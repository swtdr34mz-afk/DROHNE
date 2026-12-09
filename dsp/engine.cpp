/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* The engine: eight voices of three oscillators, their touch envelopes and effects, the modulation matrix, the stereo
 * chain (tube, filter with its component card, effect) and the ear guard at the end. */
#include "drohne.h"
#include "dsp.h"
#include "fx.h"
#include "maps.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace dro
{
namespace
{
constexpr int BLK = 16;                  /* the control-rate grid */
constexpr float CEIL = 0.7f;             /* the limiter: -3.1 dBFS */

float lerp(float a, float b, float t) { return a + (b - a) * t; }
float sat01(float x) { return clampf(x, 0.0f, 1.0f); }

/* one cycle of the morphing wave: sine - triangle - saw - square - pulse; p 0..1, dt the phase step */
float sawB(float p, float dt) { return 2.0f * p - 1.0f - blep(p, dt); }
float sqrB(float p, float dt, float pw)
{
    float s = p < pw ? 1.0f : -1.0f;
    s += blep(p, dt);
    float q = p - pw + (p < pw ? 1.0f : 0.0f);
    s -= blep(q, dt);
    return s;
}
float triW(float p) { return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; }
float shape(int k, float p, float dt)
{
    switch (k) {
    case 0: return fsin01(p);
    case 1: return triW(p);
    case 2: return sawB(p, dt);
    case 3: return sqrB(p, dt, 0.5f);
    default: return sqrB(p, dt, 0.12f);
    }
}
float morph(float w, float p, float dt)
{
    float x = clampf(w, 0.0f, 1.0f) * 3.999f;
    int k = (int)x;
    float f = x - (float)k;
    float a = shape(k, p, dt);
    return f < 0.01f ? a : lerp(a, shape(k + 1, p, dt), f);
}
void step(float &p, float dt)
{
    p += dt;
    if (p >= 1.0f)
        p -= 1.0f;
}

/* chords in just intonation (the MOD knob of the small Elmyra: 1-5-8 .. minor seventh) */
const float CHORD[10][3] = {{1.0f, 1.5f, 2.0f},       {1.0f, 1.25f, 1.5f},      {1.0f, 1.2f, 1.5f},
                            {1.0f, 1.2f, 1.4222f},    {1.0f, 1.125f, 1.5f},     {1.0f, 1.3333f, 1.5f},
                            {1.0f, 1.25f, 1.5625f},   {1.0f, 1.25f, 1.875f},    {1.0f, 1.25f, 1.75f},
                            {1.0f, 1.2f, 1.8f}};
const float FM_RATIO[10] = {0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 7.0f};

/* the scales: semitones above A0 snapped */
float quantise(float s, int q)
{
    static const int EDO[6] = {0, 12, 7, 9, 15, 17};
    if (q <= 0)
        return s;
    if (q <= 5) {
        float n = (float)EDO[q];
        return std::round(s / 12.0f * n) * 12.0f / n;
    }
    static const int MAJ[7] = {0, 2, 4, 5, 7, 9, 11}, MIN[7] = {0, 2, 3, 5, 7, 8, 10}, PEN[5] = {0, 2, 4, 7, 9};
    const int *sc = q == 6 ? MAJ : q == 7 ? MIN : PEN;
    int len = q == 8 ? 5 : 7;
    float c = s - 3.0f;                  /* from C */
    int r = (int)std::round(c), best = r;
    float bd = 99.0f;
    for (int t = r - 2; t <= r + 2; t++) {
        int deg = ((t % 12) + 12) % 12;
        for (int k = 0; k < len; k++)
            if (sc[k] == deg && std::fabs((float)t - c) < bd) {
                bd = std::fabs((float)t - c);
                best = t;
            }
    }
    return (float)best + 3.0f;
}

struct Lfo {
    float ph = 0.0f, val = 0.0f, a = 0.0f, b = 0.0f;
    /* a shape (CH_LSHP / CH_MSHP: 0 sine .. 5 S&G) at hz, BLK samples on */
    float run(int shp, float hz, float sr, Rng &rng)
    {
        float p = ph + hz * (float)BLK / sr;
        bool wrap = p >= 1.0f;
        ph = p - std::floor(p);
        if (wrap) {
            a = b;
            b = rng.bi();
        }
        switch (shp) {
        case 0: val = fsin01(ph); break;
        case 1: val = triW(ph); break;
        case 2: val = 2.0f * ph - 1.0f; break;
        case 3: val = ph < 0.5f ? 1.0f : -1.0f; break;
        case 4: val = b; break;
        default: {
            float t = ph * ph * (3.0f - 2.0f * ph);
            val = lerp(a, b, t);
        }
        }
        return val;
    }
};

struct Voice {
    float ph[8] = {0.0f, 0.31f, 0.67f, 0.13f, 0.52f, 0.86f, 0.44f, 0.71f}, fb = 0.0f;
    /* the analog in it: per oscillator a static tolerance (cents) and a slow wander (two smoothing stages: no jitter) */
    float trim[8] = {}, drift[8] = {}, drift1[8] = {}, driftTo[8] = {};
    float wob = 0.0f, wob1 = 0.0f, wobTo = 0.0f;   /* the timbre breathing, very slowly */
    float side[BLK] = {};                          /* the stereo part (L +, R -): the oscillators heard apart */
    float lpM = 0.0f, lpS = 0.0f;                  /* the warm one-pole on both */
    float apx = 0.0f, apy = 0.0f;                  /* RESO: the fundamental turned a quarter for the sides */
    Svf rs[3], nf;
    float env = 0.0f, envBlk = 0.0f;
    bool key = false;
    float vel = 0.0f, at = 0.0f;
    int note = -1;
    float noteSemis = 0.0f, semis = -1.0f;
    long age = 0;
    Lfo mlfo;
    float modOut = 0.0f;
    Rng rng;
    float hold = 0.0f, holdCnt = 0.0f;
    EffectSlot fx1, fx2;
    int fx1Sel = -1, fx2Sel = -1;
    float dcx = 0.0f, dcy = 0.0f;
    float buf[BLK] = {}, w1[BLK] = {}, w2[BLK] = {};
    float pL = 0.7f, pR = 0.7f;          /* the pan gains, smoothed */
};

struct Side {
    float s1 = 0.0f, s2 = 0.0f, ldr = 0.0f, capz = 0.0f, dcx = 0.0f, dcy = 0.0f;
    float cw = 0.0f, cw1 = 0.0f, cwTo = 0.0f;      /* the cutoff's slow wander (each side its own) */
    float wLo = 0.0f, wHi = 0.0f;                  /* the warmth: a low shelf up, the top gently down */
    EffectSlot fx;
    int fxSel = -1;
    float in[BLK] = {}, wet[BLK] = {};
    void clear()
    {
        s1 = s2 = ldr = capz = dcx = dcy = 0.0f;
        wLo = wHi = 0.0f;
        fx.clear();
    }
};
} // namespace

struct Impl {
    float sr = 48000.0f;
    float p[NPARAMS];
    Voice v[NV];
    Side side[2];
    Lfo lfo[2];
    Rng rng;
    float walk = 0.0f, walkTo = 0.0f;
    float bendV = 0.0f, wheel = 0.0f, lastVel = 0.0f, lastAt = 0.0f;
    long clock = 0;
    double bpm = 120.0;
    /* the sequencer: each voice its own steps (polymetric: one clock, each its length) */
    float seq[NV][SEQ_MAX] = {};
    int seqLen[NV] = {}, seqCur[NV] = {-1, -1, -1, -1, -1, -1, -1, -1};
    double ppq = 0.0, stepPos = 0.0;
    bool hostPlay = false;

    /* the block buffers (served sample by sample to any host buffer) */
    float oL[BLK] = {}, oR[BLK] = {};
    float sepB[NV][2][BLK] = {};
    int pos = BLK;
    float *const *sep = nullptr;
    bool split = false;
    bool sepOn[NV] = {};

    /* the ear guard */
    float lim = 1.0f, hfEnv = 0.0f, hfGain = 1.0f, hfLast = 1.0f, hpz[2] = {}, odcx[2] = {}, odcy[2] = {};
    float glow = 0.0f;

    int ip(int i) const { return (int)std::lround(p[i]); }
    bool sw(int i) const { return p[i] >= 0.5f; }
    float vp(int v_, int base) const { return p[base + v_ * VSTRIDE]; }

    void reset()
    {
        for (auto &x : v) {
            x.env = x.envBlk = 0.0f;
            x.key = false;
            x.note = -1;
            x.fb = 0.0f;
            x.dcx = x.dcy = 0.0f;
            x.hold = 0.0f;
            x.lpM = x.lpS = x.apx = x.apy = 0.0f;
            std::memset(x.side, 0, sizeof x.side);
            for (auto &r : x.rs)
                r.clear();
            x.nf.clear();
            x.fx1.clear();
            x.fx2.clear();
        }
        for (auto &s : side)
            s.clear();
        lim = 1.0f;
        hfEnv = 0.0f;
        hfGain = hfLast = 1.0f;
        hpz[0] = hpz[1] = odcx[0] = odcx[1] = odcy[0] = odcy[1] = 0.0f;
    }

    /* ------------------------------------------------------------------------------------- notes --- */
    int voiceFor(int note, bool plate) const
    {
        if (plate)
            return note >= 0 && note < NV ? note : -1;
        if (ip(KEYS) == 0)
            return note >= 60 && note < 60 + NV ? note - 60 : -1;
        for (int i = 0; i < NV; i++)
            if (v[i].key && v[i].note == note)
                return i;
        return -1;
    }
    void noteOn(int note, float vel, bool plate)
    {
        lastVel = vel;
        int i = voiceFor(note, plate);
        if (i < 0 && !plate && ip(KEYS) == 1) {   /* PITCH: a free voice (not in MOD), else the oldest */
            long best = -1;
            float lo = 9.0f;
            for (int k = 0; k < NV; k++) {
                if (sw(V1_MOD + k * VSTRIDE))
                    continue;
                if (!v[k].key && v[k].env < lo) {
                    lo = v[k].env;
                    i = k;
                }
            }
            if (i < 0)
                for (int k = 0; k < NV; k++)
                    if (!sw(V1_MOD + k * VSTRIDE) && (best < 0 || v[k].age < best)) {
                        best = v[k].age;
                        i = k;
                    }
        }
        if (i < 0)
            return;
        Voice &x = v[i];
        x.key = true;
        x.vel = vel;
        x.at = 0.0f;
        x.note = note;
        x.age = clock;
        x.noteSemis = (float)(note - 21);
        if (ip(KEYS) == 1 && map::glide(p[GLIDE]) < 0.001f)
            x.semis = -1.0f;             /* (no glide: the new pitch at once) */
    }
    void noteOff(int note, bool plate)
    {
        int i = voiceFor(note, plate);
        if (i >= 0 && v[i].note == note)
            v[i].key = false;
        else if (i >= 0 && (plate || ip(KEYS) == 0))
            v[i].key = false;
    }
    void pressure(int note, float a)
    {
        lastAt = a;
        for (int i = 0; i < NV; i++)
            if (v[i].key && (note < 0 || v[i].note == note || (ip(KEYS) == 0 && note == 60 + i)))
                v[i].at = a;
    }

    /* ---------------------------------------------------------------------------------- the block --- */
    void block()
    {
        clock++;
        static const float BR[5] = {0.0f, 1.0f, 2.0f, 7.0f, 12.0f};
        const float bendSemis = bendV * BR[std::min(4, std::max(0, ip(BEND)))];
        const int quant = ip(QUANT);

        /* the modulation sources */
        float src[NSRC] = {};
        /* the clock: the host's position while it plays, else free at its tempo */
        const double beatsPerBlock = (double)BLK * bpm / 60.0 / (double)sr;
        for (int l = 0; l < 2; l++) {
            const int rp = l ? LFO2_RATE : LFO1_RATE, sp = l ? LFO2_SHP : LFO1_SHP;
            float hz = map::lfoHz(p[rp]);
            if (sw(l ? LFO2_SYNC : LFO1_SYNC)) {   /* to the clock: a division, in phase with the host's bars */
                const float beats = lfoSyncBeats(p[rp]);
                hz = (float)(bpm / 60.0) / beats;
                if (hostPlay) {
                    double ph = ppq / beats;
                    lfo[l].ph = (float)(ph - std::floor(ph));
                }
            }
            src[S_LFO1 + l] = lfo[l].run(ip(sp), hz, sr, rng);
        }
        if (sw(SEQ_PLAY)) {
            const double bs = seqBeats(ip(SEQ_RATE));
            stepPos = hostPlay ? ppq / bs : stepPos + beatsPerBlock / bs;
            const long st = (long)std::floor(stepPos);
            for (int i = 0; i < NV; i++)
                seqCur[i] = seqLen[i] > 0 ? (int)(((st % seqLen[i]) + seqLen[i]) % seqLen[i]) : -1;
        } else {
            stepPos = 0.0;
            for (int i = 0; i < NV; i++)
                seqCur[i] = -1;
        }
        ppq += beatsPerBlock;
        for (int i = 0; i < NV; i++) {
            src[S_V1 + i] = v[i].modOut;
            src[S_E1 + i] = v[i].env;
        }
        src[S_VEL] = lastVel;
        src[S_PRESS] = lastAt;
        src[S_WHEEL] = wheel;
        if ((clock & 255) == 0)
            walkTo = rng.bi();
        walk += (walkTo - walk) * 0.004f;
        src[S_RANDOM] = walk;

        /* the matrix */
        float vm[NV][8] = {};            /* per voice: TUNE WAV CTL1 CTL2 AMP PAN FXAMT FXMIX */
        float cm[6] = {};                /* the chain: CUT RESO BITE FCTL1 FCTL2 FMIX */
        for (int m = 0; m < 8; m++) {
            int s = ip(M1_SRC + m * MSTRIDE), d = ip(M1_DST + m * MSTRIDE);
            if (s <= S_OFF || s >= NSRC || d <= DS_OFF || d >= NDST)
                continue;
            float val = src[s] * map::bip(p[M1_AMT + m * MSTRIDE]);
            if (d >= DS_CUT) {
                cm[d - DS_CUT] += val;
                continue;
            }
            int who = ip(M1_VCE + m * MSTRIDE);
            for (int i = 0; i < NV; i++) {
                bool hit = who == 0 || who == i + 1 || (who == 9 && i < 4) || (who == 10 && i >= 4);
                if (hit)
                    vm[i][d - DS_TUNE] += val;
            }
        }

        /* the voices */
        float bus[2][BLK] = {}, grp[2][BLK] = {};
        for (int i = 0; i < NV; i++) {
            Voice &x = v[i];
            const bool modv = sw(V1_MOD + i * VSTRIDE);
            const bool drone = sw(V1_DRONE + i * VSTRIDE);
            const float envK = vp(i, V1_ENV);
            /* the touch envelope */
            float target = drone ? 1.0f : x.key ? clampf(0.35f + 0.65f * std::max(x.vel, x.at), 0.0f, 1.0f) : 0.0f;
            float t = target > x.env ? map::attack(envK) : map::release(envK) * (1.0f + envK);
            float k = 1.0f - std::exp(-(float)BLK / (t * sr));
            float e0 = x.env;
            x.env += (target - x.env) * k;
            if (x.env < 1e-6f && target == 0.0f)
                x.env = 0.0f;

            const float tuneK = clampf(seqCur[i] >= 0 ? seq[i][seqCur[i]] : vp(i, V1_TUNE), 0.0f, 1.0f);   /* (the sequence plays TUNE) */
            if (modv) {                  /* a modulation source: an LFO (or its envelope), silent */
                int shp = ip(V1_MSHP + i * VSTRIDE);
                float o = shp == 6 ? x.env * 2.0f - 1.0f : x.mlfo.run(shp, map::modVoiceHz(tuneK), sr, x.rng);
                x.modOut = o * clampf(vp(i, V1_AMP) + vm[i][4], 0.0f, 1.0f);
                x.envBlk = x.env;
                continue;
            }
            x.modOut = 0.0f;
            x.envBlk = x.env;
            if (e0 == 0.0f && x.env == 0.0f) {   /* silent: nothing to compute, the effects' tails still run */
                std::memset(x.buf, 0, sizeof x.buf);
                std::memset(x.side, 0, sizeof x.side);
            } else {
                float semis = ip(KEYS) == 1 && x.note >= 0 ? x.noteSemis + map::pitchOffset(tuneK) : map::tuneSemis(tuneK);
                semis = quantise(semis, quant) + vm[i][0] * 24.0f + bendSemis;
                if (x.semis < 0.0f)
                    x.semis = semis;
                float g = map::glide(p[GLIDE]);
                x.semis += (semis - x.semis) * (g < 0.001f ? 1.0f : 1.0f - std::exp(-(float)BLK / (g * sr)));
                float hz = map::semisHz(x.semis);
                renderVoice(x, ip(V1_MODE + i * VSTRIDE), hz, sat01(vp(i, V1_WAV) + vm[i][1]),
                            sat01(vp(i, V1_CTL1) + vm[i][2]), sat01(vp(i, V1_CTL2) + vm[i][3]),
                            map::amp(sat01(vp(i, V1_AMP) + vm[i][4])), e0, x.env);
            }
            /* its effects (FX1 -> FX2), the tails ringing on */
            float amt = sat01(vp(i, V1_FXAMT) + vm[i][6]), mix = sat01(vp(i, V1_FXMIX) + vm[i][7]);
            int f1 = ip(V1_FX1 + i * VSTRIDE), f2 = ip(V1_FX2 + i * VSTRIDE);
            float dry[BLK];
            std::memcpy(dry, x.buf, sizeof dry);
            float keep = 1.0f;
            if (f1 > 0) {
                if (f1 - 1 != x.fx1Sel) {
                    x.fx1.select(f1 - 1);
                    x.fx1Sel = f1 - 1;
                }
                x.fx1.process(x.buf, x.w1, BLK, amt, 0.5f, 0.5f);
                for (int n = 0; n < BLK; n++)
                    x.buf[n] += (x.w1[n] - x.buf[n]) * mix;
                keep *= 1.0f - mix;
            }
            if (f2 > 0) {
                if (f2 - 1 != x.fx2Sel) {
                    x.fx2.select(f2 - 1);
                    x.fx2Sel = f2 - 1;
                }
                x.fx2.process(x.buf, x.w2, BLK, 1.0f - amt * 0.5f, 0.5f, 0.5f);
                for (int n = 0; n < BLK; n++)
                    x.buf[n] += (x.w2[n] - x.buf[n]) * mix;
                keep *= 1.0f - mix;
            }
            /* pan: the dry part where PAN says, the effects' part mirrored (wider) */
            float pan = clampf(map::bip(vp(i, V1_PAN)) + vm[i][5], -1.0f, 1.0f);
            float aL = std::cos((pan + 1.0f) * PI * 0.25f), aR = std::sin((pan + 1.0f) * PI * 0.25f);
            float bL = std::cos((-pan * 0.7f + 1.0f) * PI * 0.25f), bR = std::sin((-pan * 0.7f + 1.0f) * PI * 0.25f);
            const bool own = sepOn[i];
            const bool inMix = !(own && split);
            const float sk = 0.55f + 0.45f * keep;   /* the oscillators' stereo part (not through the voice's effects) */
            for (int n = 0; n < BLK; n++) {
                float d = dry[n] * keep, w = x.buf[n] - d, sd = x.side[n] * sk;
                float l = d * aL + w * bL + sd * aL, r = d * aR + w * bR - sd * aR;
                sepB[i][0][n] = l;
                sepB[i][1][n] = r;
                if (inMix) {
                    bus[0][n] += l;
                    bus[1][n] += r;
                    grp[i < 4 ? 0 : 1][n] += (l + r) * 0.707f;
                }
            }
        }

        /* the chain: tube -> filter -> effect, each side */
        const int route = ip(ROUTE);
        const bool link = sw(LINK);
        float lvl = 0.0f;
        if (route == 2) {                /* CHAIN: left into right, mono */
            for (int n = 0; n < BLK; n++)
                side[0].in[n] = (bus[0][n] + bus[1][n]) * 0.6f;
            runSide(0, 0, cm);
            std::memcpy(side[1].in, oL, sizeof oL);
            runSide(1, link ? 0 : 1, cm);
            for (int n = 0; n < BLK; n++)
                oR[n] = oL[n] = oR[n];
        } else {
            for (int n = 0; n < BLK; n++) {
                side[0].in[n] = route == 1 ? grp[0][n] : bus[0][n];
                side[1].in[n] = route == 1 ? grp[1][n] : bus[1][n];
            }
            runSide(0, 0, cm);
            runSide(1, link ? 0 : 1, cm);
        }

        /* the ear guard: no NaN, no DC, no screaming highs, never over -3 dBFS */
        const float vol = map::volume(p[VOLUME]);
        float peak = 0.0f;
        bool bad = false;
        for (int n = 0; n < BLK; n++) {
            float *o[2] = {&oL[n], &oR[n]};
            for (int c = 0; c < 2; c++) {
                float y = *o[c] * vol;
                if (!std::isfinite(y)) {
                    bad = true;
                    y = 0.0f;
                }
                float dc = y - odcx[c] + 0.9995f * odcy[c];
                odcx[c] = y;
                odcy[c] = dc;
                hpz[c] += 0.48f * (dc - hpz[c]);   /* (~5 kHz at 48k: what is above it) */
                float hi = dc - hpz[c];
                hfEnv += 0.002f * (hi * hi - hfEnv);
                *o[c] = dc;
                peak = std::max(peak, std::fabs(dc));
                lvl = std::max(lvl, std::fabs(dc));
            }
        }
        if (bad || !std::isfinite(hfEnv)) {
            reset();
            std::memset(oL, 0, sizeof oL);
            std::memset(oR, 0, sizeof oR);
            std::memset(sepB, 0, sizeof sepB);
            return;
        }
        float hfT = hfEnv > 0.02f ? std::sqrt(0.02f / hfEnv) : 1.0f;
        hfGain += (hfT - hfGain) * (hfT < hfGain ? 0.3f : 0.01f);
        peak *= hfGain;
        float tg = peak > CEIL * 0.92f ? CEIL * 0.92f / peak : 1.0f;
        const float lim0 = lim, hf0 = hfLast;
        lim = tg < lim ? tg : lim + (tg - lim) * 0.002f;   /* down within the block, up slowly (no pumping) */
        hfLast = hfGain;
        /* the gain glides sample by sample (a step in it is a click); what still pokes over runs into a soft knee
           below the ceiling, never into a hard clip */
        auto knee = [](float x) {
            const float k = CEIL * 0.8f, ax = std::fabs(x);
            if (ax <= k)
                return x;
            const float y = k + (CEIL - k) * ftanh((ax - k) / (CEIL - k));
            return x < 0.0f ? -y : y;
        };
        for (int n = 0; n < BLK; n++) {
            const float t = (float)(n + 1) / (float)BLK;
            const float g = (lim0 + (lim - lim0) * t) * (hf0 + (hfGain - hf0) * t);
            oL[n] = knee(oL[n] * g);
            oR[n] = knee(oR[n] * g);
        }
        glow += (clampf(p[L_BITE] * 0.6f + lvl, 0.0f, 1.0f) - glow) * 0.02f;
    }

    /* one side of the chain: its in[] into oL (side 0) or oR (side 1); k: whose knobs (LINK: the left's) */
    void runSide(int s, int k, const float *cm)
    {
        Side &S = side[s];
        const int o = k * SIDE;
        float bite = sat01(p[L_BITE + o] + cm[2]), reso = sat01(p[L_RESO + o] + cm[1]);
        float cut = sat01(p[L_CUT + o] + cm[0] * 0.5f);
        float c1 = sat01(p[L_CTL1 + o] + cm[3]), c2 = sat01(p[L_CTL2 + o] + cm[4]), mix = sat01(p[L_MIX + o] + cm[5]);
        int fx = std::min(NFX - 1, std::max(0, ip(L_FX + o)));
        const int ftype = ip(FTYPE), card = ip(CARD);
        float gain = map::biteGain(bite), norm = 0.5f / ftanh(gain * 0.5f);
        if ((clock & 4095) == (unsigned)(s * 2048))   /* every ~1.4 s a new place to wander to */
            S.cwTo = rng.bi();
        S.cw1 += (S.cwTo - S.cw1) * 0.0004f;
        S.cw += (S.cw1 - S.cw) * 0.0004f;
        float fc = map::filterHz(cut) * (1.0f + S.ldr * (card == 5 ? 0.6f : 0.0f)) * map::ex2(S.cw * 0.07f);
        float gg = std::tan(PI * clampf(fc, 20.0f, sr * 0.45f) / sr);
        float kk = 2.0f - 1.97f * std::pow(reso, 0.7f);
        if (card == 5)                   /* LDR: the resonance blooms as the sound fades (a lazy cell) */
            kk *= 1.0f + 1.5f * S.ldr;
        kk = clampf(kk, 0.03f, 2.0f);
        float a1 = 1.0f / (1.0f + gg * (gg + kk)), a2 = gg * a1, a3 = gg * a2;
        float *out = s == 0 ? oL : oR;
        float env = 0.0f;
        for (int n = 0; n < BLK; n++) {
            /* the tube: mostly odd harmonics, a hint of even */
            float x = S.in[n] * gain;
            float y = ftanh(x + 0.04f * x * x * (x > 0.0f ? 1.0f : 0.5f)) * norm;
            float dc = y - S.dcx + 0.999f * S.dcy;
            S.dcx = y;
            S.dcy = dc;
            /* the filter (TPT state variable), its resonance path shaped by the card */
            float v3 = dc - S.s2, v1 = a1 * S.s1 + a2 * v3, v2 = S.s2 + a2 * S.s1 + a3 * v3;
            S.s1 = card_(2.0f * v1 - S.s1, card, S);
            S.s2 = 2.0f * v2 - S.s2;
            float f = ftype == 0 ? v2 : ftype == 1 ? v1 * kk * 1.4f : dc - kk * v1 - v2;
            S.in[n] = f;
            env = std::max(env, std::fabs(f));
        }
        S.ldr += ((env > 0.05f ? 0.0f : 1.0f) - S.ldr) * 0.003f;
        if (fx != S.fxSel) {
            S.fx.select(fx);
            S.fxSel = fx;
        }
        S.fx.process(S.in, S.wet, BLK, c1, c2, 0.5f);
        /* the warmth: the body up (a low shelf, about +2.5 dB under 140 Hz), the top laid down (about -3 dB over 6 kHz),
           a soft, slightly uneven saturation (tape-like: a touch of even harmonics) */
        const float aLo = 1.0f - std::exp(-2.0f * PI * 140.0f / sr), aHi = 1.0f - std::exp(-2.0f * PI * 6000.0f / sr);
        for (int n = 0; n < BLK; n++) {
            float y = S.in[n] + (S.wet[n] - S.in[n]) * mix;
            S.wLo += aLo * (y - S.wLo);
            S.wHi += aHi * (y - S.wHi);
            y += 0.33f * S.wLo - 0.3f * (y - S.wHi);
            out[n] = 0.7f * (ftanh(y * 0.85f) / 0.85f + 0.035f * y * y / (1.0f + y * y));   /* (-3 dB: room before the guard) */
        }
    }

    static float card_(float st, int card, Side &S)
    {
        switch (card) {
        case 1: return st > 0.0f ? ftanh(st * 1.6f) / 1.6f * 1.4f : ftanh(st * 0.9f) / 0.9f;   /* DIODE */
        case 2: return (ftanh(st * 2.4f + 0.15f) - ftanh(0.15f)) / 2.4f;                             /* GERMANIUM */
        case 3: S.capz += 0.25f * (st - S.capz); return ftanh(S.capz * 0.7f + st * 0.3f);     /* CAP: darker */
        case 4: return ftanh(st / 3.0f) * 3.0f;                                               /* LED: clean, loud */
        case 6: return clampf(st, -0.8f, 0.8f);                                               /* ZENER: hard */
        default: return ftanh(st / 1.5f) * 1.5f;                                              /* NONE, LDR */
        }
    }

    /* a voice's oscillators, BLK samples into x.buf (and their stereo part into x.side), the envelope ramped from e0 to
     * e1. Made for drones: every oscillator drifts like an analog one (a static tolerance of a few cents and a slow
     * wander), two of them never quite agree (a slow beating even with CTL1 at zero), the timbre breathes very slowly,
     * and the oscillators are heard apart left and right (a wide, moving carpet, mono-safe: L + R is the voice). */
    void renderVoice(Voice &x, int mode, float hz, float w, float c1, float c2, float amp, float e0, float e1)
    {
        /* the drift: a new place to wander to now and then (each oscillator its own time), smoothed twice */
        const int nOsc = mode == MO_SUPER ? 7 : 3;
        for (int o = 0; o < nOsc; o++) {
            if (((clock + (long)o * 977) & 2047) == 0)
                x.driftTo[o] = x.rng.bi();
            x.drift1[o] += (x.driftTo[o] - x.drift1[o]) * 0.0006f;
            x.drift[o] += (x.drift1[o] - x.drift[o]) * 0.0006f;
        }
        if ((clock & 8191) == 0)
            x.wobTo = x.rng.bi();
        x.wob1 += (x.wobTo - x.wob1) * 0.00015f;
        x.wob += (x.wob1 - x.wob) * 0.00015f;
        auto cents = [&](int o, float depth) { return map::ex2((x.trim[o] + x.drift[o] * depth) / 1200.0f); };
        w = sat01(w + 0.035f * x.wob);
        const float dt = clampf(hz / sr, 0.0f, 0.45f);
        float r[3] = {1.0f, 1.0f, 1.0f};
        if (mode == MO_CHORD) {
            int c = std::min(9, (int)(w * 10.0f));
            for (int o = 0; o < 3; o++)
                r[o] = CHORD[c][o] * cents(o, 4.0f + c2 * 15.0f);
        }
        if (mode == MO_RESO) {
            static const float IN[3] = {1.0f, 2.756f, 5.404f};
            float q = 2.0f + c1 * c1 * 250.0f;
            for (int o = 0; o < 3; o++)
                x.rs[o].set(hz * lerp((float)(o + 1), IN[o], w) * cents(o, 3.0f), q, sr);
        }
        if (mode == MO_NOISE)
            x.nf.set(hz * 2.0f, 0.5f + c1 * c1 * 30.0f, sr);
        /* the beating: a floor of about 3 cents, CTL1 opens it up (the breathing of the timbre widens it a little) */
        const float det = (0.0018f + c1 * c1 * (mode == MO_SUPER ? 0.05f : 0.035f)) * (1.0f + 0.15f * x.wob);
        const float fmR = FM_RATIO[std::min(9, (int)(w * 10.0f))], idx = c1 * c1 * 1.0f;
        const int holdN = 1 + (int)(c2 * c2 * 40.0f);
        const float aw = 1.0f - std::exp(-2.0f * PI * 8500.0f / sr);   /* the warm one-pole: no glassy top */
        const float tq = std::tan(PI * clampf(hz, 10.0f, sr * 0.4f) / sr), apA = (tq - 1.0f) / (tq + 1.0f);
        /* SUPER: seven saws spread like the classic supersaw (the outer ones further), the drift on each */
        static const float SPREAD[7] = {0.0f, -0.11f, 0.11f, -0.34f, 0.34f, -1.0f, 1.0f};
        static const float SIDEW[7] = {0.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f};
        float dS[7];
        if (mode == MO_SUPER)
            for (int o = 0; o < 7; o++)
                dS[o] = clampf(dt * (1.0f + SPREAD[o] * det) * cents(o, 3.0f), 0.0f, 0.45f);
        const float d0 = dt * cents(0, 3.0f), d1 = dt * (1.0f + det) * cents(1, 3.0f), d2 = dt * 0.5f * cents(2, 2.0f);
        for (int n = 0; n < BLK; n++) {
            float s = 0.0f, sd = 0.0f;
            switch (mode) {
            case MO_WAVE: {              /* two waves a hair apart, a sub an octave down (CTL2) */
                float A = morph(w, x.ph[0], d0), B = morph(w, x.ph[1], d1), C = morph(w, x.ph[2], d2);
                s = 0.5f * (A + 0.85f * B + c2 * 0.95f * C);
                sd = 0.22f * (0.85f * B - A);
                step(x.ph[0], d0);
                step(x.ph[1], d1);
                step(x.ph[2], d2);
                break;
            }
            case MO_SUPER: {
                for (int o = 0; o < 7; o++) {
                    float v = lerp(sawB(x.ph[o], dS[o]), sqrB(x.ph[o], dS[o], 0.5f), w) * (o == 0 ? 1.0f : 0.78f);
                    s += v;
                    sd += v * SIDEW[o];
                    step(x.ph[o], dS[o]);
                }
                s *= 0.22f;
                sd *= 0.1f;
                s += c2 * 0.55f * fsin01(x.ph[7]);   /* a round sub (a sine: no edge in it) */
                step(x.ph[7], d0 * 0.5f);
                break;
            }
            case MO_FM: {
                float m = fsin01(x.ph[1] + x.fb * c2 * 0.35f);
                x.fb = m;
                float A = fsin01(x.ph[0] + idx * m), B = fsin01(x.ph[2] + idx * 0.7f * m);
                s = 0.6f * A + 0.4f * B;
                sd = 0.2f * (B - A);
                step(x.ph[0], d0);
                step(x.ph[1], clampf(dt * fmR, 0.0f, 0.45f));
                step(x.ph[2], dt * (1.0f + det * 0.7f) * cents(2, 3.0f));
                break;
            }
            case MO_RESO: {
                float ex = x.rng.bi() * (0.3f + 0.7f * c2) + (1.0f - c2) * 0.5f * sawB(x.ph[0], d0);
                step(x.ph[0], d0);
                float b3[3];
                for (int o = 0; o < 3; o++) {
                    float lp, bp, hp;
                    x.rs[o].run(ex, lp, bp, hp);
                    b3[o] = bp * x.rs[o].k * (o == 0 ? 1.0f : 0.6f);
                    s += b3[o];
                }
                s *= 1.2f;
                /* the sides: the fundamental a quarter turned (an allpass at its pitch), the partials placed apart */
                const float q4 = apA * b3[0] + x.apx - apA * x.apy;
                x.apx = b3[0];
                x.apy = q4;
                sd = 0.42f * q4 - 0.5f * b3[1] + 0.4f * b3[2];
                break;
            }
            case MO_CHORD: {
                float o3[3];
                for (int o = 0; o < 3; o++) {
                    float d = clampf(dt * r[o], 0.0f, 0.45f);
                    o3[o] = morph(c1, x.ph[o], d);
                    s += o3[o];
                    step(x.ph[o], d);
                }
                s *= 0.4f;
                sd = 0.16f * (o3[2] - o3[0]);
                break;
            }
            default: {                   /* NOISE: coloured (LP - BP - HP), crushed */
                if (x.holdCnt <= 0.0f) {
                    float lp, bp, hp;
                    x.nf.run(x.rng.bi(), lp, bp, hp);
                    float col = w * 2.0f;
                    x.hold = col < 1.0f ? lerp(lp, bp * x.nf.k * 2.0f, col) : lerp(bp * x.nf.k * 2.0f, hp, col - 1.0f);
                    x.holdCnt = (float)holdN;
                }
                x.holdCnt -= 1.0f;
                s = x.hold * 0.8f;
            }
            }
            x.lpM += aw * (s - x.lpM);
            x.lpS += aw * (sd - x.lpS);
            float e = e0 + (e1 - e0) * (float)(n + 1) / (float)BLK;
            const float m = ftanh(x.lpM * 1.1f);
            x.buf[n] = m * amp * e;
            x.side[n] = x.lpS * (1.0f - 0.25f * m * m) * amp * e;   /* (as the voice saturates, its sides narrow a little) */
        }
    }
};

Engine::Engine() : d(new Impl)
{
    for (int i = 0; i < NPARAMS; i++)
        d->p[i] = PARAMS[i].def;
}
Engine::~Engine() = default;

void Engine::prepare(double sampleRate)
{
    d->sr = (float)sampleRate;
    uint32_t seed = 0x5eed1234u;
    for (auto &x : d->v) {
        x.fx1.prepare(d->sr, seed++);
        x.fx2.prepare(d->sr, seed++);
        x.fx1Sel = x.fx2Sel = -1;
        x.rng.seed(seed++ * 2654435761u);
        for (int o = 0; o < 8; o++)   /* each oscillator a little off, as built: a few cents */
            x.trim[o] = o == 0 ? 0.0f : x.rng.bi() * 3.5f;
        x.semis = -1.0f;
    }
    for (auto &s : d->side) {
        s.fx.prepare(d->sr, seed++);
        s.fxSel = -1;
    }
    d->rng.seed(0xd20e1u);
    d->reset();
    d->pos = BLK;
}

void Engine::set(int i, float v)
{
    if (i >= 0 && i < NPARAMS)
        d->p[i] = v != v ? PARAMS[i].def : clampf(v, 0.0f, paramMax(i));
}
float Engine::get(int i) const { return i >= 0 && i < NPARAMS ? d->p[i] : 0.0f; }
void Engine::noteOn(int note, float vel, bool plate) { d->noteOn(note, clampf(vel, 0.0f, 1.0f), plate); }
void Engine::noteOff(int note, bool plate) { d->noteOff(note, plate); }
void Engine::pressure(int note, float v) { d->pressure(note, clampf(v, 0.0f, 1.0f)); }
void Engine::allNotesOff()
{
    for (auto &x : d->v)
        x.key = false;
}
void Engine::panic()
{
    d->reset();
    std::memset(d->oL, 0, sizeof d->oL);
    std::memset(d->oR, 0, sizeof d->oR);
    std::memset(d->sepB, 0, sizeof d->sepB);
}
void Engine::bend(float v) { d->bendV = clampf(v, -1.0f, 1.0f); }
void Engine::modWheel(float v) { d->wheel = clampf(v, 0.0f, 1.0f); }
void Engine::tempo(double bpm) { d->bpm = bpm > 1.0 ? bpm : 120.0; }
void Engine::position(double ppq, bool playing)
{
    d->hostPlay = playing;
    if (playing)
        d->ppq = ppq;
}
void Engine::seqSet(int v, const float *tunes, int n)
{
    if (v < 0 || v >= NV)
        return;
    n = std::max(0, std::min(SEQ_MAX, n));
    for (int k = 0; k < n; k++)
        d->seq[v][k] = clampf(tunes[k], 0.0f, 1.0f);
    d->seqLen[v] = n;
}
int Engine::seqStep(int v) const { return v >= 0 && v < NV ? d->seqCur[v] : -1; }

void Engine::outputs(float *const *sep, bool split)
{
    d->sep = sep;
    d->split = split;
    for (int m = 0; m < NV; m++)
        d->sepOn[m] = sep && sep[2 * m] && sep[2 * m + 1];
}

void Engine::render(float *left, float *right, int n)
{
    Impl &I = *d;
    for (int k = 0; k < n; k++) {
        if (I.pos >= BLK) {
            I.block();
            I.pos = 0;
        }
        left[k] = I.oL[I.pos];
        right[k] = I.oR[I.pos];
        if (I.sep)
            for (int m = 0; m < NV; m++)
                if (I.sepOn[m]) {
                    I.sep[2 * m][k] = I.sepB[m][0][I.pos];
                    I.sep[2 * m + 1][k] = I.sepB[m][1][I.pos];
                }
        I.pos++;
    }
    I.sep = nullptr;
}

float Engine::voiceLevel(int v) const { return v >= 0 && v < NV ? d->v[v].envBlk : 0.0f; }
float Engine::lfo(int l) const { return l >= 0 && l < 2 ? d->lfo[l].val : 0.0f; }
float Engine::light() const { return d->glow; }
} // namespace dro
