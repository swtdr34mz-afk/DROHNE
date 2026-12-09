/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* The factory programs: each one the parameters' defaults with its own changes. None of them sounds by itself (no
 * DRONE on): a voice speaks when its key or touch plate is played. The tunings are notes above A0 (TUNE knob). */
#include "drohne.h"
#include "maps.h"
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace dro
{
namespace
{
struct Set {
    std::string id;
    float v;
};
struct Program {
    const char *name;
    std::vector<Set> set;
};

/* a voice's TUNE for a MIDI note plus cents */
float note(float midi, float cents = 0.0f) { return std::fmin(1.0f, std::fmax(0.0f, (midi - 21.0f + cents / 100.0f) / (map::TUNE_OCT * 12.0f))); }
std::string vid(int v, const char *k) { return "v" + std::to_string(v) + "_" + k; }

/* eight voices tuned to these notes, all in one MODE */
std::vector<Set> voices(std::initializer_list<float> notes, int mode, float wav, float c1, float c2, float env)
{
    std::vector<Set> s;
    int v = 1;
    for (float n : notes) {
        s.push_back({vid(v, "tune"), note(n)});
        s.push_back({vid(v, "mode"), (float)mode});
        s.push_back({vid(v, "wav"), wav});
        s.push_back({vid(v, "ctl1"), c1});
        s.push_back({vid(v, "ctl2"), c2});
        s.push_back({vid(v, "env"), env});
        v++;
    }
    return s;
}
std::vector<Set> operator+(std::vector<Set> a, const std::vector<Set> &b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

const std::vector<Program> &programs()
{
    static const std::vector<Program> P = {
        {"INIT", {}},
        {"HIVE MIND",                    /* D minor stack, warm waves, a slow filter breath */
         voices({38, 45, 50, 53, 57, 62, 65, 69}, MO_WAVE, 0.32f, 0.35f, 0.4f, 0.55f) +
             std::vector<Set>{{"l_bite", 0.35f}, {"l_cut", 0.62f}, {"l_reso", 0.3f}, {"l_fx", 2}, {"l_mix", 0.3f},
                              {"m1_src", S_LFO1}, {"m1_dst", DS_CUT}, {"m1_amt", 0.62f}, {"lfo1_rate", 0.18f}}},
        {"COPPER CATHEDRAL",             /* chords in just intonation through a long hall */
         voices({33, 40, 45, 52, 57, 64, 69, 76}, MO_CHORD, 0.05f, 0.25f, 0.3f, 0.6f) +
             std::vector<Set>{{"l_bite", 0.3f}, {"l_cut", 0.7f}, {"l_fx", 1}, {"l_mix", 0.38f}, {"l_ctl1", 0.7f}}},
        {"BEE SWARM",                    /* detuned saws, the tubes pushed */
         voices({36, 36.1f, 43, 48, 48.2f, 55, 60, 67}, MO_SUPER, 0.1f, 0.45f, 0.3f, 0.3f) +
             std::vector<Set>{{"l_bite", 0.6f}, {"l_reso", 0.35f}, {"l_cut", 0.55f}, {"card", 1}, {"l_fx", 7}, {"l_mix", 0.25f},
                              {"m1_src", S_RANDOM}, {"m1_dst", DS_TUNE}, {"m1_amt", 0.505f}}},
        {"GLASS ORGAN",                  /* FM bells, voice 8 an LFO over every voice's WAV */
         voices({45, 52, 57, 61, 64, 69, 73, 76}, MO_FM, 0.15f, 0.4f, 0.2f, 0.45f) +
             std::vector<Set>{{"v8_mod", 1}, {"v8_tune", 0.25f}, {"v8_amp", 0.5f}, {"m1_src", S_V1 + 7}, {"m1_dst", DS_CTL1},
                              {"m1_amt", 0.65f}, {"l_fx", 0}, {"l_mix", 0.3f}, {"l_cut", 0.85f}}},
        {"RUST BELT",                    /* resonators struck by noise, the zener card, dirty */
         voices({28, 35, 40, 47, 52, 59, 64, 71}, MO_RESO, 0.4f, 0.55f, 0.5f, 0.3f) +
             std::vector<Set>{{"l_bite", 0.7f}, {"card", 6}, {"l_reso", 0.55f}, {"l_cut", 0.5f}, {"l_fx", 4}, {"l_mix", 0.3f}}},
        {"MOTH WINGS",                   /* noise bands, a phaser, wide */
         voices({50, 55, 62, 67, 74, 79, 86, 91}, MO_NOISE, 0.5f, 0.6f, 0.0f, 0.6f) +
             std::vector<Set>{{"route", 1}, {"link", 0}, {"l_fx", 8}, {"r_fx", 1}, {"l_mix", 0.35f}, {"r_mix", 0.4f},
                              {"r_cut", 0.65f}, {"r_bite", 0.25f}, {"r_reso", 0.2f}}},
        {"DEEP WATER",                   /* low waves, the LDR card blooming as notes fade */
         voices({26, 33, 38, 40, 45, 50, 52, 57}, MO_WAVE, 0.08f, 0.2f, 0.7f, 0.65f) +
             std::vector<Set>{{"card", 5}, {"l_reso", 0.45f}, {"l_cut", 0.45f}, {"l_fx", 15}, {"l_mix", 0.3f}}},
        {"TUBE CHOIR",                   /* each voice its own shimmer, the tubes warm */
         voices({45, 49, 52, 57, 61, 64, 69, 73}, MO_WAVE, 0.18f, 0.3f, 0.2f, 0.5f) +
             std::vector<Set>{{"l_bite", 0.45f}, {"l_cut", 0.72f}, {"l_fx", 2}, {"l_mix", 0.2f},
                              {"v1_fx1", 1}, {"v2_fx1", 1}, {"v3_fx1", 1}, {"v4_fx1", 1}, {"v5_fx1", 1}, {"v6_fx1", 1},
                              {"v7_fx1", 1}, {"v8_fx1", 1}}},
        {"EIGHT MOONS",                  /* KEYS = PITCH: eight mono synths, glide */
         voices({45, 45, 45, 45, 45, 45, 45, 45}, MO_SUPER, 0.0f, 0.3f, 0.4f, 0.15f) +
             std::vector<Set>{{"keys", 1}, {"glide", 0.25f}, {"l_bite", 0.4f}, {"l_cut", 0.6f}, {"l_reso", 0.3f},
                              {"v1_tune", 0.5f}, {"v2_tune", 0.5f}, {"v3_tune", 0.5f}, {"v4_tune", 0.5f},
                              {"v5_tune", 0.5f}, {"v6_tune", 0.5f}, {"v7_tune", 0.5f}, {"v8_tune", 0.5f}}},
        {"STATIC PRAYER",                /* 17-EDO, chained left into right */
         voices({40, 43, 47, 50, 54, 57, 61, 64}, MO_FM, 0.35f, 0.3f, 0.5f, 0.5f) +
             std::vector<Set>{{"quant", 5}, {"route", 2}, {"l_fx", 21}, {"l_mix", 0.3f}, {"r_fx", 2}, {"r_mix", 0.35f},
                              {"link", 0}, {"r_cut", 0.7f}}},
        {"FURNACE",                      /* the tubes all the way, germanium card, resonance high */
         voices({24, 31, 36, 43, 48, 55, 60, 67}, MO_SUPER, 0.6f, 0.35f, 0.6f, 0.25f) +
             std::vector<Set>{{"l_bite", 0.9f}, {"card", 2}, {"l_reso", 0.65f}, {"l_cut", 0.42f}, {"l_fx", 3}, {"l_mix", 0.2f},
                              {"m1_src", S_LFO2}, {"m1_dst", DS_CUT}, {"m1_amt", 0.6f}, {"lfo2_rate", 0.3f}}},
    };
    return P;
}
} // namespace

int numPresets() { return (int)programs().size(); }
const char *presetName(int k)
{
    const auto &P = programs();
    return P[(size_t)(k < 0 ? 0 : k >= (int)P.size() ? (int)P.size() - 1 : k)].name;
}
void presetValues(int k, float *out)
{
    for (int i = 0; i < NPARAMS; i++)
        out[i] = PARAMS[i].def;
    const auto &P = programs();
    if (k < 0 || k >= (int)P.size())
        return;
    for (const auto &s : P[(size_t)k].set) {
        int i = paramIndex(s.id.c_str());
        if (i >= 0)
            out[i] = s.v;
    }
}
} // namespace dro
