/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
#include "PluginProcessor.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "SwtdFolder.h"

using namespace dro;

juce::AudioProcessorValueTreeState::ParameterLayout DrohneProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < NPARAMS; i++) {
        const ParamDef &d = PARAMS[i];
        juce::ParameterID pid{d.id, 1};
        if (d.kind == K_CH) {
            juce::StringArray ch;
            for (int k = 0; k < d.nChoices; k++)
                ch.add(d.choices[k]);
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, ch, (int)d.def));
        } else if (d.kind == K_SW) {   /* (a choice of two: its value always 0 or 1, whatever a host sets) */
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, juce::StringArray{"OFF", "ON"}, d.def >= 0.5f ? 1 : 0));
        } else {
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                pid, d.name, juce::NormalisableRange<float>(0.0f, 1.0f), d.def,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([i](float v, int) {
                    char t[32];
                    paramText(i, v, t, sizeof t);
                    return juce::String(t);
                })));
        }
    }
    return layout;
}

DrohneProcessor::DrohneProcessor()
    : AudioProcessor(buses()),
      apvts(*this, nullptr, "DROHNE", createLayout())
{
    for (auto &st : seqStep)
        st = -1;
    for (int i = 0; i < NPARAMS; i++)
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
    for (auto &a : lfo)
        a = 0.0f;
    for (auto &a : voice)
        a = 0.0f;
    for (auto &c : ccParam)
        c = -1;
    {                                    /* (the MIDI map last used, in any instance) */
        auto f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("DROHNE").getChildFile("midimap.txt");
        if (f.existsAsFile())
            setMidiMap(f.loadFileAsString());
    }
    loadUserPresets();
    setCurrentProgram(1);                /* (a program that sounds when the plugin opens) */
    setupRemote();
}

/* the phone remote: the voices' levels and drones, the chain, the presets (< >) */
void DrohneProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    for (int v = 1; v <= 8; v++)
        remote.addParam("v" + juce::String(v) + "_amp", "Voice " + juce::String(v), "VOICES", K::fader);
    for (int v = 1; v <= 8; v++)
        remote.addParam("v" + juce::String(v) + "_drone", "Drone " + juce::String(v), "DRONE", K::toggle);
    for (auto [id, label] : {std::pair{"l_bite", "Bite L"}, {"l_reso", "Reso L"}, {"l_cut", "Cutoff L"}, {"l_ctl1", "FX Ctl1 L"},
                             {"l_ctl2", "FX Ctl2 L"}, {"l_mix", "FX Mix L"}, {"r_bite", "Bite R"}, {"r_reso", "Reso R"},
                             {"r_cut", "Cutoff R"}, {"r_mix", "FX Mix R"}, {"volume", "Volume"}})
        remote.addParam(id, label, "CHAIN");
    remote.addParam("link", "Link", "CHAIN", K::toggle);
    for (auto [id, label] : {std::pair{"lfo1_rate", "LFO 1 Rate"}, {"lfo2_rate", "LFO 2 Rate"}, {"glide", "Glide"}})
        remote.addParam(id, label, "MOTION");
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, program) + d + n) % n);
                          },
                          [this] { return getProgramName(program); });
    remote.start();
}


/* ----------------------------------------------------------------------------------- programs --- */
juce::File DrohneProcessor::presetFolder()
{
    auto dir = swtd::folder::of("DROHNE").getChildFile("Presets");
    return dir;
}

void DrohneProcessor::loadUserPresets()
{
    userPresets.clear();
    userCategories.clear();
    /* every subfolder is a category (Bass, Pads ...); loose files first, the old bank (Legacy) last */
    auto files = swtd::presets::files(presetFolder(), "*.drh");
    for (auto &f : files)
        if (auto xml = juce::XmlDocument::parse(f)) {
            if (!xml->hasTagName("DROHNEPRESET"))
                continue;
            UserPreset u;
            u.name = xml->getStringAttribute("name", f.getFileNameWithoutExtension());
            u.v.resize(NPARAMS);
            for (int i = 0; i < NPARAMS; i++)   /* (a parameter the file lacks: its default) */
                u.v[(size_t)i] = juce::jlimit(0.0f, paramMax(i), (float)xml->getDoubleAttribute(PARAMS[i].id, PARAMS[i].def));
            userPresets.push_back(std::move(u));
            userCategories.push_back(swtd::presets::categoryOf(f, presetFolder()));
        }
}

int DrohneProcessor::writePreset(const juce::String &name)
{
    auto clean = name.trim().toUpperCase().substring(0, 16);
    if (clean.isEmpty())
        return -1;
    juce::XmlElement xml("DROHNEPRESET");
    xml.setAttribute("name", clean);
    xml.setAttribute("version", 1);
    for (int i = 0; i < NPARAMS; i++)
        xml.setAttribute(PARAMS[i].id, raw[(size_t)i]->load());
    auto folder = presetFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".drh")))
        return -1;
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == clean) {
            program = numPresets() + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

void DrohneProcessor::setCurrentProgram(int index)
{
    std::vector<float> v((size_t)NPARAMS);
    if (index >= 0 && index < numPresets())
        presetValues(index, v.data());
    else if (index >= numPresets() && index < programCount())
        v = userPresets[(size_t)(index - numPresets())].v;
    else
        return;
    program = index;
    for (int i = 0; i < NPARAMS; i++)
        if (auto *p = apvts.getParameter(paramId(i)))
            p->setValueNotifyingHost(p->convertTo0to1(v[(size_t)i]));
}

const juce::String DrohneProcessor::getProgramName(int index)
{
    if (index >= 0 && index < numPresets())
        return presetName(index);
    if (index >= numPresets() && index < programCount())
        return userPresets[(size_t)(index - numPresets())].name;
    return {};
}

/* -------------------------------------------------------------------------------------- audio --- */
/* the main output and, switched off until the host turns them on, a stereo output for each of the mixer's channels */
const char *const DrohneProcessor::OUT_NAME[8] = {"Voice 1", "Voice 2", "Voice 3", "Voice 4", "Voice 5", "Voice 6", "Voice 7", "Voice 8"};
juce::AudioProcessor::BusesProperties DrohneProcessor::buses()
{
    auto b = BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true);
    for (int i = 0; i < 8; ++i)
        b = b.withOutput(OUT_NAME[i], juce::AudioChannelSet::stereo(), false);
    return b;
}

bool DrohneProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    for (int b = 1; b < layouts.outputBuses.size(); ++b) {
        auto s = layouts.getChannelSet(false, b);
        if (!s.isDisabled() && s != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void DrohneProcessor::prepareToPlay(double sampleRate, int)
{
    engine.prepare(sampleRate);
    fresh = true;
}

void DrohneProcessor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, false))
        return;
    const bool plate = m.getChannel() == PLATE_CHANNEL;   /* (the touch plates play on their own channel) */
    if (m.isNoteOn())
        engine.noteOn(m.getNoteNumber(), m.getFloatVelocity(), plate);
    else if (m.isNoteOff())
        engine.noteOff(m.getNoteNumber(), plate);
    else if (m.isAftertouch())
        engine.pressure(plate ? 60 + m.getNoteNumber() : m.getNoteNumber(), (float)m.getAfterTouchValue() / 127.0f);
    else if (m.isChannelPressure())
        engine.pressure(-1, (float)m.getChannelPressureValue() / 127.0f);
    else if (m.isPitchWheel())
        engine.bend((float)(m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isAllSoundOff())
        engine.panic();
    else if (m.isAllNotesOff())
        engine.allNotesOff();
    else if (m.isController()) {
        int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc < 120) {                  /* MIDI learn: the next CC moved belongs to the parameter waiting for one */
            int l = learning.load();
            if (l >= 0 && l < NPARAMS && cc != 0 && cc != 32) {   /* (bank select is never learned) */
                for (auto &c : ccParam)
                    if (c.load() == l)
                        c = -1;
                ccParam[(size_t)cc] = l;
                learning = -1;
                lastLearned = l;
                mapChanged = true;
            }
            int p = ccParam[(size_t)cc].load();
            if (p >= 0 && p < NPARAMS) { /* a mapped CC moves its parameter (and does nothing else) */
                if (auto *prm = apvts.getParameter(paramId(p))) {
                    prm->setValueNotifyingHost((float)v / 127.0f);
                    float val = raw[(size_t)p]->load();
                    engine.set(p, val);
                    sent[p] = val;
                }
                return;
            }
        }
        if (cc == 1)
            engine.modWheel((float)v / 127.0f);
        else if (cc == 121) {
            engine.bend(0.0f);
            engine.modWheel(0.0f);
        }
    }
}

void DrohneProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    auto mainOut = getBusBuffer(buffer, false, 0);
    float *L = mainOut.getWritePointer(0), *R = mainOut.getWritePointer(mainOut.getNumChannels() > 1 ? 1 : 0);
    /* OUTS: the channels whose own output the host switched on. MIX: every channel stays in the main mix and the own
       outputs are silent (a host that sums them, like Logic's collapsed multi-output channel, would play them
       twice); SPLIT: a channel with its own output there only */
    float *sep[16] = {};
    const bool split = splitOuts.load();
    for (int m = 0; m < 8; ++m)
        if (m + 1 < getBusCount(false) && getBus(false, m + 1)->isEnabled()) {
            auto o = getBusBuffer(buffer, false, m + 1);
            if (o.getNumChannels() > 1) {
                o.clear();
                if (split) {
                    sep[2 * m] = o.getWritePointer(0);
                    sep[2 * m + 1] = o.getWritePointer(1);
                }
            }
        }
    auto renderAt = [&](int from, int cnt) {
        float *s[16];
        for (int c = 0; c < 16; ++c)
            s[c] = sep[c] ? sep[c] + from : nullptr;
        engine.outputs(s, split);
        engine.render(L + from, R + from, cnt);
    };
    for (int i = 0; i < NPARAMS; i++) {  /* the parameters, when they change */
        float v = raw[(size_t)i]->load();
        if (fresh || v != sent[i]) {
            engine.set(i, v);
            sent[i] = v;
        }
    }
    fresh = false;
    if (auto *ph = getPlayHead())        /* the host's tempo and position (the sequencer's clock) */
        if (auto pos = ph->getPosition()) {
            if (auto bpm = pos->getBpm())
                engine.tempo(*bpm);
            auto ppq = pos->getPpqPosition();
            engine.position(ppq ? *ppq : 0.0, pos->getIsPlaying() && ppq.hasValue());
        }
    if (seqDirty.load()) {               /* the sequences changed on the panel (a try: never wait on the audio thread) */
        const juce::SpinLock::ScopedTryLockType tl(seqLock);
        if (tl.isLocked()) {
            for (int v = 0; v < 8; v++)
                engine.seqSet(v, seqData[v].data(), (int)seqData[v].size());
            seqDirty = false;
        }
    }
    keyboardState.processNextMidiBuffer(midi, 0, n, true);   /* the touch plates join the host's notes */
    int done = 0;
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > done) {
            renderAt(done, at - done);
            done = at;
        }
        handleMidi(meta.getMessage());
    }
    if (n > done)
        renderAt(done, n - done);
    light = engine.light();
    for (int v = 0; v < 8; v++)
        seqStep[v] = engine.seqStep(v);
    for (int l = 0; l < 2; l++)
        lfo[l] = engine.lfo(l);
    for (int v = 0; v < 8; v++)
        voice[v] = engine.voiceLevel(v);
}

/* -------------------------------------------------------------------------------------- state --- */
int DrohneProcessor::ccFor(int param) const
{
    for (int c = 0; c < 120; c++)
        if (ccParam[(size_t)c].load() == param)
            return c;
    return -1;
}

void DrohneProcessor::forget(int param)
{
    for (auto &c : ccParam)
        if (c.load() == param)
            c = -1;
    mapChanged = true;
}

juce::String DrohneProcessor::midiMap() const
{
    juce::StringArray a;
    for (int c = 0; c < 120; c++)
        if (int p = ccParam[(size_t)c].load(); p >= 0 && p < NPARAMS)
            a.add(juce::String(c) + ":" + paramId(p));
    return a.joinIntoString(" ");
}

void DrohneProcessor::setMidiMap(const juce::String &s)
{
    for (auto &c : ccParam)
        c = -1;
    for (auto &t : juce::StringArray::fromTokens(s, " ,;\n", ""))
        if (t.containsChar(':')) {
            int c = t.upToFirstOccurrenceOf(":", false, false).getIntValue();
            int p = dro::paramIndex(t.fromFirstOccurrenceOf(":", false, false).trim().toRawUTF8());
            if (c >= 0 && c < 120 && p >= 0)
                ccParam[(size_t)c] = p;
        }
}

void DrohneProcessor::setSeq(int v, const std::vector<float> &steps)
{
    if (v < 0 || v >= 8)
        return;
    {
        const juce::SpinLock::ScopedLockType l(seqLock);
        seqData[v].assign(steps.begin(), steps.begin() + std::min<size_t>(steps.size(), (size_t)dro::SEQ_MAX));
    }
    seqDirty = true;
}
std::vector<float> DrohneProcessor::getSeq(int v) const
{
    const juce::SpinLock::ScopedLockType l(seqLock);
    return v >= 0 && v < 8 ? seqData[v] : std::vector<float>();
}

void DrohneProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("midimap", midiMap(), nullptr);
    state.setProperty("program", program, nullptr);
    state.setProperty("programName", getProgramName(program), nullptr);   /* (found by name if the list changed) */
    state.setProperty("uiScale", uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("uiFinish", uiFinish.load(), nullptr);
    state.setProperty("outs", splitOuts.load() ? "SPLIT" : "MIX", nullptr);
    {   /* the sequences: "v:0.3125,0.4;v:..." */
        juce::StringArray all;
        for (int v = 0; v < 8; v++) {
            juce::StringArray st;
            for (float x : getSeq(v))
                st.add(juce::String(x, 5));
            all.add(st.joinIntoString(","));
        }
        state.setProperty("seq", all.joinIntoString(";"), nullptr);
    }
    midiLearn.save(state, *this);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void DrohneProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType())) {
            auto state = juce::ValueTree::fromXml(*xml);
            program = juce::jlimit(0, juce::jmax(0, programCount() - 1), (int)state.getProperty("program", 0));
            if (state.hasProperty("programName")) {   /* (a preset added or removed keeps the right one) */
                const auto want = state.getProperty("programName").toString();
                if (getProgramName(program) != want)
                    for (int i = 0; i < programCount(); i++)
                        if (getProgramName(i) == want) {
                            program = i;
                            break;
                        }
            }
            state.removeProperty("programName", nullptr);
            program = juce::jlimit(0, juce::jmax(0, programCount() - 1), program);   /* (never past the list: COMPARE reads it) */
            uiScale = juce::jlimit(0.3f, 2.0f, (float)state.getProperty("uiScale", 0.8f));
            uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
            uiFinish = juce::jlimit(0, 1, (int)state.getProperty("uiFinish", 0));
            splitOuts = state.getProperty("outs", "MIX").toString() == "SPLIT";
            state.removeProperty("outs", nullptr);
            {
                auto all = juce::StringArray::fromTokens(state.getProperty("seq", "").toString(), ";", "");
                for (int v = 0; v < 8; v++) {
                    std::vector<float> st;
                    if (v < all.size())
                        for (auto &t : juce::StringArray::fromTokens(all[v], ",", ""))
                            if (t.isNotEmpty())
                                st.push_back(juce::jlimit(0.0f, 1.0f, t.getFloatValue()));
                    setSeq(v, st);
                }
                state.removeProperty("seq", nullptr);
            }
            if (state.hasProperty("midimap"))   /* (older projects: the map last used stays) */
                setMidiMap(state.getProperty("midimap").toString());
            midiLearn.load(state, *this);
            apvts.replaceState(state);
        }
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new DrohneProcessor(); }
