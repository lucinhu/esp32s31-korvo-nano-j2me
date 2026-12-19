/* SPDX-License-Identifier: MIT */
#include "korvo_gm.h"
#include "korvo_midi_file.h"
#include "korvo_voice.h"
#include "esp_heap_caps.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *heap_caps_calloc(size_t count, size_t size, unsigned caps)
{
    (void)caps;
    return calloc(count, size);
}

void *heap_caps_malloc(size_t size, unsigned caps)
{
    (void)caps;
    return malloc(size);
}

void heap_caps_free(void *p) { free(p); }

typedef struct {
    unsigned frames, nonzero, peak, cancel;
    uint64_t early, late;
    FILE *output;
} sink;

static int consume(void *ctx, int16_t *pcm, unsigned frames)
{
    sink *s = ctx;
    assert(frames > 0 && frames <= 256);
    if (s->output && fwrite(pcm, sizeof(*pcm), frames, s->output) != frames) return 0;
    for (unsigned i = 0; i < frames; ++i) {
        unsigned a = abs(pcm[i]);
        assert(a <= 32000u);
        s->nonzero += a != 0;
        if (a > s->peak) s->peak = a;
        if (s->frames < KORVO_MIDI_RATE / 4) s->early += a;
        if (s->frames >= KORVO_MIDI_RATE / 2) s->late += a;
        ++s->frames;
    }
    return !s->cancel;
}

static int run(const uint8_t *track, unsigned len, sink *s, korvo_gm_stats *stats)
{
    uint8_t file[1024] = {'M','T','h','d',0,0,0,6,0,0,0,1,0,96,'M','T','r','k',0,0,0,0};
    assert(len <= sizeof(file) - 22);
    file[20] = len >> 8;
    file[21] = len;
    memcpy(file + 22, track, len);
    return korvo_gm_play(file, 22 + len, consume, s, stats);
}

static void test_gm(void)
{
    korvo_gm_stats stats;
    for (unsigned i = 0; i < NJ_GM_PATCHES; ++i) {
        int drums = i >= 128;
        uint8_t t[] = {0,192,drums ? 0 : i, 0,drums ? 153 : 144,drums ? NJ_GM_DRUM_MIN+i-128 : 69,100,
                       96,255,47,0};
        sink s = {0};
        assert(run(t, sizeof(t), &s, &stats));
        assert(s.frames == 11025 && s.nonzero > 0 && stats.notes == 1 && !stats.stolen);
    }
    /* Running status, note-on velocity zero, sustain and channel volume. */
    uint8_t legato[] = {0,192,99, 0,176,64,127, 0,144,69,108, 12,69,0,
                        120,176,64,0, 60,255,47,0};
    sink sustained = {0}, dry = {0}, mute = {0}, cancel = {.cancel = 1};
    assert(run(legato, sizeof(legato), &sustained, &stats) && sustained.frames == KORVO_MIDI_RATE);
    assert(stats.notes == 1 && stats.controllers == 2);
    legato[6] = 0;
    assert(run(legato, sizeof(legato), &dry, &stats) && sustained.late > 10 * dry.late);
    legato[5] = 7;
    assert(run(legato, sizeof(legato), &mute, &stats) && !mute.nonzero);
    assert(!run(legato, sizeof(legato), &cancel, &stats) && cancel.frames == 256);
    /* A short, self-contained MIDI file must not lose a partial PCM block.
     * A mid-track tempo change alters the second quarter's frame count. */
    uint8_t tempo[] = {0,192,40, 0,144,60,100, 48,224,127,127,
                       48,255,81,3,3,208,144, 0,128,60,0, 96,255,47,0};
    sink two = {0};
    assert(run(tempo, sizeof(tempo), &two, &stats));
    assert(two.frames == 16538 && stats.peak == 2 && !stats.stolen);
    assert(!run(tempo, sizeof(tempo) - 1, &two, &stats));
    /* A stuck pedal must not accumulate every re-strike indefinitely. */
    uint8_t repeats[1000] = {0,192,99, 0,176,64,127};
    unsigned pos = 7;
    for (unsigned i = 0; i < 140; ++i) {
        memcpy(repeats + pos, "\0\x90\x45\x64\x18\x45\0", 7);
        pos += 7;
    }
    memcpy(repeats + pos, "\x60\xff\x2f\0", 4);
    sink pedal = {0};
    assert(run(repeats, pos + 4, &pedal, &stats));
    assert(stats.notes == 140 && !stats.stolen && stats.peak < 32);
    /* 160 sustained notes force deterministic voice replacement. */
    uint8_t many[700] = {0,192,99};
    unsigned n = 3;
    for (unsigned i = 0; i < 160; ++i) {
        many[n++] = 0; many[n++] = 144; many[n++] = i % 128; many[n++] = 110;
    }
    memcpy(many + n, "\x60\xff\x2f\0", 4);
    sink dense = {0};
    assert(run(many, n + 4, &dense, &stats));
    /* One note can start several layers. Account for each allocation. */
    assert(stats.notes == 160 && stats.peak == 128 && stats.stolen > 0 && dense.nonzero);
    assert(stats.peak + stats.stolen == stats.notes * nj_gm_patches[99].count);
    puts("GM bank, time, release, sustain, silence, cancellation and bounded polyphony passed");
}

/* For comparisons pass a local MIDI path and an optional 22,050 Hz S16
 * mono output path. The same normalizer and mixer run on the board. */
int main(int argc, char **argv)
{
    if (argc == 1) { test_gm(); return 0; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    uint8_t *buf = malloc(512 * 1024u + 1);
    assert(buf);
    size_t len = fread(buf, 1, 512 * 1024u + 1, f);
    fclose(f);
    uint8_t *data;
    uint32_t size;
    int valid = korvo_midi_file_prepare(buf, len, &data, &size);
    free(buf);
    if (!valid) return 3;
    sink s = {0};
    if (argc == 3) {
        s.output = fopen(argv[2], "wb");
        if (!s.output) { free(data); return 4; }
    }
    korvo_gm_stats stats;
    int ok = korvo_gm_play(data, size, consume, &s, &stats);
    free(data);
    if (s.output && fclose(s.output)) return 5;
    printf("GM frames=%u nonzero=%u peak=%u notes=%u layers=%u stolen=%u limited=%u\n",
           s.frames, s.nonzero, s.peak, stats.notes, stats.peak, stats.stolen, stats.limited);
    return ok == 1 ? 0 : 6;
}
