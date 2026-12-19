#include "korvo_midi_file.h"
#include "esp_heap_caps.h"
#include <stdbool.h>
#include <string.h>

#define MAX_INPUT (512u * 1024u)
#define MAX_OUTPUT (2u * MAX_INPUT)
#define MAX_TRACKS 64u
#define MAX_DELTA 0x0fffffffu

typedef struct {
    uint32_t offset, end, body, length;
    uint64_t tick;
    unsigned running, status;
    bool ready, repair;
} track_cursor;

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int vlq(const uint8_t *data, uint32_t end, uint32_t *offset, uint32_t *value)
{
    *value = 0;
    for (unsigned i = 0; i < 4 && *offset < end; ++i) {
        unsigned b = data[(*offset)++];
        *value = (*value << 7) | (b & 127u);
        if (!(b & 128u)) return 1;
    }
    return 0;
}

/* Read one bounded event. Running status belongs to its source track. */
static int next_event(const uint8_t *data, track_cursor *track)
{
    uint32_t offset = track->offset, delta, count;
    track->ready = track->repair = false;
    if (offset == track->end) return 1;
    if (!vlq(data, track->end, &offset, &delta) || offset >= track->end) return 0;
    track->tick += delta;
    unsigned status = data[offset];
    if (status & 128u) {
        ++offset;
        if (status < 240u) track->running = status;
    } else status = track->running;
    track->body = offset;
    track->status = status;
    if (status >= 128u && status < 240u) {
        count = (status & 224u) == 192u ? 1u : 2u;
        if (count > track->end - offset) return 0;
        /* A few handset exporters use inclusive pan 0..128 or store
         * a drum kit ID in an unsigned byte. Only repair these known
         * fixed-width fields. Never guess the width of a broken event. */
        if (status == 0xc9u && data[offset] >= 128u && data[offset] < 240u) {
            track->repair = true;
        } else if ((status & 240u) == 176u && data[offset] == 10u &&
                   data[offset + 1] == 128u) {
            track->repair = true;
        } else if ((data[offset] & 128u) || (count == 2u && (data[offset + 1] & 128u))) {
            return 0;
        }
        offset += count;
    } else if (status == 255u || status == 240u || status == 247u) {
        if (status == 255u) {
            if (offset >= track->end) return 0;
            ++offset;
        } else track->running = 0;
        if (!vlq(data, track->end, &offset, &count) || count > track->end - offset) return 0;
        if (status == 255u && data[track->body] == 47u && count != 0) return 0;
        offset += count;
    } else return 0;
    track->offset = offset;
    track->length = offset - track->body;
    track->ready = true;
    return 1;
}

static uint32_t write_delta(uint8_t *output, uint64_t delta)
{
    if (delta > MAX_DELTA) return 0;
    unsigned bytes = 1;
    for (uint64_t value = delta; value >>= 7;) ++bytes;
    if (output) for (unsigned i = 0; i < bytes; ++i)
        output[i] = ((delta >> (7u * (bytes - 1u - i))) & 127u) | (i + 1u < bytes ? 128u : 0u);
    return bytes;
}

/* Different instruments commonly play the same pitch at once. Pair
 * note-on/off by channel as well as key so a long string note does not
 * inflate the buffer for a short harp note. Only this scan needs the
 * onset timestamps. A failed scratch allocation keeps full-length PCM. */
typedef struct {
    uint64_t start[16][128];
    uint16_t effects;
} note_scan;

static void scan_note(note_scan *scan, korvo_midi_timing *timing, unsigned status,
                      const uint8_t *body, uint64_t now, uint32_t units_per_ms)
{
    unsigned type = status & 0xf0u;
    unsigned channel = status & 15u;
    if (channel == 9) return; /* percussion has instrument-specific tails */
    if (type == 0xe0 || (type == 0xb0 && body[1] >= 64 &&
                         (body[0] == 64 || body[0] == 66 || body[0] == 69))) {
        scan->effects |= (uint16_t)(1u << channel);
        return;
    }
    if (type != 0x80 && type != 0x90) return;
    unsigned key = body[0];
    uint8_t *span = &timing->quarters[channel][key];
    uint64_t *start = &scan->start[channel][key];
    if (type == 0x90 && body[1]) {
        if (*start) *span = 16; /* ambiguous same-channel retrigger */
        *start = now + 1u;
    } else if (*start) {
        uint64_t ms = (now + 1u - *start) / units_per_ms;
        /* Retain at least 500 ms beyond note-off, including the fade. */
        unsigned slices = ms >= 3250 ? 16 : 3u + (unsigned)ms / 250u;
        if (slices > *span) *span = (uint8_t)slices;
        *start = 0;
    }
}

/* Two passes give an exact allocation without storing an event list. Stable
 * ordering by tick, then source track, preserves same-tick controller changes. */
static uint32_t merge(const uint8_t *data, uint32_t input_size,
                      unsigned count, uint8_t *output, korvo_midi_timing *timing,
                      note_scan *notes, bool *repaired)
{
    /* One cursor array for both passes keeps the stack bounded even for
     * large arrangements. Re-read chunk offsets on the writing pass. */
    uint32_t offset = 8u + be32(data + 4);
    track_cursor tracks[MAX_TRACKS] = {0};
    for (unsigned i = 0; i < count; ++i) {
        if (input_size - offset < 8u || memcmp(data + offset, "MTrk", 4)) return 0;
        uint32_t length = be32(data + offset + 4);
        offset += 8;
        if (!length || length > input_size - offset) return 0;
        tracks[i].offset = offset; tracks[i].end = offset + length;
        offset += length;
    }
    if (offset != input_size) return 0;
    uint32_t size = 22;
    uint64_t previous = 0, finish = 0, elapsed = 0;
    uint32_t tempo = 500000;
    uint32_t units_per_ms = ((uint32_t)data[12] * 256u + data[13]) * 1000u;
    /* Accumulate tick*microseconds without rounding at each event. Cap
     * before overflow at one millisecond past MMAPI's port range. */
    uint64_t limit = ((uint64_t)UINT32_MAX + 1u) * units_per_ms;
    for (unsigned i = 0; i < count; ++i) if (!next_event(data, &tracks[i])) return 0;
    while (true) {
        unsigned selected = count;
        for (unsigned i = 0; i < count; ++i) {
            if (tracks[i].tick > finish) finish = tracks[i].tick;
            if (tracks[i].ready && (selected == count || tracks[i].tick < tracks[selected].tick)) selected = i;
        }
        if (selected == count) break;
        track_cursor *track = &tracks[selected];
        /* Source EOTs terminate only their own tracks, never the merged song. */
        if (track->status == 255u && data[track->body] == 47u) {
            if (track->offset != track->end) {
                /* Some single-track files include one NUL padding byte
                 * in MTrk's declared size. Reject any other trailing data. */
                if (track->end - track->offset != 1u || data[track->offset]) return 0;
                *repaired = true;
            }
            track->ready = false;
            continue;
        }
        if (track->repair) *repaired = true;
        uint32_t delta_size = write_delta(NULL, track->tick - previous);
        if (!delta_size || size > MAX_OUTPUT - delta_size - 1u ||
            track->length > MAX_OUTPUT - size - delta_size - 1u) return 0;
        if (output) {
            write_delta(output + size, track->tick - previous);
            output[size + delta_size] = track->status;
            uint8_t *body = output + size + delta_size + 1u;
            memcpy(body, data + track->body, track->length);
            if (track->repair) {
                if (track->status == 0xc9u) body[0] &= 127u;
                else body[1] = 127u;
            }
        }
        if (timing) {
            if (elapsed < limit) elapsed += (track->tick - previous) * tempo;
            if (notes && track->status < 240u)
                scan_note(notes, timing, track->status, data + track->body, elapsed, units_per_ms);
            if (track->status == 255u && data[track->body] == 81u) {
                uint32_t pos = track->body + 1, length;
                if (vlq(data, track->offset, &pos, &length) && length == 3) {
                    uint32_t us = (uint32_t)data[pos] << 16 | (uint32_t)data[pos+1] << 8 | data[pos+2];
                    if (us) tempo = us;
                }
            }
        }
        size += delta_size + 1u + track->length;
        previous = track->tick;
        if (!next_event(data, track)) return 0;
    }
    uint32_t delta_size = write_delta(NULL, finish - previous);
    if (!delta_size || size > MAX_OUTPUT - delta_size - 3u) return 0;
    if (output) {
        write_delta(output + size, finish - previous);
        output[size + delta_size] = 255;
        output[size + delta_size + 1u] = 47;
        output[size + delta_size + 2u] = 0;
    }
    if (timing) {
        if (elapsed < limit) elapsed += (finish - previous) * tempo;
        timing->duration_ms = elapsed >= limit ? 0 : (uint32_t)(elapsed / units_per_ms);
        if (notes) {
            for (unsigned ch = 0; ch < 16; ++ch) {
                for (unsigned key = 0; key < 128; ++key) {
                    if (elapsed >= limit || notes->start[ch][key] || (notes->effects & (1u << ch)))
                        timing->quarters[ch][key] = 0;
                }
            }
        }
    }
    return size + delta_size + 3u;
}

int korvo_midi_file_prepare(const uint8_t *data, uint32_t size,
                           uint8_t **output, uint32_t *output_size)
{
    return korvo_midi_file_prepare_timed(data, size, output, output_size, NULL);
}

int korvo_midi_file_prepare_timed(const uint8_t *data, uint32_t size,
                                 uint8_t **output, uint32_t *output_size,
                                 korvo_midi_timing *timing)
{
    korvo_midi_timing result = {0};
    if (timing) *timing = result;
    if (!output || !output_size) return 0;
    *output = NULL; *output_size = 0;
    if (!data || size < 14u || size > MAX_INPUT || memcmp(data, "MThd", 4) ||
        data[8] || data[9] > 1 || data[10] || !data[11] || data[11] > MAX_TRACKS ||
        (data[9] == 0 && data[11] != 1) || (data[12] & 128u) || !(data[12] | data[13])) return 0;
    uint32_t header = be32(data + 4);
    if (header < 6u || header > size - 8u) return 0;
    unsigned count = data[11];
    note_scan *notes = timing ? heap_caps_calloc(1, sizeof(*notes),
                                               MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : NULL;
    bool repaired = false;
    uint32_t normalized_size = merge(data, size, count, NULL, timing ? &result : NULL, notes, &repaired);
    if (notes) heap_caps_free(notes);
    if (!normalized_size) return 0;
    /* Keep conforming format-0 bytes unchanged, including original
     * running-status encoding. Multi-track input always becomes format 0. */
    bool verbatim = data[9] == 0 && !repaired;
    uint32_t bytes = verbatim ? size : normalized_size;
    uint8_t *copy = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!copy) return 0;
    if (verbatim) memcpy(copy, data, bytes);
    else {
        if (merge(data, size, count, copy, NULL, NULL, &repaired) != bytes) { heap_caps_free(copy); return 0; }
        memcpy(copy, "MThd\0\0\0\6\0\0\0\1", 12);
        copy[12] = data[12]; copy[13] = data[13];
        memcpy(copy + 14, "MTrk", 4);
        uint32_t length = bytes - 22u;
        for (unsigned i = 0; i < 4; ++i) copy[18 + i] = length >> (24u - i * 8u);
    }
    if (timing) *timing = result;
    *output = copy; *output_size = bytes;
    return 1;
}

int korvo_midi_walk(const uint8_t *data, uint32_t size, unsigned rate,
                    korvo_midi_event visit, void *ctx)
{
    if (!data || !visit || size < 22 || rate > 192000 || !rate ||
        memcmp(data, "MThd", 4) || data[8] || data[9] || data[10] || data[11] != 1)
        return 0;
    uint32_t header = be32(data + 4);
    if (header < 6 || header > size - 16 || memcmp(data + 8 + header, "MTrk", 4) ||
        be32(data + header + 12) != size - 16 - header) return 0;
    uint64_t units = ((unsigned)data[12] * 256u + data[13]) * 1000000ULL;
    if (!units || data[12] >= 128) return 0;
    track_cursor t = { .offset = header + 16, .end = size };
    uint64_t previous = 0, remainder = units / 2;
    uint32_t tempo = 500000;
    while (t.offset < size) {
        if (!next_event(data, &t) || !t.ready || t.repair) return 0;
        /* Split before multiplying so even a maximum VLQ gap cannot wrap. */
        uint64_t delta = (t.tick - previous) * tempo;
        uint64_t fractional = (delta % units) * rate + remainder;
        uint64_t frames = (delta / units) * rate + fractional / units;
        remainder = fractional % units;
        previous = t.tick;
        if (!visit(ctx, frames, t.status, data + t.body)) return 0;
        if (t.status == 255 && data[t.body] == 81) {
            uint32_t pos = t.body + 1, length;
            if (vlq(data, t.offset, &pos, &length) && length == 3) {
                unsigned us = ((unsigned)data[pos] << 16) | ((unsigned)data[pos+1] << 8) | data[pos+2];
                if (us) tempo = us;
            }
        }
    }
    return 1;
}
