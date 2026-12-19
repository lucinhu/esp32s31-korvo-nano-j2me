#pragma once

/* Keep enough PCM ahead of playback to cover short producer stalls. */
#define AUDIO_QUEUE_MS 160
/* The MIDI producer expands several voices at once on a chord. Use
 * spare capacity in the same fixed queue, without delaying short SFX. */
#define MIDI_QUEUE_MS 210
#define AUDIO_DRAIN_MS (MIDI_QUEUE_MS + 40)
