/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* DROHNE as a plugin (VST3, AU on the Mac, LV2 on Linux) and a standalone app: the engine (dsp/drohne.h), all its
 * parameters for the host, its programs as the host's programs (the factory's, then your own: files in
 * Documents/DROHNE/Presets), MIDI in (the voice keys or pitches, aftertouch as pressure, pitch bend, the mod wheel,
 * CC 120/123), eight own outputs (one per voice). */
#pragma once
#include <memory>
#include <array>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "drohne.h"
#include "SwtdMidiLearn.h"
#include "SwtdRemote.h"

class DrohneProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    swtd::MidiLearn midiLearn;                   /* the plugin's own MIDI learn (saved with the project) */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    DrohneProcessor();
    ~DrohneProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    static BusesProperties buses();
    static const char *const OUT_NAME[8];
    std::atomic<bool> splitOuts{false};                  /* OUTS: MIX (all in the main mix) or SPLIT */
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DROHNE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }

    /* A VST3 host (Cubase, FL Studio) sizes its program parameter when the plugin opens: a patch saved later lay
     * past that size, so the host answered the save with another patch. The VST3 host is told a fixed number
     * of slots instead; the slots past the real patches are empty. */
    static constexpr int HOST_PROGRAMS = 1024;
    int getNumPrograms() override { return wrapperType == wrapperType_VST3 ? juce::jmax(HOST_PROGRAMS, programCount()) : programCount(); }
    int programCount() const { return dro::numPresets() + (int)userPresets.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    /* your own programs */
    struct UserPreset {
        juce::String name;
        std::vector<float> v;
    };
    std::vector<UserPreset> userPresets;
    std::vector<juce::String> userCategories;   /* the subfolder each one is in ("" = none) */
    static juce::File presetFolder();
    void loadUserPresets();
    /* the folder read again (after an import): the sound playing keeps its number */
    void rescanUser()
    {
        auto cur = getProgramName(program);
        loadUserPresets();
        if (getProgramName(program) != cur)
            for (int i = programCount(); --i >= 0;)
                if (getProgramName(i) == cur) {
                    program = i;
                    break;
                }
        updateHostDisplay(ChangeDetails().withProgramChanged(true));
    }
    int writePreset(const juce::String &name);   /* the sound as it is, kept under this name: its program number */

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String paramId(int i) { return dro::PARAMS[i].id; }

    juce::MidiKeyboardState keyboardState;   /* the touch plates (on PLATE_CHANNEL: note 0..7 = voice 1..8) */
    static constexpr int PLATE_CHANNEL = 16;
    /* for the panel */
    std::atomic<float> light{0.0f}, lfo[2], voice[8];
    std::atomic<int> seqStep[8];             /* the step each voice's sequence plays (-1: none) */

    /* the sequences (each voice its recorded TUNE steps, up to dro::SEQ_MAX): set from the panel, sent to the engine
     * at the next block, kept with the project */
    void setSeq(int v, const std::vector<float> &steps);
    std::vector<float> getSeq(int v) const;
    std::atomic<float> uiScale{0.8f};
    std::atomic<bool> uiScaleSet{false};       /* (a size chosen: else the window opens at its first size) */
    std::atomic<int> uiFinish{0};            /* the panel's finish (Look.h), kept with the project */

    /* MIDI learn (the plugin's own, for hosts that have none): a controller (CC 0-119) moves a parameter. Kept with
     * the project, and the last map is what a new instance starts with. */
    void learn(int param) { learning = param; }   /* the next CC moved is this parameter's (-1: stop learning) */
    int learningParam() const { return learning.load(); }
    int ccFor(int param) const;               /* its CC, or -1 */
    void forget(int param);
    juce::String midiMap() const;             /* "21:d1_volt 74:fl_freq ..." */
    void setMidiMap(const juce::String &);
    std::atomic<int> lastLearned{-1};         /* (for the panel's readout: the parameter just given a CC) */
    std::atomic<bool> mapChanged{false};

private:
    dro::Engine engine;
    std::vector<std::atomic<float> *> raw;
    float sent[dro::NPARAMS] = {};
    bool fresh = true;
    int program = 0;
    void handleMidi(const juce::MidiMessage &m);
    std::array<std::atomic<int>, 120> ccParam;   /* CC -> parameter (-1: none) */
    std::atomic<int> learning{-1};

public:
    /* the phone remote (swtd-remote/): the main controls from a phone on the Wi-Fi */
    swtd::remote::Remote remote{"DROHNE", juce::Colour(0xffffb02e), this};

private:
    mutable juce::SpinLock seqLock;
    std::vector<float> seqData[8];
    std::atomic<bool> seqDirty{true};
    void setupRemote();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrohneProcessor)
};
