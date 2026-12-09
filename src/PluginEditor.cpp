/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
#include "PluginEditor.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "ui/Art.h"

using namespace drui;
using namespace dro;
using Panel = DrohnePanel;

namespace
{
constexpr double SHOW_FOR = 1.6;                 /* a touched control's value on the display: seconds */
constexpr double SAVER_AFTER = 25.0;             /* the screensaver: after so long untouched */
constexpr float LS = 11.0f;                      /* the legends' size */
constexpr float ART = 2.0f;                      /* the materials' pixels per unit (MF FRANZBAER's Art) */
const juce::Colour CYAN_LED{0xff2fe3ff};

/* where things are (the panel's units) */
const float LEFT[4] = {175.0f, 355.0f, 535.0f, 715.0f}, RIGHT[4] = {1085.0f, 1265.0f, 1445.0f, 1625.0f};
float vx(int v) { return v < 4 ? LEFT[v] : RIGHT[v - 4]; }
constexpr float KROW0 = 545.0f, KROWD = 105.0f;  /* the voice knobs' rows (CTL2, CTL1, WAV, TUNE) */
constexpr float CHAIN_Y = 295.0f, BUS_Y = 377.0f, PLATE_Y = 1052.0f;
const juce::Rectangle<float> WINDOW{805.0f, 452.0f, 190.0f, 190.0f}, OLED{818.0f, 742.0f, 164.0f, 100.0f};
const char *const ROMAN[8] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII"};
const char *const VKNOB[4] = {"CTL2", "CTL1", "WAV", "TUNE"};
const int VKNOB_P[4] = {V1_CTL2, V1_CTL1, V1_WAV, V1_TUNE};
const char *const CHAIN[6] = {"BITE", "RESO", "CUTOFF", "CTL1", "CTL2", "MIX"};
const int CHAIN_P[6] = {L_BITE, L_RESO, L_CUT, L_CTL1, L_CTL2, L_MIX};
float chainX(int side, int i) { return (side ? 1080.0f : 110.0f) + (float)i * 122.0f; }
/* the jacks' kinds: a voice's (top rows), the centre's */
enum JackKind { J_GATE, J_PAN, J_ENV, J_OUT, J_TUNE, J_WAV, J_CTL1, J_CTL2, J_BITE, J_VCF, J_FX, J_LP, J_BP, J_HP, J_MAIN };
const char *const JNAME[] = {"GATE", "PAN", "ENV", "OUT", "TUNE", "WAV", "CTL1", "CTL2", "IN", "IN", "IN", "LP", "BP", "HP", "OUT"};

static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p)
        if (auto *ed = c.findParentComponentOfClass<juce::AudioProcessorEditor>())
            if (auto *ctx = ed->getHostContext())
                if (auto menu = ctx->getContextMenuForParameter(p))
                    menu->showNativeMenu(ed->getMouseXYRelative());
    return true;
}

/* ------------------------------------------------------------------------------- a knob --- */
class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &p, int prm, float diameter) : panel(p), index(prm), prmp(p.param(prm)), d(diameter) {}
    /* (MF FRANZBAER's knob: lit by the lamp where it sits, each its own black, its gloss over the painted line) */
    void paint(juce::Graphics &g) override
    {
        const auto c = getBounds().toFloat().getCentre();
        const auto variant = (juce::uint32)(getX() * 131 + getY() * 7919);
        auto imgs = fb_art::knob(d, c, variant, ART);
        const float size = imgs.size;
        juce::Rectangle<float> r(((float)getWidth() - size) * 0.5f, ((float)getHeight() - size) * 0.5f, size, size);
        g.setOpacity(1.0f);
        g.drawImage(imgs.body, r, juce::RectanglePlacement::stretchToFit);
        const float a = -0.75f * juce::MathConstants<float>::pi + 1.5f * juce::MathConstants<float>::pi * juce::jlimit(0.0f, 1.0f, shown);
        const float R = d * 0.5f, cx = r.getCentreX(), cy = r.getCentreY(), sx = std::sin(a), sy = -std::cos(a);
        const float wear = (float)((variant >> 7) & 255) / 255.0f, w = d * 0.075f;
        g.setColour(juce::Colour(0x60000000));
        g.drawLine(cx + sx * R * 0.16f, cy + sy * R * 0.16f + 0.5f, cx + sx * R * 0.8f, cy + sy * R * 0.8f + 0.5f, w + 0.8f);
        const auto paint = juce::Colour(0xfff6f5f0).interpolatedWith(juce::Colour(0xffe4ddcc), wear * 0.7f);
        juce::Path ptr;
        ptr.startNewSubPath(cx + sx * R * 0.16f, cy + sy * R * 0.16f);
        ptr.lineTo(cx + sx * R * 0.71f, cy + sy * R * 0.71f);
        g.setColour(paint.withAlpha(0.94f));
        g.strokePath(ptr, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(paint.withMultipliedBrightness(0.62f).withAlpha(0.85f - 0.4f * wear));
        g.drawLine(cx + sx * R * 0.71f, cy + sy * R * 0.71f, cx + sx * R * 0.8f, cy + sy * R * 0.8f, w * 0.9f);
        if (wear > 0.55f) {
            g.setColour(juce::Colour(0xff161616));
            const float t = 0.4f + 0.25f * wear;
            g.fillEllipse(cx + sx * R * t - w * 0.3f, cy + sy * R * t - w * 0.3f, w * 0.6f, w * 0.6f);
        }
        g.setOpacity(1.0f);
        g.drawImage(imgs.gloss, r, juce::RectanglePlacement::stretchToFit);
    }
    void poll() override
    {
        float v = prmp ? prmp->getValue() : 0.0f;
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        right = hostMenu(*this, e, prmp);
        if (right || !prmp)
            return;
        startY = e.position.y;
        startV = prmp->getValue();
        prmp->beginChangeGesture();
        panel.touch(index);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (right || e.mods.isPopupMenu() || !prmp)
            return;
        float dy = startY - e.position.y;
        prmp->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startV + dy / (e.mods.isShiftDown() ? 900.0f : 220.0f)));
        panel.touch(index);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (right) {
            right = false;
            return;
        }
        if (prmp)
            prmp->endChangeGesture();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (!prmp || w.deltaY == 0.0f)
            return;
        prmp->beginChangeGesture();
        prmp->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, prmp->getValue() + (w.deltaY > 0 ? 0.01f : -0.01f)));
        prmp->endChangeGesture();
        panel.touch(index);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || !prmp)
            return;
        prmp->beginChangeGesture();
        prmp->setValueNotifyingHost(prmp->getDefaultValue());
        prmp->endChangeGesture();
    }
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.6f; }
    swtd::Found tip() { swtd::Found f; f.param = prmp; return f; }

private:
    Panel &panel;
    int index;
    juce::RangedAudioParameter *prmp;
    float d;
    float shown = -1.0f, startY = 0.0f, startV = 0.0f;
    bool right = false;
};

/* ------------------------------------------------------------------------------ a toggle --- */
class Toggle : public juce::Component, public Panel::Live
{
public:
    Toggle(Panel &p, int prm) : panel(p), index(prm), prmp(p.param(prm)) {}
    void paint(juce::Graphics &g) override { drawToggle(g, getLocalBounds().toFloat(), on); }
    void poll() override
    {
        bool v = prmp && prmp->getValue() >= 0.5f;
        if (v != on) {
            on = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, prmp) || !prmp)
            return;
        prmp->beginChangeGesture();
        prmp->setValueNotifyingHost(on ? 0.0f : 1.0f);
        prmp->endChangeGesture();
        panel.touch(index);
        poll();
    }
    swtd::Found tip() { swtd::Found f; f.param = prmp; return f; }

private:
    Panel &panel;
    int index;
    juce::RangedAudioParameter *prmp;
    bool on = false;
};

/* ------------------------------------------------------------------------------- a fader --- */
class Fader : public juce::Component, public Panel::Live
{
public:
    Fader(Panel &p, int prm) : panel(p), index(prm), prmp(p.param(prm)) {}
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        const float top = 10.0f, travel = r.getHeight() - 20.0f, cx = r.getCentreX();
        auto slot = juce::Rectangle<float>(4.0f, travel + 8.0f).withCentre({cx, top + travel * 0.5f});
        g.setColour(juce::Colour(0x70ffffff));
        g.fillRoundedRectangle(slot.translated(0.0f, 1.0f), 2.0f);
        g.setColour(juce::Colour(0xff060606));
        g.fillRoundedRectangle(slot, 2.0f);
        const float cy = top + (1.0f - juce::jlimit(0.0f, 1.0f, shown)) * travel;
        auto img = fb_art::faderCap(getBounds().toFloat().getCentre(), (juce::uint32)(getX() * 31 + getY()), ART);
        g.setOpacity(1.0f);
        g.drawImage(img, juce::Rectangle<float>(26.0f, 20.0f).withCentre({cx, cy}), juce::RectanglePlacement::stretchToFit);
    }
    void poll() override
    {
        float v = prmp ? prmp->getValue() : 0.0f;
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        right = hostMenu(*this, e, prmp);
        if (right || !prmp)
            return;
        startY = e.position.y;
        startV = prmp->getValue();
        prmp->beginChangeGesture();
        panel.touch(index);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (right || e.mods.isPopupMenu() || !prmp)
            return;
        float travel = (float)getHeight() - 26.0f;
        prmp->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startV + (startY - e.position.y) / (travel * (e.mods.isShiftDown() ? 4.0f : 1.0f))));
        panel.touch(index);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (right) {
            right = false;
            return;
        }
        if (prmp)
            prmp->endChangeGesture();
    }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        if (!prmp)
            return;
        prmp->beginChangeGesture();
        prmp->setValueNotifyingHost(prmp->getDefaultValue());
        prmp->endChangeGesture();
    }
    swtd::Found tip() { swtd::Found f; f.param = prmp; return f; }

private:
    Panel &panel;
    int index;
    juce::RangedAudioParameter *prmp;
    float shown = -1.0f, startY = 0.0f, startV = 0.0f;
    bool right = false;
};

/* ------------------------------------------------------------------- a push button, an encoder --- */
class Push : public juce::Component, public Panel::Live
{
public:
    Push(std::function<void()> press, std::function<bool()> lit, juce::String name, juce::RangedAudioParameter *p = nullptr)
        : onPress(std::move(press)), isLit(std::move(lit)), label(std::move(name)), prmp(p)
    {
    }
    void paint(juce::Graphics &g) override
    {
        auto c = getLocalBounds().toFloat().getCentre().translated(6.0f, 0.0f);
        const float capD = 20.0f, size = capD + 18.0f;
        auto img = fb_art::buttonCap(capD, getPosition().toFloat() + c, (juce::uint32)(getX() * 13 + getY() * 3), ART);
        g.setOpacity(1.0f);
        g.drawImage(img, juce::Rectangle<float>(size, size).withCentre(c.translated(0.0f, down ? 0.7f : 0.0f)), juce::RectanglePlacement::stretchToFit);
        fb_art::led(g, c.translated(-21.0f, 0.0f), 3.6f, on ? 1.0f : 0.0f, CYAN_LED);
    }
    void poll() override
    {
        bool v = isLit && isLit();
        if (v != on) {
            on = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, prmp))
            return;
        down = true;
        repaint();
        if (onPress)
            onPress();
        poll();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        down = false;
        repaint();
    }
    swtd::Found tip() { swtd::Found f; f.param = prmp; f.label = prmp ? juce::String() : label; return f; }

private:
    std::function<void()> onPress;
    std::function<bool()> isLit;
    juce::String label;
    juce::RangedAudioParameter *prmp;
    bool on = false, down = false;
};

class Encoder : public juce::Component
{
public:
    Encoder(std::function<void(int)> t, juce::String name) : turn(std::move(t)), label(std::move(name)) {}
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        const int seed = getX() * 31 + getY() * 17;
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (body.isNull() || sc != bodyScale) {
            bodyScale = sc;
            body = juce::Image(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(r.getWidth() * sc)), juce::jmax(1, (int)std::ceil(r.getHeight() * sc)), true);
            juce::Graphics bg(body);
            bg.addTransform(juce::AffineTransform::scale(sc));
            drawKnob(bg, r, seed, 0.5f, 0.7f);
        }
        g.drawImage(body, r, juce::RectanglePlacement::stretchToFit);
        drawKnobPointer(g, r, pos, seed);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        startY = e.position.y;
        acc = 0.0f;
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        float dy = startY - e.position.y;
        int n = (int)((dy - acc) / 9.0f);
        if (n != 0) {
            acc += (float)n * 9.0f;
            step(n);
        }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (w.deltaY != 0.0f)
            step(w.deltaY > 0 ? 1 : -1);
    }
    swtd::Found tip() { swtd::Found f; f.label = label; return f; }

private:
    void step(int n)
    {
        pos = std::fmod(pos + 0.04f * (float)n + 10.0f, 1.0f);
        repaint();
        turn(n);
    }
    std::function<void(int)> turn;
    juce::String label;
    float pos = 0.5f, startY = 0.0f, acc = 0.0f, bodyScale = 0.0f;
    juce::Image body;
};

class LampKey : public juce::Component, public Panel::Live
{
public:
    LampKey(std::function<void()> press, std::function<bool()> lit, juce::String name) : onPress(std::move(press)), isLit(std::move(lit)), label(std::move(name)) {}
    void paint(juce::Graphics &g) override { drawLampKey(g, getLocalBounds().toFloat(), on, down, getX() * 7 + getY() * 3); }
    void poll() override
    {
        bool v = isLit && isLit();
        if (v != on) {
            on = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        down = true;
        if (onPress)
            onPress();
        poll();
        repaint();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        down = false;
        repaint();
    }
    swtd::Found tip() { swtd::Found f; f.label = label; return f; }

private:
    std::function<void()> onPress;
    std::function<bool()> isLit;
    juce::String label;
    bool on = false, down = false;
};

/* the program's number in seven segments (P01.., your own U01..); a click: the program menu */
class Seg : public juce::Component, public Panel::Live
{
public:
    explicit Seg(Panel &p) : panel(p) {}
    void paint(juce::Graphics &g) override { drawSeg7(g, getLocalBounds().toFloat().reduced(6.0f), last); }
    void poll() override
    {
        int pr = panel.proc.getCurrentProgram();
        juce::String t = pr < numPresets() ? "P" + juce::String(pr).paddedLeft('0', 2) : "U" + juce::String(pr - numPresets() + 1).paddedLeft('0', 2);
        if (t != last) {
            last = t;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            panel.programMenu();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (w.deltaY != 0.0f)
            panel.stepProgram(w.deltaY > 0 ? 1 : -1);
    }
    swtd::Found tip() { swtd::Found f; f.label = "PROGRAM"; return f; }

private:
    Panel &panel;
    juce::String last;
};

/* ------------------------------------------------------------------------------- LEDs --- */
class Led : public juce::Component, public Panel::Live
{
public:
    explicit Led(std::function<float()> l) : level(std::move(l)) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { fb_art::led(g, getLocalBounds().toFloat().getCentre(), 3.4f, shown, CYAN_LED); }
    void poll() override
    {
        float v = std::round(juce::jlimit(0.0f, 1.0f, level()) * 16.0f) / 16.0f;
        if (v != shown) {
            shown = v;
            repaint();
        }
    }

private:
    std::function<float()> level;
    float shown = -1.0f;
};

/* ------------------------------------------------------------------------------- a jack --- */
class Jack : public juce::Component
{
public:
    Jack(Panel &p, int k, int v) : panel(p), kind(k), voice(v) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paint(juce::Graphics &g) override { fb_art::jack(g, getLocalBounds().toFloat().getCentre(), 7.0f, (juce::uint32)(getX() * 7 + getY() * 11)); }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            panel.jack(kind, voice);
    }
    swtd::Found tip() { swtd::Found f; f.label = "JACK"; return f; }

private:
    Panel &panel;
    int kind, voice;
};

/* ------------------------------------------------------------------------- the card socket --- */
class Card : public juce::Component, public Panel::Live
{
public:
    explicit Card(Panel &p) : panel(p), prmp(p.param(CARD)) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paint(juce::Graphics &g) override { drawCardSocket(g, getLocalBounds().toFloat(), shown); }
    void poll() override
    {
        int v = prmp ? (int)std::lround(prmp->convertFrom0to1(prmp->getValue())) : 0;
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, prmp) || !prmp)
            return;
        juce::PopupMenu m;
        for (int k = 0; k < PARAMS[CARD].nChoices; k++)
            m.addItem(k + 1, PARAMS[CARD].choices[k], true, k == shown);
        juce::Component::SafePointer<Card> self(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self](int r) {
            if (self && r > 0 && self->prmp) {
                self->prmp->beginChangeGesture();
                self->prmp->setValueNotifyingHost(self->prmp->convertTo0to1((float)(r - 1)));
                self->prmp->endChangeGesture();
                self->panel.touch(CARD);
            }
        });
    }
    swtd::Found tip() { swtd::Found f; f.param = prmp; return f; }

private:
    Panel &panel;
    juce::RangedAudioParameter *prmp;
    int shown = -1;
};

/* ------------------------------------------------------------------------- the touch plates --- */
class Plates : public juce::Component, public Panel::Live
{
public:
    Plates(Panel &p, int v) : panel(p), voice(v) {}
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        const float cy = r.getCentreY(), rr = 19.0f;
        drawGrille(g, juce::Rectangle<float>(34.0f, 40.0f).withCentre({r.getCentreX(), cy}), glow);
        drawTouchPlate(g, {r.getCentreX() - 25.0f, cy}, rr, down, voice * 2);
        drawTouchPlate(g, {r.getCentreX() + 25.0f, cy}, rr, down, voice * 2 + 1);
    }
    void poll() override
    {
        float v = std::round(juce::jlimit(0.0f, 1.0f, panel.proc.voice[voice].load()) * 24.0f) / 24.0f;
        if (v != glow) {
            glow = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        down = true;
        float vel = juce::jlimit(0.3f, 1.0f, 0.45f + (e.position.y / (float)getHeight()) * 0.55f);
        panel.proc.keyboardState.noteOn(DrohneProcessor::PLATE_CHANNEL, voice, vel);
        panel.selVoice = voice;
        repaint();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (!down)
            return;
        down = false;
        panel.proc.keyboardState.noteOff(DrohneProcessor::PLATE_CHANNEL, voice, 0.0f);
        repaint();
    }
    swtd::Found tip() { swtd::Found f; f.label = "PLATE"; return f; }

private:
    Panel &panel;
    int voice;
    float glow = -1.0f;
    bool down = false;
};

/* ------------------------------------------------------------------- the tubes' light, the bus --- */
class TubeLight : public juce::Component, public Panel::Live
{
public:
    explicit TubeLight(Panel &p) : panel(p) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { drawTubeGlow(g, getLocalBounds().toFloat().reduced(14.0f), shown); }
    void poll() override
    {
        float v = std::round(juce::jlimit(0.0f, 1.0f, panel.proc.light.load()) * 40.0f) / 40.0f;
        if (v != shown) {
            shown = v;
            repaint();
        }
    }

private:
    Panel &panel;
    float shown = -1.0f;
};

class Bus : public juce::Component, public Panel::Live
{
public:
    Bus(Panel &p, bool left) : panel(p), isLeft(left) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override
    {
        juce::Path p;
        auto o = getPosition().toFloat();
        if (isLeft) {
            p.startNewSubPath(juce::Point<float>(100.0f, BUS_Y) - o);
            p.lineTo(juce::Point<float>(770.0f, BUS_Y) - o);
            p.quadraticTo(juce::Point<float>(806.0f, BUS_Y) - o, juce::Point<float>(810.0f, 450.0f) - o);
        } else {
            p.startNewSubPath(juce::Point<float>(1700.0f, BUS_Y) - o);
            p.lineTo(juce::Point<float>(1030.0f, BUS_Y) - o);
            p.quadraticTo(juce::Point<float>(994.0f, BUS_Y) - o, juce::Point<float>(990.0f, 450.0f) - o);
        }
        drawConduit(g, p, 8.0f, shown);
    }
    void poll() override
    {
        float s = 0.0f;
        for (int v = isLeft ? 0 : 4; v < (isLeft ? 4 : 8); v++)
            s = juce::jmax(s, panel.proc.voice[v].load());
        s = std::round(s * 24.0f) / 24.0f;
        if (s != shown) {
            shown = s;
            repaint();
        }
    }

private:
    Panel &panel;
    bool isLeft;
    float shown = -1.0f;
};

/* ---------------------------------------------------------------------------------- the OLED --- */
class Oled : public juce::Component, public Panel::Live
{
public:
    explicit Oled(Panel &p) : panel(p) {}
    void poll() override
    {
        /* (redrawn when what it shows changes; the screensaver moves, 15 times a second) */
        double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        juce::String key = state(now);
        bool saver = panel.page == Panel::P_HOME && now - panel.lastTouch > SAVER_AFTER && panel.msg.isEmpty();
        if (key != last || (saver && now - drawnAt > 1.0 / 15.0)) {
            last = key;
            drawnAt = now;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(col::oledBg);
        g.fillRect(r);
        const double now = Time::getMillisecondCounterHiRes() * 0.001;
        auto in = r.reduced(6.0f, 4.0f);
        g.setFont(font(Face::mono, 11.5f));
        auto text = [&](const String &t, Rectangle<float> b, bool bright, Justification j = Justification::centredLeft) {
            g.setColour(bright ? col::oled : col::oledDim);
            g.drawText(t, b, j, false);
        };
        if (panel.msg.isNotEmpty()) {           /* a moment's message */
            g.setFont(font(Face::mono, 12.0f));
            g.setColour(col::oled);
            g.drawFittedText(panel.msg, in.toNearestInt(), Justification::centred, 4, 0.8f);
        } else if (panel.shownParam >= 0 && now - panel.shownAt < SHOW_FOR) {   /* a control touched: its name, its value */
            const int p = panel.shownParam;
            char t[48];
            float v = panel.proc.apvts.getRawParameterValue(PARAMS[p].id)->load();
            paramText(p, v, t, sizeof t);
            g.setFont(font(Face::mono, 11.0f));
            text(PARAMS[p].name, in.withHeight(22.0f), false, Justification::centred);
            g.setFont(font(Face::mono, 22.0f));
            text(t, in.withTrimmedTop(26.0f).withHeight(34.0f), true, Justification::centred);
            float x = (float)panel.proc.apvts.getParameter(PARAMS[p].id)->getValue();   /* a bar under it */
            auto bar = in.withTrimmedTop(70.0f).withHeight(5.0f).reduced(8.0f, 0.0f);
            g.setColour(col::oledDim);
            g.drawRect(bar, 1.0f);
            g.setColour(col::oled);
            g.fillRect(bar.withWidth(bar.getWidth() * x));
        } else if (panel.page == Panel::P_HOME) {
            /* home: the program on top (< name >), the logo; alone for a while the logo drifts */
            auto top = in.withHeight(14.0f);
            text("<", top.withWidth(14.0f), true);
            text(">", top.withTrimmedLeft(top.getWidth() - 14.0f), true, Justification::centredRight);
            text(panel.proc.getProgramName(panel.proc.getCurrentProgram()).toUpperCase(), top.reduced(14.0f, 0.0f), true, Justification::centred);
            float idle = (float)(now - panel.lastTouch - SAVER_AFTER);
            Point<float> c = in.withTrimmedTop(16.0f).getCentre();
            float scale = 1.0f;
            if (idle > 0.0f) {                   /* the screensaver: the cell wanders, the name fades */
                c = c.translated(std::sin(idle * 0.37f) * 42.0f, std::sin(idle * 0.53f + 1.0f) * 16.0f);
                scale = 0.8f;
            }
            drawCell(g, c.translated(0.0f, -6.0f), 22.0f * scale, 2.2f, col::oled);
            if (idle <= 0.0f) {
                g.setFont(font(Face::logo, 12.0f).withExtraKerningFactor(0.3f));
                text("DROHNE", Rectangle<float>(in.getX(), c.y + 20.0f, in.getWidth(), 14.0f), true, Justification::centred);
            }
        } else {                                 /* a page: its title, five lines round the one picked */
            static const char *const TITLE[] = {"", "VOICE ", "MOD MATRIX", "GLOBAL"};
            String title = TITLE[panel.page];
            if (panel.page == Panel::P_VOICE)
                title << ROMAN[panel.selVoice];
            g.setColour(col::oledDim);
            g.fillRect(in.withHeight(14.0f));
            g.setColour(col::oledBg);
            g.drawText(title, in.withHeight(14.0f), Justification::centred, false);
            auto lines = panel.entries();
            const int n = (int)lines.size(), show = 5;
            int first = jlimit(0, jmax(0, n - show), panel.item - 2);
            for (int i = 0; i < show && first + i < n; i++) {
                int e = first + i;
                auto row = Rectangle<float>(in.getX(), in.getY() + 17.0f + (float)i * 15.0f, in.getWidth(), 14.0f);
                bool sel = e == panel.item;
                if (sel) {
                    g.setColour(col::oled.withAlpha(0.18f));
                    g.fillRect(row);
                }
                auto t = panel.lineText(e);
                text(t.upToFirstOccurrenceOf("\t", false, false), row.withTrimmedLeft(2.0f), sel);
                text(t.fromFirstOccurrenceOf("\t", false, false), row.withTrimmedRight(2.0f), true, Justification::centredRight);
            }
        }
        /* the pixels' fine grid, then the glass in front */
        g.setColour(Colours::black.withAlpha(0.22f));
        for (float y = r.getY(); y < r.getBottom(); y += 2.0f)
            g.fillRect(r.getX(), y, r.getWidth(), 0.5f);
        drawOledGlass(g, r);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        panel.lastTouch = juce::Time::getMillisecondCounterHiRes() * 0.001;
        panel.msg.clear();
        panel.shownAt = -10.0;
        if (panel.page == Panel::P_HOME) {
            float x = e.position.x / (float)getWidth();
            if (e.position.y < 22.0f && x < 0.18f)
                panel.stepProgram(-1);
            else if (e.position.y < 22.0f && x > 0.82f)
                panel.stepProgram(1);
            else
                panel.programMenu();
            return;
        }
        auto lines = panel.entries();
        int first = juce::jlimit(0, juce::jmax(0, (int)lines.size() - 5), panel.item - 2);
        int i = (int)((e.position.y - 4.0f - 17.0f) / 15.0f);
        if (i >= 0 && i < 5 && first + i < (int)lines.size()) {
            panel.item = first + i;
            panel.entryMenu(panel.item);
        }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (w.deltaY != 0.0f)
            panel.valueTurn(w.deltaY > 0 ? 1 : -1);
    }

private:
    juce::String state(double now) const
    {
        juce::String s;
        s << (int)panel.page << "/" << panel.item << "/" << panel.selVoice << "/" << panel.msg << "/" << panel.proc.getCurrentProgram();
        if (panel.shownParam >= 0 && now - panel.shownAt < SHOW_FOR)
            s << "/p" << panel.shownParam << "=" << panel.proc.apvts.getRawParameterValue(PARAMS[panel.shownParam].id)->load();
        if (panel.page != Panel::P_HOME)
            for (int e : panel.entries())
                s << "," << (e >= 0 ? panel.proc.apvts.getRawParameterValue(PARAMS[e].id)->load() : (panel.proc.splitOuts.load() ? 1.0f : 0.0f));
        if (now - panel.lastTouch > SAVER_AFTER)
            s << "/saver";
        return s;
    }
    Panel &panel;
    juce::String last;
    double drawnAt = 0.0;
};
} // namespace

/* =================================================================================== the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(*raw);
    if (auto *lv = dynamic_cast<Live *>(raw))
        live.push_back(lv);
    parts.push_back(std::move(c));
    return raw;
}

Panel::DrohnePanel(DrohneProcessor &p) : proc(p)
{
    drui::printScale = 1.15f;
    setLookAndFeel(&look);
    setSize(W, H);
    lastTouch = juce::Time::getMillisecondCounterHiRes() * 0.001;
    build();
    startTimerHz(30);
}
Panel::~DrohnePanel()
{
    stopTimer();
    if (dialog != nullptr)
        delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

juce::RangedAudioParameter *Panel::param(int i) const { return i >= 0 && i < NPARAMS ? proc.apvts.getParameter(PARAMS[i].id) : nullptr; }

void Panel::touch(int p)
{
    shownParam = p;
    shownAt = lastTouch = juce::Time::getMillisecondCounterHiRes() * 0.001;
    msg.clear();
    if (p >= V1_TUNE && p < V1_TUNE + NV * VSTRIDE)   /* a voice's control: that voice selected */
        selVoice = (p - V1_TUNE) / VSTRIDE;
}

void Panel::message(const juce::String &m)
{
    msg = m;
    shownAt = lastTouch = juce::Time::getMillisecondCounterHiRes() * 0.001;
}

std::vector<int> Panel::entries() const
{
    std::vector<int> e;
    const int b = selVoice * VSTRIDE;
    switch (page) {
    case P_VOICE:
        for (int k : {V1_MODE, V1_MSHP, V1_FX1, V1_FX2, V1_FXAMT, V1_FXMIX, V1_DRONE, V1_MOD})
            e.push_back(k + b);
        break;
    case P_MATRIX:
        for (int m = 0; m < 8; m++)
            for (int k : {M1_SRC, M1_DST, M1_VCE, M1_AMT})
                e.push_back(k + m * MSTRIDE);
        break;
    case P_GLOBAL:
        for (int k : {QUANT, KEYS, GLIDE, BEND, FTYPE, CARD, ROUTE, LINK, L_FX, R_FX, LFO1_RATE, LFO1_SHP, LFO2_RATE, LFO2_SHP})
            e.push_back(k);
        e.push_back(-1);                         /* OUTS (not a parameter: kept with the project) */
        break;
    default:
        break;
    }
    return e;
}

juce::String Panel::lineText(int i) const
{
    auto lines = entries();
    if (i < 0 || i >= (int)lines.size())
        return {};
    int p = lines[(size_t)i];
    if (p < 0)
        return juce::String("OUTS\t") + (proc.splitOuts.load() ? "SPLIT" : "MIX");
    char t[48];
    paramText(p, proc.apvts.getRawParameterValue(PARAMS[p].id)->load(), t, sizeof t);
    juce::String name = PARAMS[p].name;
    if (page == P_VOICE)
        name = name.fromFirstOccurrenceOf(" ", false, false).fromFirstOccurrenceOf(" ", false, false);   /* ("VOICE 3 MODE": MODE) */
    if (page == P_MATRIX)
    {
        static const char *const F[4] = {"SOURCE", "DEST", "VOICE", "AMOUNT"};
        name = "M" + juce::String((p - M1_SRC) / MSTRIDE + 1) + " " + F[(p - M1_SRC) % MSTRIDE];
    }
    if (p == L_FX || p == R_FX)
        name = p == L_FX ? "FX L" : "FX R";
    return name + "\t" + juce::String(t);
}

void Panel::openPage(Page p, int at)
{
    page = p;
    item = at;
    shownAt = -10.0;
    msg.clear();
    lastTouch = juce::Time::getMillisecondCounterHiRes() * 0.001;
}

void Panel::selectTurn(int d)
{
    lastTouch = juce::Time::getMillisecondCounterHiRes() * 0.001;
    shownAt = -10.0;
    if (page == P_HOME) {
        stepProgram(d);
        return;
    }
    item = juce::jlimit(0, juce::jmax(0, (int)entries().size() - 1), item + d);
}

void Panel::valueTurn(int d)
{
    lastTouch = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (page == P_HOME) {
        stepProgram(d);
        return;
    }
    auto lines = entries();
    if (item < 0 || item >= (int)lines.size())
        return;
    int p = lines[(size_t)item];
    if (p < 0) {
        proc.splitOuts = !proc.splitOuts.load();
        return;
    }
    auto *prm = param(p);
    const auto &def = PARAMS[p];
    float v = proc.apvts.getRawParameterValue(def.id)->load();
    float nv = def.kind == K_CH || def.kind == K_SW ? juce::jlimit(0.0f, paramMax(p), std::round(v) + (float)d) : juce::jlimit(0.0f, 1.0f, v + 0.01f * (float)d);
    prm->beginChangeGesture();
    prm->setValueNotifyingHost(prm->convertTo0to1(nv));
    prm->endChangeGesture();
}

void Panel::entryMenu(int line)
{
    auto lines = entries();
    if (line < 0 || line >= (int)lines.size())
        return;
    int p = lines[(size_t)line];
    if (p < 0) {
        proc.splitOuts = !proc.splitOuts.load();
        return;
    }
    const auto &def = PARAMS[p];
    if (def.kind != K_CH && def.kind != K_SW)
        return;                                  /* (a continuous one: the VALUE knob or the wheel) */
    juce::PopupMenu m;
    int cur = (int)std::lround(proc.apvts.getRawParameterValue(def.id)->load());
    for (int k = 0; k < def.nChoices; k++)
        m.addItem(k + 1, def.kind == K_SW ? (k ? "ON" : "OFF") : def.choices[k], true, k == cur);
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options(), [self, p](int r) {
        if (self && r > 0)
            if (auto *prm = self->param(p)) {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost(prm->convertTo0to1((float)(r - 1)));
                prm->endChangeGesture();
            }
    });
}

void Panel::stepProgram(int d)
{
    const int n = proc.programCount();
    if (n > 0)
        proc.setCurrentProgram((proc.getCurrentProgram() + d + n) % n);
    lastTouch = juce::Time::getMillisecondCounterHiRes() * 0.001;
}

void Panel::programMenu()
{
    juce::PopupMenu m, fac, own;
    const int cur = proc.getCurrentProgram();
    for (int i = 0; i < numPresets(); i++)
        fac.addItem(i + 1, presetName(i), true, i == cur);
    for (int i = numPresets(); i < proc.programCount(); i++)
        own.addItem(i + 1, proc.getProgramName(i), true, i == cur);
    m.addSubMenu("FACTORY", fac);
    m.addSubMenu("YOUR SOUNDS", own, proc.programCount() > numPresets());
    m.addSeparator();
    m.addItem(100001, "SAVE...");
    m.addItem(100002, "FOLDER / IMPORT...");
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options(), [self](int r) {
        if (!self || r <= 0)
            return;
        if (r == 100001)
            self->writeDialog();
        else if (r == 100002) {
            auto *w = new juce::AlertWindow("YOUR SOUNDS", "Your own sounds' folder: open it, or take sounds in (files or a zip).", juce::MessageBoxIconType::NoIcon, self.getComponent());
            pfio::addButtons(*w);
            w->addButton("CLOSE", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            w->setLookAndFeel(&self->look);
            self->dialog = w;
            w->enterModalState(true, juce::ModalCallbackFunction::create([self](int res) {
                                   if (self)
                                       pfio::handle(res, *self, DrohneProcessor::presetFolder(), ".drh", "sound", [self] { if (self) self->proc.rescanUser(); });
                               }),
                               true);
        } else
            self->proc.setCurrentProgram(r - 1);
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("SAVE", "A name for this sound:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", proc.getProgramName(proc.getCurrentProgram()).toUpperCase());
    w->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("CANCEL", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->setLookAndFeel(&look);
    dialog = w;
    juce::Component::SafePointer<Panel> self(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && r == 1)
                               if (self->proc.writePreset(w->getTextEditorContents("name")) >= 0)
                                   self->message("SAVED");
                       }),
                       true);
}

/* a jack clicked: patched in the matrix - a free slot (or the last) gets the jack as its destination or source, the
 * display opens on it to pick the other end */
void Panel::jack(int kind, int voice)
{
    auto set = [this](int p, float v) {
        if (auto *prm = param(p)) {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost(prm->convertTo0to1(v));
            prm->endChangeGesture();
        }
    };
    auto rawv = [this](int p) { return proc.apvts.getRawParameterValue(PARAMS[p].id)->load(); };
    if (kind == J_LP || kind == J_BP || kind == J_HP) {
        set(FTYPE, (float)(kind - J_LP));
        touch(FTYPE);
        return;
    }
    if (kind == J_GATE) {
        message("GATE " + juce::String(ROMAN[voice]) + "\nTOUCH THE PLATES\nOR PLAY ITS KEY");
        return;
    }
    if (kind == J_MAIN) {
        message("THE MAIN OUTPUT\nOWN OUTPUTS:\nOPT/CFG > OUTS");
        return;
    }
    int dst = -1, src = -1, vce = voice + 1;
    switch (kind) {
    case J_TUNE: dst = DS_TUNE; break;
    case J_WAV: dst = DS_WAV; break;
    case J_CTL1: dst = DS_CTL1; break;
    case J_CTL2: dst = DS_CTL2; break;
    case J_PAN: dst = DS_PAN; break;
    case J_ENV: src = S_E1 + voice; break;
    case J_OUT: src = S_V1 + voice; break;
    case J_BITE: dst = DS_BITE; vce = 0; break;
    case J_VCF: dst = DS_CUT; vce = 0; break;
    case J_FX: dst = DS_FMIX; vce = 0; break;
    default: return;
    }
    int slot = 7;
    for (int m = 0; m < 8; m++)
        if (rawv(M1_SRC + m * MSTRIDE) < 0.5f && rawv(M1_DST + m * MSTRIDE) < 0.5f) {
            slot = m;
            break;
        }
    const int b = slot * MSTRIDE;
    if (dst >= 0) {
        set(M1_DST + b, (float)dst);
        set(M1_VCE + b, (float)vce);
    }
    if (src >= 0) {
        set(M1_SRC + b, (float)src);
        if (kind == J_OUT && rawv(V1_MOD + voice * VSTRIDE) < 0.5f)
            set(V1_MOD + voice * VSTRIDE, 1.0f);   /* (a voice patched as a source: it becomes one) */
    }
    if (rawv(M1_AMT + b) > 0.49f && rawv(M1_AMT + b) < 0.51f)
        set(M1_AMT + b, 0.7f);
    openPage(P_MATRIX, slot * 4 + (dst >= 0 ? 0 : 1));
}

/* ---------------------------------------------------------------------------------- the build --- */
void Panel::build()
{
    using R = juce::Rectangle<float>;
    auto place = [](juce::Component *c, juce::Point<float> ctr, float w, float h) {
        c->setBounds(R(w, h).withCentre(ctr).toNearestInt());
    };
    /* the patch field: two rows of four jacks per voice, the centre's three rows */
    for (int side = 0; side < 2; side++) {
        const float x0 = side ? 1080.0f : 90.0f;
        for (int row = 0; row < 2; row++)
            for (int i = 0; i < 16; i++) {
                int voice = side * 4 + i / 4, k = row == 0 ? i % 4 : 4 + i % 4;
                place(add<Jack>(*this, k, voice), {x0 + (float)i * 42.0f, 70.0f + (float)row * 58.0f}, 22.0f, 22.0f);
            }
    }
    {
        const int r0[4] = {J_BITE, J_MAIN, J_MAIN, J_BITE}, r1[8] = {J_LP, J_BP, J_HP, J_VCF, J_VCF, J_HP, J_BP, J_LP}, r2[4] = {J_FX, J_MAIN, J_MAIN, J_FX};
        for (int i = 0; i < 4; i++)
            place(add<Jack>(*this, r0[i], 0), {900.0f + ((float)i - 1.5f) * 36.0f, 60.0f}, 22.0f, 22.0f);
        for (int i = 0; i < 8; i++)
            place(add<Jack>(*this, r1[i], 0), {900.0f + ((float)i - 3.5f) * 36.0f, 112.0f}, 22.0f, 22.0f);
        for (int i = 0; i < 4; i++)
            place(add<Jack>(*this, r2[i], 0), {900.0f + ((float)i - 1.5f) * 36.0f, 164.0f}, 22.0f, 22.0f);
    }
    place(add<Card>(*this), {778.0f, 52.0f}, 40.0f, 46.0f);
    /* the chain: left and right; the right's toggles link it to the left */
    for (int side = 0; side < 2; side++)
        for (int i = 0; i < 6; i++) {
            const float x = chainX(side, i);
            place(add<Knob>(*this, CHAIN_P[i] + side * SIDE, 52.0f), {x, CHAIN_Y}, 88.0f, 88.0f);
            place(add<Jack>(*this, i < 3 ? (i == 0 ? J_BITE : J_VCF) : J_FX, 0), {x, 236.0f}, 22.0f, 22.0f);
            if (side == 1)
                place(add<Toggle>(*this, LINK), {x - 32.0f, 238.0f}, 30.0f, 48.0f);
        }
    place(add<Knob>(*this, VOLUME, 48.0f), {900.0f, 252.0f}, 84.0f, 84.0f);
    /* the voices */
    for (int v = 0; v < NV; v++) {
        const float cx = vx(v), lx = cx - 40.0f;
        const int b = v * VSTRIDE;
        place(add<Fader>(*this, V1_AMP + b), {lx - 18.0f, 440.0f}, 26.0f, 90.0f);
        place(add<Led>([this, v] { return proc.voice[v].load(); }), {lx + 12.0f, 912.0f}, 34.0f, 34.0f);
        place(add<Toggle>(*this, V1_MOD + b), {cx + 55.0f, 407.0f}, 34.0f, 54.0f);
        place(add<Knob>(*this, V1_PAN + b, 24.0f), {cx + 18.0f, 466.0f}, 58.0f, 58.0f);
        for (int j = 0; j < 4; j++)
            place(add<Knob>(*this, VKNOB_P[j] + b, 48.0f), {lx, KROW0 + (float)j * KROWD}, 84.0f, 84.0f);
        auto *drone = add<Push>([this, v] {
            if (auto *p = param(V1_DRONE + v * VSTRIDE)) {
                p->beginChangeGesture();
                p->setValueNotifyingHost(p->getValue() >= 0.5f ? 0.0f : 1.0f);
                p->endChangeGesture();
            }
            touch(V1_DRONE + v * VSTRIDE);
        }, [this, v] { return proc.apvts.getRawParameterValue(PARAMS[V1_DRONE + v * VSTRIDE].id)->load() >= 0.5f; }, "SEL/DRONE",
                                param(V1_DRONE + b));
        place(drone, {lx - 6.0f + (v >= 4 ? 8.0f : 0.0f), 946.0f}, 58.0f, 42.0f);
        place(add<Knob>(*this, V1_ENV + b, 24.0f), {cx + 40.0f, 946.0f}, 58.0f, 58.0f);
        place(add<Plates>(*this, v), {cx - 5.0f, PLATE_Y}, 100.0f, 56.0f);
    }
    /* the bus into the tubes, the tubes' light */
    add<Bus>(*this, true)->setBounds(80, 362, 760, 100);
    add<Bus>(*this, false)->setBounds(960, 362, 760, 100);
    add<TubeLight>(*this)->setBounds(WINDOW.toNearestInt());
    /* the display, its knobs and keys */
    add<Oled>(*this)->setBounds(OLED.toNearestInt());
    add<Seg>(*this)->setBounds(836, 386, 128, 50);
    place(add<Encoder>([this](int d) { selectTurn(d); }, "SELECT"), {860.0f, 905.0f}, 44.0f, 44.0f);
    place(add<Encoder>([this](int d) { valueTurn(d); }, "VALUE"), {940.0f, 905.0f}, 44.0f, 44.0f);
    place(add<LampKey>([this] { openPage(page == P_VOICE ? P_HOME : P_VOICE); }, [this] { return page == P_VOICE; }, "FX/SEQ"), {832.0f, 960.0f}, 46.0f, 46.0f);
    place(add<LampKey>([this] { openPage(page != P_HOME ? P_HOME : P_MATRIX); }, [this] { return page == P_MATRIX; }, "BACK/MULT"), {900.0f, 960.0f}, 46.0f, 46.0f);
    place(add<LampKey>([this] { openPage(page == P_GLOBAL ? P_HOME : P_GLOBAL); }, [this] { return page == P_GLOBAL; }, "OPT/CFG"), {968.0f, 960.0f}, 46.0f, 46.0f);
}

/* ------------------------------------------------------------------------------- painting --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    using R = Rectangle<float>;
    const float CH = 58.0f;                       /* the cheeks */
    drawCheek(g, R(0.0f, 0.0f, CH, (float)H), true);
    drawCheek(g, R((float)W - CH, 0.0f, CH, (float)H), false);
    /* the body: steel panels, each its own grain, seams and a rubber strip between */
    const float x0 = CH, x1 = (float)W - CH;
    {   /* the body: ground stainless panels, lit pixel by pixel by the lamp (MF FRANZBAER's metal), each its own grain;
           polished where hands go (the chain's knobs, the tunings, the plates), fingerprints there */
        const R panels[5] = {R(x0, 0.0f, x1 - x0, 205.0f), R(x0, 205.0f, x1 - x0, 155.0f), R(x0, 360.0f, 790.0f - x0, (float)H - 360.0f),
                             R(790.0f, 360.0f, 220.0f, (float)H - 360.0f), R(1010.0f, 360.0f, x1 - 1010.0f, (float)H - 360.0f)};
        for (int i = 0; i < 5; i++) {
            auto pr = panels[i];
            if (metal[i].isNull()) {
                auto loc = [&](float x, float y) { return Point<float>(x - pr.getX(), y - pr.getY()); };
                std::vector<R> wear;
                std::vector<fb_art::Print> prints;
                if (i == 1)
                    wear = {R(loc(80.0f, 270.0f), loc(760.0f, 320.0f)), R(loc(1050.0f, 270.0f), loc(1720.0f, 320.0f))};
                if (i == 2 || i == 4) {
                    wear = {R(loc(pr.getX() + 30.0f, 830.0f), loc(pr.getRight() - 30.0f, 880.0f)), R(loc(pr.getX() + 40.0f, 1030.0f), loc(pr.getRight() - 40.0f, 1075.0f))};
                    prints = {{loc(pr.getX() + 140.0f, 1000.0f), 9.0f, 0.5f, (juce::uint32)(11 + i)}, {loc(pr.getX() + 470.0f, 700.0f), 8.5f, -0.4f, (juce::uint32)(21 + i)},
                              {loc(pr.getX() + 620.0f, 1010.0f), 9.0f, 1.1f, (juce::uint32)(31 + i)}};
                }
                if (i == 3)
                    prints = {{loc(900.0f, 990.0f), 8.5f, 0.3f, 41}};
                metal[i] = fb_art::groundMetal((int)pr.getWidth(), (int)pr.getHeight(), ART, Colour(0xffacb2b9), 0x7A2Bu + (juce::uint32)i * 977u,
                                               pr.getX(), pr.getY(), wear, prints);
            }
            g.setOpacity(1.0f);
            g.drawImage(metal[i], pr, RectanglePlacement::stretchToFit);
            fb_art::scratches(g, pr, 0x5C5Cu + (juce::uint32)i, Colour(0x50ffffff), Colour(0x30000000));
        }
    }
    drawSeam(g, {x0, 205.0f}, {x1, 205.0f});
    drawSeam(g, {790.0f, 360.0f}, {790.0f, (float)H});
    drawSeam(g, {1010.0f, 360.0f}, {1010.0f, (float)H});
    drawTrim(g, R(x0, 355.0f, x1 - x0, 9.0f));
    for (auto p : {Point<float>(x0 + 14.0f, 14.0f), Point<float>(x1 - 14.0f, 14.0f), Point<float>(x0 + 14.0f, (float)H - 14.0f), Point<float>(x1 - 14.0f, (float)H - 14.0f)})
        fb_art::screw(g, p, 5.0f, (juce::uint32)(p.x + p.y), false);

    auto L = [&](const String &t, float x, float y, float size = LS) { drawLegend(g, t, R(160.0f, 16.0f).withCentre({x, y}), size); };
    int tapes = 0;
    auto T = [&](const String &t, float x, float y, float size, bool red) { drawTape(g, t, {x, y}, size, red, ++tapes); };
    auto B = [&](const String &t, float x, float y, float size = LS) { T(t, x, y, size, false); };
    auto line = [&](Point<float> a, Point<float> b, float w = 1.1f) {
        g.setColour(col::line.withAlpha(0.85f));
        g.drawLine(Line<float>(a, b), w);
    };
    /* the patch field's print */
    static const char *const ROW0[4] = {"GATE", "PAN", "ENV", "OUT"}, *const ROW1[4] = {"TUNE", "WAV", "CTL1", "CTL2"};
    for (int side = 0; side < 2; side++) {
        const float xs = side ? 1080.0f : 90.0f;
        for (int i = 0; i < 16; i++) {
            B(ROW0[i % 4], xs + (float)i * 42.0f, 89.0f, 7.5f);
            B(ROW1[i % 4], xs + (float)i * 42.0f, 147.0f, 7.5f);
        }
        for (int v = 0; v < 4; v++) {
            const float a = xs + (float)v * 168.0f - 12.0f;
            for (float x = a; x < a + 150.0f; x += 5.0f)
                g.fillEllipse(x - 0.8f, 165.0f, 1.6f, 1.6f);
            L(ROMAN[side * 4 + v], a + 75.0f, 180.0f);
        }
    }
    {
        static const char *const N0[4] = {"IN", "L", "R", "IN"}, *const N1[8] = {"LP", "BP", "HP", "L", "R", "HP", "BP", "LP"};
        for (int i = 0; i < 4; i++) {
            L(N0[i], 900.0f + ((float)i - 1.5f) * 36.0f, 79.0f, 8.0f);
            L(N0[i], 900.0f + ((float)i - 1.5f) * 36.0f, 183.0f, 8.0f);
        }
        for (int i = 0; i < 8; i++)
            L(N1[i], 900.0f + ((float)i - 3.5f) * 36.0f, 131.0f, 8.0f);
        T("BITE", 900.0f, 42.0f, 8.5f, true);
        T("VCF", 900.0f, 94.0f, 8.5f, true);
        T("FX", 900.0f, 146.0f, 8.5f, true);
        B("CARD", 778.0f, 86.0f, 8.0f);
    }
    /* the chain's print */
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < 6; i++) {
            const float x = chainX(side, i);
            line({x, 247.0f}, {x, 262.0f});
            T(CHAIN[i], x, 338.0f, 9.5f, true);
        }
        L("VCF", (chainX(side, 1) + chainX(side, 2)) * 0.5f, 312.0f, 10.0f);
        L("FX", (chainX(side, 3) + chainX(side, 4)) * 0.5f, 312.0f, 10.0f);
        T(side ? "RIGHT" : "LEFT", side ? 1718.0f : 80.0f, 224.0f, 7.5f, false);
    }
    T("VOLUME", 900.0f, 293.0f, 9.0f, true);
    L("LINK", chainX(1, 0) - 32.0f, 266.0f, 8.0f);
    /* the voices' print */
    for (int v = 0; v < NV; v++) {
        const float cx = vx(v), lx = cx - 40.0f;
        L("AMP", lx - 18.0f, 497.0f, 10.0f);
        L("MOD", cx + 55.0f, 450.0f, 10.0f);
        L("PAN", cx + 18.0f, 490.0f, 10.0f);
        line({lx, 506.0f}, {lx, KROW0 - 32.0f});
        for (int j = 0; j < 4; j++) {
            const float y = KROW0 + (float)j * KROWD;
            if (j > 0)
                line({lx, y - KROWD + 31.0f}, {lx, y - 31.0f});
            g.setColour(col::line);
            for (float x = lx + 34.0f; x < cx + 22.0f; x += 5.0f)
                g.fillEllipse(x - 0.8f, y - 0.8f, 1.6f, 1.6f);
            B(VKNOB[j], cx + 44.0f, y, 9.0f);
        }
        L(ROMAN[v], lx + 34.0f, 912.0f, 15.0f);
        B("SEL/DRONE", lx + (v >= 4 ? 8.0f : 0.0f), 977.0f, 7.5f);
        L("ENV", cx + 40.0f, 977.0f, 10.0f);
    }
    /* the workshop's add-ons: a loom of wires along the seam, steel hoses along the foot into a brass mesh */
    {
        Path loom;
        loom.startNewSubPath(x0 - 4.0f, 198.0f);
        loom.cubicTo(400.0f, 206.0f, 700.0f, 194.0f, 860.0f, 201.0f);
        loom.cubicTo(1100.0f, 208.0f, 1500.0f, 195.0f, x1 + 4.0f, 200.0f);
        drawLoom(g, loom, 7);
        drawMesh(g, R(812.0f, 1012.0f, 176.0f, 150.0f));
        Path h1, h2;
        h1.startNewSubPath(x0 - 4.0f, 1112.0f);
        h1.cubicTo(300.0f, 1118.0f, 600.0f, 1104.0f, 812.0f, 1110.0f);
        h2.startNewSubPath(x1 + 4.0f, 1112.0f);
        h2.cubicTo(1500.0f, 1118.0f, 1200.0f, 1104.0f, 988.0f, 1110.0f);
        drawHose(g, h1, 12.0f);
        drawHose(g, h2, 12.0f);
    }
    /* the window, the name, the display's frame, its keys' names */
    drawTubeWindow(g, WINDOW.reduced(14.0f));
    drawSticker(g, R(814.0f, 664.0f, 172.0f, 66.0f), 5);
    drawLogo(g, R(814.0f, 668.0f, 172.0f, 38.0f), Colour(0xffefede5));
    drawLegend(g, "swtd audio", R(160.0f, 16.0f).withCentre({900.0f, 716.0f}), 9.0f, Justification::centred, Colour(0xffc9c7bf));
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillRect(OLED.expanded(5.0f).translated(1.0f, 1.5f));
    g.setGradientFill(ColourGradient(Colour(0xff2a2d31), OLED.getX(), OLED.getY() - 5.0f, Colour(0xff0b0c0d), OLED.getX(), OLED.getBottom() + 5.0f, false));
    g.fillRect(OLED.expanded(5.0f));
    line({860.0f, 852.0f}, {860.0f, 880.0f});
    line({940.0f, 852.0f}, {940.0f, 880.0f});
    B("SELECT", 860.0f, 934.0f, 8.0f);
    B("VALUE", 940.0f, 934.0f, 8.0f);
    B("FX/SEQ", 832.0f, 991.0f, 6.5f);
    B("BACK/MULT", 900.0f, 991.0f, 6.5f);
    B("OPT/CFG", 968.0f, 991.0f, 6.5f);
    drawTag(g, R(1580.0f, 1150.0f, 120.0f, 22.0f), col::legend);
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    float full = sharp.full(sc);
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = juce::Image(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float dd) { paintBackground(zg, dd); });
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    if (msg.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() * 0.001 - shownAt > SHOW_FOR + 1.4)
        msg.clear();
}

/* the section zoom: each voice (its numeral), each side of the chain (VCF), the middle (the name), the patch field */
std::vector<szoom::Section> Panel::zoomSections()
{
    std::vector<szoom::Section> v;
    for (int i = 0; i < NV; i++) {
        const float lx = vx(i) - 40.0f;
        v.push_back({{vx(i) - 100.0f, 365.0f, 185.0f, 730.0f}, {lx + 20.0f, 902.0f, 30.0f, 20.0f}});
    }
    for (int s = 0; s < 2; s++) {
        float tx = (chainX(s, 1) + chainX(s, 2)) * 0.5f;
        v.push_back({{s ? 1030.0f : 58.0f, 208.0f, 712.0f, 146.0f}, {tx - 16.0f, 304.0f, 32.0f, 16.0f}});
    }
    v.push_back({{792.0f, 365.0f, 216.0f, 805.0f}, {814.0f, 666.0f, 172.0f, 40.0f}});
    v.push_back({{60.0f, 30.0f, 1680.0f, 165.0f}, {880.0f, 38.0f, 40.0f, 16.0f}});
    return v;
}

/* ================================================================================ the editor === */
DrohneEditor::DrohneEditor(DrohneProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, DrohnePanel::W, DrohnePanel::H);
    zoom.setSections(panel.zoomSections());
    const double W = DrohnePanel::W, H = DrohnePanel::H;
    /* the window: the first time at most the panel's own size and about 70 % of the screen (a host's frame comes
     * round it); after that as it was left, but never larger than the screen */
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    const double first = juce::jmin(1.0, 0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H);
    const double most = juce::jmax(0.4, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet.load();
    setResizable(true, true);
    setResizeLimits((int)(W * 0.35), (int)(H * 0.35), (int)(W * most), (int)(H * most));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("DROHNE", first);
    s = juce::jlimit(0.35, most, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    addAndMakeVisible(help);
    help.place(0.07f, 0.955f, 0.018f);
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Toggle *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Fader *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Push *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Encoder *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Jack *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Card *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Plates *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<LampKey *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Seg *>(&c)) return k->tip();
        return {};
    });
}

void DrohneEditor::resized()
{
    help.place(0.07f, 0.955f, 0.018f);
    float s = (float)getWidth() / (float)DrohnePanel::W;
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("DROHNE", (double)s);
}

juce::AudioProcessorEditor *DrohneProcessor::createEditor() { return new DrohneEditor(*this); }
