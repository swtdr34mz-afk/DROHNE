/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* DROHNE's engine checked without JUCE: every program at several rates (sound, finite, never over -3 dBFS), any
 * buffer size the same bit for bit, every parameter swept while it plays, every mode, effect, card and routing, the
 * ear guard against a screaming patch, long releases, a voice in MOD silent, no program sounding by itself.
 *
 *   engine_tests                                       all checks
 *   engine_tests bench                                 the CPU, each program
 *   engine_tests render <program> <seconds> <out.wav>  to listen (all eight voices played from 0.5 s) */
#include "drohne.h"
#include "maps.h"
#include "../src/WindowMath.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace dro;

static int failures = 0;
#define CHECK(cond, ...)                                                                                               \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            failures++;                                                                                                \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                           \
            std::printf(__VA_ARGS__);                                                                                  \
            std::printf("\n");                                                                                         \
        }                                                                                                              \
    } while (0)

static void load(Engine &e, int prog)
{
    std::vector<float> v(NPARAMS);
    presetValues(prog, v.data());
    for (int i = 0; i < NPARAMS; i++)
        e.set(i, v[i]);
}

struct Stats {
    double peak = 0, rms = 0;
    bool finite = true;
};

static void acc(Stats &s, const float *L, const float *R, int n, double &sum)
{
    for (int i = 0; i < n; i++) {
        if (!std::isfinite(L[i]) || !std::isfinite(R[i]))
            s.finite = false;
        s.peak = std::max(s.peak, (double)std::max(std::fabs(L[i]), std::fabs(R[i])));
        sum += (double)L[i] * L[i] + (double)R[i] * R[i];
    }
}

/* a program: the eight voice keys (C3..G3) down at 0.5 s, up at secs - 1; block: the host's buffer size (0: varied) */
static Stats play(int prog, double rate, double secs, int block, std::vector<float> *keep = nullptr,
                  void (*each)(Engine &, int) = nullptr, bool keys = true)
{
    Engine e;
    e.prepare(rate);
    load(e, prog);
    const int n = (int)(secs * rate);
    std::vector<float> L(4096), R(4096);
    Stats s;
    double sum = 0;
    int done = 0, k = 0;
    while (done < n) {
        int b = block ? block : 1 + (k * 37 + 11) % 700;
        b = std::min(b, n - done);
        for (int at : {(int)(0.5 * rate), (int)((secs - 1.0) * rate)})   /* (the keys at the same sample, any block) */
            if (keys && done < at && done + b > at)
                b = at - done;
        if (keys && done == (int)(0.5 * rate))
            for (int v = 0; v < 8; v++)
                e.noteOn(60 + v, 0.8f);
        if (keys && done == (int)((secs - 1.0) * rate))
            for (int v = 0; v < 8; v++)
                e.noteOff(60 + v);
        if (each)
            each(e, k);
        e.render(L.data(), R.data(), b);
        acc(s, L.data(), R.data(), b, sum);
        if (keep)
            for (int i = 0; i < b; i++) {
                keep->push_back(L[(size_t)i]);
                keep->push_back(R[(size_t)i]);
            }
        done += b;
        k++;
    }
    s.rms = std::sqrt(sum / (2.0 * n));
    return s;
}

static void writeWav(const char *path, const std::vector<float> &x, int rate)
{
    FILE *f = std::fopen(path, "wb");
    if (!f)
        return;
    uint32_t data = (uint32_t)x.size() * 2, riff = 36 + data, sr = (uint32_t)rate, br = sr * 4, fmt = 16;
    uint16_t pcm = 1, ch = 2, ba = 4, bits = 16;
    std::fwrite("RIFF", 1, 4, f), std::fwrite(&riff, 4, 1, f), std::fwrite("WAVEfmt ", 1, 8, f);
    std::fwrite(&fmt, 4, 1, f), std::fwrite(&pcm, 2, 1, f), std::fwrite(&ch, 2, 1, f), std::fwrite(&sr, 4, 1, f);
    std::fwrite(&br, 4, 1, f), std::fwrite(&ba, 2, 1, f), std::fwrite(&bits, 2, 1, f), std::fwrite("data", 1, 4, f);
    std::fwrite(&data, 4, 1, f);
    for (float v : x) {
        int16_t s = (int16_t)std::lround(std::max(-1.0f, std::min(1.0f, v)) * 32767.0f);
        std::fwrite(&s, 2, 1, f);
    }
    std::fclose(f);
}

int main(int argc, char **argv)
{
    if (argc >= 5 && !std::strcmp(argv[1], "render")) {
        std::vector<float> x;
        play(std::atoi(argv[2]), 48000, std::atof(argv[3]), 512, &x);
        writeWav(argv[4], x, 48000);
        return 0;
    }
    if (argc >= 2 && !std::strcmp(argv[1], "bench")) {
        for (int p = 0; p < numPresets(); p++) {
            auto t0 = std::chrono::steady_clock::now();
            play(p, 48000, 10.0, 256);
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            std::printf("%-20s %5.1f%% of one core\n", presetName(p), ms / 100.0);
        }
        return 0;
    }

    /* every program sounds, finite, under the ceiling, at three rates */
    for (int p = 0; p < numPresets(); p++)
        for (double r : {44100.0, 48000.0, 96000.0}) {
            Stats s = play(p, r, 4.0, 256);
            CHECK(s.finite, "%s at %.0f: not finite", presetName(p), r);
            CHECK(s.peak <= 0.708, "%s at %.0f: peak %.3f over -3 dBFS", presetName(p), r, s.peak);
            CHECK(s.rms > 0.005, "%s at %.0f: silent (rms %.5f)", presetName(p), r, s.rms);
        }

    /* no program sounds by itself */
    for (int p = 0; p < numPresets(); p++) {
        Stats s = play(p, 48000, 2.0, 256, nullptr, nullptr, false);
        CHECK(s.peak < 1e-4, "%s sounds by itself (peak %.5f)", presetName(p), s.peak);
    }

    /* any buffer size renders the same, bit for bit */
    for (int p = 0; p < numPresets(); p += 3) {
        std::vector<float> a, b;
        play(p, 48000, 3.0, 64, &a);
        play(p, 48000, 3.0, 0, &b);
        CHECK(a == b, "%s: block size changes the sound", presetName(p));
    }

    /* every parameter swept from 0 to its maximum while all voices play */
    static int sweep;
    for (sweep = 0; sweep < NPARAMS; sweep++) {
        Stats s = play(1, 48000, 1.5, 256, nullptr, [](Engine &e, int k) {
            e.set(sweep, paramMax(sweep) * (float)(k % 64) / 63.0f);
        });
        CHECK(s.finite && s.peak <= 0.708, "sweep %s: finite %d peak %.3f", PARAMS[sweep].id, s.finite, s.peak);
    }

    /* every mode, every voice effect, every chain effect, card, filter type and routing */
    static int what, val;
    for (what = 0; what < 6; what++) {
        int lim = what == 0 ? NMODE : what == 1 ? NFX + 1 : what == 2 ? NFX : what == 3 ? 7 : what == 4 ? 3 : 3;
        for (val = 0; val < lim; val++) {
            Stats s = play(0, 48000, 2.5, 256, nullptr, [](Engine &e, int k) {
                if (k)
                    return;
                for (int v = 0; v < NV; v++) {
                    if (what == 0)
                        e.set(V1_MODE + v * VSTRIDE, (float)val);
                    if (what == 1)
                        e.set(V1_FX1 + v * VSTRIDE, (float)val), e.set(V1_FXMIX + v * VSTRIDE, 0.7f);
                }
                if (what == 2)
                    e.set(L_FX, (float)val), e.set(L_MIX, 0.8f);
                if (what == 3)
                    e.set(CARD, (float)val), e.set(L_RESO, 0.95f), e.set(L_BITE, 0.9f);
                if (what == 4)
                    e.set(FTYPE, (float)val), e.set(L_CUT, 0.45f);
                if (what == 5)
                    e.set(ROUTE, (float)val);
            });
            CHECK(s.finite && s.peak <= 0.708 && s.rms > 0.002, "case %d/%d: finite %d peak %.3f rms %.4f", what, val,
                  s.finite, s.peak, s.rms);
        }
    }

    /* the ear guard: everything at its loudest and harshest stays finite and under the ceiling */
    {
        Stats s = play(0, 48000, 3.0, 256, nullptr, [](Engine &e, int k) {
            if (k)
                return;
            e.set(VOLUME, 1.0f);
            for (int v = 0; v < NV; v++) {
                e.set(V1_AMP + v * VSTRIDE, 1.0f);
                e.set(V1_MODE + v * VSTRIDE, (float)MO_NOISE);
                e.set(V1_WAV + v * VSTRIDE, 1.0f);
                e.set(V1_FX1 + v * VSTRIDE, 21.0f);   /* FOLD */
            }
            e.set(L_BITE, 1.0f), e.set(L_RESO, 1.0f), e.set(L_CUT, 1.0f), e.set(CARD, 6.0f), e.set(L_FX, 20.0f), e.set(L_MIX, 1.0f);
        });
        CHECK(s.finite && s.peak <= 0.708, "screaming patch: finite %d peak %.3f", s.finite, s.peak);
    }

    /* a long release: one second after the keys are let go the voices still sound */
    {
        Engine e;
        e.prepare(48000);
        load(e, 0);
        for (int v = 0; v < NV; v++)
            e.set(V1_ENV + v * VSTRIDE, 1.0f);
        std::vector<float> L(48000), R(48000);
        for (int v = 0; v < 8; v++)
            e.noteOn(60 + v, 1.0f);
        for (int i = 0; i < 12; i++)     /* the attack (10 s at the top) */
            e.render(L.data(), R.data(), 48000);
        for (int v = 0; v < 8; v++)
            e.noteOff(60 + v);
        e.render(L.data(), R.data(), 48000);
        e.render(L.data(), R.data(), 4800);
        float pk = 0;
        for (int i = 0; i < 4800; i++)
            pk = std::max(pk, std::fabs(L[(size_t)i]));
        CHECK(pk > 0.01f, "long release: silent 1 s after the keys (peak %.4f)", pk);
    }

    /* a voice in MOD is silent; DRONE holds a voice open without a key */
    {
        Stats s = play(0, 48000, 2.0, 256, nullptr, [](Engine &e, int k) {
            if (k == 0)
                for (int v = 0; v < NV; v++)
                    e.set(V1_MOD + v * VSTRIDE, 1.0f), e.set(V1_DRONE + v * VSTRIDE, 1.0f);
        });
        CHECK(s.peak < 1e-4, "voices in MOD sound (peak %.5f)", s.peak);
        Stats d = play(0, 48000, 2.0, 256, nullptr, [](Engine &e, int k) {
            if (k == 0)
                e.set(V1_DRONE, 1.0f);
        }, false);
        CHECK(d.rms > 0.005, "DRONE: voice 1 silent without a key (rms %.5f)", d.rms);
    }

    /* KEYS = PITCH: a key plays at its pitch on a free voice */
    {
        Stats s = play(0, 48000, 2.0, 256, nullptr, [](Engine &e, int k) {
            if (k == 0)
                e.set(KEYS, 1.0f);
            if (k == 10)
                e.noteOn(36, 0.9f), e.noteOn(48, 0.9f), e.noteOn(55, 0.9f);
        }, false);
        CHECK(s.rms > 0.005, "KEYS = PITCH: silent (rms %.5f)", s.rms);
    }

    /* made for drones: one voice held in the middle is wide (its oscillators heard apart left and right) but stays whole
       in mono, and it moves (the beating and the drift: the level is never still); every program swells in slowly */
    for (int mode = 0; mode < 5; mode++) {
        Engine e;
        e.prepare(48000);
        e.set(V1_MODE, (float)mode);
        e.set(V1_PAN, 0.5f);
        e.set(L_MIX, 0.0f);
        e.set(V1_DRONE, 1.0f);
        const int N = 48000 * 6;
        std::vector<float> L(N), R(N);
        for (int k = 0; k < N; k += 256)
            e.render(&L[k], &R[k], 256);
        double lr = 0, ll = 0, rr = 0, mono = 0;
        std::vector<double> env;
        double acc2 = 0;
        for (int i = N / 2; i < N; i++) {
            lr += L[i] * R[i], ll += L[i] * L[i], rr += R[i] * R[i];
            double m = 0.5 * (L[i] + R[i]);
            mono += m * m;
            acc2 += m * m;
            if ((i - N / 2) % 2400 == 2399)
                env.push_back(10.0 * std::log10(acc2 / 2400 + 1e-12)), acc2 = 0;
        }
        const double corr = lr / std::sqrt(ll * rr + 1e-12), monoKeep = mono / (0.5 * (ll + rr) + 1e-12);
        double lo = 1e9, hi = -1e9;
        for (double v : env)
            lo = std::min(lo, v), hi = std::max(hi, v);
        CHECK(corr < 0.97, "drone: mode %d not wide (L/R correlation %.3f)", mode, corr);
        CHECK(monoKeep > 0.55, "drone: mode %d falls apart in mono (%.2f)", mode, monoKeep);
        CHECK(hi - lo > 0.15, "drone: mode %d does not move (%.2f dB)", mode, hi - lo);
    }
    for (int pr = 0; pr < numPresets(); pr++) {
        std::vector<float> v(NPARAMS);
        presetValues(pr, v.data());
        for (int i = 0; i < NV; i++)
            if (!(v[V1_MOD + i * VSTRIDE] >= 0.5f))
                CHECK(map::attack(v[V1_ENV + i * VSTRIDE]) > 0.5f && map::release(v[V1_ENV + i * VSTRIDE]) > 1.5f,
                      "%s: voice %d not a drone's swell (attack %.2f s, release %.2f s)", presetName(pr), i + 1,
                      map::attack(v[V1_ENV + i * VSTRIDE]), map::release(v[V1_ENV + i * VSTRIDE]));
    }

    /* the window: the first time never over the panel's own size nor about 70 % of the screen; a huge kept size never
       bigger than the screen */
    for (auto sz : {std::pair<double, double>{1280, 720}, {1366, 768}, {1920, 1080}, {2560, 1440}, {3840, 2160}}) {
        auto f = winmath::start(1536, 1024, sz.first, sz.second, false, 0.0, -1.0);
        CHECK(f.start <= 1.0 + 1e-9 && 1536 * f.start <= 0.7 * sz.first + 1 && 1024 * f.start <= 0.7 * sz.second + 1,
              "first window too big on %.0fx%.0f (%.2f)", sz.first, sz.second, f.start);
        auto k = winmath::start(1536, 1024, sz.first, sz.second, true, 5.0, -1.0);
        CHECK(1536 * k.start <= sz.first && 1024 * k.start <= sz.second, "a kept huge size opens bigger than %.0fx%.0f", sz.first, sz.second);
        auto l = winmath::start(1536, 1024, sz.first, sz.second, false, 0.0, 9.0);
        CHECK(1536 * l.start <= sz.first && 1024 * l.start <= sz.second, "a huge last size opens bigger than %.0fx%.0f", sz.first, sz.second);
    }

    /* no clicks: a held drone has no short bursts of highs (the guard's gain glides; a step in it was a click) */
    for (int pr : {1, 7, 11}) {
        Engine e;
        e.prepare(48000);
        load(e, pr);
        for (int v = 0; v < NV; v++)
            e.noteOn(v, 0.8f, true);
        const int N = 48000 * 8;
        std::vector<float> L(N), R(N);
        for (int k = 0; k < N; k += 256)
            e.render(&L[k], &R[k], 256);
        std::vector<double> fr;   /* 1 ms frames of the third difference (the highs) */
        double acc = 0;
        for (int i = 3; i < N; i++) {
            double h = L[i] - 3.0 * L[i - 1] + 3.0 * L[i - 2] - L[i - 3];
            acc += h * h;
            if (i % 48 == 0)
                fr.push_back(std::sqrt(acc / 48.0) + 1e-9), acc = 0;
        }
        int clicks = 0;
        for (size_t i = 1500; i + 50 < fr.size(); i++) {   /* (after the swell's first echoes: the onset itself is no click) */
            double m = 0;
            for (size_t j = i - 50; j < i + 50; j++)
                m += fr[j];
            m /= 100.0;
            if (fr[i] > 6.0 * m && fr[i] > 1e-4) {
                clicks++;
                std::printf("  (%s: a burst at %.3f s, %.1f x)\n", presetName(pr), (double)i * 0.001, fr[i] / m);
            }
        }
        CHECK(clicks == 0, "%s: %d clicks in 8 s of drone", presetName(pr), clicks);
    }

    /* the sequencer: each voice its own length on one clock (polymetric), only while SEQ PLAY is on */
    {
        Engine e;
        e.prepare(48000);
        const float a[3] = {0.2f, 0.3f, 0.4f}, b[5] = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f};
        e.seqSet(0, a, 3);
        e.seqSet(1, b, 5);
        e.set(SEQ_RATE, 6.0f);           /* 1/16 at 120 bpm: 0.125 s a step */
        float L[256], R[256];
        bool seen0[3] = {}, seen1[5] = {};
        for (int k = 0; k < 48000 / 256; k++)
            e.render(L, R, 256);
        CHECK(e.seqStep(0) == -1, "sequencer runs without SEQ PLAY");
        e.set(SEQ_PLAY, 1.0f);
        for (int k = 0; k < 2 * 48000 / 256; k++) {
            e.render(L, R, 256);
            if (e.seqStep(0) >= 0) seen0[e.seqStep(0)] = true;
            if (e.seqStep(1) >= 0) seen1[e.seqStep(1)] = true;
            CHECK(e.seqStep(2) == -1, "a voice without steps plays a step");
        }
        for (bool x : seen0) CHECK(x, "sequencer: voice 1 skips a step");
        for (bool x : seen1) CHECK(x, "sequencer: voice 2 skips a step");
        e.position(4.0, true);           /* the host at beat 4 plays: step 16 -> voice 1 at 16 % 3 = 1 */
        e.render(L, R, 16);
        CHECK(e.seqStep(0) == 1, "sequencer not in step with the host (%d)", e.seqStep(0));
    }
    /* an LFO synced: 1/4 at 120 bpm is 2 Hz */
    {
        Engine e;
        e.prepare(48000);
        e.set(LFO1_SYNC, 1.0f);
        e.set(LFO1_RATE, 0.62f);         /* (the 1/4 division) */
        CHECK(std::fabs(lfoSyncBeats(0.62f) - 1.0f) < 1e-6f, "LFO sync: 0.62 is not 1/4 (%s)", lfoSyncName(0.62f));
        float L[16], R[16], last = 0.0f;
        int ups = 0;
        for (int k = 0; k < 2 * 48000 / 16; k++) {
            e.render(L, R, 16);
            float v = e.lfo(0);
            if (last < 0.0f && v >= 0.0f) ups++;
            last = v;
        }
        CHECK(ups >= 3 && ups <= 5, "LFO sync: %d cycles in 2 s at 1/4, 120 bpm (want 4)", ups);
    }

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
