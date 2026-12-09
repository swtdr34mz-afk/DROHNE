/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* DROHNE: an eight-voice drone machine in the spirit of the big touch-plate drone synths.
 *
 *   VOICES 1-8   three oscillators each (MODE: WAVE, FM, RESO, CHORD, SUPER, NOISE; WAV, CTL1, CTL2 shape them),
 *                quantised to a scale or free (QUANT), a touch envelope (ENV) opened by its key / touch plate and its
 *                pressure, DRONE holds it open; AMP, PAN; two effect slots of its own (FX1 -> FX2, AMOUNT, MIX).
 *                MOD on: the voice is silent and becomes a modulation source (MOD SHAPE), for the matrix
 *   CHAIN        the voices into a stereo tube (BITE), an analog multimode filter (CUTOFF, RESO, TYPE; its
 *                resonance flavoured by a component CARD) and an effect (CTL1, CTL2, MIX), left and right on their
 *                own (LINK: the right follows the left). ROUTING: STEREO, DUAL MONO (voices 1-4 left, 5-8 right),
 *                CHAIN (left into right)
 *   KEYS         VOICE: keys C3..G3 (and the touch plates) play voices 1-8, tuned by TUNE; PITCH: eight mono synths
 *   MODULATION   two LFOs, the voices in MOD, their envelopes, velocity / pressure / the mod wheel, a random walk;
 *                eight matrix slots onto a voice (or all) or the chain
 *
 * Every parameter is a float: K_CONT and K_BIP 0..1, K_SW 0 or 1, K_CH the choice's index. The engine runs on a grid
 * of 16 samples (control rate), so any buffer size renders the same. All calls from the audio thread except prepare. */
#pragma once
#include <cstdint>
#include <memory>

namespace dro
{
enum Kind { K_CONT, K_BIP, K_SW, K_CH };

#define P(e, id, name, shortName, kind, ch, def) e,
enum ParamId {
#include "params_list.inc"
    NPARAMS
};
#undef P

constexpr int NV = 8;                    /* voices */
constexpr int VSTRIDE = V2_TUNE - V1_TUNE;   /* a voice's parameters: V1_x + v * VSTRIDE */
constexpr int MSTRIDE = M2_SRC - M1_SRC;
constexpr int SIDE = R_BITE - L_BITE;

struct ParamDef {
    const char *id, *name, *shortName;
    int kind;
    const char *const *choices;          /* K_CH: the names */
    int nChoices;                        /* K_CH: how many; K_SW: 2; else 0 */
    float def;
};
extern const ParamDef PARAMS[NPARAMS];
int paramIndex(const char *id);          /* -1: none */
void paramText(int i, float v, char *out, int n);   /* the value as the panel and the host show it */
float paramMax(int i);                   /* 1 (K_CONT, K_BIP, K_SW) or nChoices - 1 */

constexpr int NFX = 24;                  /* the effect programs (a voice's slot: 0 = OFF, then these) */
const char *fxName(int fx);
const char *fxLabel(int fx, int k);      /* X, Y, Z */

enum Mode { MO_WAVE, MO_FM, MO_RESO, MO_CHORD, MO_SUPER, MO_NOISE, NMODE };
enum Src { S_OFF, S_LFO1, S_LFO2, S_V1, S_E1 = S_V1 + NV, S_VEL = S_E1 + NV, S_PRESS, S_WHEEL, S_RANDOM, NSRC };
enum Dst { DS_OFF, DS_TUNE, DS_WAV, DS_CTL1, DS_CTL2, DS_AMP, DS_PAN, DS_FXAMT, DS_FXMIX,
           DS_CUT, DS_RESO, DS_BITE, DS_FCTL1, DS_FCTL2, DS_FMIX, NDST };

/* the clock: the sequencer's step (SEQ_RATE) and an LFO's division when synced (its RATE knob), in beats */
constexpr int SEQ_MAX = 128;             /* steps a voice's sequence holds */
float seqBeats(int rate);
float lfoSyncBeats(float rateKnob);
const char *lfoSyncName(float rateKnob);

/* the factory programs */
int numPresets();
const char *presetName(int k);
void presetValues(int k, float *out);   /* NPARAMS values (VOLUME too) */

struct Impl;
class Engine
{
public:
    Engine();
    ~Engine();
    void prepare(double sampleRate);     /* a fresh engine (not on the audio thread: it sizes the delay lines) */
    void set(int i, float v);
    float get(int i) const;
    void noteOn(int note, float vel, bool plate = false);   /* plate: a touch plate's (note = 0..7, the voice) */
    void noteOff(int note, bool plate = false);
    void pressure(int note, float v);    /* polyphonic aftertouch (note < 0: the channel's, all voices) */
    void allNotesOff();
    void panic();
    void bend(float v);                  /* -1..1 */
    void modWheel(float v);              /* 0..1 */
    void tempo(double bpm);
    void position(double ppq, bool playing);
    void render(float *left, float *right, int n);
    /* the own outputs: voice m on its stereo pair sep[2m], sep[2m+1] (after its effects and pan), or null; split: a
     * voice with an output leaves the main mix */
    void outputs(float *const *sep, bool split);

    /* for the panel (read on another thread: approximate) */
    float voiceLevel(int v) const;       /* the envelope, 0..1 */
    float lfo(int l) const;              /* -1..1 */
    float light() const;                 /* the tubes' glow, 0..1 */
    int seqStep(int v) const;            /* the step a voice's sequence plays (-1: none) */

    /* a voice's sequence: n TUNE values (0..1, as the knob), n = 0 clears it (call on the audio thread) */
    void seqSet(int v, const float *tunes, int n);

private:
    std::unique_ptr<Impl> d;
};
} // namespace dro
