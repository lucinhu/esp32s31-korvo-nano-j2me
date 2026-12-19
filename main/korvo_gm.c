/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 lucinhu and nano_j2me contributors */
/* The board consumes mono blocks. nano_j2me owns the instrument bank and
 * mixer. The adapter retains only the current block and the playback sink. */
#include "korvo_gm.h"
#include "korvo_midi_file.h"
#include "korvo_voice.h"
#include <stdlib.h>

enum { BLOCK = 256 };
typedef struct {
    nj_gm_synth synth;
    int16_t buffer[BLOCK];
    unsigned used;
    korvo_gm_output output;
    void *ctx;
} player;

static int render(player *p, unsigned n)
{
    int32_t mix[BLOCK];
    nj_gm_mix(&p->synth, mix, NULL, n);
    for (unsigned i = 0; i < n; ++i)
        p->buffer[p->used++] = nj_gm_limit(&p->synth, mix[i]);
    if (p->used != BLOCK) return 1;
    p->used = 0;
    return p->output(p->ctx, p->buffer, BLOCK);
}

static int event(void *ctx, uint64_t frames, unsigned status, const uint8_t *body)
{
    player *p = ctx;
    while (frames) {
        unsigned n = BLOCK - p->used;
        if (frames < n) n = (unsigned)frames;
        if (!render(p, n)) return 0;
        frames -= n;
    }
    if (status < 0xf0)
        nj_gm_event(&p->synth, status, body[0], (status & 0xe0) == 0xc0 ? 0 : body[1]);
    return 1;
}

int korvo_gm_play(const uint8_t *data, uint32_t size, korvo_gm_output output,
                  void *ctx, korvo_gm_stats *stats)
{
    if (!stats || !output) return 0;
    *stats = (korvo_gm_stats){0};
    player *p = calloc(1, sizeof(*p));
    if (!p) return -1;
    p->output = output;
    p->ctx = ctx;
    nj_gm_init(&p->synth, KORVO_MIDI_RATE);
    int ok = korvo_midi_walk(data, size, KORVO_MIDI_RATE, event, p);
    if (ok && p->used) ok = output(ctx, p->buffer, p->used);
    *stats = p->synth.stats;
    free(p);
    return ok;
}
