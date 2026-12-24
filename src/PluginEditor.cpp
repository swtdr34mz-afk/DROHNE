/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "WindowMath.h"
#include "ui/Art.h"
#include "ui/PanelGeo.h"
#include "BinaryData.h"
#include "../common/SwtdPicture.h"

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

/* where things are: res/panel.jpg's pixels (the panel is the picture, 1536 x 1024); the knobs: ui/PanelGeo.h, found in it */
const float FADER_X[8] = {100.0f, 253.0f, 407.0f, 560.0f, 878.0f, 1031.0f, 1184.0f, 1337.0f};
const float MOD_X[8] = {196.0f, 349.0f, 502.0f, 655.0f, 975.0f, 1129.0f, 1282.0f, 1436.0f};
const float LINK_X[6] = {892.0f, 994.0f, 1099.0f, 1202.0f, 1307.0f, 1411.0f};
const float CJACK_X[12] = {96.0f, 199.0f, 302.5f, 407.5f, 510.0f, 613.8f, 921.0f, 1025.6f, 1128.8f, 1233.0f, 1337.0f, 1440.0f};
const juce::Point<float> VLED[8] = {{124, 771}, {277, 772}, {431, 772}, {585, 772}, {902, 773}, {1056, 773}, {1210, 773}, {1364, 773}};
const juce::Point<float> NUMT[8] = {{142, 772}, {296, 772}, {451, 772}, {604, 772}, {921, 773}, {1077, 773}, {1232, 773}, {1384, 773}};
const float PLATE_A[8] = {125.6f, 277.5f, 432.0f, 585.0f, 902.5f, 1055.6f, 1210.0f, 1363.8f};
const float PLATE_B[8] = {167.5f, 319.0f, 474.0f, 627.5f, 945.0f, 1097.5f, 1250.6f, 1405.6f};
float plateY(int v) { return v < 4 ? 890.6f : 892.0f; }
constexpr float PLATE_R = 18.5f;
float patchX(int i) { return i < 16 ? 79.0f + 35.45f * (float)i : 922.5f + 35.7f * (float)(i - 16); }
constexpr float PATCH_Y0 = 38.8f, PATCH_Y1 = 82.5f, TAPE_Y0 = 57.5f, TAPE_Y1 = 106.0f;
const juce::Rectangle<float> OLED{697.0f, 631.0f, 144.0f, 84.0f}, SEG{713.0f, 320.0f, 110.0f, 45.0f};
const float KEY_X[3] = {713.0f, 768.0f, 825.0f};
constexpr float KEY_Y = 815.0f, KEYNAME_Y = 842.0f;
const char *const ROMAN[8] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII"};
const char *const VKNOB[4] = {"CTL2", "CTL1", "WAV", "TUNE"};
const int VKNOB_P[4] = {V1_CTL2, V1_CTL1, V1_WAV, V1_TUNE};
const char *const CHAIN[6] = {"BITE", "RESO", "CUTOFF", "CTL1", "CTL2", "MIX"};
const int CHAIN_P[6] = {L_BITE, L_RESO, L_CUT, L_CTL1, L_CTL2, L_MIX};
/* the jacks' kinds: a voice's (top rows), the centre's */
enum JackKind { J_GATE, J_PAN, J_ENV, J_OUT, J_TUNE, J_WAV, J_CTL1, J_CTL2, J_BITE, J_VCF, J_FX, J_LP, J_BP, J_HP, J_MAIN };
const char *const JNAME[] = {"GATE", "PAN", "ENV", "OUT", "TUNE", "WAV", "CTL1", "CTL2", "IN", "IN", "IN", "LP", "BP", "HP", "OUT"};

static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p)
        swtd::MidiLearn::showMenuFor(c, p);   /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}

/* ------------------------------------------------------------------------------- a knob --- */
/* a knob's white line (the cap is in the picture, lit as painted): angle a (0 up, clockwise), the cap's radius R. Each
 * its own paint and wear; the lamp's side of the line a shade brighter, a thin shadow in the cap's grooves */
void drawPointer(juce::Graphics &g, float cx, float cy, float R, float a, juce::uint32 variant)
{
    const float sx = std::sin(a), sy = -std::cos(a), w = juce::jmax(1.5f, R * 0.125f);
    const float wear = (float)((variant >> 7) & 255) / 255.0f, r0 = R * 0.18f, r1 = R * 0.86f;
    g.setColour(juce::Colour(0x78000000));
    g.drawLine(cx + sx * r0 + 0.35f, cy + sy * r0 + 0.8f, cx + sx * r1 + 0.35f, cy + sy * r1 + 0.8f, w + 0.9f);
    const float lit = 0.88f + 0.12f * juce::jlimit(-1.0f, 1.0f, -0.7f * sx - 0.7f * sy);
    const auto paint = juce::Colour(0xfff4f2ec).interpolatedWith(juce::Colour(0xffded6c4), wear * 0.6f).withMultipliedBrightness(lit);
    juce::Path ptr;
    ptr.startNewSubPath(cx + sx * r0, cy + sy * r0);
    ptr.lineTo(cx + sx * r1, cy + sy * r1);
    g.setColour(paint.withAlpha(0.95f));
    g.strokePath(ptr, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (wear > 0.6f) {   /* a chip in the paint */
        g.setColour(juce::Colour(0xff151515));
        const float t = 0.45f + 0.3f * wear;
        g.fillEllipse(cx + sx * R * t - w * 0.28f, cy + sy * R * t - w * 0.28f, w * 0.56f, w * 0.56f);
    }
}

class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &p, int prm, float diameter) : panel(p), index(prm), prmp(p.param(prm)), d(diameter) {}
    /* (MF FRANZBAER's knob: lit by the lamp where it sits, each its own black, its gloss over the painted line) */
    void paint(juce::Graphics &g) override
    {
        const float a = -0.75f * juce::MathConstants<float>::pi + 1.5f * juce::MathConstants<float>::pi * juce::jlimit(0.0f, 1.0f, shown);
        drawPointer(g, (float)getWidth() * 0.5f, (float)getHeight() * 0.5f, d * 0.5f, a, (juce::uint32)(getX() * 131 + getY() * 7919));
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
        wasFine = e.mods.isShiftDown();
        swtd::gestureBegin(prmp);
        panel.touch(index);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (right || e.mods.isPopupMenu() || !prmp)
            return;
        /* SHIFT: fine - on a TUNE knob one cent a pixel (the semitones stay put); pressing or letting go of SHIFT
           mid-drag goes on from where the knob is, no jump */
        const bool fine = e.mods.isShiftDown();
        if (fine != wasFine) { startY = e.position.y; startV = prmp->getValue(); wasFine = fine; }
        const bool tune = index >= V1_TUNE && index < V1_TUNE + NV * VSTRIDE && (index - V1_TUNE) % VSTRIDE == 0;
        float dy = startY - e.position.y;
        prmp->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startV + dy / (fine ? (tune ? 7200.0f : 900.0f) : 220.0f)));
        panel.touch(index);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (right) {
            right = false;
            return;
        }
        if (prmp)
            swtd::gestureEnd(prmp);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (!prmp || w.deltaY == 0.0f)
            return;
        prmp->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, prmp->getValue() + (w.deltaY > 0 ? 0.01f : -0.01f)));
        swtd::gestureTouch(this, prmp);
        panel.touch(index);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || !prmp)
            return;
        swtd::gestureBegin(prmp);
        prmp->setValueNotifyingHost(prmp->getDefaultValue());
        swtd::gestureEnd(prmp);
    }
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.6f; }
    swtd::Found tip() { swtd::Found f; f.param = prmp; return f; }

private:
    Panel &panel;
    int index;
    juce::RangedAudioParameter *prmp;
    float d;
    float shown = -1.0f, startY = 0.0f, startV = 0.0f;
    bool wasFine = false;
    bool right = false;
};

/* ------------------------------------------------------------------------------ a toggle --- */
/* A nickel-plated toggle, satin and no brighter than the panel: its washer and hex nut finely brushed across like the
 * panel's steel (each pixel lit by the lamp up to the left; the lamp a soft band across the grain), the threaded
 * bushing, the bat narrow at the root and fuller to its rounded, dimpled end; its shadow on the steel. r: the part's
 * box, sc: pixels per unit. Its own grain and a hair's tilt per seed. */
void drawBrushedToggle(juce::Graphics &g, juce::Rectangle<float> r, bool up, float sc, juce::uint32 seed)
{
    using namespace juce;
    const float w = r.getWidth(), h = r.getHeight();
    const Point<float> c(r.getCentreX(), r.getCentreY() + (up ? 0.12f : -0.12f) * h);
    const float Rw = 0.34f * w, Rn = 0.25f * w, Rb = 0.165f * w, L = 0.37f * h;
    auto hash = [seed](int i) {
        juce::uint32 x = (juce::uint32)i * 0x9E3779B1u ^ seed * 0x85EBCA77u;
        x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15;
        return (float)(x & 0xffff) / 32767.5f - 1.0f;
    };
    auto vn = [&](float t) { const int i = (int)std::floor(t); const float f = t - (float)i, s2 = f * f * (3.0f - 2.0f * f); return hash(i) + (hash(i + 1) - hash(i)) * s2; };
    /* the shadow of the mount */
    g.setColour(Colour(0x48000000));
    g.fillEllipse(Rectangle<float>(Rw * 2.0f + 2.5f, Rw * 2.0f + 2.5f).withCentre(c.translated(1.4f, 1.9f)));
    g.setColour(Colour(0x30000000));
    g.fillEllipse(Rectangle<float>(Rw * 2.0f + 0.8f, Rw * 2.0f + 0.8f).withCentre(c.translated(0.8f, 1.1f)));
    /* the mount, pixel by pixel */
    const int px0 = (int)std::floor((c.x - Rw - 1.0f) * sc), py0 = (int)std::floor((c.y - Rw - 1.0f) * sc);
    const int n = (int)std::ceil((Rw * 2.0f + 2.0f) * sc) + 1;
    Image m = swtd::picture(Image::ARGB, n, n, true);
    {
        Image::BitmapData bd(m, Image::BitmapData::writeOnly);
        const float lx = -0.52f, ly = -0.6f, lz = 0.61f;
        for (int j = 0; j < n; j++)
            for (int i = 0; i < n; i++) {
                const float x = ((float)(px0 + i) + 0.5f) / sc, y = ((float)(py0 + j) + 0.5f) / sc;
                const float dx = x - c.x, dy = y - c.y, d = std::sqrt(dx * dx + dy * dy);
                const float a = jlimit(0.0f, 1.0f, (Rw - d) * sc + 0.5f);
                if (a <= 0.0f)
                    continue;
                /* the grain: fine lines across, long and uneven */
                const float grain = 0.55f * vn(y * 9.0f + 0.6f * vn(x * 0.35f)) + 0.3f * vn(y * 23.0f + 3.0f * vn(x * 0.9f + 7.0f)) + 0.15f * vn(x * 2.5f + y * 31.0f);
                float nx = 0.0f, ny = 0.0f, base, band;
                /* the hex nut: across flats 2 Rn; its top chamfered round */
                const float ang = std::atan2(dy, dx), sector = std::round(ang / (MathConstants<float>::pi / 3.0f)) * (MathConstants<float>::pi / 3.0f);
                const float apo = d * std::cos(ang - sector);
                if (d < Rb) {                                    /* the threaded bushing, the bat's hole */
                    const float th = std::sin(d / 0.62f * juce::MathConstants<float>::twoPi);   /* the thread's rings */
                    base = 0.72f;
                    nx = dx / jmax(0.01f, d) * 0.55f * th; ny = dy / jmax(0.01f, d) * 0.55f * th;
                    if (d < Rb * 0.38f) { base = 0.1f; nx = ny = 0.0f; }
                    if (std::abs(d - Rb) < 0.35f) base *= 0.6f;
                    band = 0.5f;
                } else if (apo < Rn) {
                    if (d < Rn * 0.74f) { base = 0.86f; band = 1.0f; }                 /* the nut's flat top */
                    else { base = 0.8f; nx = std::cos(sector) * 0.72f; ny = std::sin(sector) * 0.72f; band = 0.6f; }   /* its chamfer, six facets */
                    if ((Rn - apo) < 0.45f) base *= 0.55f;                                /* the hex's edge */
                    if (std::abs(d - Rn * 0.74f) < 0.3f) base *= 0.8f;                   /* the top's edge */
                } else {
                    base = 0.7f; band = 0.9f;                                             /* the washer */
                    if (Rw - d < 1.1f) { nx = dx / d * 0.55f; ny = dy / d * 0.55f; }   /* its rounded rim */
                    if (apo - Rn < 0.8f) base *= 0.5f + 0.5f * (apo - Rn) / 0.8f;         /* the nut's shadow on it */
                }
                const float nz = std::sqrt(jmax(0.05f, 1.0f - nx * nx - ny * ny));
                const float diff = jmax(0.0f, nx * lx + ny * ly + nz * lz);
                /* the lamp in the brushed steel: a soft band across the grain, left of centre, and the grain in it */
                const float bx = (x - (c.x - 0.3f * Rw)) / (0.32f * Rw);
                const float sheen = band * 0.32f * std::exp(-bx * bx) * (0.7f + 0.3f * grain);
                float v = 0.8f * (base * (0.35f + 0.75f * diff) + sheen) + grain * 0.04f;   /* nickel, satin: as dark as the panel allows */
                v = jlimit(0.0f, 1.0f, v);
                bd.setPixelColour(i, j, Colour::fromFloatRGBA(v, v * 0.975f, v * 0.92f, 1.0f).withMultipliedAlpha(a));
            }
    }
    g.setOpacity(1.0f);   /* (drawImage takes the current colour's alpha) */
    g.drawImage(m, Rectangle<float>((float)px0 / sc, (float)py0 / sc, (float)n / sc, (float)n / sc));
    /* the bat: nickel, narrow at the bushing and a little fuller toward its rounded end (a dimple in it) */
    const float tilt = 0.06f * hash(7);
    const Point<float> tip = c + Point<float>(std::sin(tilt), up ? -std::cos(tilt) : std::cos(tilt)) * L;
    auto along = [&](float t) { return c + (tip - c) * t; };
    const Point<float> ax = (tip - c) / L, nrm(-ax.y, ax.x);
    const float wb = 0.068f * w, wt = 0.098f * w;
    Path sh;   /* its shadow on the steel */
    sh.startNewSubPath(c.translated(1.5f, 1.9f));
    sh.lineTo(tip.translated(2.4f, up ? 3.2f : 2.3f));
    g.setColour(Colour(0x50000000));
    g.strokePath(sh, PathStrokeType(wt * 2.2f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(Colour(0xff121212));   /* the bushing's mouth under the bat */
    g.fillEllipse(Rectangle<float>(wb * 2.2f, wb * 2.2f).withCentre(c));
    Path bat;
    const auto end = along(1.0f - wt / L);
    bat.startNewSubPath(c + nrm * wb);
    bat.lineTo(end + nrm * wt);
    for (int i = 1; i < 12; i++) {   /* the rounded end */
        const float an = juce::MathConstants<float>::pi * (float)i / 12.0f;
        bat.lineTo(end + nrm * (wt * std::cos(an)) + ax * (wt * std::sin(an)));
    }
    bat.lineTo(end - nrm * wt);
    bat.lineTo(c - nrm * wb);
    bat.closeSubPath();
    const auto mid = along(0.6f), e0 = mid - nrm * wt * 1.02f, e1 = mid + nrm * wt * 1.02f;
    const bool lampLeft = nrm.x < 0.0f;   /* which edge of the bat faces the lamp (up and to the left) */
    ColourGradient cg(Colour(0xff252420), e0.x, e0.y, Colour(0xff1f1e1b), e1.x, e1.y, false);
    cg.addColour(lampLeft ? 0.7 : 0.2, Colour(0xff6e6b64));
    cg.addColour(lampLeft ? 0.6 : 0.33, Colour(0xffc2beb4));
    cg.addColour(lampLeft ? 0.5 : 0.45, Colour(0xff8f8b83));
    cg.addColour(lampLeft ? 0.22 : 0.78, Colour(0xff45433e));
    g.setGradientFill(cg);
    g.fillPath(bat);
    {   /* the plating's fine marks along it, the light pooling toward the end */
        Graphics::ScopedSaveState st(g);
        g.reduceClipRegion(bat);
        for (int k = 0; k < 6; k++) {
            const float o = hash(20 + k) * wt * 0.85f;
            g.setColour((hash(40 + k) > 0.0f ? Colours::white : Colours::black).withAlpha(0.05f + 0.05f * std::abs(hash(60 + k))));
            g.drawLine(Line<float>(c + nrm * o * (wb / wt), along(0.98f) + nrm * o), 0.3f);
        }
        const auto hl = end - nrm * (wt * 0.35f) * (lampLeft ? -1.0f : 1.0f);
        ColourGradient eg(Colour(0x40ffffff), hl.x, hl.y, Colour(0x00ffffff), hl.x + wt * 1.4f, hl.y, true);
        g.setGradientFill(eg);
        g.fillEllipse(Rectangle<float>(wt * 2.8f, wt * 2.8f).withCentre(hl));
    }
    g.setColour(Colour(0x55000000));
    g.strokePath(bat, PathStrokeType(0.45f));
    g.setColour(Colour(0x90141310));   /* the dimple in the end */
    g.fillEllipse(Rectangle<float>(wt * 0.7f, wt * 0.5f).withCentre(along(1.0f - wt * 0.55f / L)));
}

/* A black push button as SEL/DRONE's: a satin metal bezel, a black domed cap with the lamp's highlight on it; on, a
 * cyan light glows out from under it (inside this component: r + 10 all round). */
void drawBlackButton(juce::Graphics &g, juce::Point<float> c, float r, bool on, juce::uint32 seed)
{
    using namespace juce;
    const float j = (float)((seed >> 5) & 255) / 255.0f;
    if (on) {   /* the glow from under the cap */
        ColourGradient gl(CYAN_LED.withAlpha(0.0f), c.x, c.y, CYAN_LED.withAlpha(0.0f), c.x + r + 9.5f, c.y, true);
        gl.addColour(r * 0.85f / (r + 9.5f), CYAN_LED.withAlpha(0.75f));
        gl.addColour((r + 3.0f) / (r + 9.5f), CYAN_LED.withAlpha(0.32f));
        g.setGradientFill(gl);
        g.fillEllipse(Rectangle<float>(2.0f * (r + 9.5f), 2.0f * (r + 9.5f)).withCentre(c.translated(0.0f, 0.8f)));
    }
    /* its shadow, the bezel */
    g.setColour(Colour(on ? 0x30000000 : 0x60000000));
    g.fillEllipse(Rectangle<float>(2.0f * r + 4.0f, 2.0f * r + 4.0f).withCentre(c.translated(1.2f, 1.8f)));
    const auto bz = Rectangle<float>(2.0f * r + 3.0f, 2.0f * r + 3.0f).withCentre(c);
    ColourGradient bg(Colour(0xffc9cccf), bz.getX(), bz.getY(), Colour(0xff2b2d30), bz.getRight(), bz.getBottom(), false);
    bg.addColour(0.45, Colour(0xff6c7075));
    g.setGradientFill(bg);
    g.fillEllipse(bz);
    if (on) {   /* the light in the gap between bezel and cap */
        g.setColour(CYAN_LED.interpolatedWith(Colours::white, 0.35f).withAlpha(0.9f));
        g.drawEllipse(Rectangle<float>(2.0f * r + 0.6f, 2.0f * r + 0.6f).withCentre(c), 1.1f);
    } else {
        g.setColour(Colour(0xff0a0b0c));
        g.drawEllipse(Rectangle<float>(2.0f * r + 0.6f, 2.0f * r + 0.6f).withCentre(c), 0.9f);
    }
    /* the cap: black, domed, a hair worn */
    const auto cap = Rectangle<float>(2.0f * r, 2.0f * r).withCentre(c);
    ColourGradient cg(Colour(0xff2a2c2f), c.x - r * 0.35f, c.y - r * 0.4f, Colour(0xff030303), c.x + r * 0.7f, c.y + r * 0.8f, true);
    cg.addColour(0.55, Colour(0xff0d0e0f));
    g.setGradientFill(cg);
    g.fillEllipse(cap);
    {   /* the lamp's highlight: a soft arc up to the left, a small bright spot */
        Path arc;
        arc.addCentredArc(c.x, c.y, r * 0.8f, r * 0.8f, 0.0f, -2.2f, -0.45f, true);
        g.setColour(Colours::white.withAlpha(0.22f + 0.06f * j));
        g.strokePath(arc, PathStrokeType(r * 0.16f, PathStrokeType::curved, PathStrokeType::rounded));
        ColourGradient hs(Colours::white.withAlpha(0.35f), c.x - r * 0.4f, c.y - r * 0.45f, Colours::white.withAlpha(0.0f), c.x - r * 0.05f, c.y - r * 0.1f, true);
        g.setGradientFill(hs);
        g.fillEllipse(Rectangle<float>(r * 0.9f, r * 0.7f).withCentre({c.x - r * 0.38f, c.y - r * 0.42f}));
    }
    if (on) {   /* the cyan light caught low on the dome */
        ColourGradient rl(CYAN_LED.withAlpha(0.28f), c.x, c.y + r, CYAN_LED.withAlpha(0.0f), c.x, c.y + r * 0.2f, false);
        g.setGradientFill(rl);
        g.fillEllipse(cap.reduced(r * 0.08f));
    }
}

class Toggle : public juce::Component, public Panel::Live
{
public:
    Toggle(Panel &p, int prm) : panel(p), index(prm), prmp(p.param(prm)) {}
    /* (a black button now, SEL/DRONE's own cap taken from the panel's picture; on: its ring lit, cyan glowing out
       from under it) */
    void paint(juce::Graphics &g) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float r = juce::jmin(getWidth(), getHeight()) * 0.5f - 10.0f;
        if (on) {
            juce::ColourGradient gl(CYAN_LED.withAlpha(0.0f), c.x, c.y, CYAN_LED.withAlpha(0.0f), c.x + r + 9.5f, c.y, true);
            gl.addColour(r * 0.8f / (r + 9.5f), CYAN_LED.withAlpha(0.6f));
            gl.addColour((r + 3.0f) / (r + 9.5f), CYAN_LED.withAlpha(0.25f));
            g.setGradientFill(gl);
            g.fillEllipse(juce::Rectangle<float>(2.0f * (r + 9.5f), 2.0f * (r + 9.5f)).withCentre(c.translated(0.0f, 0.6f)));
        }
        auto &img = cap[on ? 1 : 0];
        if (img.isNull())
            img = on ? swtd::soft(juce::ImageFileFormat::loadFrom(BinaryData::btn_on_png, (size_t)BinaryData::btn_on_pngSize))
                     : swtd::soft(juce::ImageFileFormat::loadFrom(BinaryData::btn_off_png, (size_t)BinaryData::btn_off_pngSize));
        const float k = r / 10.3f;   /* (the picture's cap: 10.3 px round in its 34) */
        g.setOpacity(1.0f);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(img, juce::Rectangle<float>(34.0f * k, 34.0f * k).withCentre(c));
    }
    bool hitTest(int x, int y) override
    {
        const float r = juce::jmin(getWidth(), getHeight()) * 0.5f - 6.0f;
        return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < r;
    }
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
        swtd::gestureBegin(prmp);
        prmp->setValueNotifyingHost(on ? 0.0f : 1.0f);
        swtd::gestureEnd(prmp);
        panel.touch(index);
        poll();
    }
    swtd::Found tip() { swtd::Found f; f.param = prmp; return f; }

private:
    Panel &panel;
    int index;
    juce::RangedAudioParameter *prmp;
    bool on = false;
    juce::Image cap[2];
};

/* ------------------------------------------------------------------------------- a fader --- */
class Fader : public juce::Component, public Panel::Live
{
public:
    Fader(Panel &p, int prm) : panel(p), index(prm), prmp(p.param(prm)) {}
    /* (its screw, the slot cut in the steel, MF FRANZBAER's cap riding in it) */
    static constexpr float TOP = 24.0f, TRAVEL = 48.0f;   /* the cap's centre: from TOP down TRAVEL (value 1 at the top) */
    void paint(juce::Graphics &g) override
    {
        const float cx = (float)getWidth() * 0.5f;
        fb_art::screw(g, {cx, 8.0f}, 3.4f, (juce::uint32)(getX() * 7 + 3), false);
        auto slot = juce::Rectangle<float>(cx - 2.6f, 15.0f, 5.2f, 66.0f);
        g.setColour(juce::Colour(0x55ffffff));                 /* the lit lower lip */
        g.fillRoundedRectangle(slot.translated(0.4f, 1.0f), 2.6f);
        g.setColour(juce::Colour(0xff050505));
        g.fillRoundedRectangle(slot, 2.6f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0x50000000), cx - 2.6f, 0.0f, juce::Colour(0x00000000), cx + 2.6f, 0.0f, false));
        g.fillRoundedRectangle(slot.expanded(1.2f, 0.8f), 3.2f);
        const float cy = TOP + (1.0f - juce::jlimit(0.0f, 1.0f, shown)) * TRAVEL;
        auto img = fb_art::faderCap(getBounds().toFloat().getCentre(), (juce::uint32)(getX() * 31 + getY()), ART);
        g.setOpacity(1.0f);
        g.drawImage(img, juce::Rectangle<float>(25.0f, 19.3f).withCentre({cx, cy}), juce::RectanglePlacement::stretchToFit);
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
        swtd::gestureBegin(prmp);
        panel.touch(index);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (right || e.mods.isPopupMenu() || !prmp)
            return;
        const float travel = TRAVEL;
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
            swtd::gestureEnd(prmp);
    }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        if (!prmp)
            return;
        swtd::gestureBegin(prmp);
        prmp->setValueNotifyingHost(prmp->getDefaultValue());
        swtd::gestureEnd(prmp);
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
    /* the component: the LED left, the cap (in the picture) right: CAP from the right edge */
    static constexpr float CAP_R = 10.5f, LED_DX = 19.5f;
    juce::Point<float> cap() const { return {(float)getWidth() - 14.0f, (float)getHeight() * 0.5f}; }
    void paint(juce::Graphics &g) override
    {
        const auto c = cap();
        if (down) {   /* pressed: the cap sinks out of the light */
            g.setColour(juce::Colour(0x5a000000));
            g.fillEllipse(juce::Rectangle<float>(CAP_R * 2.0f, CAP_R * 2.0f).withCentre(c));
            g.setColour(juce::Colour(0x30000000));
            g.drawEllipse(juce::Rectangle<float>(CAP_R * 2.0f + 2.0f, CAP_R * 2.0f + 2.0f).withCentre(c), 1.4f);
        }
        fb_art::led(g, c.translated(-LED_DX, 0.0f), 3.5f, on ? 1.0f : 0.0f, CYAN_LED);
    }
    bool hitTest(int x, int y) override
    {
        const juce::Point<float> p((float)x, (float)y);
        return p.getDistanceFrom(cap()) < CAP_R + 4.0f || p.getDistanceFrom(cap().translated(-LED_DX, 0.0f)) < 7.0f;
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
        drawPointer(g, (float)getWidth() * 0.5f, (float)getHeight() * 0.5f, (float)getWidth() * 0.5f - 6.0f,
                    juce::MathConstants<float>::twoPi * pos, (juce::uint32)(getX() * 31 + getY() * 17));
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
            step(swtd::wheelSteps(this, w));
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
    float pos = 0.0f, startY = 0.0f, acc = 0.0f, bodyScale = 0.0f;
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
            panel.stepProgram(swtd::wheelSteps(this, w));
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
    void paint(juce::Graphics &g) override   /* (the jack is in the picture; under the mouse a thin ring of light) */
    {
        if (isMouseOver()) {
            g.setColour(CYAN_LED.withAlpha(0.55f));
            g.drawEllipse(getLocalBounds().toFloat().reduced(2.5f), 1.3f);
        }
    }
    void mouseEnter(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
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
    void paint(juce::Graphics &) override {}   /* (the socket is in the picture) */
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
                swtd::gestureBegin(self->prmp);
                self->prmp->setValueNotifyingHost(self->prmp->convertTo0to1((float)(r - 1)));
                swtd::gestureEnd(self->prmp);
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
    /* the plates and the grille are in the picture; the code: the grille's light (the voice sounding), the press */
    juce::Point<float> plate(int k) const { return {k ? (float)getWidth() - 24.0f : 24.0f, (float)getHeight() * 0.5f}; }
    void paint(juce::Graphics &g) override
    {
        const auto mid = (plate(0) + plate(1)) * 0.5f;
        if (glow > 0.01f) {
            juce::ColourGradient cg(CYAN_LED.withAlpha(0.5f * glow), mid.x, mid.y, CYAN_LED.withAlpha(0.0f), mid.x + 13.0f, mid.y, true);
            cg.addColour(0.35, CYAN_LED.withAlpha(0.28f * glow));
            g.setGradientFill(cg);
            g.fillEllipse(juce::Rectangle<float>(26.0f, 34.0f).withCentre(mid));
        }
        if (down) {
            const auto c = plate(which);
            g.setColour(juce::Colour(0x40000000));
            g.fillEllipse(juce::Rectangle<float>(PLATE_R * 2.0f, PLATE_R * 2.0f).withCentre(c.translated(0.0f, 0.6f)));
            juce::ColourGradient rim(CYAN_LED.withAlpha(0.0f), c.x, c.y, CYAN_LED.withAlpha(0.55f), c.x + PLATE_R + 3.0f, c.y, true);
            rim.addColour(0.8, CYAN_LED.withAlpha(0.0f));
            g.setGradientFill(rim);
            g.fillEllipse(juce::Rectangle<float>(PLATE_R * 2.0f + 6.0f, PLATE_R * 2.0f + 6.0f).withCentre(c));
        }
    }
    bool hitTest(int x, int y) override
    {
        const juce::Point<float> p((float)x, (float)y);
        return p.getDistanceFrom(plate(0)) < PLATE_R + 3.0f || p.getDistanceFrom(plate(1)) < PLATE_R + 3.0f;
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
        which = e.position.getDistanceFrom(plate(0)) < e.position.getDistanceFrom(plate(1)) ? 0 : 1;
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
    int which = 0;
};

/* ------------------------------------------------------------------- the tubes' light, the bus --- */
/* The three tubes (the brand's three strokes): their light lives. The picture holds them lit; a mask of that light
 * (res/tubeglow.png) dims them or brightens them, each its own: a slow breath, a flicker, now and then a brown-out
 * dip; a pale band of plasma drifts along each; and they crackle, short jagged arcs along the glass with a few sparks
 * off the electrodes, the more the synth plays (the engine's light). Its own clock, 30 frames a second. */
class TubeLight : public juce::Component, private juce::Timer
{
public:
    explicit TubeLight(Panel &p) : panel(p), rng(0x51ee7u)
    {
        setInterceptsMouseClicks(false, false);
        auto m = swtd::soft(juce::ImageFileFormat::loadFrom(BinaryData::tubeglow_png, (size_t)BinaryData::tubeglow_pngSize));
        if (m.isValid()) {   /* each tube its own share of the light, softly parted (the nearer tube's, mostly) */
            const int w = m.getWidth(), h = m.getHeight();
            juce::Image::BitmapData src(m, juce::Image::BitmapData::readOnly);
            for (int k = 0; k < 3; k++) {
                light[k] = swtd::picture(juce::Image::ARGB, w, h, true);
                shade[k] = swtd::picture(juce::Image::ARGB, w, h, true);
            }
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    const float a = src.getPixelColour(x, y).getFloatRed();
                    float wk[3], sum = 0.0f;
                    for (int k = 0; k < 3; k++) {
                        const auto n = normal(k);
                        const float d = ((float)x - axis(k, 0.0f).x) * n.x + ((float)y - axis(k, 0.0f).y) * n.y;
                        sum += (wk[k] = std::exp(-d * d / (2.0f * 11.0f * 11.0f)) + 1.0e-4f);
                    }
                    for (int k = 0; k < 3; k++) {
                        const float ak = a * wk[k] / sum;
                        juce::Image::BitmapData dl(light[k], x, y, 1, 1, juce::Image::BitmapData::writeOnly), ds(shade[k], x, y, 1, 1, juce::Image::BitmapData::writeOnly);
                        dl.setPixelColour(0, 0, CYAN_LED.interpolatedWith(juce::Colours::white, a * a * 0.75f).withAlpha(ak));
                        ds.setPixelColour(0, 0, juce::Colour(0xff02080a).withAlpha(ak));
                    }
                }
        }
        startTimerHz(30);
    }
    void paint(juce::Graphics &g) override
    {
        const auto r = getLocalBounds().toFloat();
        const float tw = juce::MathConstants<float>::twoPi;
        const float breath = 0.5f + 0.5f * std::sin(tw * 0.42f * t) * (0.7f + 0.3f * std::sin(tw * 0.11f * t));
        for (int k = 0; k < 3; k++) {
            float b = 0.6f + 0.2f * breath + 0.05f * std::sin(tw * (1.9f + 0.37f * (float)k) * t + (float)k) + flick[k] + 0.28f * lv - 0.5f * dip[k];
            if (b < 0.72f) {
                g.setOpacity(juce::jmin(0.85f, (0.72f - b) * 1.7f));
                g.drawImage(shade[k], r);
            } else {
                g.setOpacity(juce::jmin(0.95f, (b - 0.72f) * 1.9f));
                g.drawImage(light[k], r);
            }
            /* the plasma: a pale band drifting down the tube */
            const float pos = std::fmod(t * (0.23f + 0.05f * (float)k) + 0.37f * (float)k, 1.0f);
            const auto c = axis(k, 0.08f + pos * 0.84f);
            juce::ColourGradient pg(juce::Colours::white.withAlpha(0.22f * juce::jlimit(0.2f, 1.2f, b)), c.x, c.y, CYAN_LED.withAlpha(0.0f), c.x + 8.0f, c.y, true);
            g.setOpacity(1.0f);
            g.setGradientFill(pg);
            g.fillEllipse(juce::Rectangle<float>(13.0f, 20.0f).withCentre(c));
        }
        /* the crackle */
        for (auto &arc : arcs) {
            juce::Path p;
            juce::uint32 s = arc.seed;
            const int n = 7;
            for (int i = 0; i <= n; i++) {
                s = s * 1664525u + 1013904223u;
                const float u = arc.a0 + arc.len * (float)i / (float)n, j = (i == 0 || i == n) ? 0.0f : ((float)(s >> 8 & 1023) / 1023.0f - 0.5f) * 7.0f;
                auto q = axis(arc.tube, u) + normal(arc.tube) * j;
                if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
            }
            const float a = (float)arc.life / (float)arc.life0;
            g.setColour(CYAN_LED.withAlpha(0.22f * a));
            g.strokePath(p, juce::PathStrokeType(6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(CYAN_LED.interpolatedWith(juce::Colours::white, 0.5f).withAlpha(0.5f * a));
            g.strokePath(p, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(juce::Colours::white.withAlpha(0.95f * a));
            g.strokePath(p, juce::PathStrokeType(0.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        for (auto &sp : sparks) {
            const float a = (float)sp.life / 7.0f;
            g.setColour(CYAN_LED.withAlpha(0.35f * a));
            g.fillEllipse(sp.x - 2.0f, sp.y - 2.0f, 4.0f, 4.0f);
            g.setColour(juce::Colours::white.withAlpha(a));
            g.fillEllipse(sp.x - 0.7f, sp.y - 0.7f, 1.4f, 1.4f);
        }
    }

private:
    /* the tubes in the window's (this component's) pixels: top centre (51 + 30k, 29), bottom centre (34 + 30.3k, 122) */
    static juce::Point<float> axis(int k, float u)
    {
        const juce::Point<float> a(51.0f + 30.0f * (float)k, 29.0f), b(34.0f + 30.3f * (float)k, 122.0f);
        return a + (b - a) * u;
    }
    static juce::Point<float> normal(int k)
    {
        auto d = axis(k, 1.0f) - axis(k, 0.0f);
        return juce::Point<float>(d.y, -d.x) / d.getDistanceFromOrigin();
    }
public:
    void advance(int frames)   /* (for the snapshot tool: the clock moved on by hand) */
    {
        for (int i = 0; i < frames; i++)
            timerCallback();
    }

private:
    float rnd() { return (float)((rng = rng * 1664525u + 1013904223u) >> 8) / 16777216.0f; }
    void timerCallback() override
    {
        t += 1.0f / 30.0f;
        lv += (juce::jlimit(0.0f, 1.0f, panel.proc.light.load()) - lv) * 0.12f;
        for (int k = 0; k < 3; k++) {
            flick[k] = flick[k] * 0.82f + (rnd() - 0.5f) * 0.09f;
            dip[k] *= 0.55f;
            if (rnd() < 0.004f)
                dip[k] = 0.7f + 0.3f * rnd();
            if (rnd() < 0.045f + 0.22f * lv && arcs.size() < 6) {
                Arc a;
                a.tube = k;
                a.len = 0.12f + 0.35f * rnd();
                a.a0 = 0.04f + (0.92f - a.len) * rnd();
                a.life = a.life0 = 2 + (int)(rnd() * 3.0f);
                a.seed = (juce::uint32)(rnd() * 1.0e6f);
                arcs.push_back(a);
                flick[k] += 0.18f;   /* the arc's flash through the tube */
                if (rnd() < 0.55f) {   /* sparks off the nearer electrode */
                    const bool top = a.a0 < 0.5f - a.len * 0.5f;
                    auto at = axis(k, top ? 0.03f : 0.97f);
                    for (int i = 0, n = 2 + (int)(rnd() * 4.0f); i < n; i++)
                        sparks.push_back({at.x + (rnd() - 0.5f) * 8.0f, at.y, (rnd() - 0.5f) * 2.4f, (top ? -1.0f : 1.0f) * (0.4f + rnd() * 1.6f), 4 + (int)(rnd() * 4.0f)});
                }
            }
        }
        for (auto &a : arcs) {
            a.life--;
            a.seed = a.seed * 69069u + 1u;   /* the arc flickers its shape while it lives */
        }
        arcs.erase(std::remove_if(arcs.begin(), arcs.end(), [](const Arc &a) { return a.life <= 0; }), arcs.end());
        for (auto &sp : sparks) {
            sp.x += sp.vx;
            sp.y += sp.vy;
            sp.vy += 0.15f;
            sp.life--;
        }
        sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const Spark &s2) { return s2.life <= 0; }), sparks.end());
        repaint();
    }
    struct Arc { int tube = 0; float a0 = 0.0f, len = 0.0f; int life = 0, life0 = 1; juce::uint32 seed = 1; };
    struct Spark { float x, y, vx, vy; int life; };
    Panel &panel;
    juce::Image light[3], shade[3];
    juce::uint32 rng;
    float t = 0.0f, lv = 0.0f, flick[3] = {}, dip[3] = {};
    std::vector<Arc> arcs;
    std::vector<Spark> sparks;
};

/* The lamp behind the brass mesh: it keeps its painted warm glow and breathes, slowly (a little more when the synth
 * plays). Its light: a mask of the painted glow (res/meshglow.png), dimmed or brightened. */
class MeshGlow : public juce::Component, private juce::Timer
{
public:
    explicit MeshGlow(Panel &p) : panel(p)
    {
        setInterceptsMouseClicks(false, false);
        auto m = swtd::soft(juce::ImageFileFormat::loadFrom(BinaryData::meshglow_png, (size_t)BinaryData::meshglow_pngSize));
        if (m.isValid()) {
            const int w = m.getWidth(), h = m.getHeight();
            light = swtd::picture(juce::Image::ARGB, w, h, true);
            shade = swtd::picture(juce::Image::ARGB, w, h, true);
            juce::Image::BitmapData src(m, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData dl(light, juce::Image::BitmapData::writeOnly), ds(shade, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    const float a = src.getPixelColour(x, y).getFloatRed();
                    dl.setPixelColour(x, y, juce::Colour(0xffff8a2a).interpolatedWith(juce::Colour(0xffffe2a8), a * a * 0.8f).withAlpha(a));
                    ds.setPixelColour(x, y, juce::Colour(0xff0a0502).withAlpha(a));
                }
        }
        startTimerHz(20);
    }
    void paint(juce::Graphics &g) override
    {
        const float tw = juce::MathConstants<float>::twoPi;
        const float b = 0.5f + 0.5f * std::sin(tw * 0.16f * t) * (0.85f + 0.15f * std::sin(tw * 0.05f * t)) + 0.02f * std::sin(tw * 1.3f * t) + 0.25f * lv;
        const auto r = getLocalBounds().toFloat();
        if (b < 0.55f) {
            g.setOpacity(juce::jmin(0.7f, (0.55f - b) * 1.3f));
            g.drawImage(shade, r);
        } else {
            g.setOpacity(juce::jmin(0.9f, (b - 0.55f) * 1.5f));
            g.drawImage(light, r);
        }
    }
    void advance(int frames)
    {
        for (int i = 0; i < frames; i++)
            timerCallback();
    }

private:
    void timerCallback() override
    {
        t += 1.0f / 20.0f;
        lv += (juce::jlimit(0.0f, 1.0f, panel.proc.light.load()) - lv) * 0.05f;
        repaint();
    }
    Panel &panel;
    juce::Image light, shade;
    float t = 0.0f, lv = 0.0f;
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
            panel.valueTurn(swtd::wheelSteps(this, w));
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
        e.push_back(-2);                         /* SEQ: its steps; turn or click: record */
        e.push_back(-3);                         /* SEQ CLEAR */
        break;
    case P_MATRIX:
        for (int m = 0; m < 8; m++)
            for (int k : {M1_SRC, M1_DST, M1_VCE, M1_AMT})
                e.push_back(k + m * MSTRIDE);
        break;
    case P_GLOBAL:
        for (int k : {QUANT, KEYS, GLIDE, BEND, FTYPE, CARD, ROUTE, LINK, L_FX, R_FX, SEQ_PLAY, SEQ_RATE, LFO1_RATE, LFO1_SHP, LFO1_SYNC, LFO2_RATE, LFO2_SHP, LFO2_SYNC})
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
    if (p == -1)
        return juce::String("OUTS\t") + (proc.splitOuts.load() ? "SPLIT" : "MIX");
    if (p == -2) {
        if (recVoice == selVoice)
            return "SEQ\tREC " + juce::String((int)recSteps.size());
        const int n = (int)proc.getSeq(selVoice).size();
        return "SEQ\t" + (n ? juce::String(n) + " STEPS" : juce::String("EMPTY"));
    }
    if (p == -3)
        return "SEQ CLEAR\t" + juce::String(proc.getSeq(selVoice).empty() ? "-" : ">");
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
    name = name.replace("SEQUENCER", "SEQ");
    if ((p == LFO1_RATE && proc.apvts.getRawParameterValue(PARAMS[LFO1_SYNC].id)->load() >= 0.5f) ||
        (p == LFO2_RATE && proc.apvts.getRawParameterValue(PARAMS[LFO2_SYNC].id)->load() >= 0.5f))   /* (synced: a division) */
        return name + "\t" + juce::String(lfoSyncName(proc.apvts.getRawParameterValue(PARAMS[p].id)->load()));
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
        seqAction(p);
        return;
    }
    auto *prm = param(p);
    const auto &def = PARAMS[p];
    float v = proc.apvts.getRawParameterValue(def.id)->load();
    float nv = def.kind == K_CH || def.kind == K_SW ? juce::jlimit(0.0f, paramMax(p), std::round(v) + (float)d) : juce::jlimit(0.0f, 1.0f, v + 0.01f * (float)d);
    swtd::gestureBegin(prm);
    prm->setValueNotifyingHost(prm->convertTo0to1(nv));
    swtd::gestureEnd(prm);
}

void Panel::entryMenu(int line)
{
    auto lines = entries();
    if (line < 0 || line >= (int)lines.size())
        return;
    int p = lines[(size_t)line];
    if (p < 0) {
        seqAction(p);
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
                swtd::gestureBegin(prm);
                prm->setValueNotifyingHost(prm->convertTo0to1((float)(r - 1)));
                swtd::gestureEnd(prm);
            }
    });
}

/* the lines that are no parameter: OUTS (-1), SEQ (-2: record or store), SEQ CLEAR (-3) */
void Panel::seqAction(int code)
{
    if (code == -1)
        proc.splitOuts = !proc.splitOuts.load();
    else if (code == -2)
        recVoice >= 0 ? recStop() : recStart(selVoice);
    else if (code == -3) {
        if (recVoice == selVoice)
            recSteps.clear();
        proc.setSeq(selVoice, {});
        message("VOICE " + juce::String(selVoice + 1) + "\nSEQUENCE CLEARED");
    }
}

void Panel::recStart(int v)
{
    recVoice = v;
    recSteps.clear();
    message("REC VOICE " + juce::String(v + 1) + "\nSET TUNE, PRESS FX/SEQ\nBACK/MULT: STORE");
}

void Panel::recStep()
{
    if (recVoice < 0 || (int)recSteps.size() >= SEQ_MAX)
        return;
    recSteps.push_back(proc.apvts.getRawParameterValue(PARAMS[V1_TUNE + recVoice * VSTRIDE].id)->load());
    char t[48];
    paramText(V1_TUNE + recVoice * VSTRIDE, recSteps.back(), t, sizeof t);
    message("REC VOICE " + juce::String(recVoice + 1) + "\nSTEP " + juce::String((int)recSteps.size()) + "  " + juce::String(t) +
            "\nBACK/MULT: STORE");
}

void Panel::recStop()
{
    if (recVoice < 0)
        return;
    const int v = recVoice, n = (int)recSteps.size();
    if (n > 0)
        proc.setSeq(v, recSteps);
    recVoice = -1;
    recSteps.clear();
    message("VOICE " + juce::String(v + 1) + "\n" + (n ? juce::String(n) + " STEPS STORED" : juce::String("NOTHING RECORDED")) +
            (n && !proc.apvts.getRawParameterValue(PARAMS[SEQ_PLAY].id)->load() ? "\nSEQ PLAY: OPT/CFG" : ""));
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
    swtd::presets::addGrouped(own, proc.userCategories, cur - numPresets(), [&](juce::PopupMenu &t, int u) {
        int i = numPresets() + u;
        t.addItem(i + 1, proc.getProgramName(i), true, i == cur);
    });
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
            swtd::gestureBegin(prm);
            prm->setValueNotifyingHost(prm->convertTo0to1(v));
            swtd::gestureEnd(prm);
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
    auto knob = [&](int prm, const geo::K &k) { place(add<Knob>(*this, prm, k.r * 2.0f), {k.x, k.y}, k.r * 2.0f + 14.0f, k.r * 2.0f + 14.0f); };
    /* the patch field: per voice four jacks in each row (GATE PAN ENV OUT, TUNE WAV CTL1 CTL2); the centre's three rows */
    for (int i = 0; i < 32; i++) {
        const int voice = i / 4;
        place(add<Jack>(*this, i % 4, voice), {patchX(i), PATCH_Y0}, 24.0f, 24.0f);
        place(add<Jack>(*this, 4 + i % 4, voice), {patchX(i), PATCH_Y1}, 24.0f, 24.0f);
    }
    {
        const float x4[4] = {722.0f, 753.0f, 782.0f, 815.0f}, x8[8] = {660.0f, 691.0f, 722.0f, 753.0f, 782.0f, 815.0f, 845.0f, 875.0f};
        const int r0[4] = {J_BITE, J_MAIN, J_MAIN, J_BITE}, r1[8] = {J_LP, J_BP, J_HP, J_VCF, J_VCF, J_HP, J_BP, J_LP}, r2[4] = {J_FX, J_MAIN, J_MAIN, J_FX};
        for (int i = 0; i < 4; i++)
            place(add<Jack>(*this, r0[i], 0), {x4[i], 36.0f}, 24.0f, 24.0f);
        for (int i = 0; i < 8; i++)
            place(add<Jack>(*this, r1[i], 0), {x8[i], 80.0f}, 24.0f, 24.0f);
        for (int i = 0; i < 4; i++)
            place(add<Jack>(*this, r2[i], 0), {x4[i], 123.0f}, 24.0f, 24.0f);
    }
    place(add<Card>(*this), {663.0f, 39.0f}, 26.0f, 24.0f);
    /* the chain: left and right; the right's toggles link it to the left */
    for (int side = 0; side < 2; side++)
        for (int i = 0; i < 6; i++) {
            knob(CHAIN_P[i] + side * SIDE, geo::CHAIN[side * 6 + i]);
            place(add<Jack>(*this, i < 3 ? (i == 0 ? J_BITE : J_VCF) : J_FX, 0), {CJACK_X[side * 6 + i], 192.0f}, 22.0f, 22.0f);
            if (side == 1)
                place(add<Toggle>(*this, LINK), {LINK_X[i], 187.0f}, 37.0f, 37.0f);
        }
    knob(VOLUME, geo::VOLUME[0]);
    /* the voices */
    for (int v = 0; v < NV; v++) {
        const int b = v * VSTRIDE;
        add<Fader>(*this, V1_AMP + b)->setBounds(R(FADER_X[v] - 16.0f, 329.0f, 32.0f, 86.0f).toNearestInt());
        place(add<Toggle>(*this, V1_MOD + b), {MOD_X[v], 349.0f}, 41.0f, 41.0f);
        knob(V1_PAN + b, geo::PAN[v]);
        for (int j = 0; j < 4; j++)
            knob(VKNOB_P[j] + b, geo::VKNOB[v * 4 + j]);
        place(add<Led>([this, v] { return proc.voice[v].load(); }), VLED[v], 30.0f, 30.0f);
        auto *drone = add<Push>([this, v] {
            if (auto *p = param(V1_DRONE + v * VSTRIDE)) {
                swtd::gestureBegin(p);
                p->setValueNotifyingHost(p->getValue() >= 0.5f ? 0.0f : 1.0f);
                swtd::gestureEnd(p);
            }
            touch(V1_DRONE + v * VSTRIDE);
        }, [this, v] { return proc.apvts.getRawParameterValue(PARAMS[V1_DRONE + v * VSTRIDE].id)->load() >= 0.5f; }, "SEL/DRONE",
                                param(V1_DRONE + b));
        const auto &sel = geo::SEL[v];
        drone->setBounds(R(sel.x + 14.0f - 46.0f, sel.y - 15.0f, 46.0f, 30.0f).toNearestInt());
        knob(V1_ENV + b, geo::ENV[v]);
        add<Plates>(*this, v)->setBounds(R(PLATE_A[v] - 24.0f, plateY(v) - 25.0f, PLATE_B[v] - PLATE_A[v] + 48.0f, 50.0f).toNearestInt());
    }
    /* the tubes' light, the lamp behind the mesh */
    add<MeshGlow>(*this)->setBounds(R(geo::MESH[0], geo::MESH[1], geo::MESH[2], geo::MESH[3]).toNearestInt());
    add<TubeLight>(*this)->setBounds(R(geo::TUBES[0], geo::TUBES[1], geo::TUBES[2], geo::TUBES[3]).toNearestInt());
    /* the display, its knobs and keys */
    add<Oled>(*this)->setBounds(OLED.toNearestInt());
    add<Seg>(*this)->setBounds(SEG.toNearestInt());
    for (int e = 0; e < 2; e++) {
        const auto &k = geo::ENC[e];
        auto *enc = e == 0 ? add<Encoder>([this](int d) { selectTurn(d); }, "SELECT") : add<Encoder>([this](int d) { valueTurn(d); }, "VALUE");
        place(enc, {k.x, k.y}, k.r * 2.0f + 12.0f, k.r * 2.0f + 12.0f);
    }
    /* while recording: FX/SEQ records a step (its lamp blinks), BACK/MULT stores */
    place(add<LampKey>([this] { if (recVoice >= 0) recStep(); else openPage(page == P_VOICE ? P_HOME : P_VOICE); },
                       [this] { return recVoice >= 0 ? (juce::Time::getMillisecondCounter() / 300) % 2 == 0 : page == P_VOICE; }, "FX/SEQ"),
          {KEY_X[0], KEY_Y}, 30.0f, 22.0f);
    place(add<LampKey>([this] { if (recVoice >= 0) recStop(); else openPage(page != P_HOME ? P_HOME : P_MATRIX); }, [this] { return page == P_MATRIX; }, "BACK/MULT"), {KEY_X[1], KEY_Y}, 30.0f, 22.0f);
    place(add<LampKey>([this] { openPage(page == P_GLOBAL ? P_HOME : P_GLOBAL); }, [this] { return page == P_GLOBAL; }, "OPT/CFG"), {KEY_X[2], KEY_Y}, 30.0f, 22.0f);
}

/* ------------------------------------------------------------------------------- painting --- */
/* the picture, and on it the names the code prints: on the label tapes (their text was taken out of the picture), the
 * voices' numerals, a garbled name put right, the maker's tag on its plate */
void Panel::paintBackground(juce::Graphics &g, float)
{
    using namespace juce;
    using R = Rectangle<float>;
    if (pic.isNull())
        pic = swtd::soft(ImageFileFormat::loadFrom(BinaryData::panel_jpg, (size_t)BinaryData::panel_jpgSize));
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.drawImage(pic, R(0.0f, 0.0f, (float)W, (float)H), RectanglePlacement::stretchToFit);
    const Colour tapeInk(0xffe8e5dc), ink(0xff17181a);
    auto print = [&](const String &t, float cx, float cy, float w, float size, Colour c) {
        g.setColour(c);
        g.setFont(font(Face::label, size));
        g.drawFittedText(t, R(w, size + 4.0f).withCentre({cx, cy}).toNearestInt(), Justification::centred, 1, 0.72f);
    };
    const char *row0[4] = {"GATE", "PAN", "ENV", "OUT"}, *row1[4] = {"TUNE", "WAV", "CTL1", "CTL2"};
    for (int i = 0; i < 32; i++) {
        print(row0[i % 4], patchX(i), TAPE_Y0 + 0.3f, 28.0f, 10.0f, tapeInk);
        print(row1[i % 4], patchX(i), TAPE_Y1 + 0.3f, 28.0f, 10.0f, tapeInk);
    }
    g.setFont(font(Face::logo, 13.0f));   /* (as heavy as the painted LP and HP beside it) */
    g.setColour(Colour(0xff0c0d0e));
    g.drawText("BP", R(28.0f, 15.0f).withCentre({845.5f, 95.5f}), Justification::centred);
    for (int v = 0; v < NV; v++)
        print(ROMAN[v], NUMT[v].x, NUMT[v].y + 0.3f, 26.0f, 9.5f, tapeInk);
    const char *keys[3] = {"FX/SEQ", "BACK/MULT", "OPT/CFG"};
    for (int i = 0; i < 3; i++)
        print(keys[i], KEY_X[i], KEYNAME_Y + 0.2f, 44.0f, 8.6f, tapeInk);
    /* the maker's tag: its plate's black face, the real logo on it */
    const R plate(1333.0f, 970.5f, 118.0f, 18.5f);
    g.setColour(Colour(0xff121315));
    g.fillRoundedRectangle(plate, 4.0f);
    g.setColour(Colours::white.withAlpha(0.06f));
    g.drawRoundedRectangle(plate.reduced(0.6f), 3.6f, 0.8f);
    drawTag(g, plate.reduced(9.0f, 3.2f), Colour(0xffd9d5ca));
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    float full = sharp.full(sc);
    if (!keptTried) {   /* (a window opened again: the picture the last one drew, if it fits) */
        keptTried = true;
        if (keptFace->img.isValid() && std::abs(keptFace->scale - full) < 0.01f) { background = keptFace->img; backgroundScale = full; }
    }
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
        keptFace->img = background; keptFace->scale = full;
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float dd) { paintBackground(zg, dd); });
}

void Panel::animate(int frames)
{
    for (auto *c : getChildren())
    {
        if (auto *t = dynamic_cast<TubeLight *>(c))
            t->advance(frames);
        if (auto *m = dynamic_cast<MeshGlow *>(c))
            m->advance(frames);
    }
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    if (msg.isNotEmpty() && recVoice < 0 && juce::Time::getMillisecondCounterHiRes() * 0.001 - shownAt > SHOW_FOR + 1.4)
        msg.clear();
}

/* the section zoom: each voice (its numeral), each side of the chain (LEFT, RIGHT), the middle (the name), the patch
 * field (BITE) */
std::vector<szoom::Section> Panel::zoomSections()
{
    std::vector<szoom::Section> v;
    for (int i = 0; i < NV; i++)
        v.push_back({{FADER_X[i] - 32.0f, 318.0f, 160.0f, 610.0f}, {NUMT[i].x - 12.0f, NUMT[i].y - 8.0f, 24.0f, 16.0f}});
    v.push_back({{44.0f, 168.0f, 632.0f, 140.0f}, {52.0f, 175.0f, 36.0f, 15.0f}});
    v.push_back({{862.0f, 168.0f, 632.0f, 140.0f}, {1446.0f, 176.0f, 38.0f, 15.0f}});
    v.push_back({{684.0f, 300.0f, 170.0f, 700.0f}, {692.0f, 563.0f, 153.0f, 54.0f}});
    v.push_back({{40.0f, 12.0f, 1456.0f, 128.0f}, {742.0f, 9.0f, 52.0f, 21.0f}});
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
    const double last = winsize::last("DROHNE", -1.0);
    const auto sc = winmath::start(W, H, area.getWidth(), area.getHeight(), proc.uiScaleSet.load(), (double)proc.uiScale.load(), last > 0.0 ? last : first);
    const double most = sc.most;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.35), (int)(H * 0.35), (int)(W * most), (int)(H * most));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = sc.start;
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, juce::String::fromUTF8("DROHNE"));
    addAndMakeVisible(help);
    help.place(107.0f / (float)DrohnePanel::W, 972.0f / (float)DrohnePanel::H, 27.0f / (float)DrohnePanel::W);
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
    help.place(107.0f / (float)DrohnePanel::W, 972.0f / (float)DrohnePanel::H, 27.0f / (float)DrohnePanel::W);
    float s = (float)getWidth() / (float)DrohnePanel::W;
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("DROHNE", (double)s);
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<swtdkeep::Face> r0;
    juce::SharedResourcePointer<drui::UiResources> r1;
};

} // namespace

juce::AudioProcessorEditor *DrohneProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new DrohneEditor(*this); }
