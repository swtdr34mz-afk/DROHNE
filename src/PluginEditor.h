/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* The editor: DROHNE's panel, a picture of it (res/panel.jpg, 1536 x 1024) with the moving parts and the names drawn on
 * it, scaled to the window (drag the corner). Eight voices left and
 * right, the stereo chain above them, the patch field on top (a jack clicked: patched in the matrix), the window with
 * the three tubes, the display and its two knobs and three keys in the middle.
 *
 * The display: home shows the logo (after a while alone it drifts, a screensaver) and the program (< name >: a click
 * on the arrows steps, on the name a menu); a control touched shows its value for a moment; FX/SEQ opens the selected
 * voice's page, BACK/MULT the modulation matrix, OPT/CFG the global page. SELECT picks a line, VALUE sets it; the
 * mouse wheel over the display is VALUE, a click on a line a menu of its values. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "ui/Look.h"
#include "../common/SwtdPicture.h"

namespace swtdkeep { struct Face { juce::Image img; float scale = 0; }; }   /* the panel's picture, shared by the windows of this plugin */

class DrohnePanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1536, H = 1024;
    explicit DrohnePanel(DrohneProcessor &);
    ~DrohnePanel() override;
    void paint(juce::Graphics &) override;

    DrohneProcessor &proc;
    szoom::Sharp sharp;
    std::vector<szoom::Section> zoomSections();
    void animate(int frames);                    /* (the snapshot tool: the tubes' clock moved on) */

    enum Page { P_HOME, P_VOICE, P_MATRIX, P_GLOBAL };
    Page page = P_HOME;
    int item = 0, selVoice = 0;
    std::vector<int> entries() const;            /* the page's lines: parameter indices (-1: OUTS) */
    void openPage(Page p, int at = 0);
    void selectTurn(int d);
    void valueTurn(int d);
    void touch(int param);                       /* a control in hand: its value on the display */
    void message(const juce::String &);
    void jack(int kind, int voice);              /* a jack clicked (kind: see the .cpp) */
    void entryMenu(int line);
    void programMenu();
    void stepProgram(int d);
    juce::String lineText(int e) const;
    juce::RangedAudioParameter *param(int i) const;

    /* the sequencer's recording (as on the hardware: TUNE set, FX/SEQ records it as a step; BACK/MULT stores) */
    int recVoice = -1;
    std::vector<float> recSteps;
    void recStart(int v);
    void recStep();
    void recStop();
    void seqAction(int code);

    int shownParam = -1;
    double shownAt = -10.0, lastTouch = 0.0;
    juce::String msg;

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float sc);
    juce::Image pic;                         /* res/panel.jpg: the panel, painted (tools/panel/make_background.py) */
    drui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background;
    juce::SharedResourcePointer<swtdkeep::Face> keptFace;   /* (kept while the plugin is loaded) */
    bool keptTried = false;
    float backgroundScale = 0.0f;
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    void writeDialog();
    template <class T, class... A> T *add(A &&...a);
};

class DrohneEditor : public juce::AudioProcessorEditor
{
public:
    explicit DrohneEditor(DrohneProcessor &);
    void resized() override;
    bool sized = false;

private:
    DrohneProcessor &proc;
    juce::SharedResourcePointer<drui::UiResources> resources;   // (before the panel: freed after it)
    DrohnePanel panel;
    szoom::Driver zoom{*this, panel, (float)DrohnePanel::W, (float)DrohnePanel::H, drui::col::cyan, drui::col::legend, &panel.sharp};
    swtd::Tips tips{this, "drohne", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"drohne"};
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrohneEditor)
};
