/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* The parameters (dsp/params_list.inc, made by tools/gen_params.py), their choices and their value texts. */
#include "drohne.h"
#include "maps.h"
#include <cstdio>
#include <cstring>

namespace dro
{
namespace
{
const char *const CH_MODE[] = {"WAVE", "FM", "RESO", "CHORD", "SUPER", "NOISE"};
const char *const CH_MSHP[] = {"SINE", "TRIANGLE", "SAW", "SQUARE", "S&H", "S&G", "ENV"};
const char *const CH_LSHP[] = {"SINE", "TRIANGLE", "SAW", "SQUARE", "S&H", "S&G"};
const char *const CH_VFX[] = {"OFF",      "SHIMMER", "CLOUD",    "HALL",     "ECHOVERB", "TAPE",     "PITCHDLY",
                              "TREMOLO",  "CHORUS",  "PHASER",   "AUTOWAH",  "RESONATR", "FORMANT",  "OCTAVER",
                              "HARMONZR", "FREEZE",  "BLACKHOL", "GRAINS",   "SPACEDLY", "RINGMOD",  "S&H RING",
                              "FOLD",     "CRUSH",   "VINYL",    "RADIO"};
const char *const CH_FX[NFX] = {"SHIMMER", "CLOUD",    "HALL",    "ECHOVERB", "TAPE",     "PITCHDLY",
                                "TREMOLO", "CHORUS",   "PHASER",  "AUTOWAH",  "RESONATR", "FORMANT",
                                "OCTAVER", "HARMONZR", "FREEZE",  "BLACKHOL", "GRAINS",   "SPACEDLY",
                                "RINGMOD", "S&H RING", "FOLD",    "CRUSH",    "VINYL",    "RADIO"};
const char *const CH_FTYPE[] = {"LP", "BP", "HP"};
const char *const CH_CARD[] = {"NONE", "DIODE", "GERMANIUM", "CAP", "LED", "LDR", "ZENER"};
const char *const CH_ROUTE[] = {"STEREO", "DUAL MONO", "CHAIN"};
const char *const CH_SEQRATE[] = {"4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16"};
const char *const CH_QUANT[] = {"FREE", "12-EDO", "7-EDO", "9-EDO", "15-EDO", "17-EDO", "MAJOR", "MINOR", "PENTA"};
const char *const CH_KEYS[] = {"VOICE", "PITCH"};
const char *const CH_BEND[] = {"OFF", "1", "2", "7", "12"};
const char *const CH_SRC[] = {"OFF",   "LFO 1", "LFO 2", "VOICE 1", "VOICE 2", "VOICE 3", "VOICE 4", "VOICE 5",
                              "VOICE 6", "VOICE 7", "VOICE 8", "ENV 1", "ENV 2", "ENV 3", "ENV 4", "ENV 5",
                              "ENV 6", "ENV 7", "ENV 8", "VELOCITY", "PRESSURE", "WHEEL", "RANDOM"};
const char *const CH_DST[] = {"OFF",  "TUNE", "WAV",     "CTL1",   "CTL2",   "AMP",    "PAN",    "FX AMT",
                              "FX MIX", "CUTOFF", "RESO", "BITE", "FX CTL1", "FX CTL2", "FX MIX L/R"};
const char *const CH_VCE[] = {"ALL", "1", "2", "3", "4", "5", "6", "7", "8", "1-4", "5-8"};

const char *const FX_LABEL[NFX][3] = {
    {"OCT UP", "DECAY", "TONE"},     {"SIZE", "DECAY", "MOTION"},    {"PRE-DELAY", "DECAY", "DAMP"},
    {"FEEDBACK", "TIME", "REVERB"},  {"FEEDBACK", "TIME", "WOBBLE"}, {"FEEDBACK", "TIME", "PITCH"},
    {"DEPTH", "RATE", "REVERB"},     {"DEPTH", "RATE", "REVERB"},    {"DEPTH", "RATE", "FEEDBACK"},
    {"SENS", "FREQ", "RESO"},        {"PITCH", "DECAY", "BRIGHT"},   {"VOWEL", "RATE", "RESO"},
    {"OCT DOWN", "OCT UP", "DIRECT"}, {"PITCH 1", "PITCH 2", "MIX"}, {"HOLD", "LENGTH", "SMEAR"},
    {"SIZE", "FEEDBACK", "MOTION"},  {"DENSITY", "SIZE", "SCATTER"}, {"FEEDBACK", "TIME", "DIFFUSE"},
    {"FREQ", "RATE", "REVERB"},      {"FREQ", "S&H RATE", "SPREAD"}, {"FOLD", "BIAS", "TONE"},
    {"RATE", "BITS", "TONE"},        {"CRACKLE", "WEAR", "WOW"},     {"BAND", "STATIC", "DRIVE"},
};

template <size_t N> constexpr const char *const *chp(const char *const (&a)[N]) { return a; }
constexpr const char *const *chp(int) { return nullptr; }
template <size_t N> constexpr int chn(const char *const (&)[N]) { return (int)N; }
constexpr int chn(int) { return 0; }
} // namespace

#define P(e, id, name, shortName, kind, ch, def) {id, name, shortName, kind, chp(ch), kind == K_SW ? 2 : chn(ch), def},
const ParamDef PARAMS[NPARAMS] = {
#include "params_list.inc"
};
#undef P

float seqBeats(int rate)
{
    static const float B[7] = {16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f};
    return B[rate < 0 ? 0 : rate > 6 ? 6 : rate];
}
static int lfoDiv(float v) { int k = (int)(v * 9.0f); return k < 0 ? 0 : k > 8 ? 8 : k; }
float lfoSyncBeats(float v)
{
    static const float B[9] = {32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f};
    return B[lfoDiv(v)];
}
const char *lfoSyncName(float v)
{
    static const char *const N[9] = {"8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16", "1/32"};
    return N[lfoDiv(v)];
}
const char *fxName(int fx) { return CH_FX[fx < 0 ? 0 : fx >= NFX ? NFX - 1 : fx]; }
const char *fxLabel(int fx, int k) { return FX_LABEL[fx < 0 ? 0 : fx >= NFX ? NFX - 1 : fx][k < 0 ? 0 : k > 2 ? 2 : k]; }

int paramIndex(const char *id)
{
    for (int i = 0; i < NPARAMS; i++)
        if (!std::strcmp(PARAMS[i].id, id))
            return i;
    return -1;
}

float paramMax(int i) { return PARAMS[i].kind == K_CH ? (float)(PARAMS[i].nChoices - 1) : 1.0f; }


void paramText(int i, float v, char *out, int n)
{
    if (i < 0 || i >= NPARAMS || n <= 0) {
        if (n > 0)
            out[0] = 0;
        return;
    }
    const ParamDef &d = PARAMS[i];
    v = v != v ? 0.0f : v < 0.0f ? 0.0f : v > paramMax(i) ? paramMax(i) : v;   /* (anything a host asks about) */
    if (d.kind == K_CH) {
        int k = (int)std::lround(v);
        k = k < 0 ? 0 : k >= d.nChoices ? d.nChoices - 1 : k;
        std::snprintf(out, (size_t)n, "%s", d.choices[k]);
        return;
    }
    if (d.kind == K_SW) {
        std::snprintf(out, (size_t)n, "%s", v >= 0.5f ? "ON" : "OFF");
        return;
    }
    auto hz = [&](float f) {
        if (f >= 1000.0f)
            std::snprintf(out, (size_t)n, "%.2f kHz", f / 1000.0f);
        else if (f >= 100.0f)
            std::snprintf(out, (size_t)n, "%.0f Hz", f);
        else if (f >= 10.0f)
            std::snprintf(out, (size_t)n, "%.1f Hz", f);
        else
            std::snprintf(out, (size_t)n, "%.2f Hz", f);
    };
    auto secs = [&](float t) {
        if (t < 1.0f)
            std::snprintf(out, (size_t)n, "%.0f ms", t * 1000.0f);
        else
            std::snprintf(out, (size_t)n, "%.1f s", t);
    };
    auto pct = [&](float x) { std::snprintf(out, (size_t)n, "%.0f%%", x * 100.0f); };
    auto bipPct = [&](float x) { std::snprintf(out, (size_t)n, "%+.0f%%", map::bip(x) * 100.0f); };

    if (i == VOLUME) {
        float g = map::volume(v);
        if (g <= 0.0001f)
            std::snprintf(out, (size_t)n, "-inf dB");
        else
            std::snprintf(out, (size_t)n, "%.1f dB", 20.0f * std::log10(g));
        return;
    }
    if (i >= V1_TUNE && i < V1_TUNE + NV * VSTRIDE) {
        int k = (i - V1_TUNE) % VSTRIDE;
        if (k == V1_TUNE - V1_TUNE) {    /* a note and cents above A0 */
            static const char *const nm[12] = {"A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#"};
            float s = map::tuneSemis(v);
            int r = (int)std::lround(s);
            int oct = (r + 9) / 12;
            std::snprintf(out, (size_t)n, "%s%d %+d", nm[((r % 12) + 12) % 12], oct, (int)std::lround((s - (float)r) * 100.0f));
            return;
        }
        if (k == V1_ENV - V1_TUNE) {
            float a = map::attack(v);
            if (a < 1.0f)
                std::snprintf(out, (size_t)n, "%.0f ms", a * 1000.0f);
            else
                std::snprintf(out, (size_t)n, "%.1f s", a);
            return;
        }
        if (k == V1_PAN - V1_TUNE) {
            float x = map::bip(v);
            if (std::fabs(x) < 0.01f)
                std::snprintf(out, (size_t)n, "C");
            else
                std::snprintf(out, (size_t)n, "%s%.0f", x < 0 ? "L" : "R", std::fabs(x) * 50.0f);
            return;
        }
    }
    switch (i) {
    case L_CUT: case R_CUT:
        hz(map::filterHz(v));
        return;
    case LFO1_RATE: case LFO2_RATE:
        hz(map::lfoHz(v));
        return;
    case GLIDE:
        secs(map::glide(v));
        return;
    default:
        break;
    }
    if (d.kind == K_BIP) {
        bipPct(v);
        return;
    }
    pct(v);
}
} // namespace dro
