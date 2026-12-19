#include "korvo_simd.h"
#include "nj2me/nj_rgb565.h"
#include "korvo_parallel.h"
#include "korvo_display.h"
#include "korvo_ppa.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static bool enabled = true;
static unsigned fills, blocks, ppa_blits;
extern void korvo_simd_fill_blocks(uint32_t *destination, const uint32_t *value, unsigned count);
extern void korvo_pie_argb565_convert_rows(uint16_t *destination, const uint32_t *source,
                                           int width, int height,
                                           int dst_stride, int src_stride);

void korvo_simd_enable(bool value) { enabled = value; }
bool korvo_simd_enabled(void) { return enabled; }
void korvo_simd_reset(void) { fills = blocks = ppa_blits = 0; }
void korvo_simd_stats(void)
{
    printf("SIMD enabled=%d core=1 fills=%u blocks128=%u ppa_blits=%u\n", enabled, fills, blocks, ppa_blits);
}

void korvo_simd_prime(void)
{
    /* This function is called by the worker on Core 1, before any VM starts.
     * Warm the task's lazy PIE state, and verify broadcast/postincrement. */
    _Alignas(16) uint32_t output[8] = {0};
    _Alignas(16) uint32_t value = 0x13579bdf;
    configASSERT(xPortGetCoreID() == 1);
    korvo_simd_fill_blocks(output, &value, 2);
    for (unsigned i = 0; i < 8; ++i) configASSERT(output[i] == value);

    /* Verify the ARGB8888->RGB565 PIE path (including a 2-byte-offset
     * destination row) before a game can call it. */
    _Alignas(16) uint32_t pixels[8];
    _Alignas(16) uint8_t raw[32] = {0};
    for (unsigned i = 0; i < 8; ++i) {
        pixels[i] = 0xff000000u | ((i * 0x35u + 0x11u) << 16) |
                    ((i * 0x51u + 0x22u) << 8) | (i * 0x73u + 0x33u);
    }
    uint16_t *dst = (uint16_t *)(raw + 2);
    korvo_pie_argb565_convert_rows(dst, pixels, 8, 1, 16, 32);
    for (unsigned i = 0; i < 8; ++i) {
        uint32_t c = pixels[i];
        uint16_t want = (uint16_t)(((c >> 8) & 0xF800u) |
                                   ((c >> 5) & 0x07E0u) | ((c >> 3) & 0x001Fu));
        if (dst[i] != want) {
            printf("PIE_CONVERT_TEST failed i=%u got=%04x want=%04x\n", i, dst[i], want);
            abort();
        }
    }
}

typedef struct {
    uint8_t *dst;
    const uint8_t *src;
    int w, h, dst_stride, src_stride;
    int paint;
} argb565_job;

static inline uint32_t argb565_load32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

static inline void argb565_store16(uint8_t *p, uint16_t v)
{
    memcpy(p, &v, sizeof(v));
}

static void argb565_scalar_rows(argb565_job *job, int first, int end)
{
    for (int y = first; y < end; ++y) {
        const uint8_t *sp = job->src + (size_t)y * job->src_stride;
        uint8_t *dp = job->dst + (size_t)y * job->dst_stride;
        int n = job->w;
        if ((((uintptr_t)sp & 3u) == 0u) && (((uintptr_t)dp & 1u) == 0u)) {
            const uint32_t *s = (const uint32_t *)sp;
            uint16_t *d = (uint16_t *)dp;
            while (n >= 2) {
                uint32_t p0 = nj_argb_to_565(*s++);
                uint32_t p1 = nj_argb_to_565(*s++);
                if (((uintptr_t)d & 3u) == 0u) {
                    *(uint32_t *)d = p0 | (p1 << 16);
                    d += 2;
                } else {
                    d[0] = (uint16_t)p0;
                    d[1] = (uint16_t)p1;
                    d += 2;
                }
                n -= 2;
            }
            if (n > 0) *d = nj_argb_to_565(*s);
        } else {
            for (int x = 0; x < n; ++x)
                argb565_store16(dp + (size_t)x * 2u, nj_argb_to_565(argb565_load32(sp + (size_t)x * 4u)));
        }
    }
}

static int argb565_row_opaque(const uint32_t *row, int n)
{
    uint32_t all = 0xFFFFFFFFu;
    int x = 0;
    for (; x + 8 <= n; x += 8) {
        all &= row[x] & row[x + 1] & row[x + 2] & row[x + 3] &
               row[x + 4] & row[x + 5] & row[x + 6] & row[x + 7];
        if (all < 0xff000000u) return 0;
    }
    for (; x < n; ++x) all &= row[x];
    return (all >> 24) == 0xFFu;
}

static inline void argb565_paint_row(argb565_job *job, int y)
{
    nj_rgb565_paint_row((uint16_t *)(job->dst + (size_t)y * job->dst_stride),
                        (const uint32_t *)(job->src + (size_t)y * job->src_stride),
                        job->w);
}

static void argb565_convert_range(argb565_job *job, int first, int end);

static void argb565_paint_range(argb565_job *job, int first, int end)
{
    /* Only the vector kernel needs a separate opacity scan. On the
     * scalar core load, classify and paint each group in one pass. */
    if (!enabled || xPortGetCoreID() != 1 || job->w < 8) {
        for (int y = first; y < end; ++y) argb565_paint_row(job, y);
        return;
    }
    /* Scan only a cache-sized run of rows before converting it. Scanning the
     * whole band first evicted the source from L1 and made the second read
     * hit PSRAM again; a row's four bytes per pixel stay resident here. */
    int chunk = 16384 / (job->w > 0 ? job->w * 4 : 1);
    if (chunk < 1) chunk = 1;
    int y = first;
    while (y < end) {
        const uint8_t *sp = job->src + (size_t)y * job->src_stride;
        if (argb565_row_opaque((const uint32_t *)sp, job->w)) {
            int limit = y + chunk;
            if (limit > end) limit = end;
            int run = y + 1;
            while (run < limit) {
                const uint8_t *next = job->src + (size_t)run * job->src_stride;
                if (!argb565_row_opaque((const uint32_t *)next, job->w)) break;
                ++run;
            }
            argb565_convert_range(job, y, run);
            y = run;
        } else {
            argb565_paint_row(job, y);
            ++y;
        }
    }
}

/* At a 43.2% split scalar PAINT now finishes in 2.32 s versus 2.71 s
 * for the vector band including opacity checks (704 full-screen calls).
 * Equalize time per band, keeping the existing raw-copy split. */
enum { ARGB565_COPY_SHARE = 432, ARGB565_PAINT_SHARE = 470 };
static void argb565_convert_range(argb565_job *job, int first, int end)
{
    int rows = end - first;
    if (rows <= 0) return;
    uint16_t *dst = (uint16_t *)(job->dst + (size_t)first * job->dst_stride);
    const uint32_t *src = (const uint32_t *)(job->src + (size_t)first * job->src_stride);
    if (enabled && xPortGetCoreID() == 1 && job->w >= 8) {
        int width8 = job->w & ~7;
        korvo_pie_argb565_convert_rows(dst, src, width8, rows,
                                       job->dst_stride, job->src_stride);
        if (width8 < job->w) {
            argb565_job tail = { (uint8_t *)dst + width8 * 2,
                                 (const uint8_t *)src + width8 * 4,
                                 job->w - width8, rows,
                                 job->dst_stride, job->src_stride, 0 };
            argb565_scalar_rows(&tail, 0, rows);
        }
    } else {
        argb565_scalar_rows(job, first, end);
    }
}

typedef struct {
    argb565_job job;
} argb565_split;

static void argb565_band(void *context, nj_u4 part)
{
    argb565_split *split = context;
    argb565_job *job = &split->job;
    int main_share = !enabled ? 500 : job->paint ? ARGB565_PAINT_SHARE : ARGB565_COPY_SHARE;
    int middle = (int)((long long)job->h * main_share / 1000);
    if (middle < 1) middle = 1;
    if (middle > job->h) middle = job->h;
    int first = part ? middle : 0;
    int end = part ? job->h : middle;
    if (job->paint) argb565_paint_range(job, first, end);
    else argb565_convert_range(job, first, end);
}

/* Synchronous 2D backend: exact ARGB8888 -> RGB565 conversion and opaque-row
 * PAINT conversion, distributed between Core 0 and the PIE-capable Core 1.
 * Full opaque copies may use the qualified PPA conversion. Translucent
 * pixels still take the exact scalar source-over blend. */
static int korvo_gfx_blit(void *ud, const nj_gfx *g, const nj_gfx_blit *blit)
{
    (void)ud;
    if (!g || !g->surf || !blit || !g->surf->pixels || blit->pixels == NULL) return NJ_GFX_ACCEL_DECLINE;
    if (g->surf->format != NJ_PIXFMT_RGB565 || blit->format != NJ_PIXFMT_ARGB8888) return NJ_GFX_ACCEL_DECLINE;
    if (blit->transform != NJ_TRANS_NONE || blit->mask || blit->xor_enabled ||
        blit->alpha != 255) return NJ_GFX_ACCEL_DECLINE;
    if (blit->rop != NJ_ROP_SET && blit->rop != NJ_ROP_PAINT && blit->rop != NJ_ROP_OPAQUE)
        return NJ_GFX_ACCEL_DECLINE;
    int w = blit->clip_w, h = blit->clip_h;
    if (w <= 0 || h <= 0 || blit->width <= 0 || blit->height <= 0) return NJ_GFX_ACCEL_DECLINE;
    if ((long long)w * h < 4096) return NJ_GFX_ACCEL_DECLINE;
    if (blit->stride <= 0 || (blit->stride & 3) != 0 || blit->stride < (nj_s8)blit->width * 4)
        return NJ_GFX_ACCEL_DECLINE;
    if (g->surf->stride <= 0 || g->surf->stride < g->surf->width * 2 ||
        ((uintptr_t)g->surf->pixels & 1u) || (g->surf->stride & 1)) return NJ_GFX_ACCEL_DECLINE;
    int64_t X0 = (int64_t)blit->dx + g->translate_x;
    int64_t Y0 = (int64_t)blit->dy + g->translate_y;
    int64_t sx = (int64_t)blit->sx + ((int64_t)blit->clip_x - X0);
    int64_t sy = (int64_t)blit->sy + ((int64_t)blit->clip_y - Y0);
    int source_width = (int)(blit->stride / 4);
    if (blit->clip_x < 0 || blit->clip_y < 0 ||
        blit->clip_x > g->surf->width - w || blit->clip_y > g->surf->height - h ||
        sx < 0 || sy < 0 || sx > source_width - w) return NJ_GFX_ACCEL_DECLINE;
    const uint8_t *src = blit->pixels + (size_t)sy * (size_t)blit->stride + (size_t)sx * 4u;
    uint8_t *dst = (uint8_t *)g->surf->pixels + (size_t)blit->clip_y * (size_t)g->surf->stride +
                   (size_t)blit->clip_x * 2u;
    if (((uintptr_t)src & 3u) != 0u) return NJ_GFX_ACCEL_DECLINE;
    /* Refuse aliases; a synchronous conversion must not overwrite unread rows. */
    uint64_t src_bytes = (uint64_t)(h - 1) * (uint64_t)blit->stride + (uint64_t)w * 4u;
    uint64_t dst_bytes = (uint64_t)(h - 1) * (uint64_t)g->surf->stride + (uint64_t)w * 2u;
    uint64_t sa = (uint64_t)(uintptr_t)src, da = (uint64_t)(uintptr_t)dst;
    if (sa < da + dst_bytes && da < sa + src_bytes) return NJ_GFX_ACCEL_DECLINE;
    if (korvo_ppa_enabled() && w <= 4095 && h <= 4095 && w*h >= 16384 &&
        blit->stride == w*4 && g->surf->stride == w*2 && blit->rop != NJ_ROP_PAINT &&
        korvo_display_argb565((uint16_t *)dst, (const uint32_t *)src, w, h)) {
        ++ppa_blits;
        return NJ_GFX_ACCEL_DONE;
    }
    argb565_split split = {{ dst, src, w, h, g->surf->stride, (int)blit->stride,
                             blit->rop == NJ_ROP_PAINT }};
    if (korvo_parallel_enabled() && xPortGetCoreID() == 0)
        korvo_parallel_run(NULL, argb565_band, &split, 2u);
    else if (split.job.paint)
        argb565_paint_range(&split.job, 0, h);
    else
        argb565_convert_range(&split.job, 0, h);
    return NJ_GFX_ACCEL_DONE;
}

static const nj_gfx_accel korvo_gfx_backend = {
    NJ_GFX_ACCEL_VERSION, NULL, korvo_gfx_blit
};

const nj_gfx_accel *korvo_gfx_accel_get(void) { return &korvo_gfx_backend; }

typedef struct {
    const nj_surface *surface;
    int x, y, w, h, bpp;
    _Alignas(16) uint32_t value;
} fill_job;

static void fill_band(void *context, nj_u4 part)
{
    fill_job *job = context;
    int split = job->h * NJ_PARALLEL_SPLIT_PERMILLE / 1000;
    if (split < 1) split = 1;
    if (split > job->h) split = job->h;
    int first = part ? split : 0;
    int end = part ? job->h : split;
    bool vector = enabled && xPortGetCoreID() == 1;
    for (int y = first; y < end; ++y) {
        uint8_t *destination = (uint8_t *)job->surface->pixels +
            (job->y+y)*job->surface->stride + job->x*job->bpp;
        unsigned bytes = job->w*job->bpp;
        while (((uintptr_t)destination & 15u) && bytes >= (unsigned)job->bpp) {
            memcpy(destination, &job->value, job->bpp);
            destination += job->bpp; bytes -= job->bpp;
        }
        unsigned count = bytes/16;
        if (count) {
            if (vector) {
                korvo_simd_fill_blocks((uint32_t *)destination, &job->value, count);
                blocks += count;
            } else {
                uint32_t *words = (uint32_t *)destination;
                for (unsigned i = 0; i < count*4; ++i) words[i] = job->value;
            }
            destination += count*16; bytes -= count*16;
        }
        while (bytes) {
            memcpy(destination, &job->value, job->bpp);
            destination += job->bpp; bytes -= job->bpp;
        }
    }
}

int korvo_simd_fill_rect(void *ud, const nj_surface *surface,
                         int x, int y, int w, int h, nj_u4 packed_color)
{
    (void)ud;
    if (korvo_ppa_fill(surface, x, y, w, h, packed_color)) return 1;
    int bpp = surface->format == NJ_PIXFMT_RGB565 ? 2 :
              surface->format == NJ_PIXFMT_ARGB8888 ? 4 : 0;
    if (!korvo_parallel_enabled() || !bpp || w <= 0 || h < 4 ||
        (size_t)w*h < 4096 || surface->bpp != bpp ||
        ((uintptr_t)surface->pixels % bpp) || surface->stride % bpp) return 0;
    uint32_t word = bpp == 2 ? (packed_color & 0xffffu)*0x10001u : packed_color;
    fill_job job = {surface, x, y, w, h, bpp, word};
    korvo_parallel_run(NULL, fill_band, &job, 2);
    ++fills;
    return 1;
}

/* Exercise both bands on real PSRAM. Odd width, padding and an offset
 * destination cover the vector tail and stores between cache lines. */
static unsigned test_argb565(nj_surface *surface, uint8_t *actual,
                             uint8_t *expected, size_t size)
{
    enum { PITCH = 137, HEIGHT = 73 };
    uint32_t *src = heap_caps_malloc(PITCH * HEIGHT * sizeof(*src),
                                     MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!src) return 1;
    nj_surface reference = *surface;
    reference.pixels = expected + ((uint8_t *)surface->pixels - actual);
    nj_gfx g = {.surf = surface};
    nj_gfx_blit blit = {
        .pixels = (const uint8_t *)src, .stride = PITCH * 4, .format = NJ_PIXFMT_ARGB8888,
        .width = 131, .height = HEIGHT, .dx = 2, .dy = 5, .alpha = 255,
        .clip_x = 4, .clip_y = 5, .clip_w = 129, .clip_h = HEIGHT,
        .transform = NJ_TRANS_NONE, .rop = NJ_ROP_PAINT,
    };
    unsigned errors = 0;
    for (int pass = 0; pass < 4; ++pass) {
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < PITCH; ++x) {
                uint32_t v = (y * PITCH + x) * 2654435761u;
                if (pass == 0 || (pass == 3 && y % 3)) v |= 0xff000000u;
                else if (pass == 1) v &= 0x00ffffffu;
                src[y * PITCH + x] = v;
                if (x >= 2 && x < 131) nj_gfx_blend_pixel(&reference, x + 2, y + 5, v, 255);
            }
        }
        if (korvo_gfx_blit(NULL, &g, &blit) != NJ_GFX_ACCEL_DONE ||
            memcmp(actual, expected, size) != 0) ++errors;
    }
    heap_caps_free(src);
    printf("ARGB565_TEST rounds=4 mismatches=%u\n", errors);
    return errors;
}

void korvo_simd_test(void)
{
    bool ppa = korvo_ppa_enabled();
    korvo_ppa_enable(false);
    unsigned mismatches = 0, rounds = 0;
    for (int bpp = 2; bpp <= 4; bpp += 2) {
        int stride = 137*bpp+8;
        size_t size = stride*83+128;
        uint8_t *output = heap_caps_aligned_alloc(64, (size+63)&~(size_t)63, MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        uint8_t *expected = heap_caps_malloc(size, MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if (!output || !expected) {
            heap_caps_free(output); heap_caps_free(expected);
            korvo_ppa_enable(ppa);
            puts("SIMD_TEST allocation failed"); return;
        }
        memset(output, 0xa5, size); memset(expected, 0xa5, size);
        nj_surface surface = {.pixels = output+64+bpp, .width = 137, .height = 83,
            .stride = stride, .format = bpp == 2 ? NJ_PIXFMT_RGB565 : NJ_PIXFMT_ARGB8888, .bpp = bpp};
        for (unsigned n = 0; n < 64; ++n) {
            uint32_t value = n*1664525u+1013904223u;
            if (!korvo_simd_fill_rect(NULL, &surface, 3, 5, 129, 73, value)) {
                ++mismatches; break;
            }
            for (int y = 5; y < 78; ++y) for (int x = 3; x < 132; ++x)
                memcpy(expected+64+bpp+y*stride+x*bpp, &value, bpp);
            mismatches += memcmp(output, expected, size) != 0;
            ++rounds;
        }
        if (bpp == 2) mismatches += test_argb565(&surface, output, expected, size);
        heap_caps_free(output); heap_caps_free(expected);
    }
    printf("SIMD_TEST rounds=%u mismatches=%u core=1 blocks128=%u\n", rounds, mismatches, blocks);
    korvo_ppa_enable(ppa);
}
