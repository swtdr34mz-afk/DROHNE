/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
/* DROHNE's look: unpainted brushed stainless steel in panels like a stainless sports car's body (the grain of each
 * panel its own way, fine seams between them, a faint blue cast), between bamboo cheeks; black print in framed labels,
 * black knurled knobs with a white line, chrome toggles, black fader caps, nickel jacks, spun steel touch plates with a
 * perforated grille glowing cyan from inside, a window with three glass tubes leaning as the logo's three stripes
 * (///), glowing cyan-white; a cyan OLED behind glass. One light colour: cyan. A studio lamp to the left: a soft
 * streak across the grain. The fonts are embedded (Fira Sans, Anonymous Pro: SIL OFL, fonts/). */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>

namespace drui
{
inline float printScale = 1.0f;
inline float legendSize(float s) { return printScale > 1.0f ? juce::jmax(s * printScale, juce::jmin(14.5f, s * 1.5f)) : s; }
namespace col
{
const juce::Colour panel{0xffa7adb2}, legend{0xff15171a}, dim{0xff4a4f55}, line{0xff1b1d20}, cyan{0xff2fe3ff},
    orange{0xff2fe3ff}, oledBg{0xff010406}, oled{0xff6cefff}, oledDim{0xff1f6a78}, bamboo{0xffc0904f};
}

enum class Face { label, title, logo, mono };

/* the fonts, the coat, the toggles' pictures, the tag: they live while an editor is open (a SharedResourcePointer) */
struct UiResources
{
    UiResources() = default;
    ~UiResources();
};
juce::Font font(Face f, float height);
float textWidth(const juce::Font &, const juce::String &);

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font &) override;
    juce::Font getPopupMenuFont() override { return font(Face::label, 15.0f); }
    void drawPopupMenuBackground(juce::Graphics &, int w, int h) override;
};

/* a knob seen from above (r square): the black knurled skirt and flat top, the lamp on it, its own wear (seed). The
 * body drawn once by the caller and kept; the white line (drawKnobPointer) moves. pos 0..1 */
void drawKnob(juce::Graphics &, juce::Rectangle<float> r, int seed, float fx, float fy);
void drawKnobPointer(juce::Graphics &, juce::Rectangle<float> r, float pos, int seed);
void drawToggle(juce::Graphics &, juce::Rectangle<float> r, bool up);
void drawFader(juce::Graphics &, juce::Rectangle<float> r, float pos, int seed);
void drawJack(juce::Graphics &, juce::Point<float> c, float r, int seed);
void drawPushButton(juce::Graphics &, juce::Point<float> c, float r, bool lit, bool down, int seed);
void drawLed(juce::Graphics &, juce::Point<float> c, float size, float level);
void drawTouchPlate(juce::Graphics &, juce::Point<float> c, float r, bool pressed, int seed);
void drawGrille(juce::Graphics &, juce::Rectangle<float> r, float glow);   /* the perforation between the plates */
void drawTubeWindow(juce::Graphics &, juce::Rectangle<float> r);           /* the window, its gasket, the three tubes (///) cold */
void drawTubeGlow(juce::Graphics &, juce::Rectangle<float> r, float glow); /* their light, live */
void drawOledGlass(juce::Graphics &, juce::Rectangle<float> r);            /* over the display: smoked glass, a soft streak */
void drawCardSocket(juce::Graphics &, juce::Rectangle<float> r, int card); /* 0 none, 1 diode, 2 germanium, 3 cap, 4 LED, 5 LDR, 6 zener */
/* the print */
void drawLegend(juce::Graphics &, const juce::String &, juce::Rectangle<float>, float size = 12.0f,
                juce::Justification j = juce::Justification::centred, juce::Colour c = col::legend);
void drawLegendBox(juce::Graphics &, const juce::String &, juce::Point<float> c, float size);   /* framed, as on the panel */
juce::Rectangle<float> legendBoxBounds(const juce::String &, juce::Point<float> c, float size);
void drawPanelFace(juce::Graphics &, juce::Rectangle<float> r, float sc, int grain = 0);   /* grain: 0 across, 1 up, 2 slanted */
void drawSeam(juce::Graphics &, juce::Point<float> a, juce::Point<float> b);                 /* a fine gap between two panels */
void drawCheek(juce::Graphics &, juce::Rectangle<float> r, bool left);     /* the ends: matte black with louvres */
void drawTrim(juce::Graphics &, juce::Rectangle<float> r);                 /* a black rubber strip along the body */
/* a clear, ribbed conduit along a path, lit cyan from inside (glow 0..1): the voices' bus into the tubes */
void drawConduit(juce::Graphics &, const juce::Path &p, float thick, float glow);
void drawWear(juce::Graphics &, juce::Rectangle<float> r, float px, const std::vector<juce::Point<float>> &played,
              const std::vector<juce::Rectangle<float>> &keepOut);
void drawScrew(juce::Graphics &, juce::Point<float> c, float r);
void drawTag(juce::Graphics &, juce::Rectangle<float> r, juce::Colour c = col::legend);
void drawLogo(juce::Graphics &, juce::Rectangle<float> r, juce::Colour c = col::legend);   /* DROHNE and the comb cell */
void drawCell(juce::Graphics &, juce::Point<float> c, float r, float thick, juce::Colour c2);   /* the comb cell alone */
juce::Image makeSheen(int w, int h, float density);
/* the workshop's add-ons: embossed label tape (black or red, raised white letters, a hair crooked), a loom of
 * coloured wires with cable ties, a braided steel hose, a brass mesh */
void drawTape(juce::Graphics &, const juce::String &, juce::Point<float> c, float size, bool red, int seed);
juce::Rectangle<float> tapeBounds(const juce::String &, juce::Point<float> c, float size);
void drawLoom(juce::Graphics &, const juce::Path &p, int seed);
void drawHose(juce::Graphics &, const juce::Path &p, float thick);
void drawMesh(juce::Graphics &, juce::Rectangle<float> r);
/* a square lamp key (as the dash's): a frosted lens in a black bezel, lit from inside (centre brightest, glow onto
 * the panel, inside its own box r) */
void drawLampKey(juce::Graphics &, juce::Rectangle<float> r, bool lit, bool down, int seed);
/* seven-segment digits behind smoked glass: lit segments glow in layers, the dark ones shimmer through */
void drawSeg7(juce::Graphics &, juce::Rectangle<float> r, const juce::String &text);
/* a vinyl sticker under the logo: a hair crooked, a corner lifting, its edge catching the light, worn at the feet */
void drawSticker(juce::Graphics &, juce::Rectangle<float> r, int seed);
} // namespace drui
