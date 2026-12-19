/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 lucinhu and nano_j2me contributors */
#pragma once
#include "nj_gm.h"

typedef nj_gm_stats korvo_gm_stats;

typedef int (*korvo_gm_output)(void *ctx, int16_t *pcm, unsigned frames);
/* Input is a validated, single-track SMF from korvo_midi_file_prepare.
 * Return 1 on completion, 0 on interruption or invalid input, -1 on OOM. */
int korvo_gm_play(const uint8_t *data, uint32_t size, korvo_gm_output output,
                  void *ctx, korvo_gm_stats *stats);
