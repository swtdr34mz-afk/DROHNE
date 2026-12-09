/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* The factory programs: each one the parameters' defaults with its own changes. All of them made for drones: slow
 * swells and long tails, voices tuned in octaves, fifths and the odd third (beating against each other), the low
 * voices near the middle and the high ones spread wide, a room or a cloud on both sides, something moving slowly.
 * None of them sounds by itself (no DRONE on): a voice speaks when its key or touch plate is played. The tunings are
 * notes above A0 (TUNE knob). */
#include "drohne.h"
#include "maps.h"
#include <cmath>
#include <algorithm>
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

/* eight voices tuned to these notes, all in one MODE; the low ones near the middle, the high ones spread wide, the
 * lowest a little louder (the floor of the drone) */
std::vector<Set> voices(std::initializer_list<float> notes, int mode, float wav, float c1, float c2, float env)
{
    static const float PAN[8] = {0.47f, 0.53f, 0.38f, 0.62f, 0.3f, 0.7f, 0.2f, 0.8f};
    std::vector<float> ns(notes);
    std::vector<int> order(ns.size());
    for (size_t i = 0; i < ns.size(); i++)
        order[i] = (int)i;
    std::sort(order.begin(), order.end(), [&](int a, int b) { return ns[(size_t)a] < ns[(size_t)b]; });
    std::vector<Set> s;
    for (size_t r = 0; r < order.size(); r++) {
        const int v = order[r] + 1;
        const float n = ns[(size_t)order[r]];
        s.push_back({vid(v, "tune"), note(n)});
        s.push_back({vid(v, "mode"), (float)mode});
        s.push_back({vid(v, "wav"), wav});
        s.push_back({vid(v, "ctl1"), c1});
        s.push_back({vid(v, "ctl2"), r < 2 ? c2 : c2 * 0.6f});   /* the sub: under the low voices */
        s.push_back({vid(v, "env"), std::fmin(1.0f, env + 0.015f * (float)r)});
        s.push_back({vid(v, "pan"), PAN[r]});
        s.push_back({vid(v, "amp"), 0.74f - 0.012f * (float)r});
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
        {"HIVE MIND",                    /* D minor, warm waves a hair apart, a sub under it, the filter breathing over minutes */
         voices({38, 45, 50, 57, 62, 65, 69, 74}, MO_WAVE, 0.3f, 0.3f, 0.6f, 0.78f) +
             std::vector<Set>{{"l_bite", 0.36f}, {"l_cut", 0.6f}, {"l_reso", 0.22f}, {"l_fx", 2}, {"l_mix", 0.36f},
                              {"l_ctl1", 0.3f}, {"l_ctl2", 0.78f}, {"m1_src", S_LFO1}, {"m1_dst", DS_CUT}, {"m1_amt", 0.6f},
                              {"lfo1_rate", 0.12f}}},
        {"COPPER CATHEDRAL",             /* chords in just intonation (root, fifth, octave) under a big cloud */
         voices({33, 40, 45, 52, 57, 64, 69, 76}, MO_CHORD, 0.05f, 0.32f, 0.35f, 0.82f) +
             std::vector<Set>{{"l_bite", 0.3f}, {"l_cut", 0.64f}, {"l_fx", 1}, {"l_mix", 0.46f}, {"l_ctl1", 0.8f},
                              {"l_ctl2", 0.82f}, {"m1_src", S_RANDOM}, {"m1_dst", DS_CUT}, {"m1_amt", 0.58f}}},
        {"BEE SWARM",                    /* seven saws a voice, beating slowly, the tubes warm, a tape on top */
         voices({36, 43, 48, 55, 60, 63, 67, 72}, MO_SUPER, 0.04f, 0.38f, 0.5f, 0.76f) +
             std::vector<Set>{{"l_bite", 0.44f}, {"l_reso", 0.22f}, {"l_cut", 0.54f}, {"card", 1}, {"l_fx", 4}, {"l_mix", 0.28f},
                              {"l_ctl1", 0.3f}, {"l_ctl2", 0.5f}, {"m1_src", S_LFO1}, {"m1_dst", DS_CUT}, {"m1_amt", 0.57f},
                              {"lfo1_rate", 0.1f}}},
        {"GLASS ORGAN",                  /* soft FM, little index, a shimmer over it; voice 8 slowly turns every timbre */
         voices({45, 52, 57, 64, 69, 73, 76, 81}, MO_FM, 0.15f, 0.32f, 0.15f, 0.8f) +
             std::vector<Set>{{"v8_mod", 1}, {"v8_tune", 0.08f}, {"v8_amp", 0.5f}, {"m1_src", S_V1 + 7}, {"m1_dst", DS_CTL1},
                              {"m1_amt", 0.62f}, {"l_fx", 0}, {"l_mix", 0.38f}, {"l_ctl1", 0.35f}, {"l_ctl2", 0.75f},
                              {"l_cut", 0.7f}, {"l_bite", 0.28f}}},
        {"RUST BELT",                    /* resonators bowed by noise: metal singing, a long echo */
         voices({28, 35, 40, 47, 52, 59, 64, 71}, MO_RESO, 0.35f, 0.62f, 0.45f, 0.8f) +
             std::vector<Set>{{"l_bite", 0.5f}, {"card", 3}, {"l_reso", 0.35f}, {"l_cut", 0.62f}, {"l_fx", 3},
                              {"l_mix", 0.34f}, {"l_ctl1", 0.55f}, {"l_ctl2", 0.6f}}},
        {"MOTH WINGS",                   /* wind: noise bands at the notes, a cloud each side, the sides apart */
         voices({50, 55, 62, 67, 74, 79, 86, 91}, MO_NOISE, 0.42f, 0.7f, 0.0f, 0.84f) +
             std::vector<Set>{{"route", 1}, {"link", 0}, {"l_fx", 1}, {"r_fx", 15}, {"l_mix", 0.42f}, {"r_mix", 0.45f},
                              {"l_cut", 0.7f}, {"r_cut", 0.66f}, {"r_bite", 0.3f}, {"r_reso", 0.25f}, {"l_reso", 0.25f},
                              {"v1_amp", 0.95f}, {"v2_amp", 0.95f}, {"v3_amp", 0.92f}, {"v4_amp", 0.92f},
                              {"v5_amp", 0.9f}, {"v6_amp", 0.9f}, {"v7_amp", 0.88f}, {"v8_amp", 0.88f}, {"volume", 0.86f}}},
        {"DEEP WATER",                   /* low, round waves, the LDR card blooming as they fade, a black hole of a room */
         voices({26, 33, 38, 45, 50, 52, 57, 62}, MO_WAVE, 0.08f, 0.22f, 0.75f, 0.84f) +
             std::vector<Set>{{"card", 5}, {"l_reso", 0.4f}, {"l_cut", 0.5f}, {"l_fx", 15}, {"l_mix", 0.32f},
                              {"l_ctl1", 0.7f}, {"l_ctl2", 0.55f}}},
        {"TUBE CHOIR",                   /* each voice its own chorus, the tubes warm, a hall */
         voices({45, 49, 52, 57, 61, 64, 69, 73}, MO_WAVE, 0.2f, 0.28f, 0.45f, 0.8f) +
             std::vector<Set>{{"l_bite", 0.42f}, {"l_cut", 0.62f}, {"l_fx", 2}, {"l_mix", 0.34f}, {"l_ctl2", 0.75f},
                              {"v1_fx1", 8}, {"v2_fx1", 8}, {"v3_fx1", 8}, {"v4_fx1", 8}, {"v5_fx1", 8}, {"v6_fx1", 8},
                              {"v7_fx1", 8}, {"v8_fx1", 8}}},
        {"EIGHT MOONS",                  /* A in octaves and fifths, seven saws each, into a black hole */
         voices({33, 40, 45, 52, 57, 64, 69, 76}, MO_SUPER, 0.0f, 0.3f, 0.55f, 0.84f) +
             std::vector<Set>{{"l_bite", 0.38f}, {"l_cut", 0.5f}, {"l_reso", 0.28f}, {"l_fx", 15}, {"l_mix", 0.3f},
                              {"l_ctl1", 0.6f}, {"l_ctl2", 0.6f}, {"m1_src", S_LFO1}, {"m1_dst", DS_CUT},
                              {"m1_amt", 0.6f}, {"lfo1_rate", 0.08f}}},
        {"STATIC PRAYER",                /* 17-EDO, FM: a strange choir, a tape on the left, a hall on the right */
         voices({40, 43, 47, 50, 54, 57, 61, 64}, MO_FM, 0.35f, 0.28f, 0.45f, 0.82f) +
             std::vector<Set>{{"quant", 5}, {"l_fx", 4}, {"l_mix", 0.3f}, {"r_fx", 2}, {"r_mix", 0.4f},
                              {"r_ctl2", 0.8f}, {"link", 0}, {"r_cut", 0.62f}, {"l_cut", 0.66f}, {"r_bite", 0.3f}}},
        {"FURNACE",                      /* low saws through the tubes pushed, germanium, a tape; dark and hot */
         voices({24, 31, 36, 43, 48, 51, 55, 60}, MO_SUPER, 0.2f, 0.3f, 0.6f, 0.76f) +
             std::vector<Set>{{"l_bite", 0.72f}, {"card", 2}, {"l_reso", 0.4f}, {"l_cut", 0.52f}, {"l_fx", 4}, {"l_mix", 0.3f},
                              {"l_ctl1", 0.35f}, {"m1_src", S_LFO2}, {"m1_dst", DS_CUT}, {"m1_amt", 0.58f},
                              {"lfo2_rate", 0.1f}, {"lfo2_shp", 5}}},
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
