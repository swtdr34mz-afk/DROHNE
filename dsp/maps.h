/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* What each knob's 0..1 means: shared by the engine and the value texts, so the panel shows what sounds. */
#pragma once
#include <cmath>

namespace dro
{
namespace map
{
inline float ex2(float x) { return std::exp2(x); }
constexpr float TUNE_OCT = 6.0f;                                        /* TUNE: A0 .. A6 */
inline float tuneSemis(float v) { return v * TUNE_OCT * 12.0f; }        /* semitones above A0 */
inline float semisHz(float s) { return 27.5f * ex2(s / 12.0f); }
inline float pitchOffset(float v) { return (v - 0.5f) * 24.0f; }        /* KEYS = PITCH: TUNE is +-12 st */
inline float attack(float v) { return 0.004f * ex2(11.3f * v); }       /* 4 ms .. 10 s */
inline float release(float v) { return 0.02f * ex2(10.0f * v); }       /* 20 ms .. 20 s */
inline float glide(float v) { return v * v * 2.0f; }                   /* 0 .. 2 s */
inline float filterHz(float v) { return 20.0f * ex2(9.97f * v); }      /* 20 Hz .. 20 kHz */
inline float lfoHz(float v) { return 0.01f * ex2(11.0f * v); }         /* 0.01 .. 20 Hz */
inline float modVoiceHz(float v) { return 0.02f * ex2(10.0f * v); }    /* a voice as LFO: 0.02 .. 20 Hz */
inline float volume(float v) { return v * v * 2.0f; }                  /* 0.7: about 0 dB */
inline float amp(float v) { return v * v * 1.4f; }
inline float bip(float v) { return (v - 0.5f) * 2.0f; }
inline float biteGain(float v) { return ex2(5.5f * v); }               /* 1 .. 45 into the tube */
} // namespace map
} // namespace dro
