#include "korvo_voice.h"
#include <math.h>

const int16_t korvo_sine[256] = {
    0, 804, 1608, 2410, 3212, 4011, 4808, 5602,
    6393, 7179, 7962, 8739, 9512, 10278, 11039, 11793,
    12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530,
    18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
    23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790,
    27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
    30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971,
    32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
    32767, 32757, 32728, 32678, 32609, 32521, 32412, 32285,
    32137, 31971, 31785, 31580, 31356, 31113, 30852, 30571,
    30273, 29956, 29621, 29268, 28898, 28510, 28105, 27683,
    27245, 26790, 26319, 25832, 25329, 24811, 24279, 23731,
    23170, 22594, 22005, 21403, 20787, 20159, 19519, 18868,
    18204, 17530, 16846, 16151, 15446, 14732, 14010, 13279,
    12539, 11793, 11039, 10278, 9512, 8739, 7962, 7179,
    6393, 5602, 4808, 4011, 3212, 2410, 1608, 804,
    0, -804, -1608, -2410, -3212, -4011, -4808, -5602,
    -6393, -7179, -7962, -8739, -9512, -10278, -11039, -11793,
    -12539, -13279, -14010, -14732, -15446, -16151, -16846, -17530,
    -18204, -18868, -19519, -20159, -20787, -21403, -22005, -22594,
    -23170, -23731, -24279, -24811, -25329, -25832, -26319, -26790,
    -27245, -27683, -28105, -28510, -28898, -29268, -29621, -29956,
    -30273, -30571, -30852, -31113, -31356, -31580, -31785, -31971,
    -32137, -32285, -32412, -32521, -32609, -32678, -32728, -32757,
    -32767, -32757, -32728, -32678, -32609, -32521, -32412, -32285,
    -32137, -31971, -31785, -31580, -31356, -31113, -30852, -30571,
    -30273, -29956, -29621, -29268, -28898, -28510, -28105, -27683,
    -27245, -26790, -26319, -25832, -25329, -24811, -24279, -23731,
    -23170, -22594, -22005, -21403, -20787, -20159, -19519, -18868,
    -18204, -17530, -16846, -16151, -15446, -14732, -14010, -13279,
    -12539, -11793, -11039, -10278, -9512, -8739, -7962, -7179,
    -6393, -5602, -4808, -4011, -3212, -2410, -1608, -804
};

/* Four GM programs share one spectral family. Program-specific brightness,
 * onset and decay give the variants separate cache identities. Relative
 * harmonic strengths are normalised after removing partials above Nyquist. */
typedef struct {
    uint8_t partial[8];
    uint16_t attack_ms, decay_ms;
    uint8_t sustain, chorus;
} patch;

static const patch bank[32] = {
    {{100,43,22,12, 7, 4, 2,1},  3, 610,  6, 0}, /* piano */
    {{100,15,31, 2, 9, 1, 4,0},  5, 460, 12, 0}, /* electric keys */
    {{100, 3, 1,52, 0, 3, 0,9},  1, 350,  1, 0}, /* bells */
    {{100, 7, 2,35, 1, 0, 0,3},  2, 180,  0, 0}, /* mallets */
    {{100,67,23,44, 0,12, 0,8},  8,  85, 91, 2}, /* organ */
    {{100,75,58,33,29,16,14,8}, 22, 110, 72, 3}, /* accordion */
    {{100,56,25, 5,12, 7, 3,4},  2, 370,  4, 0}, /* nylon / steel */
    {{100,73,49,32,26,20,13,9},  4, 510, 22, 1}, /* electric guitar */
    {{100,41,18, 9, 5, 1, 1,0},  3, 300, 21, 0}, /* bass */
    {{100,27,49, 9,11, 6, 4,1},  6, 205, 40, 0}, /* synth bass */
    {{100,72,45,28,22,14,10,7}, 32, 180, 76, 2}, /* bowed strings */
    {{100,45,24,15, 8, 3, 2,1},  2, 260,  3, 0}, /* pizzicato / harp */
    {{100,58,34,28,16,12, 8,5}, 58, 300, 79, 3}, /* ensemble */
    {{100,18,31,11,19, 4, 2,1}, 72, 215, 82, 2}, /* choir */
    {{100,82,62,42,25,18,12,8}, 16, 145, 73, 0}, /* trumpet */
    {{100,59,32,21,13, 9, 6,4}, 27, 240, 78, 1}, /* horn */
    {{100,62,39,30,11,19, 5,6}, 13, 170, 73, 0}, /* sax */
    {{100, 8,57, 4,25, 4,13,2}, 19, 180, 81, 0}, /* reed */
    {{100,15, 6, 2, 1, 0, 0,0}, 25, 160, 84, 0}, /* flute */
    {{100, 6, 1, 0, 0, 0, 0,0}, 12, 185, 72, 1}, /* whistle */
    {{100, 0,33, 0,20, 0,14,0},  4, 135, 75, 0}, /* square lead */
    {{100,51,33,25,20,17,14,9},  8, 190, 68, 2}, /* saw lead */
    {{100,31,15,13, 4, 6, 2,3}, 95, 485, 78, 4}, /* warm pad */
    {{100,14,31, 4, 9, 2, 8,2},115, 390, 73, 3}, /* glass pad */
    {{100,22, 3,28, 8,16, 0,9}, 55, 345, 39, 4}, /* effects */
    {{100, 5,24, 0,37, 5, 8,1},  9, 455, 31, 3},
    {{100,75,47,37,15,21, 8,5},  2, 235,  9, 1}, /* ethnic strings */
    {{100,20,56,12,36,19, 8,6}, 14, 225, 68, 1}, /* pipes */
    {{100,31, 4,57, 1,12, 1,5},  1, 125,  0, 0}, /* tuned percussion */
    {{100,19,15, 0, 3, 0, 0,0},  2, 170,  0, 0},
    {{100,32,59,22,16, 6, 5,3}, 11, 180,  4, 2}, /* sound effects */
    {{100,13,26,28,18,20, 7,4},  2,  95,  0, 0}
};

/* A four-program family is a poor fit where the playing technique
 * changes. Give these instruments their own spectrum and envelope. */
static const patch *instrument(unsigned program)
{
    static const patch tubular = {{100,10,6,45,0,12,0,3}, 2,540,1,0};
    static const patch viola = {{100,66,44,26,18,9,6,4}, 37,190,74,2};
    static const patch cello = {{100,79,38,28,13,9,4,3}, 42,210,77,2};
    static const patch bass = {{100,89,32,21,10,6,3,2}, 51,235,71,1};
    static const patch harp = {{100,51,19,12,7,3,1,1}, 2,440,2,0};
    static const patch timpani = {{100,43,14,7,3,1,0,0}, 3,220,0,0};
    static const patch horn = {{100,53,27,18,10,5,3,1}, 23,190,72,1};
    static const patch oboe = {{100,56,72,35,32,19,12,5}, 18,160,76,0};
    static const patch clarinet = {{100,4,64,3,17,1,11,1}, 14,210,77,0};
    switch (program) {
    case 14: return &tubular;
    case 41: return &viola;
    case 42: return &cello;
    case 43: return &bass;
    case 44: return &bank[10]; /* tremolo strings */
    case 46: return &harp;
    case 47: return &timpani;
    case 60: return &horn;
    case 68: return &oboe;
    case 71: return &clarinet;
    case 81: return &bank[21]; /* saw lead */
    default: return &bank[(program & 127u) >> 2];
    }
}

typedef struct {
    uint16_t ms, hz, sweep, ring;
    uint8_t noise;
} drum;

/* Duration, body pitch, initial pitch drop, second resonance and noise %.
 * The two resonances are independent, notably for bells and cymbals. */
static const drum kit[] = {
    {420,47,108,0,4}, {380,57,126,0,5},                  /* 35 kicks */
    {90,510,55,1580,34}, {310,181,64,336,61},            /* rim, snare */
    {230,610,42,0,94}, {260,214,90,412,69},              /* clap, electric snare */
    {510,90,64,166,10}, {100,5010,0,7610,86},            /* 41 floor tom, hi-hat */
    {480,106,70,197,10}, {148,4720,0,7270,89},
    {455,127,77,232,11}, {510,5430,0,8140,84},
    {426,150,81,283,10}, {390,176,85,332,10},
    {1340,2367,0,5501,82}, {368,209,91,393,10},         /* 49 crash, high tom */
    {1060,3150,0,6867,63}, {950,1730,0,4031,84},
    {790,1025,0,2490,28}, {216,4510,0,7657,86},
    {775,3760,0,7243,80}, {235,552,0,845,6},
    {1210,2741,0,5737,78}, {431,742,52,1475,24},
    {1130,2914,0,6530,67},                               /* 59 ride */
    {215,392,85,640,9}, {254,317,72,502,10},              /* bongos */
    {145,273,66,486,18}, {332,262,57,449,10}, {391,195,62,321,9},
    {347,348,44,563,23}, {399,249,48,417,20},            /* timbales */
    {265,815,0,1564,6}, {321,621,0,1222,6},
    {192,4840,0,0,98}, {138,4220,0,0,97},                /* cabasa, maracas */
    {174,2360,220,0,4}, {415,1760,320,0,3},
    {176,812,52,0,71}, {466,718,67,0,76},               /* guiro */
    {83,2480,0,3720,6}, {119,1160,0,1925,11}, {133,805,0,1397,13},
    {119,340,72,0,40}, {379,212,115,0,34},               /* cuica */
    {182,1880,0,4259,9}, {780,2110,0,4781,8}             /* triangles */
};
_Static_assert(sizeof(kit) / sizeof(kit[0]) == 81 - 35 + 1, "GM percussion");

static drum percussion(unsigned key)
{
    if (key >= 35 && key <= 81) return kit[key - 35];
    return (drum){238, 185 + (key % 17) * 36, 45, 0, 28};
}

unsigned korvo_voice_frames(unsigned program, unsigned note)
{
    if (program == KORVO_DRUM_KIT)
        return KORVO_MIDI_RATE * percussion(note).ms / 1000u;
    return KORVO_MIDI_RATE * 4u;
}

static void render_drum(int16_t *out, unsigned count, unsigned key, unsigned shift)
{
    drum d = percussion(key);
    uint32_t phase = 0, seed = 0x839ef73u + key;
    uint32_t step = d.hz * (UINT32_MAX / KORVO_MIDI_RATE);
    uint32_t sweep = d.sweep * (UINT32_MAX / KORVO_MIDI_RATE);
    uint32_t ring = 0, ring_step = d.ring * (UINT32_MAX / KORVO_MIDI_RATE);
    int last = 0;
    for (unsigned i = 0; i < count; ++i) {
        seed = seed * 1664525u + 1013904223u;
        int noise = (int)(seed >> 16) - 32768;
        int hiss = d.hz > 2000 ? (noise - last) / 2 : noise;
        last = noise;
        int body = korvo_sine[phase >> 24];
        if (d.ring) {
            body = (body * 5 + korvo_sine[ring >> 24] * 3) >> 3;
            ring += ring_step;
        }
        phase += step + sweep;
        sweep -= sweep >> 9;
        int env = (int)((count - i) * 16384u / count);
        env = (env * env) >> 14;
        env = (env * env) >> 14;
        /* Three early reflections on a hand clap, a shorter excitation
         * than the resonating shell on pitched drums. */
        if (key == 39 && i < 864u) env = env * (int)(288u - i % 288u) / 288;
        if (d.hz < 500 && i > 256) hiss = hiss * 3 / 4;
        if (i < 16) env = env * (int)i / 16;
        int mix = (body * (100 - (int)d.noise) + hiss * (int)d.noise) / 256;
        out[i] = (int16_t)((mix * env) >> shift);
    }
}

void korvo_voice_render(int16_t *out, unsigned program, unsigned note, unsigned frames, int headroom)
{
    /* Reserve mixer headroom in the existing fixed-point conversion.
     * Avoid reading and rewriting a complete PSRAM buffer for every note. */
    unsigned shift = headroom ? 17u : 15u;
    if (program == KORVO_DRUM_KIT) {
        render_drum(out, frames, note, shift - 1u);
        return;
    }
    const patch *p = instrument(program);
    unsigned variation = program & 3u;
    float hz = 440.0f * exp2f(((int)note - 69) / 12.0f);
    /* Above Nyquist the fundamental itself would fold down. */
    if (hz >= KORVO_MIDI_RATE * .5f) hz *= .5f;
    int bowed = program >= 40 && program <= 44;
    int wind = program >= 56 && program <= 77;
    int pluck = program < 8 || (program >= 24 && program < 40) ||
                program == 45 || program == 46 || program == 47;
    int bell = program >= 8 && program < 16;
    int16_t table[257];
    int weights[8], sum = 0, peak = 1;
    for (int h = 0; h < 8; ++h) {
        weights[h] = (h + 1) * hz < KORVO_MIDI_RATE * .497f ?
            p->partial[h] * (int)(16 + h * variation) : 0;
        sum += weights[h];
    }
    for (unsigned i = 0; i < 256; ++i) {
        int sample = 0;
        for (unsigned h = 0; h < 8; ++h)
            sample += weights[h] * korvo_sine[(i * (h + 1)) & 255];
        sample /= sum;
        if (sample > peak) peak = sample;
        table[i] = (int16_t)sample;
    }
    for (unsigned i = 0; i < 256; ++i) table[i] = (int16_t)(table[i] * 11000 / peak);
    table[256] = table[0];
    uint32_t phase = 0, second = 0;
    uint32_t step = (uint32_t)(hz * (4294967296.0f / KORVO_MIDI_RATE));
    /* A short, non-harmonic strike gives mallets a separate attack.
     * Keep the extra partial below Nyquist even on the highest notes. */
    float ratio = program == 14 ? 2.76f : (program == 11 ? 3.98f : 2.41f);
    if (bell && hz * ratio >= KORVO_MIDI_RATE * .5f) bell = 0;
    uint32_t secondary = bell ? (uint32_t)(hz * ratio * (4294967296.0f / KORVO_MIDI_RATE))
                              : step + (p->chorus ? step / 256u : 0u);
    uint32_t lfo = 0;
    uint32_t speed = (bowed ? 5u : 4u) * (UINT32_MAX / KORVO_MIDI_RATE);
    if (program == 44) speed *= 2;
    unsigned lag = KORVO_MIDI_RATE / 8u;
    unsigned attack = (p->attack_ms + variation) * KORVO_MIDI_RATE / 1000u;
    unsigned decay = (p->decay_ms + variation * 19u) * KORVO_MIDI_RATE / 1000u;
    int sustain = p->sustain * 32768 / 100;
    int level = 0;
    /* Smooth gain between control points. The hot loop only needs integer
     * interpolation and two phase accumulators, with unsigned wrap. */
    for (unsigned i = 0; i < frames;) {
        unsigned n = frames - i > 64 ? 64 : frames - i;
        if (i < attack && attack - i < n) n = attack - i;
        int target;
        if (i < attack) target = (int)((i + n) * 32768u / attack);
        else target = level - (level - sustain) * (int)n / (int)decay;
        if (frames - i < KORVO_MIDI_RATE / 10u)
            target = level * (int)(frames - i - n) / (int)(frames - i);
        int gain = level << 12, slope = (target - level) * 4096 / (int)n;
        /* Update slow controls once per 64 samples. Plucks mellow after
         * the attack, sustained strings and winds acquire a delayed vibrato. */
        unsigned fade = i < 8192u ? i >> 9 : 16u;
        int blend = p->chorus;
        if (pluck) blend += (int)(fade * (program < 8 ? 6u : 5u) >> 4);
        if (bell) blend = (int)((16u - fade) * 5u >> 4);
        uint32_t pitch = step;
        if ((bowed || wind) && i >= lag) {
            unsigned depth = (i - lag) / 64u;
            if (depth > 64u) depth = 64u;
            int wave = (korvo_sine[lfo >> 24] * (int)depth) >> 8;
            if (program == 44) {
                int tremolo = 32768 - (int)depth * 128 + wave;
                gain = (int)(((int64_t)gain * tremolo) >> 15);
                slope = (int)(((int64_t)slope * tremolo) >> 15);
            } else {
                int delta = ((int)(step >> 14) * wave) >> (bowed ? 7 : 8);
                pitch += (uint32_t)delta;
            }
            lfo += speed * n;
        }
        for (unsigned j = 0; j < n; ++j) {
            unsigned k = phase >> 24;
            int v = table[k] + (((table[k+1] - table[k]) * (int)((phase >> 16) & 255)) >> 8);
            if (blend) v += ((korvo_sine[second >> 24] / 3 - v) * blend) >> 4;
            out[i+j] = (int16_t)((v * (gain >> 12)) >> shift);
            phase += pitch;
            second += secondary;
            gain += slope;
        }
        level = target;
        i += n;
    }
}
