/* the tooltips' words (until the manual's tools make them from the DROHNE manual) */
#pragma once
#include "SwtdHelp.h"

static const swtd::TipText kTips[] = {
    { "TUNE", u8"The voice's pitch (quantised as QUANTISE says). With MOD on: its speed." },
    { "WAV", u8"The sound of the voice's mode: wave shape, FM ratio, resonator spread, chord or noise colour." },
    { "CTL1", u8"The mode's first control: detune, FM depth, resonance, chord wave or noise peak." },
    { "CTL2", u8"The mode's second control: sub octave, feedback, excitation, drift or grit." },
    { "AMP", u8"The voice's level. With MOD on: how deep it modulates." },
    { "PAN", u8"Left or right. The voice's effects go to the other side, for width." },
    { "ENV", u8"How slowly the voice swells in and fades out when touched." },
    { "DRONE", u8"Holds the voice open without touching it." },
    { "SEL/DRONE", u8"Holds the voice open without touching it." },
    { "MOD", u8"The voice goes silent and becomes a modulation source (an LFO) for the matrix." },
    { "MODE", u8"What the three oscillators do: WAVE, FM, RESO, CHORD, SUPER or NOISE." },
    { "BITE", u8"The tube: warm at first, nasty all the way up." },
    { "RESO", u8"The filter's resonance. The card changes how it sounds when pushed." },
    { "CUTOFF", u8"Bright or dark." },
    { "FX CTL1", u8"The effect's first control (the display names it)." },
    { "FX CTL2", u8"The effect's second control (the display names it)." },
    { "FX MIX", u8"Dry or wet." },
    { "LINK", u8"The right side follows the left side's knobs." },
    { "CARD", u8"A part plugged into the filter's resonance: each bends it its own way." },
    { "VOLUME", u8"Loudness. Never louder than -3 dBFS." },
    { "PLATE", u8"Touch to play the voice. Lower on the plate: stronger." },
    { "JACK", u8"Click: patch it in the modulation matrix (the display shows the slot)." },
    { "FX/SEQ", u8"The selected voice's settings: mode, effects, mod shape, its sequence. While recording: records the TUNE as a step." },
    { "BACK/MULT", u8"The modulation matrix (again: back home). While recording: stores the sequence." },
    { "OPT/CFG", u8"Global settings: scale, keys, filter, routing, sequencer, LFOs and their sync, outputs." },
    { "SELECT", u8"Picks a line on the display." },
    { "VALUE", u8"Changes the line picked." },
};
