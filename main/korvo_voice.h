#pragma once
#include <stdint.h>

#define KORVO_MIDI_RATE 22050u
#define KORVO_DRUM_KIT 128u
extern const int16_t korvo_sine[256];

/* Program 0..127 or KORVO_DRUM_KIT. PCM is immutable and shareable between
 * voices: the mixer owns playback position, velocity and note-off release. */
unsigned korvo_voice_frames(unsigned program, unsigned note);
void korvo_voice_render(int16_t *out, unsigned program, unsigned note, unsigned frames, int headroom);

/* Built-in voices reserve two bits before the SDK's 16-bit mixer. Restore
 * solo level, then compress peaks progressively without a hard clip. */
static inline int korvo_voice_mix(int sample)
{
    int a = sample < 0 ? -sample : sample;
    int v = a <= 3500 ? a * 4 : a <= 8000 ? 14000 + (a - 3500) * 2 :
            23000 + (a - 8000) / 3;
    return sample < 0 ? -v : v;
}
