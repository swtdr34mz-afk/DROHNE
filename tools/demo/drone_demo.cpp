/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* DROHNE's programs as drones, measured and written as WAV (no JUCE):
 *   g++ -O2 -std=c++17 -Idsp tools/demo/drone_demo.cpp dsp/engine.cpp dsp/fx.cpp dsp/params.cpp dsp/presets.cpp -o dd
 *   ./dd out_dir [seconds]     -> out_dir/<n>.wav per program, and a line of numbers each:
 * level (dBFS RMS), the share of the energy below 300 Hz / 300 Hz..3 kHz / above 3 kHz, the stereo correlation (1: mono)
 * and the slow movement (how much the level breathes, 0.2..4 Hz, in dB). */
#include "drohne.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
using namespace dro;

static void wav(const std::string &f, const std::vector<float> &L, const std::vector<float> &R, int sr)
{
    FILE *o = std::fopen(f.c_str(), "wb");
    if (!o) return;
    int n = (int)L.size(), bytes = n * 4;
    auto w32 = [&](int v) { std::fwrite(&v, 4, 1, o); };
    auto w16 = [&](short v) { std::fwrite(&v, 2, 1, o); };
    std::fwrite("RIFF", 1, 4, o); w32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, o); w32(16); w16(1); w16(2); w32(sr); w32(sr * 4); w16(4); w16(16);
    std::fwrite("data", 1, 4, o); w32(bytes);
    for (int i = 0; i < n; i++) {
        short a = (short)std::lround(std::fmax(-1.0, std::fmin(1.0, L[i])) * 32767.0), b = (short)std::lround(std::fmax(-1.0, std::fmin(1.0, R[i])) * 32767.0);
        w16(a); w16(b);
    }
    std::fclose(o);
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const float secs = argc > 2 ? (float)std::atof(argv[2]) : 12.0f;
    const int sr = 48000, N = (int)(secs * sr);
    for (int pr = 0; pr < numPresets(); pr++) {
        Engine e;
        e.prepare(sr);
        float vals[NPARAMS];
        presetValues(pr, vals);
        for (int i = 0; i < NPARAMS; i++) e.set(i, vals[i]);
        for (int v = 0; v < NV; v++)   /* every voice held, the way a drone is played */
            e.noteOn(v, 0.8f, true);
        std::vector<float> L(N), R(N);
        for (int k = 0; k < N; k += 256) e.render(&L[k], &R[k], std::min(256, N - k));
        for (int v = 0; v < NV; v++) e.noteOff(v, true);
        /* the numbers over the second half (the drone settled) */
        double sum = 0, lo = 0, mid = 0, hi = 0, lr = 0, ll = 0, rr = 0;
        float a1 = 1.0f - std::exp(-6.2832f * 300.0f / sr), a2 = 1.0f - std::exp(-6.2832f * 3000.0f / sr), z1 = 0, z2 = 0;
        std::vector<float> envs;
        double eAcc = 0; int eN = 0;
        for (int i = 0; i < N; i++) {
            float m = 0.5f * (L[i] + R[i]);
            z1 += a1 * (m - z1);
            z2 += a2 * (m - z2);
            if (i < N / 2) continue;
            sum += m * m; lo += z1 * z1; mid += (z2 - z1) * (z2 - z1); hi += (m - z2) * (m - z2);
            lr += L[i] * R[i]; ll += L[i] * L[i]; rr += R[i] * R[i];
            eAcc += m * m; if (++eN == sr / 20) { envs.push_back((float)(10.0 * std::log10(eAcc / eN + 1e-12))); eAcc = 0; eN = 0; }
        }
        double band = lo + mid + hi + 1e-12, mv = 0;
        for (size_t i = 1; i < envs.size(); i++) mv += std::fabs(envs[i] - envs[i - 1]);
        mv /= std::max<size_t>(1, envs.size() - 1);
        std::printf("%2d %-18s rms %6.1f dB  lo %4.2f mid %4.2f hi %4.2f  corr %5.2f  move %4.2f dB\n", pr, presetName(pr),
                    10.0 * std::log10(sum / (N / 2) + 1e-12), lo / band, mid / band, hi / band, lr / std::sqrt(ll * rr + 1e-12), mv);
        wav(dir + "/" + std::to_string(pr) + ".wav", L, R, sr);
    }
}
