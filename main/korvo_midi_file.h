#pragma once
#include <stdint.h>

/* Validate SMF 0/1 and return an owned PSRAM copy. Format 1 is merged into
 * format 0 because esp_midi 1.1.0's high-level player reads only track zero.
 * Release the result with heap_caps_free(). Failure leaves outputs empty. */
int korvo_midi_file_prepare(const uint8_t *data, uint32_t size,
                           uint8_t **output, uint32_t *output_size);

typedef struct {
    uint32_t duration_ms;     /* zero for empty or unrepresentable duration */
    /* Longest note for each channel and key, including release time.
     * Zero means unknown. Never shorten an ambiguous or sustained note. */
    uint8_t quarters[16][128];  /* 250 ms units, maximum 16 */
} korvo_midi_timing;

int korvo_midi_file_prepare_timed(const uint8_t *data, uint32_t size,
                                 uint8_t **output, uint32_t *output_size,
                                 korvo_midi_timing *timing);

/* Walk a prepared single track without allocating an event list. Each event
 * follows exactly 'frames' output samples at the supplied playback rate. */
typedef int (*korvo_midi_event)(void *ctx, uint64_t frames, unsigned status, const uint8_t *body);
int korvo_midi_walk(const uint8_t *data, uint32_t size, unsigned rate,
                    korvo_midi_event visit, void *ctx);
