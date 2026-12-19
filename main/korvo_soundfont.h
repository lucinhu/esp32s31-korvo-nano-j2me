#pragma once

/* esp_midi headers leave structure packing enabled; contain that setting. */
#pragma pack(push)
#include "esp_midi_sound.h"
#include "esp_midi_sf_parse.h"
#pragma pack(pop)

#include "korvo_voice.h"
#include "korvo_midi_file.h"

/* Set once before playback. The owning Player outlives this loader. */
void korvo_soundfont_timing(esp_midi_lib_loader_handle_t handle, const korvo_midi_timing *timing);

esp_midi_lib_cfg_t korvo_soundfont_config(void);
/* The owner slot must outlive the loader; deletion clears it. */
esp_midi_lib_cfg_t korvo_soundfont_config_for_owner(esp_midi_lib_loader_handle_t *owner);

/* Bind at each synthesis task's entry, including resume with existing voices. */
void korvo_soundfont_bind(esp_midi_lib_loader_handle_t handle);

/* Release only idle PCM from the current synthesis task's loader. */
void korvo_soundfont_trim(void);

/* External SF2 samples keep their original gain staging. */
int korvo_soundfont_headroom(esp_midi_lib_loader_handle_t handle);
