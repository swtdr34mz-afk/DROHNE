/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROHNE) */
#include "Look.h"
#include "BinaryData.h"
#include <map>
#include "../../common/SwtdPicture.h"


namespace drui
{
/* the fonts and the tag: plain pointers, made when first drawn and freed when the last editor closes. Never function
 * statics: those are freed while the host unloads the DLL, under Windows' loader lock (PROPHET 67's lesson) */
struct Store
{
    juce::Typeface::Ptr t[4];
    juce::Image tag;
    std::map<int, juce::Image> coat[2];  /* the powder coat's tile, per pixel density */
    std::map<juce::String, juce::Image> toggles;   /* (each switch picture traced once: size, position, nut) */
};
static Store *store = nullptr;
static Store &get()
{
    if (store == nullptr)
    {
        store = new Store();
        store->t[0] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
        store->t[1] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
        store->t[2] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansExtraBold_ttf, BinaryData::FiraSansExtraBold_ttfSize);
        store->t[3] = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
        store->tag = swtd::soft(juce::ImageFileFormat::loadFrom(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
    }
    return *store;
}
UiResources::~UiResources()
{
    /* (the last editor closed: the fonts, the coat and the tag let go here, on the message thread, never when the
     * host unloads the plugin: on Windows that runs under the loader's lock) */
    delete store;
    store = nullptr;
    juce::Typeface::clearTypefaceCache();
    juce::ImageCache::releaseUnusedImages();
}

juce::Font font(Face f, float height) { return juce::Font(juce::FontOptions(get().t[(int)f]).withHeight(height)); }

float textWidth(const juce::Font &f, const juce::String &t)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, t, 0.0f, 0.0f);
    return ga.getBoundingBox(0, -1, true).getWidth();
}

Look::Look()
{
    using namespace juce;
    setColour(ResizableWindow::backgroundColourId, col::panel);
    setColour(PopupMenu::backgroundColourId, Colour(0xff1f2023));
    setColour(PopupMenu::textColourId, Colour(0xffeeeeea));
    setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xff127e92));
    setColour(PopupMenu::highlightedTextColourId, Colours::white);
    setColour(PopupMenu::headerTextColourId, col::orange);
    setColour(AlertWindow::backgroundColourId, Colour(0xff1f2023));
    setColour(AlertWindow::textColourId, Colour(0xffeeeeea));
    setColour(TextEditor::backgroundColourId, Colour(0xff0b0b0c));
    setColour(TextEditor::textColourId, Colour(0xffeeeeea));
    setColour(TextButton::buttonColourId, Colour(0xff2d2e31));
}

juce::Typeface::Ptr Look::getTypefaceForFont(const juce::Font &) { return get().t[0]; }

void Look::drawPopupMenuBackground(juce::Graphics &g, int w, int h)
{
    g.fillAll(findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(col::orange.withAlpha(0.7f));
    g.drawRect(0, 0, w, h, 1);
}





/* brushed stainless steel: a tile of fine streaks along one direction (made per pixel density, tiles seamlessly
 * along the grain): many thin lines of slightly different brightness, a few deeper scratches, a faint mottle */
static juce::Image makeBrush(float sc)
{
    using namespace juce;
    const int T = 512;
    std::vector<float> h((size_t)(T * T), 0.0f);
    Random rnd(5511);
    std::vector<float> row((size_t)T);
    for (int y = 0; y < T; y++) {                      /* each row its own brightness, a little wandering along it */
        float base = (rnd.nextFloat() - 0.5f) * 0.9f, drift = 0.0f;
        if (rnd.nextFloat() < 0.04f)
            base += (rnd.nextBool() ? 1.0f : -1.0f) * (0.8f + rnd.nextFloat());   /* a deeper line */
        for (int x = 0; x < T; x++) {
            drift += (rnd.nextFloat() - 0.5f) * 0.08f;
            drift *= 0.98f;
            h[(size_t)(y * T + x)] = base + drift + (rnd.nextFloat() - 0.5f) * 0.25f;
        }
    }
    const float blurY = jlimit(0.5f, 2.0f, 1.2f / jmax(0.5f, sc));   /* (the lines finer at a denser screen) */
    Image im = swtd::picture(Image::ARGB, T, T, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            float v = h[(size_t)(y * T + x)] * (1.0f - blurY * 0.2f) + blurY * 0.1f * (h[(size_t)(((y + 1) % T) * T + x)] + h[(size_t)(((y + T - 1) % T) * T + x)]);
            Colour c = v > 0.0f ? Colour(0xfff6f8fa).withAlpha(jmin(0.22f, v * 0.11f)) : Colours::black.withAlpha(jmin(0.30f, -v * 0.13f));
            bd.setPixelColour(x, y, c);
        }
    return im;
}

static void brush(juce::Graphics &g, juce::Rectangle<float> r, float sc, int grain)
{
    using namespace juce;
    auto &cache = get().coat[0];
    int key = jlimit(4, 32, (int)std::lround(sc * 4.0f));
    auto it = cache.find(key);
    if (it == cache.end())
        it = cache.emplace(key, makeBrush((float)key / 4.0f)).first;
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    float k = 4.0f / (float)key;
    float ang = grain == 1 ? MathConstants<float>::halfPi : grain == 2 ? -0.5f : 0.0f;
    g.setFillType(FillType(it->second, AffineTransform::scale(k * 3.0f, k * 0.5f).rotated(ang).translated(r.getX(), r.getY())));
    g.fillRect(r);
}

void drawPanelFace(juce::Graphics &g, juce::Rectangle<float> r, float sc, int grain)
{
    using namespace juce;
    g.setColour(col::panel);
    g.fillRect(r);
    Random rnd(1923 + grain * 7);                      /* (the steel a little lighter and darker in soft patches) */
    for (int i = 0; i < (int)(r.getWidth() * r.getHeight() / 26000.0f) + 2; i++) {
        float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        float s = 40.0f + rnd.nextFloat() * 200.0f;
        Colour c = rnd.nextFloat() < 0.5f ? Colour(0xffdfe6ee) : Colour(0xff5a6068);
        g.setGradientFill(ColourGradient(c.withAlpha(0.10f), x, y, c.withAlpha(0.0f), x + s, y, true));
        g.fillEllipse(x - s, y - s, s * 2.0f, s * 2.0f);
    }
    brush(g, r, sc, grain);
    g.setGradientFill(ColourGradient(Colour(0xff9fc4ff).withAlpha(0.05f), r.getX(), r.getY(), Colours::black.withAlpha(0.10f), r.getRight(),
                                     r.getBottom(), false));
    g.fillRect(r);
}

void drawSeam(juce::Graphics &g, juce::Point<float> a, juce::Point<float> b)
{
    using namespace juce;
    g.setColour(Colours::black.withAlpha(0.75f));
    g.drawLine(Line<float>(a, b), 1.6f);
    g.setColour(Colours::white.withAlpha(0.35f));       /* the lower panel's edge catches the lamp */
    g.drawLine(Line<float>(a.translated(0.6f, 1.3f), b.translated(0.6f, 1.3f)), 0.7f);
}

void drawWear(juce::Graphics &g, juce::Rectangle<float> r, float px, const std::vector<juce::Point<float>> &played,
              const std::vector<juce::Rectangle<float>> &keepOut)
{
    using namespace juce;
    Random rnd(4242);
    auto P = [&](float mx, float my) { return Point<float>(r.getX() + mx * r.getWidth(), r.getY() + my * r.getHeight()); };
    for (auto c : played) {
        float rr = 30.0f + rnd.nextFloat() * 8.0f;
        ColourGradient cg(Colours::white.withAlpha(0.0f), c.x, c.y, Colours::white.withAlpha(0.0f), c.x + rr * 1.6f, c.y, true);
        cg.addColour(0.62, Colours::white.withAlpha(0.03f + 0.02f * rnd.nextFloat()));
        g.setGradientFill(cg);
        g.fillEllipse(Rectangle<float>(rr * 3.2f, rr * 3.2f).withCentre(c));
        for (int k = 0; k < 10; k++) {
            float a0 = rnd.nextFloat() * 6.283f, len = 0.3f + rnd.nextFloat() * 1.1f, rad = rr * (0.85f + rnd.nextFloat() * 0.6f);
            Path p;
            p.addCentredArc(c.x, c.y, rad, rad, 0.0f, a0, a0 + len, true);
            g.setColour(Colour(0xffcfccc4).withAlpha(0.04f + 0.06f * rnd.nextFloat()));
            g.strokePath(p, PathStrokeType(px));
        }
    }
    for (int i = 0; i < 9; i++) {
        auto c = P(rnd.nextFloat(), rnd.nextFloat());
        float w = 30.0f + rnd.nextFloat() * 120.0f, h = w * (0.2f + rnd.nextFloat() * 0.3f), ang = rnd.nextFloat() * 3.14f;
        Graphics::ScopedSaveState s(g);
        g.addTransform(AffineTransform::rotation(ang, c.x, c.y));
        float a = 0.02f + 0.035f * rnd.nextFloat();
        g.setGradientFill(ColourGradient(Colour(0xff8a8780).withAlpha(a), c.x, c.y, Colour(0xff8a8780).withAlpha(0.0f), c.x + w * 0.5f, c.y, true));
        g.fillEllipse(c.x - w * 0.5f, c.y - h * 0.5f, w, h);
        for (int k = 0; k < 10; k++) {
            float yy = c.y + (rnd.nextFloat() - 0.5f) * h * 0.8f, xx = c.x + (rnd.nextFloat() - 0.5f) * w * 0.6f;
            g.setColour(Colour(0xff9a968c).withAlpha(a * 0.9f));
            g.drawLine(xx - w * 0.2f, yy, xx + w * 0.2f, yy, px);
        }
    }
    for (int i = 0; i < 90; i++) {                    /* (fewer scratches: a cared-for panel) */
        auto a = P(rnd.nextFloat(), rnd.nextFloat());
        float len = rnd.nextFloat() < 0.85f ? 4.0f + rnd.nextFloat() * 30.0f : 30.0f + rnd.nextFloat() * 120.0f;
        float ang = rnd.nextFloat() < 0.6f ? -0.3f + rnd.nextFloat() * 0.6f : rnd.nextFloat() * 3.14f;
        auto b = a + Point<float>(std::cos(ang), std::sin(ang)) * len;
        Path p;
        p.startNewSubPath(a);
        p.quadraticTo((a + b) * 0.5f + Point<float>(rnd.nextFloat() - 0.5f, rnd.nextFloat() - 0.5f) * len * 0.15f, b);
        float w = px * (1.0f + rnd.nextFloat() * 0.6f);
        PathStrokeType st(w, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour(Colours::black.withAlpha(0.16f));
        g.strokePath(p, st, AffineTransform::translation(w * 0.7f, w * 0.7f));
        g.setColour(Colour(0xffc4c1b8).withAlpha(len > 50.0f ? 0.03f + 0.035f * rnd.nextFloat() : 0.045f + 0.09f * rnd.nextFloat()));
        g.strokePath(p, st);
    }
    for (int i = 0; i < 7; i++) {
        float t = rnd.nextFloat();
        int side = rnd.nextInt(2);
        Point<float> c = side == 0 ? P(t, 0.0f) : P(t, 1.0f);
        c.y += (side == 0 ? 1.0f : -1.0f) * rnd.nextFloat() * 3.0f;
        Path chip;
        int n = 7 + rnd.nextInt(4);
        float s = 0.8f + rnd.nextFloat() * rnd.nextFloat() * 3.5f;
        for (int k = 0; k < n; k++) {
            float a = (float)k / (float)n * 6.283f;
            auto q = c + Point<float>(std::cos(a), std::sin(a)) * s * (0.45f + rnd.nextFloat() * 0.7f);
            k ? chip.lineTo(q) : chip.startNewSubPath(q);
        }
        chip.closeSubPath();
        g.setColour(Colours::black.withAlpha(0.5f));
        g.strokePath(chip, PathStrokeType(px * 1.4f));
        g.setGradientFill(ColourGradient(Colour(0xffc8c9c4), c.x - s, c.y - s, Colour(0xff626360), c.x + s, c.y + s, false));
        g.fillPath(chip);
    }
    const int n = (int)(r.getWidth() * r.getHeight() * 0.0005f / jmax(0.25f, px));
    for (int i = 0; i < n; i++) {
        auto c = P(rnd.nextFloat(), rnd.nextFloat());
        float s = px * (0.8f + rnd.nextFloat() * 1.4f);
        bool out = false;
        for (auto &k : keepOut)
            out = out || k.contains(c);
        if (out)
            continue;
        g.setColour((rnd.nextBool() ? Colour(0xff6c7076) : Colour(0xffe4e6e8)).withAlpha(0.25f + 0.35f * rnd.nextFloat()));
        g.fillEllipse(c.x, c.y, s, s * (0.6f + rnd.nextFloat() * 0.8f));
    }
}

void drawScrew(juce::Graphics &g, juce::Point<float> c, float rr)
{
    using namespace juce;
    Random rnd((int64)(c.x * 13.0f + c.y * 7.0f));
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillEllipse(Rectangle<float>(rr * 2.3f, rr * 2.3f).withCentre(c.translated(0.4f, 0.7f)));
    ColourGradient hg(Colour(0xff6a6b6e), c.x - rr * 0.5f, c.y - rr * 0.6f, Colour(0xff141416), c.x + rr, c.y + rr, true);
    hg.addColour(0.35, Colour(0xff3a3b3e));
    g.setGradientFill(hg);
    g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c));
    float a = 0.4f + rnd.nextFloat();
    Path p;                                            /* a hex socket */
    for (int s = 0; s < 6; s++) {
        auto q = Point<float>(0.0f, 0.0f).getPointOnCircumference(rr * 0.48f, (float)s * MathConstants<float>::pi / 3.0f);
        s ? p.lineTo(q) : p.startNewSubPath(q);
    }
    p.closeSubPath();
    g.setColour(Colour(0xff060606));
    g.fillPath(p, AffineTransform::rotation(a).translated(c));
    g.setColour(Colours::white.withAlpha(0.15f));
    g.strokePath(p, PathStrokeType(rr * 0.06f), AffineTransform::rotation(a).translated(c.translated(rr * 0.05f, rr * 0.08f)));
}

void drawTag(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour c)
{
    const juce::Image &tag = get().tag;
    if (tag.isNull())
        return;
    auto fit = juce::RectanglePlacement(juce::RectanglePlacement::centred).appliedTo(tag.getBounds().toFloat(), r);
    g.setColour(c);
    g.drawImage(tag, fit, juce::RectanglePlacement::stretchToFit, true);
}

/* ------------------------------------------------------------------------- the lamp in the metal --- */
/* A studio lamp to the synth's left, seen in the powder coat: not a beam, its reflection. The coat is matte, so the lamp
 * is no sharp spot but a broad, soft brightening where the angle mirrors it (low on the left, falling off across the
 * panel), the coat's grain showing through it. Made once per density as a white layer whose alpha is the light. */
juce::Image makeSheen(int w, int h, float density)
{
    using namespace juce;
    const int W = jmax(1, (int)std::ceil((float)w * density)), H = jmax(1, (int)std::ceil((float)h * density));
    Image im = swtd::picture(Image::ARGB, W, H, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    uint32_t seed = 0x9e3779b9u;
    auto rnd = [&seed] {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return (float)(seed & 0xffffff) / 16777216.0f;
    };
    const float cx = 0.22f, cy = 0.40f;             /* (the reflection's middle, in the panel's fractions) */
    for (int y = 0; y < H; y++) {
        float fy = ((float)y / (float)H - cy) / 0.95f;
        for (int x = 0; x < W; x++) {
            float fx = ((float)x / (float)W - cx) / 0.16f;   /* (brushed across: the lamp a tall streak) */
            float lobe = std::exp(-(fx * fx + fy * fy));   /* the broad glow */
            float core = std::exp(-(fx * fx * 4.0f + fy * fy * 2.5f));   /* its brighter middle */
            /* a matte satin coat: the lamp a broad soft brightening, the coat's own grain barely breaking it up */
            float a = (0.10f * lobe + 0.07f * core) * (0.9f + 0.2f * rnd());
            bd.setPixelColour(x, y, Colour(0xfff4f2ee).withAlpha(jlimit(0.0f, 0.6f, a)));
        }
    }
    return im;
}

/* a knob's cap in the room's light (fx, fy: its place on the panel, 0..1): the studio lamp to the left, as mirrored in
 * the panel, lays a soft satin glow on the matte grey on the lamp's side and lights the cap's rounded edge there;

using namespace juce;

/* ------------------------------------------------------------------------------------ switches --- */
/* ------------------------------------------------------------------------------- the toggles --- */
/* The toggle switches of HEXENKESSEL (1.9.2): traced, not drawn - a washer, a hex nut with its corners turned off, a
   threaded bushing and a polished chrome bat, each a distance field; the switch marched pixel by pixel (four rays a
   pixel), lit by a soft box and mirroring a room with windows, its soft shadow on the panel. */
namespace tg
{
struct V3 {
    float x, y, z;
};
inline V3 norm3(V3 v)
{
    float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return l > 0.0f ? V3{v.x / l, v.y / l, v.z / l} : V3{0, 0, 1};
}
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
inline float smooth(float a, float b, float x)
{
    float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
const V3 L = norm3({-0.55f, -0.75f, 0.95f});          /* the key light, from the upper left */
const V3 H = norm3({L.x, L.y, L.z + 1.0f});           /* (halfway to the eye, straight above) */
const V3 LAMP = norm3({0.62f, -0.5f, 0.75f});         /* the lamp, upper right */
inline void put(juce::Image::BitmapData &bd, int x, int y, float r, float g, float b, float a)
{
    bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(clamp01(r), clamp01(g), clamp01(b), clamp01(a)));
}
/* the rows shared out over the cores */
void tgRows(int rows, const std::function<void(int)> &row)
{
    const int cores = juce::jlimit(1, 16, (int)std::thread::hardware_concurrency());
    if (rows < 16 || cores == 1) {
        for (int y = 0; y < rows; ++y)
            row(y);
        return;
    }
    std::vector<std::thread> th;
    for (int k = 0; k < cores; ++k)
        th.emplace_back([&, k] {
            for (int y = rows * k / cores; y < rows * (k + 1) / cores; ++y)
                row(y);
        });
    for (auto &t : th)
        t.join();
}
struct TgScene {
    V3 a, b;          /* the lever's base and tip */
    float nutRot = 0.0f;
    V3 panel{0.45f, 0.33f, 0.06f};
};
inline V3 v3(float x, float y, float z) { return {x, y, z}; }
inline V3 sub3(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 add3(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 mul3(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float len3(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
inline float len2(float x, float y) { return std::sqrt(x * x + y * y); }
/* a hexagon (2D, apothem r) */
inline float sdHex(float px, float py, float r)
{
    const float kx = -0.866025404f, ky = 0.5f, kz = 0.577350269f;
    px = std::fabs(px), py = std::fabs(py);
    float d = 2.0f * std::min(kx * px + ky * py, 0.0f);
    px -= d * kx, py -= d * ky;
    px -= juce::jlimit(-kz * r, kz * r, px);
    py -= r;
    return len2(px, py) * (py > 0.0f ? 1.0f : -1.0f);
}
/* a cone with rounded ends between a (radius r1) and b (radius r2) */
inline float sdRoundCone(V3 p, V3 a, V3 b, float r1, float r2)
{
    V3 ba = sub3(b, a);
    float l2 = dot3(ba, ba), rr = r1 - r2, a2 = l2 - rr * rr, il2 = 1.0f / l2;
    V3 pa = sub3(p, a);
    float y = dot3(pa, ba), z = y - l2;
    V3 xv = sub3(mul3(pa, l2), mul3(ba, y));
    float x2 = dot3(xv, xv), y2 = y * y * l2, z2 = z * z * l2;
    float k = (rr > 0 ? 1.0f : -1.0f) * rr * rr * x2;
    if ((z > 0 ? 1.0f : -1.0f) * a2 * z2 > k)
        return std::sqrt(x2 + z2) * il2 - r2;
    if ((y > 0 ? 1.0f : -1.0f) * a2 * y2 < k)
        return std::sqrt(x2 + y2) * il2 - r1;
    return (std::sqrt(x2 * a2 * il2) + y * rr) * il2 - r1;
}
/* an upright cylinder from z0 to z1, its edges rounded by e */
inline float sdCyl(V3 p, float r, float z0, float z1, float e)
{
    float dx = len2(p.x, p.y) - (r - e), dz = std::fabs(p.z - (z0 + z1) * 0.5f) - ((z1 - z0) * 0.5f - e);
    return std::min(std::max(dx, dz), 0.0f) + len2(std::max(dx, 0.0f), std::max(dz, 0.0f)) - e;
}
constexpr float NUT_Z0 = 0.5f, NUT_Z1 = 3.1f, BUSH_Z1 = 6.0f;
/* the scene: its distance, and which part (1 washer, 2 nut, 3 bushing, 4 lever) */
inline float tgMap(const TgScene &s, V3 p, int &id)
{
    float best = 1e9f;
    /* the washer */
    float dw = sdCyl(p, 7.7f, 0.0f, NUT_Z0, 0.15f);
    if (dw < best)
        best = dw, id = 1;
    /* the nut: a hexagon, its top corners turned off round */
    float cr = std::cos(s.nutRot), sr = std::sin(s.nutRot);
    float hx = p.x * cr - p.y * sr, hy = p.x * sr + p.y * cr;
    float dh = sdHex(hx, hy, 6.4f);
    float dz = std::fabs(p.z - (NUT_Z0 + NUT_Z1) * 0.5f) - (NUT_Z1 - NUT_Z0) * 0.5f;
    float dn = std::max(dh, dz);
    float turned = len2(p.x, p.y) + (p.z - NUT_Z1 + 0.6f) * 1.1f - 7.35f;     /* (the chamfer: a cone, the corners only) */
    dn = std::max(dn, turned);
    if (dn < best)
        best = dn, id = 2;
    /* the bushing: threads round it, a turned rim on top */
    if (p.z > NUT_Z1 - 0.5f) {
        float thread = 0.22f * std::fabs(std::sin((p.z + std::atan2(p.y, p.x) * 0.09f) * 9.0f));
        float db = sdCyl(p, 4.3f - thread, NUT_Z1 - 0.5f, BUSH_Z1, 0.35f);
        if (db < best)
            best = db, id = 3;
    }
    /* the lever: a collar in the bushing, then the bat - thin at its foot, full at its rounded head */
    float dl = std::min(sdRoundCone(p, s.a, add3(s.a, mul3(sub3(s.b, s.a), 0.10f)), 2.35f, 2.2f),
                        sdRoundCone(p, add3(s.a, mul3(sub3(s.b, s.a), 0.08f)), s.b, 1.25f, 1.95f));
    if (dl < best)
        best = dl, id = 4;
    return best;
}
inline float tgDist(const TgScene &s, V3 p)
{
    int id;
    return tgMap(s, p, id);
}
inline V3 tgNormal(const TgScene &s, V3 p)
{
    const float e = 0.02f;
    return norm3({tgDist(s, add3(p, v3(e, 0, 0))) - tgDist(s, sub3(p, v3(e, 0, 0))),
                  tgDist(s, add3(p, v3(0, e, 0))) - tgDist(s, sub3(p, v3(0, e, 0))),
                  tgDist(s, add3(p, v3(0, 0, e))) - tgDist(s, sub3(p, v3(0, 0, e)))});
}
/* a soft shadow towards a light */
inline float tgShadow(const TgScene &s, V3 p, V3 l)
{
    float res = 1.0f, t = 0.05f;
    for (int i = 0; i < 40 && t < 30.0f; ++i) {
        float h = tgDist(s, add3(p, mul3(l, t)));
        res = std::min(res, 7.0f * h / t);
        if (res < 0.01f)
            return 0.0f;
        t += juce::jlimit(0.08f, 1.2f, h);
    }
    return clamp01(res);
}
/* the room the chrome reflects: the key light's soft box upper left, the lamp upper right, a window strip, the
 * ceiling's dim grey; below the horizon the panel's colour */
inline V3 tgEnv(const TgScene &s, V3 r)
{
    /* the room, as chrome shows it: mostly dark, with bright things in it. Below the horizon the panel (its colour,
     * darkened in the metal); round the horizon the walls - dark, with a big window upper left and a smaller one to
     * the right; above, a large soft box over the desk and the lamp. Hard, bright edges against the dark: chrome. */
    float az = std::atan2(r.y, r.x);
    auto win = [&](float centre, float width, float zlo, float zhi) {
        float d = std::fabs(std::remainder(az - centre, 6.2831853f));
        return smooth(width, width * 0.8f, d) * smooth(zlo - 0.05f, zlo + 0.02f, r.z) * (1.0f - smooth(zhi - 0.02f, zhi + 0.05f, r.z));
    };
    if (r.z < 0.0f) {
        /* the panel in the metal: dark close by (the switch's own shadow, the grime round it), lighter and more its
         * colour further off, towards the horizon */
        float far = smooth(-0.9f, -0.05f, r.z);
        V3 pc = add3(mul3(s.panel, 0.12f + 0.45f * far), v3(0.05f + 0.1f * far, 0.05f + 0.1f * far, 0.055f + 0.1f * far));
        float edge = 0.6f * std::exp(-std::fabs(r.z) * 12.0f) * (0.5f + win(-2.25f, 0.9f, -1.0f, 1.0f));
        return add3(pc, v3(edge, edge * 0.97f, edge * 0.9f));
    }
    float v = 0.30f + 0.12f * clamp01(-std::cos(az + 0.8f)) - 0.12f * r.z;   /* (a lit room: grey walls, lighter towards the key light) */
    v += 1.7f * win(-2.25f, 0.55f, 0.02f, 0.55f);                          /* the big window, upper left */
    v += 0.9f * win(-0.55f, 0.22f, 0.05f, 0.35f);                          /* a small one, upper right */
    v += 0.35f * win(1.6f, 0.9f, 0.0f, 0.18f);                             /* a pale wall behind you */
    float box = smooth(0.80f, 0.90f, dot3(r, norm3({-0.25f, -0.3f, 1.0f})));
    v += 1.5f * box;                                                       /* the soft box over the desk */
    v += 3.0f * smooth(0.975f, 0.992f, dot3(r, LAMP));                     /* the lamp */
    return {v * 1.0f, v * 0.99f, v * 1.02f};
}
juce::Image renderToggle(float sc, int position, int positions, int variant, juce::Colour panelUnder)
{
    const float WU = 40.0f, HU = 54.0f;                  /* the picture, in units; the switch at its centre */
    const int SW = juce::jmax(4, (int)std::ceil(WU * sc)), SH = juce::jmax(4, (int)std::ceil(HU * sc));
    juce::Image img = swtd::picture(juce::Image::ARGB, SW, SH, true);
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    TgScene s;
    s.nutRot = 0.13f + 0.37f * (float)variant;
    s.panel = {panelUnder.getFloatRed(), panelUnder.getFloatGreen(), panelUnder.getFloatBlue()};
    /* the lever: up (-y on the panel), down, or (three positions) straight */
    float lean = positions == 3 ? (position == 0 ? -1.0f : (position == 1 ? 0.0f : 1.0f)) : (position == 0 ? -1.0f : 1.0f);
    const float th = 0.68f * lean + 0.015f * (float)(variant - 1), len = 17.5f;   /* (SOLARIUM: leaning a little more, both ways readable) */
    s.a = v3(0.0f, 0.0f, 5.2f);
    s.b = add3(s.a, v3(0.012f * (float)(variant - 1) * len, std::sin(th) * len, std::cos(th) * len));
    /* the view: from above, a little from the front (a point at height h shows h * 0.5 further up) */
    const V3 rd = norm3({0.0f, -0.1f, -1.0f});   /* (SOLARIUM: seen more from above, so a lever down shows too) */
    const float ZT = 24.0f;
    const V3 Ldir = norm3({-0.4f, -0.5f, 1.25f});      /* (the shadows: from the key light, its broad box higher up) */
    tgRows(SH, [&](int y) {
        for (int x = 0; x < SW; ++x) {
            float accR = 0, accG = 0, accB = 0, cov = 0, shA = 0;
            for (int sy = 0; sy < 2; ++sy)
                for (int sx = 0; sx < 2; ++sx) {
                    float px = ((float)x + 0.25f + 0.5f * (float)sx) / sc - WU * 0.5f;
                    float py = ((float)y + 0.25f + 0.5f * (float)sy) / sc - HU * 0.5f + 5.0f;
                    /* the ray: through the panel point (px, py) at z = 0, from above it along rd */
                    V3 ro = v3(px, py + rd.y / rd.z * ZT, ZT);
                    float t = 0.0f;
                    int id = 0;
                    bool hit = false;
                    /* (quickly past what is far from the switch) */
                    if (len2(px, py) > 26.0f) {
                        continue;
                    }
                    for (int i = 0; i < 90; ++i) {
                        V3 p = add3(ro, mul3(rd, t));
                        if (p.z < -0.01f)
                            break;
                        float d = tgMap(s, p, id);
                        if (d < 0.004f) {
                            hit = true;
                            break;
                        }
                        t += d * 0.9f;
                        if (t > 60.0f)
                            break;
                    }
                    if (!hit) {
                        /* the panel: the switch's shadow on it, soft, darker close to the washer */
                        V3 pp = v3(px, py, 0.0f);
                        float sh = 1.0f - tgShadow(s, add3(pp, v3(0, 0, 0.02f)), Ldir);
                        float ao = std::exp(-std::max(0.0f, len2(px, py) - 7.7f) * 1.1f) * 0.25f;
                        shA += clamp01(sh * 0.55f + ao);
                        continue;
                    }
                    V3 p = add3(ro, mul3(rd, t));
                    V3 n = tgNormal(s, p);
                    V3 v = mul3(rd, -1.0f);
                    V3 r = sub3(rd, mul3(n, 2.0f * dot3(rd, n)));
                    float cosv = clamp01(dot3(n, v));
                    /* the materials: polished chrome (lever), bright nickel (nut), satin (bushing, washer) */
                    float rough = id == 4 ? 0.04f : (id == 2 ? 0.18f : (id == 3 ? 0.35f : 0.5f));
                    V3 base = id == 4 ? v3(0.92f, 0.91f, 0.90f) : (id == 2 ? v3(0.86f, 0.85f, 0.83f) : v3(0.78f, 0.77f, 0.75f));
                    /* (the lever, round and polished, catches the room all round it: what would mirror the panel
                     * right below it mirrors the walls and windows instead - as a chrome bat always looks lit) */
                    V3 rl = r;
                    if (id == 4 && rl.z < 0.0f)
                        rl = norm3({rl.x, rl.y, -rl.z * 0.3f});
                    V3 env = tgEnv(s, rl);
                    /* (rougher metal: the room blurred - a few reflections around the mirror direction) */
                    if (rough > 0.1f) {
                        V3 e2 = tgEnv(s, norm3(add3(rl, v3(rough, 0, 0)))), e3 = tgEnv(s, norm3(add3(rl, v3(-rough, 0, 0)))),
                           e4 = tgEnv(s, norm3(add3(rl, v3(0, rough, 0)))), e5 = tgEnv(s, norm3(add3(rl, v3(0, -rough, rough))));
                        env = mul3(add3(add3(env, e2), add3(add3(e3, e4), e5)), 0.2f);
                    }
                    float fres = 0.6f + 0.4f * std::pow(1.0f - cosv, 5.0f);
                    float shadow = 0.35f + 0.65f * tgShadow(s, add3(p, mul3(n, 0.05f)), Ldir);
                    float diff = clamp01(dot3(n, Ldir)) * shadow;
                    /* occlusion: deep in the nut's corners, in the threads, at the lever's foot */
                    float occ = clamp01(tgDist(s, add3(p, mul3(n, 0.6f))) / 0.6f);
                    occ = 0.45f + 0.55f * occ;
                    /* the threads' grime, the nut's wear; turning marks on the flat faces (fine rings) */
                    float grime = id == 3 ? 0.25f * (1.0f - occ) : 0.0f;
                    if ((id == 1 || id == 2) && n.z > 0.9f) {
                        float rr2 = len2(p.x, p.y);
                        float rings = 0.5f + 0.5f * std::sin(rr2 * 26.0f + 3.0f * std::sin(rr2 * 2.3f + (float)variant));
                        env = mul3(env, 0.82f + 0.3f * rings);
                    }
                    V3 c = v3(base.x * (env.x * fres * (0.75f + 0.25f * shadow) + 0.12f * diff),
                              base.y * (env.y * fres * (0.75f + 0.25f * shadow) + 0.12f * diff),
                              base.z * (env.z * fres * (0.75f + 0.25f * shadow) + 0.12f * diff));
                    c = mul3(c, occ * (1.0f - grime));
                    /* tone: soft roll-off of the hottest highlights (the metal never clips flat white) */
                    auto tone = [](float u) { return u / (1.0f + 0.35f * u); };
                    accR += tone(c.x) * 1.18f;
                    accG += tone(c.y) * 1.18f;
                    accB += tone(c.z) * 1.18f;
                    cov += 1.0f;
                }
            float covA = cov / 4.0f, sa = shA / 4.0f;
            if (cov > 0.0f) {
                float a = covA + sa * (1.0f - covA), k = a > 0.0f ? covA / a : 0.0f;
                put(bd, x, y, accR / cov * k, accG / cov * k, accB / cov * k, a);
            } else if (sa > 0.003f)
                put(bd, x, y, 0.06f, 0.045f, 0.02f, sa);
        }
    });
    return img;
}
} // namespace tg


/* ------------------------------------------------------------------------------- the knob --- */
static constexpr float A0 = -2.36f, A1 = 2.36f;      /* a pot's travel: 270 degrees */

struct KG {
    juce::Point<float> c;
    float rs, rk;                                      /* the skirt's radius, the flat top's */
};
static KG kgeo(juce::Rectangle<float> r)
{
    const float d = juce::jmin(r.getWidth(), r.getHeight());
    return {r.getCentre().translated(-d * 0.02f, -d * 0.03f), d * 0.40f, d * 0.31f};
}

static uint32_t hash2(int x, int y, uint32_t s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2654435761u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static float h01(int x, int y, uint32_t s) { return (float)(hash2(x, y, s) & 0xffff) / 65535.0f; }

void drawKnob(juce::Graphics &g, juce::Rectangle<float> r, int seed, float fx, float fy)
{
    using namespace juce;
    const KG G = kgeo(r);
    Random rnd(seed * 7919 + 3);
    /* the shadow it throws on the panel (down and right, away from the lamp; inside its own box) */
    {
        auto c = G.c.translated(G.rs * 0.10f, G.rs * 0.16f);
        ColourGradient sh(Colours::black.withAlpha(0.62f), c.x, c.y, Colours::black.withAlpha(0.0f), c.x + G.rs * 1.22f, c.y, true);
        sh.addColour(0.72, Colours::black.withAlpha(0.32f));
        g.setGradientFill(sh);
        g.fillEllipse(Rectangle<float>(G.rs * 2.44f, G.rs * 2.44f).withCentre(c));
    }
    const float dens = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int n = jmax(8, (int)std::ceil(G.rs * 2.0f * dens));
    const float lx = (fx - 0.02f) / 0.75f, ly = (fy - 0.40f) / 1.1f;
    const float L = 0.35f + 0.65f * std::exp(-(lx * lx + ly * ly));   /* the lamp's strength here */
    const float dir = std::atan2(-0.6f + (0.40f - fy) * 0.35f, -1.0f);  /* toward the lamp */
    const float tint = (rnd.nextFloat() - 0.5f) * 0.03f;                 /* each its own black */
    const float used = 0.1f + 0.9f * std::pow(rnd.nextFloat(), 1.5f);
    const uint32_t sd = (uint32_t)seed;
    const int teeth = 24;
    Image im = swtd::picture(Image::ARGB, n, n, true);
    {
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        const float px = 2.0f * G.rs / (float)n;
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                float dx = ((float)x + 0.5f) * px - G.rs, dy = ((float)y + 0.5f) * px - G.rs;
                float d = std::sqrt(dx * dx + dy * dy);
                if (d > G.rs + px)
                    continue;
                float ang = std::atan2(dy, dx), cd = std::cos(ang - dir);
                float fine = h01(x, y, sd) - 0.5f;
                float v;
                if (d < G.rk) {                         /* the flat top: matte, the lamp a soft lift toward it */
                    float t = d / G.rk;
                    float lift = std::exp(-((dx / G.rk + 0.45f) * (dx / G.rk + 0.45f) + (dy / G.rk + 0.5f) * (dy / G.rk + 0.5f)) * 1.6f);
                    v = 0.085f + tint + L * (0.07f * lift) + 0.025f * fine;
                    float bev = jlimit(0.0f, 1.0f, (t - 0.9f) / 0.1f);   /* its rounded edge */
                    v += bev * (0.18f * jmax(0.0f, cd) * L - 0.06f);
                } else {                                /* the knurled skirt, sloping down and out */
                    float t = (d - G.rk) / (G.rs - G.rk);
                    float groove = std::pow(jmax(0.0f, std::cos((float)teeth * ang)), 6.0f);
                    float diffuse = 0.5f + 0.5f * cd;
                    float spec = std::pow(jmax(0.0f, cd), 4.0f) * std::sin(MathConstants<float>::pi * (0.15f + 0.7f * t));
                    v = 0.05f + tint + L * (0.10f * diffuse + 0.30f * spec) * (1.0f - 0.75f * groove) - 0.05f * groove
                        - 0.06f * (1.0f - diffuse) + 0.02f * fine;
                    if (t < 0.12f)                     /* the step down from the top: a dark seam */
                        v -= 0.05f * (1.0f - t / 0.12f);
                }
                if (h01(x + 7919, y, sd) > 0.997f - 0.003f * (1.0f - used))   /* a speck of dust */
                    v += 0.25f;
                float edge = jlimit(0.0f, 1.0f, (G.rs - d) / px + 0.5f);
                Colour c = Colour::fromFloatRGBA(jlimit(0.0f, 1.0f, v), jlimit(0.0f, 1.0f, v * 1.01f), jlimit(0.0f, 1.0f, v * 1.04f), edge);
                bd.setPixelColour(x, y, c);
            }
    }
    g.setOpacity(1.0f);
    g.drawImage(im, Rectangle<float>(G.rs * 2.0f, G.rs * 2.0f).withCentre(G.c), RectanglePlacement::stretchToFit);
    /* a thumb's shine on the top, where it is turned */
    auto p = G.c.getPointOnCircumference(G.rk * 0.4f, rnd.nextFloat() * 6.283f);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.07f * used), p.x, p.y, Colours::white.withAlpha(0.0f), p.x + G.rk * 0.7f, p.y, true));
    g.fillEllipse(Rectangle<float>(G.rk * 1.4f, G.rk * 1.4f).withCentre(p));
}

void drawKnobPointer(juce::Graphics &g, juce::Rectangle<float> r, float pos, int seed)
{
    using namespace juce;
    const KG G = kgeo(r);
    Random rnd(seed * 31 + 9);
    const float a = A0 + (A1 - A0) * jlimit(0.0f, 1.0f, pos);
    const float w = G.rs * (0.15f + 0.02f * rnd.nextFloat());
    auto p0 = G.c.getPointOnCircumference(G.rk * 0.12f, a), p1 = G.c.getPointOnCircumference(G.rs * 0.97f, a);
    Path line;
    line.startNewSubPath(p0);
    line.lineTo(p1);
    PathStrokeType st(w, PathStrokeType::mitered, PathStrokeType::butt);
    g.setColour(Colours::black.withAlpha(0.45f));
    g.strokePath(line, st, AffineTransform::translation(w * 0.12f, w * 0.18f));
    const Colour cream = Colour(0xfff0eee6).withMultipliedBrightness(0.9f + 0.1f * rnd.nextFloat());
    g.setColour(cream);
    g.strokePath(line, st);
    /* the part down the skirt a touch darker (it slopes away from the lamp) */
    Path down;
    down.startNewSubPath(G.c.getPointOnCircumference(G.rk * 1.02f, a));
    down.lineTo(p1);
    g.setColour(Colours::black.withAlpha(0.18f));
    g.strokePath(down, st);
}

/* ---------------------------------------------------------------------------------- toggle --- */
void drawToggle(juce::Graphics &g, juce::Rectangle<float> r, bool up)
{
    using namespace juce;
    const float u = jmin(r.getWidth() / 17.0f, r.getHeight() / 28.0f);
    const Point<float> c = r.getCentre().translated(0.0f, -r.getHeight() * 0.07f);
    const float sc = u * jlimit(1.0f, 8.0f, (float)g.getInternalContext().getPhysicalPixelScaleFactor());
    const int variant = (int)(((uint32)(c.x * 13.0f) ^ (uint32)(c.y * 7.0f)) % 3u);
    const int q = jmax(1, (int)std::lround(sc * 256.0f));
    const String key = String(q) + "/" + String(up ? 0 : 1) + "/" + String(variant);
    auto &cache = get().toggles;
    auto it = cache.find(key);
    if (it == cache.end())
        it = cache.emplace(key, tg::renderToggle((float)q / 256.0f, up ? 0 : 1, 2, variant, col::panel)).first;
    Graphics::ScopedSaveState st(g);
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.drawImage(it->second, Rectangle<float>(c.x - 20.0f * u, c.y - 22.0f * u, 40.0f * u, 54.0f * u));
}

/* ----------------------------------------------------------------------------------- fader --- */
void drawFader(juce::Graphics &g, juce::Rectangle<float> r, float pos, int seed)
{
    using namespace juce;
    Random rnd((int64)seed * 104729 + 17);
    const float cx = r.getCentreX(), capH = jmin(15.0f, r.getHeight() * 0.18f), capW = jmin(r.getWidth() * 0.7f, 20.0f);
    const float y0 = r.getY() + capH * 0.5f, y1 = r.getBottom() - capH * 0.5f;
    auto slot = Rectangle<float>(4.2f, y1 - y0 + 8.0f).withCentre({cx, (y0 + y1) * 0.5f});
    g.setColour(Colour(0xff040506));
    g.fillRoundedRectangle(slot, 2.0f);
    g.setColour(Colours::white.withAlpha(0.10f));
    g.drawLine(slot.getX(), slot.getBottom() + 0.4f, slot.getRight(), slot.getBottom() + 0.4f, 0.8f);
    const float y = y1 - (y1 - y0) * jlimit(0.0f, 1.0f, pos);
    auto cap = Rectangle<float>(capW, capH).withCentre({cx + (rnd.nextFloat() - 0.5f) * 0.6f, y});
    g.setColour(Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(cap.translated(capW * 0.12f, capH * 0.3f).expanded(1.0f), 2.5f);
    const Colour pl = Colour(0xff17191b).withMultipliedBrightness(0.9f + 0.25f * rnd.nextFloat());
    g.setGradientFill(ColourGradient(pl.brighter(0.7f), cap.getX(), cap.getY(), pl.darker(0.4f), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle(cap, 2.5f);
    for (int k = 1; k < 5; k++) {
        float yy = cap.getY() + cap.getHeight() * (float)k / 5.0f;
        g.setColour(Colours::black.withAlpha(0.5f));
        g.drawLine(cap.getX() + 2.0f, yy, cap.getRight() - 2.0f, yy, 0.8f);
        g.setColour(Colours::white.withAlpha(0.07f));
        g.drawLine(cap.getX() + 2.0f, yy + 0.7f, cap.getRight() - 2.0f, yy + 0.7f, 0.5f);
    }
    g.setColour(col::legend.withAlpha(0.9f));
    g.fillRect(Rectangle<float>(capW - 4.0f, 1.6f).withCentre(cap.getCentre()));
    g.setColour(Colours::white.withAlpha(0.18f));
    g.drawLine(cap.getX() + 2.5f, cap.getY() + 0.6f, cap.getRight() - 2.5f, cap.getY() + 0.6f, 0.9f);
}

/* ------------------------------------------------------------------------------------ jack --- */
void drawJack(juce::Graphics &g, juce::Point<float> c, float rr, int seed)
{
    using namespace juce;
    Random rnd(seed * 613 + 1);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.5f), c.x + rr * 0.15f, c.y + rr * 0.25f, Colours::black.withAlpha(0.0f), c.x + rr * 1.45f, c.y, true));
    g.fillEllipse(Rectangle<float>(rr * 2.9f, rr * 2.9f).withCentre(c.translated(rr * 0.15f, rr * 0.25f)));
    /* the knurled nickel nut */
    const float rot = rnd.nextFloat() * 6.283f;
    Path knurl;
    const int teeth = 22;
    for (int i = 0; i <= teeth * 2; i++) {
        float a = rot + (float)i / (float)(teeth * 2) * 6.2832f, rad = rr * (i % 2 ? 0.95f : 1.0f);
        auto q = c.getPointOnCircumference(rad, a);
        i ? knurl.lineTo(q) : knurl.startNewSubPath(q);
    }
    knurl.closeSubPath();
    const Colour ni = Colour(0xffc9c8c2).withMultipliedBrightness(0.92f + 0.12f * rnd.nextFloat());
    ColourGradient ng(ni.brighter(0.35f), c.x - rr * 0.6f, c.y - rr * 0.7f, ni.darker(0.9f), c.x + rr * 0.8f, c.y + rr * 0.8f, false);
    g.setGradientFill(ng);
    g.fillPath(knurl);
    g.setColour(Colours::black.withAlpha(0.35f));
    g.strokePath(knurl, PathStrokeType(rr * 0.05f));
    /* the flat face and the sleeve */
    g.setGradientFill(ColourGradient(ni.brighter(0.15f), c.x - rr * 0.4f, c.y - rr * 0.5f, ni.darker(0.6f), c.x + rr * 0.6f, c.y + rr * 0.6f, false));
    g.fillEllipse(Rectangle<float>(rr * 1.45f, rr * 1.45f).withCentre(c));
    g.setColour(Colour(0xff050505));
    g.fillEllipse(Rectangle<float>(rr * 0.98f, rr * 0.98f).withCentre(c));
    g.setColour(Colours::white.withAlpha(0.12f));
    g.drawEllipse(Rectangle<float>(rr * 0.98f, rr * 0.98f).withCentre(c.translated(0.0f, rr * 0.05f)), rr * 0.06f);
    g.setColour(Colour(0xff1b1b1b));
    g.fillEllipse(Rectangle<float>(rr * 0.42f, rr * 0.42f).withCentre(c.translated(rr * 0.05f, rr * 0.07f)));
}

/* ----------------------------------------------------------------------------- push button --- */
void drawPushButton(juce::Graphics &g, juce::Point<float> c, float rr, bool lit, bool down, int seed)
{
    using namespace juce;
    Random rnd(seed * 97 + 5);
    if (lit) {                                         /* the ring lit from inside, its glow on the panel */
        ColourGradient gl(col::cyan.withAlpha(0.55f), c.x, c.y, col::cyan.withAlpha(0.0f), c.x + rr * 2.2f, c.y, true);
        gl.addColour(0.45, col::cyan.withAlpha(0.22f));
        g.setGradientFill(gl);
        g.fillEllipse(Rectangle<float>(rr * 4.4f, rr * 4.4f).withCentre(c));
    }
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillEllipse(Rectangle<float>(rr * 2.5f, rr * 2.5f).withCentre(c.translated(rr * 0.12f, rr * 0.22f)));
    g.setGradientFill(ColourGradient(Colour(0xff5d6064), c.x - rr, c.y - rr, Colour(0xff151618), c.x + rr, c.y + rr, false));
    g.fillEllipse(Rectangle<float>(rr * 2.3f, rr * 2.3f).withCentre(c));   /* the bezel */
    if (lit) {
        g.setColour(col::cyan.interpolatedWith(Colours::white, 0.45f));
        g.drawEllipse(Rectangle<float>(rr * 2.06f, rr * 2.06f).withCentre(c), rr * 0.16f);
    }
    auto cap = Rectangle<float>(rr * 1.8f, rr * 1.8f).withCentre(c.translated(0.0f, down ? rr * 0.08f : 0.0f));
    const Colour k = Colour(0xff121315).withMultipliedBrightness(0.9f + 0.3f * rnd.nextFloat());
    g.setGradientFill(ColourGradient(k.brighter(down ? 0.4f : 0.9f), cap.getX(), cap.getY(), k.darker(0.4f), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse(cap);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.12f), cap.getX() + rr * 0.5f, cap.getY() + rr * 0.45f, Colours::white.withAlpha(0.0f),
                                     cap.getX() + rr * 1.3f, cap.getY() + rr * 1.1f, true));
    g.fillEllipse(cap.reduced(rr * 0.15f));
}

/* ------------------------------------------------------------------------------------- LED --- */
void drawLed(juce::Graphics &g, juce::Point<float> c, float s, float level)
{
    using namespace juce;
    level = jlimit(0.0f, 1.0f, level);
    const float rr = s * 0.5f;
    if (level > 0.02f) {
        g.setGradientFill(ColourGradient(col::cyan.withAlpha(0.62f * level), c.x, c.y, Colours::transparentBlack, c.x + s * 2.4f, c.y, true));
        g.fillEllipse(Rectangle<float>(s * 4.8f, s * 4.8f).withCentre(c));
    }
    g.setColour(Colours::black.withAlpha(0.75f));
    g.fillEllipse(Rectangle<float>(rr * 2.5f, rr * 2.5f).withCentre(c.translated(0.2f, 0.5f)));
    ColourGradient cg(Colour(0xff12333b).interpolatedWith(Colour(0xffe2fdff), level), c.x - rr * 0.3f, c.y - rr * 0.35f,
                      Colour(0xff061317).interpolatedWith(Colour(0xff14b8d8), level), c.x + rr, c.y + rr, true);
    g.setGradientFill(cg);
    g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c));
    g.setColour(Colours::white.withAlpha(0.35f + 0.3f * level));
    g.fillEllipse(Rectangle<float>(rr * 0.6f, rr * 0.45f).withCentre(c.translated(-rr * 0.32f, -rr * 0.38f)));
}

/* ---------------------------------------------------------------------------- touch plates --- */
void drawTouchPlate(juce::Graphics &g, juce::Point<float> c, float rr, bool pressed, int seed)
{
    using namespace juce;
    Random rnd(seed * 211 + 7);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.6f), c.x + rr * 0.1f, c.y + rr * 0.2f, Colours::black.withAlpha(0.0f), c.x + rr * 1.3f, c.y, true));
    g.fillEllipse(Rectangle<float>(rr * 2.6f, rr * 2.6f).withCentre(c.translated(rr * 0.1f, rr * 0.2f)));
    auto disc = Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c);
    const Colour st = Colour(0xff9ea1a4).withMultipliedBrightness((pressed ? 0.85f : 1.0f) * (0.95f + 0.1f * rnd.nextFloat()));
    g.setGradientFill(ColourGradient(st.brighter(0.3f), disc.getX(), disc.getY(), st.darker(0.8f), disc.getRight(), disc.getBottom(), false));
    g.fillEllipse(disc);
    {   /* spun: fine concentric lines, the lamp caught in them as a soft bow-tie */
        Graphics::ScopedSaveState s(g);
        Path clip;
        clip.addEllipse(disc);
        g.reduceClipRegion(clip);
        for (float k = rr * 0.08f; k < rr; k += 0.55f) {
            g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.025f + 0.03f * rnd.nextFloat()));
            g.drawEllipse(Rectangle<float>(k * 2.0f, k * 2.0f).withCentre(c), 0.4f);
        }
        const float a = -2.3f;
        for (float side : {0.0f, 3.1416f}) {
            Path wedge;
            wedge.startNewSubPath(c);
            wedge.addCentredArc(c.x, c.y, rr, rr, 0.0f, a + side - 0.35f, a + side + 0.35f);
            wedge.closeSubPath();
            g.setGradientFill(ColourGradient(Colours::white.withAlpha(side > 0 ? 0.05f : 0.22f), c.x, c.y, Colours::white.withAlpha(0.0f),
                                             c.getPointOnCircumference(rr, a + side).x, c.getPointOnCircumference(rr, a + side).y, false));
            g.fillPath(wedge);
        }
        for (int i = 0, n = 2 + rnd.nextInt(4); i < n; i++) {   /* fingerprints, a faint film */
            auto p = c.getPointOnCircumference(rr * 0.5f * rnd.nextFloat(), rnd.nextFloat() * 6.28f);
            g.setGradientFill(ColourGradient(Colour(0xffd8d2c8).withAlpha(0.06f), p.x, p.y, Colour(0xffd8d2c8).withAlpha(0.0f), p.x + rr * 0.45f, p.y, true));
            g.fillEllipse(Rectangle<float>(rr * 0.9f, rr * 0.7f).withCentre(p));
        }
    }
    g.setColour(Colours::white.withAlpha(0.35f));       /* the bevel's lit edge, its far side dark */
    g.drawEllipse(disc.reduced(0.6f), 0.9f);
    Path far;
    far.addCentredArc(c.x, c.y, rr - 0.6f, rr - 0.6f, 0.0f, 0.6f, 2.6f, true);
    g.setColour(Colours::black.withAlpha(0.45f));
    g.strokePath(far, PathStrokeType(1.2f));
}

void drawGrille(juce::Graphics &g, juce::Rectangle<float> r, float glow)
{
    using namespace juce;
    glow = jlimit(0.0f, 1.0f, glow);
    const auto c = r.getCentre();
    if (glow > 0.01f) {                                 /* the light spilling out over the panel (inside r) */
        ColourGradient gl(col::cyan.withAlpha(0.35f * glow), c.x, c.y, col::cyan.withAlpha(0.0f), c.x + r.getWidth() * 0.5f, c.y, true);
        g.setGradientFill(gl);
        g.fillEllipse(r);
    }
    const float pitch = 4.0f, hr = 0.95f;
    for (int iy = -3; iy <= 3; iy++)
        for (int ix = -1; ix <= 1; ix++) {
            auto p = c.translated((float)ix * pitch + (iy % 2 ? pitch * 0.5f : 0.0f), (float)iy * pitch * 0.87f);
            if ((iy % 2) && ix == 1)
                continue;
            g.setColour(Colour(0xff020304));
            g.fillEllipse(Rectangle<float>(hr * 2.0f, hr * 2.0f).withCentre(p));
            if (glow > 0.01f) {
                g.setColour(col::cyan.interpolatedWith(Colours::white, 0.5f * glow).withAlpha(glow));
                g.fillEllipse(Rectangle<float>(hr * 1.7f, hr * 1.7f).withCentre(p));
            }
        }
}

/* ------------------------------------------------------------------- the window and its tubes --- */
/* three glass tubes leaning as the logo's stripes (///), each held by a steel clamp at both ends */
static juce::Line<float> tubeLine(juce::Rectangle<float> r, int k)
{
    const float lean = r.getWidth() * 0.16f, cx = r.getX() + r.getWidth() * (0.30f + 0.20f * (float)k);
    const float y0 = r.getY() + r.getHeight() * 0.17f, y1 = r.getBottom() - r.getHeight() * 0.17f;
    return {cx + lean * 0.5f, y0, cx - lean * 0.5f, y1};
}

void drawTubeWindow(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    const float rad = r.getWidth() * 0.16f;
    /* the black rubber gasket round the window, its top edge lit */
    auto gk = r.expanded(r.getWidth() * 0.05f);
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(gk.translated(1.5f, 2.5f).expanded(1.5f), rad * 1.25f);
    g.setGradientFill(ColourGradient(Colour(0xff2a2c2f), gk.getX(), gk.getY(), Colour(0xff0a0a0b), gk.getX(), gk.getBottom(), false));
    g.fillRoundedRectangle(gk, rad * 1.25f);
    g.setColour(Colours::white.withAlpha(0.16f));
    g.drawRoundedRectangle(gk.reduced(1.2f), rad * 1.2f, 1.0f);
    /* inside: dark, a back plate of dull metal */
    g.setGradientFill(ColourGradient(Colour(0xff24272b), r.getCentreX(), r.getY(), Colour(0xff0d0e10), r.getCentreX(), r.getBottom(), false));
    g.fillRoundedRectangle(r, rad);
    g.setColour(Colours::black.withAlpha(0.6f));
    g.drawRoundedRectangle(r.reduced(0.5f), rad, 2.5f);
    const float tw = r.getWidth() * 0.085f;
    for (int k = 0; k < 3; k++) {
        auto ln = tubeLine(r, k);
        Path tube;
        tube.startNewSubPath(ln.getStart());
        tube.lineTo(ln.getEnd());
        g.setColour(Colours::black.withAlpha(0.5f));    /* its shadow on the back plate */
        g.strokePath(tube, PathStrokeType(tw, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(3.0f, 4.0f));
        g.setColour(Colour(0x40d8e6ee));                /* the glass, cold */
        g.strokePath(tube, PathStrokeType(tw, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(Colour(0x30ffffff));
        g.strokePath(tube, PathStrokeType(tw * 0.28f, PathStrokeType::curved, PathStrokeType::rounded),
                     AffineTransform::translation(-tw * 0.22f, 0.0f));
        for (auto p : {ln.getStart(), ln.getEnd()}) {   /* the clamps: brushed steel collars */
            auto c = Rectangle<float>(tw * 1.5f, tw * 1.1f).withCentre(p);
            g.setGradientFill(ColourGradient(Colour(0xffd6dadf), c.getX(), c.getY(), Colour(0xff5c6168), c.getRight(), c.getBottom(), false));
            g.fillRoundedRectangle(c, tw * 0.2f);
            g.setColour(Colours::black.withAlpha(0.5f));
            g.drawRoundedRectangle(c, tw * 0.2f, 0.8f);
        }
    }
}

void drawTubeGlow(juce::Graphics &g, juce::Rectangle<float> r, float glow)
{
    using namespace juce;
    glow = jlimit(0.0f, 1.0f, glow);
    const float a = 0.30f + 0.70f * glow, tw = r.getWidth() * 0.085f;
    Graphics::ScopedSaveState s(g);
    Path win;
    win.addRoundedRectangle(r, r.getWidth() * 0.16f);
    g.reduceClipRegion(win);
    /* the light on the back plate */
    g.setGradientFill(ColourGradient(col::cyan.withAlpha(0.22f * a), r.getCentreX(), r.getCentreY(), col::cyan.withAlpha(0.0f), r.getRight(), r.getBottom(), true));
    g.fillRect(r);
    for (int k = 0; k < 3; k++) {
        auto ln = tubeLine(r, k);
        auto shrink = Line<float>(ln.getPointAlongLineProportionally(0.12f), ln.getPointAlongLineProportionally(0.88f));
        Path t;
        t.startNewSubPath(shrink.getStart());
        t.lineTo(shrink.getEnd());
        for (int i = 4; i >= 1; i--) {                  /* the glow in soft steps, the core nearly white */
            float w = tw * (0.35f + 0.55f * (float)i);
            g.setColour(col::cyan.withAlpha(0.10f * a));
            g.strokePath(t, PathStrokeType(w, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour(col::cyan.interpolatedWith(Colours::white, 0.55f).withAlpha(0.85f * a));
        g.strokePath(t, PathStrokeType(tw * 0.42f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(Colours::white.withAlpha(0.9f * a));
        g.strokePath(t, PathStrokeType(tw * 0.16f, PathStrokeType::curved, PathStrokeType::rounded));
    }
}

void drawOledGlass(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    Graphics::ScopedSaveState s(g);
    g.reduceClipRegion(r.toNearestInt());
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.09f), r.getX() + r.getWidth() * 0.25f, r.getY(), Colours::white.withAlpha(0.0f),
                                     r.getX() + r.getWidth() * 0.55f, r.getY() + r.getHeight() * 0.7f, false));
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.45f), r.getX(), r.getBottom(), Colours::black.withAlpha(0.0f), r.getX(), r.getBottom() - 8.0f, false));
    g.fillRect(r);
    g.setColour(Colours::black.withAlpha(0.6f));
    g.drawRect(r, 1.2f);
}

/* ---------------------------------------------------------------------------------- the card --- */
void drawCardSocket(juce::Graphics &g, juce::Rectangle<float> r, int card)
{
    using namespace juce;
    auto hdr = Rectangle<float>(r.getWidth() * 0.62f, r.getHeight() * 0.34f).withCentre({r.getCentreX(), r.getBottom() - r.getHeight() * 0.22f});
    g.setColour(Colours::black.withAlpha(0.5f));
    g.fillRect(hdr.translated(0.8f, 1.2f));
    g.setColour(Colour(0xff0c0c0d));
    g.fillRect(hdr);
    const float pw = hdr.getWidth() / 3.0f, ph = hdr.getHeight() / 2.0f;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 2; j++) {
            auto c = Point<float>(hdr.getX() + pw * ((float)i + 0.5f), hdr.getY() + ph * ((float)j + 0.5f));
            g.setColour(Colour(0xffb59a4a));
            g.fillEllipse(Rectangle<float>(pw * 0.38f, pw * 0.38f).withCentre(c));
        }
    if (card <= 0)
        return;
    /* the part, its legs into the outer pins of the top row, standing up from the panel */
    const float lx0 = hdr.getX() + pw * 0.5f, lx1 = hdr.getRight() - pw * 0.5f, ly = hdr.getY() + ph * 0.5f;
    const float top = r.getY() + r.getHeight() * 0.18f;
    Path legs;
    legs.startNewSubPath(lx0, ly);
    legs.lineTo(lx0, top + 3.0f);
    legs.lineTo(lx1, top + 3.0f);
    legs.lineTo(lx1, ly);
    g.setColour(Colours::black.withAlpha(0.4f));
    g.strokePath(legs, PathStrokeType(1.1f), AffineTransform::translation(1.2f, 1.6f));
    g.setColour(Colour(0xffcfcfca));
    g.strokePath(legs, PathStrokeType(1.0f));
    auto body = Rectangle<float>((lx1 - lx0) * 0.55f, r.getHeight() * 0.2f).withCentre({(lx0 + lx1) * 0.5f, top + 3.0f});
    switch (card) {
    case 1: case 2: case 6: {                           /* glass diodes: diode red-orange, germanium amber, zener clear red */
        Colour gl = card == 1 ? Colour(0xffd0441e) : card == 2 ? Colour(0xffc9902c) : Colour(0xffe2726a);
        g.setGradientFill(ColourGradient(gl.brighter(0.5f), body.getX(), body.getY(), gl.darker(0.6f), body.getX(), body.getBottom(), false));
        g.fillRoundedRectangle(body, body.getHeight() * 0.45f);
        g.setColour(Colours::black.withAlpha(0.85f));
        g.fillRect(body.withWidth(body.getWidth() * 0.16f).withX(body.getRight() - body.getWidth() * 0.3f));
        g.setColour(Colours::white.withAlpha(0.4f));
        g.drawLine(body.getX() + 2.0f, body.getY() + 1.2f, body.getRight() - 2.0f, body.getY() + 1.2f, 0.7f);
        break;
    }
    case 3: {                                           /* a ceramic capacitor: a yellow blob */
        auto b = body.withSizeKeepingCentre(body.getHeight() * 1.7f, body.getHeight() * 1.6f);
        g.setGradientFill(ColourGradient(Colour(0xfff2c94c), b.getX(), b.getY(), Colour(0xffa77a10), b.getRight(), b.getBottom(), false));
        g.fillEllipse(b);
        break;
    }
    case 4: {                                           /* an LED: a clear dome, lit cyan */
        auto b = body.withSizeKeepingCentre(body.getHeight() * 1.5f, body.getHeight() * 1.5f);
        g.setGradientFill(ColourGradient(col::cyan.withAlpha(0.5f), b.getCentreX(), b.getCentreY(), col::cyan.withAlpha(0.0f), b.getCentreX() + b.getWidth() * 1.4f, b.getCentreY(), true));
        g.fillEllipse(b.expanded(b.getWidth() * 1.2f));
        g.setColour(col::cyan.interpolatedWith(Colours::white, 0.5f));
        g.fillEllipse(b);
        break;
    }
    case 5: {                                           /* an LDR: an orange disc with its zigzag */
        auto b = body.withSizeKeepingCentre(body.getHeight() * 1.6f, body.getHeight() * 1.6f);
        g.setColour(Colour(0xffd88a3a));
        g.fillEllipse(b);
        Path z;
        for (int i = 0; i < 6; i++) {
            float x = b.getX() + b.getWidth() * (0.2f + 0.12f * (float)i), y = b.getCentreY() + (i % 2 ? 2.0f : -2.0f);
            i ? z.lineTo(x, y) : z.startNewSubPath(x, y);
        }
        g.setColour(Colour(0xff5a2a10));
        g.strokePath(z, PathStrokeType(0.8f));
        break;
    }
    default: break;
    }
}

/* ---------------------------------------------------------------------------------- the print --- */
void drawLegend(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float size, juce::Justification j, juce::Colour c)
{
    g.setColour(c);
    const float h = legendSize(size);
    g.setFont(font(Face::title, h).withExtraKerningFactor(0.04f));
    auto box = r.withSizeKeepingCentre(r.getWidth(), juce::jmax(r.getHeight(), h * 1.15f));
    g.drawFittedText(t, box.toNearestInt(), j, 1, 0.8f);
}

juce::Rectangle<float> legendBoxBounds(const juce::String &t, juce::Point<float> c, float size)
{
    const float h = legendSize(size);
    float w = textWidth(font(Face::title, h).withExtraKerningFactor(0.04f), t);
    return juce::Rectangle<float>(w + h * 0.7f, h * 1.35f).withCentre(c);
}

void drawLegendBox(juce::Graphics &g, const juce::String &t, juce::Point<float> c, float size)
{
    auto b = legendBoxBounds(t, c, size);
    g.setColour(col::legend.withAlpha(0.85f));
    g.drawRect(b, 1.0f);
    drawLegend(g, t, b, size);
}

void drawCheek(juce::Graphics &g, juce::Rectangle<float> r, bool left)
{
    using namespace juce;
    g.setGradientFill(ColourGradient(Colour(0xff2a2c2f), r.getX(), r.getY(), Colour(0xff0c0d0e), r.getRight(), r.getBottom(), false));
    g.fillRect(r);
    Random rnd(left ? 11 : 12);
    for (int i = 0; i < (int)(r.getWidth() * r.getHeight() * 0.05f); i++) {   /* a fine textured matte plastic */
        g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.03f + 0.04f * rnd.nextFloat()));
        g.fillRect(r.getX() + rnd.nextFloat() * r.getWidth(), r.getY() + rnd.nextFloat() * r.getHeight(), 0.8f, 0.8f);
    }
    /* the louvres: slats across, each a lit top edge over a deep shadow */
    const float x0 = r.getX() + r.getWidth() * 0.18f, x1 = r.getRight() - r.getWidth() * 0.18f;
    for (float y = r.getY() + 60.0f; y < r.getBottom() - 60.0f; y += 13.0f) {
        g.setColour(Colour(0xff030303));
        g.fillRect(Rectangle<float>(x0, y + 3.0f, x1 - x0, 6.0f));
        g.setGradientFill(ColourGradient(Colour(0xff505357), x0, y, Colour(0xff17181a), x0, y + 4.0f, false));
        g.fillRect(Rectangle<float>(x0, y, x1 - x0, 4.0f));
    }
    g.setColour(Colours::white.withAlpha(0.10f));       /* the edge toward the panel */
    g.drawLine(left ? r.getRight() - 0.5f : r.getX() + 0.5f, r.getY(), left ? r.getRight() - 0.5f : r.getX() + 0.5f, r.getBottom(), 1.0f);
}

void drawTrim(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    g.setColour(Colours::black.withAlpha(0.45f));
    g.fillRect(r.translated(0.0f, 1.5f));
    g.setGradientFill(ColourGradient(Colour(0xff3a3c3f), r.getX(), r.getY(), Colour(0xff060607), r.getX(), r.getBottom(), false));
    g.fillRect(r);
    g.setColour(Colours::white.withAlpha(0.22f));
    g.drawLine(r.getX(), r.getY() + 0.6f, r.getRight(), r.getY() + 0.6f, 0.8f);
}

void drawConduit(juce::Graphics &g, const juce::Path &p, float thick, float glow)
{
    using namespace juce;
    glow = jlimit(0.0f, 1.0f, glow);
    PathStrokeType st(thick, PathStrokeType::curved, PathStrokeType::rounded);
    g.setColour(Colours::black.withAlpha(0.35f));
    g.strokePath(p, st, AffineTransform::translation(thick * 0.25f, thick * 0.4f));
    for (int i = 3; i >= 1; i--) {                     /* its light on the steel around it */
        g.setColour(col::cyan.withAlpha(0.07f * glow));
        g.strokePath(p, PathStrokeType(thick * (1.0f + 0.7f * (float)i), PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour(Colour(0xffbfe9f2).withAlpha(0.35f));   /* the clear plastic */
    g.strokePath(p, st);
    g.setColour(col::cyan.interpolatedWith(Colours::white, 0.3f).withAlpha(0.25f + 0.65f * glow));
    g.strokePath(p, PathStrokeType(thick * 0.42f, PathStrokeType::curved, PathStrokeType::rounded));
    /* the ribs: short dark rings along it */
    PathFlatteningIterator it(p, {}, 0.5f);
    float acc = 0.0f;
    while (it.next()) {
        Line<float> seg(it.x1, it.y1, it.x2, it.y2);
        float len = seg.getLength();
        for (float t = 6.0f - acc; t < len; t += 6.0f) {
            auto q = seg.getPointAlongLine(t);
            auto n = Point<float>(-(seg.getEndY() - seg.getStartY()), seg.getEndX() - seg.getStartX()) / jmax(0.01f, len);
            g.setColour(Colour(0xff0f3640).withAlpha(0.35f));
            g.drawLine(Line<float>(q - n * thick * 0.5f, q + n * thick * 0.5f), 0.9f);
        }
        acc = std::fmod(acc + len, 6.0f);
    }
    g.setColour(Colours::white.withAlpha(0.35f));       /* the highlight along its top */
    g.strokePath(p, PathStrokeType(thick * 0.12f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(0.0f, -thick * 0.28f));
}

void drawCell(juce::Graphics &g, juce::Point<float> c, float rr, float thick, juce::Colour cl)
{
    using namespace juce;
    Path hex;
    for (int i = 0; i < 6; i++) {
        auto q = c.getPointOnCircumference(rr, MathConstants<float>::pi / 6.0f + (float)i * MathConstants<float>::pi / 3.0f);
        i ? hex.lineTo(q) : hex.startNewSubPath(q);
    }
    hex.closeSubPath();
    g.setColour(cl);
    g.strokePath(hex, PathStrokeType(thick, PathStrokeType::curved, PathStrokeType::rounded));
    /* the drone's two wings, a stroke for the body: a bee seen from above */
    for (float sx : {-1.0f, 1.0f}) {                    /* the wings, swept back */
        Graphics::ScopedSaveState s(g);
        auto wc = c.translated(sx * rr * 0.34f, -rr * 0.12f);
        g.addTransform(AffineTransform::rotation(sx * 0.45f, wc.x, wc.y));
        g.drawEllipse(Rectangle<float>(rr * 0.40f, rr * 0.62f).withCentre(wc), thick * 0.75f);
    }
    auto body = Rectangle<float>(rr * 0.30f, rr * 0.86f).withCentre(c.translated(0.0f, rr * 0.08f));
    g.fillRoundedRectangle(body, rr * 0.15f);
    g.fillEllipse(Rectangle<float>(rr * 0.24f, rr * 0.24f).withCentre({c.x, body.getY() - rr * 0.08f}));   /* the head */
}

void drawLogo(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour c)
{
    using namespace juce;
    struct Worn {                                       /* (after the letters: pin holes and rubbed feet) */
        Graphics &g;
        Rectangle<float> r;
        ~Worn()
        {
            Random rnd(77);
            for (int i = 0; i < 60; i++) {
                float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + r.getHeight() * (0.55f + 0.3f * rnd.nextFloat());
                g.setColour(Colour(0xff111214).withAlpha(0.5f + 0.4f * rnd.nextFloat()));
                g.fillEllipse(x, y, 0.5f + rnd.nextFloat() * 1.2f, 0.5f + rnd.nextFloat());
            }
        }
    } worn{g, r};
    const float h = r.getHeight();
    auto f = font(Face::logo, h * 0.72f).withExtraKerningFactor(0.06f);
    const float tw = textWidth(f, "DROHNE");
    const float cellR = h * 0.42f, total = tw + h * 0.25f + cellR * 2.0f;
    const float x0 = r.getCentreX() - total * 0.5f;
    g.setColour(c);
    g.setFont(f);
    g.drawText("DROHNE", Rectangle<float>(x0, r.getY(), tw + 4.0f, h), Justification::centredLeft, false);
    drawCell(g, {x0 + tw + h * 0.25f + cellR, r.getCentreY()}, cellR, jmax(1.2f, h * 0.06f), c);
}

juce::Rectangle<float> tapeBounds(const juce::String &t, juce::Point<float> c, float size)
{
    const float h = legendSize(size);
    float w = textWidth(font(Face::mono, h).withExtraKerningFactor(0.12f), t);
    return juce::Rectangle<float>(w + h * 1.1f, h * 1.55f).withCentre(c);
}

void drawTape(juce::Graphics &g, const juce::String &t, juce::Point<float> c, float size, bool red, int seed)
{
    using namespace juce;
    Random rnd(seed * 389 + 11);
    auto b = tapeBounds(t, c, size);
    Graphics::ScopedSaveState st(g);
    g.addTransform(AffineTransform::rotation((rnd.nextFloat() - 0.5f) * 0.03f, c.x, c.y).translated((rnd.nextFloat() - 0.5f) * 0.8f, 0.0f));
    g.setColour(Colours::black.withAlpha(0.35f));
    g.fillRect(b.translated(0.6f, 1.0f));
    const Colour tape = red ? Colour(0xffa3161c) : Colour(0xff121314);
    g.setGradientFill(ColourGradient(tape.brighter(0.25f), b.getX(), b.getY(), tape.darker(0.25f), b.getX(), b.getBottom(), false));
    g.fillRect(b);
    g.setColour(Colours::white.withAlpha(0.10f));      /* the plastic's sheen, a fine ridge along each edge */
    g.drawLine(b.getX(), b.getY() + 1.0f, b.getRight(), b.getY() + 1.0f, 0.6f);
    g.drawLine(b.getX(), b.getBottom() - 1.0f, b.getRight(), b.getBottom() - 1.0f, 0.6f);
    const float h = legendSize(size);
    auto f = font(Face::mono, h).withExtraKerningFactor(0.12f);
    g.setFont(f);
    g.setColour(Colours::black.withAlpha(0.45f));      /* the raised letters: a shadow, then the stretched white */
    g.drawText(t, b.translated(0.4f, 0.6f), Justification::centred, false);
    g.setColour(Colour(0xfff1f0ea).withAlpha(0.92f));
    g.drawText(t, b, Justification::centred, false);
}

void drawLoom(juce::Graphics &g, const juce::Path &p, int seed)
{
    using namespace juce;
    static const uint32 COL[] = {0xffd8262a, 0xfff2c21b, 0xff2f8f3a, 0xff2357c6, 0xfff07a16, 0xffe8e8e2, 0xff141414, 0xff8a3cc1};
    Random rnd(seed);
    g.setColour(Colours::black.withAlpha(0.35f));
    g.strokePath(p, PathStrokeType(12.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(2.5f, 4.0f));
    for (int i = 0; i < 8; i++) {                      /* eight wires, side by side, wandering a little */
        Path w;
        PathFlatteningIterator it(p, {}, 1.0f);
        float off = ((float)i - 3.5f) * 1.35f, ph = rnd.nextFloat() * 6.28f, along = 0.0f;
        bool first = true;
        while (it.next()) {
            Line<float> seg(it.x1, it.y1, it.x2, it.y2);
            float len = seg.getLength();
            if (len < 0.01f)
                continue;
            auto n = Point<float>(-(seg.getEndY() - seg.getStartY()), seg.getEndX() - seg.getStartX()) / len;
            for (float t = 0.0f; t <= len; t += 3.0f) {
                auto q = seg.getPointAlongLine(t) + n * (off + 0.7f * std::sin((along + t) * 0.06f + ph));
                first ? w.startNewSubPath(q) : w.lineTo(q);
                first = false;
            }
            along += len;
        }
        Colour c(COL[i]);
        g.setColour(c.darker(0.5f));
        g.strokePath(w, PathStrokeType(1.9f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(c);
        g.strokePath(w, PathStrokeType(1.3f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(Colours::white.withAlpha(0.25f));
        g.strokePath(w, PathStrokeType(0.4f), AffineTransform::translation(-0.3f, -0.4f));
    }
    PathFlatteningIterator it(p, {}, 1.0f);             /* black cable ties every so often */
    float acc = 30.0f;
    while (it.next()) {
        Line<float> seg(it.x1, it.y1, it.x2, it.y2);
        float len = seg.getLength();
        for (float t = 60.0f - acc; t < len; t += 60.0f + rnd.nextFloat() * 30.0f) {
            auto q = seg.getPointAlongLine(t);
            auto n = Point<float>(-(seg.getEndY() - seg.getStartY()), seg.getEndX() - seg.getStartX()) / jmax(0.01f, len);
            g.setColour(Colour(0xff0e0e0e));
            g.drawLine(Line<float>(q - n * 7.0f, q + n * 7.0f), 2.6f);
            g.setColour(Colours::white.withAlpha(0.18f));
            g.drawLine(Line<float>(q - n * 6.0f, q + n * 6.0f).withShortenedEnd(1.0f), 0.6f);
        }
        acc = std::fmod(acc + len, 60.0f);
    }
}

void drawHose(juce::Graphics &g, const juce::Path &p, float thick)
{
    using namespace juce;
    g.setColour(Colours::black.withAlpha(0.4f));
    g.strokePath(p, PathStrokeType(thick, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(thick * 0.25f, thick * 0.4f));
    g.setColour(Colour(0xff6b6f74));
    g.strokePath(p, PathStrokeType(thick, PathStrokeType::curved, PathStrokeType::rounded));
    PathFlatteningIterator it(p, {}, 0.5f);             /* the windings: bright ridges, dark gaps */
    float acc = 0.0f;
    while (it.next()) {
        Line<float> seg(it.x1, it.y1, it.x2, it.y2);
        float len = seg.getLength();
        if (len < 0.01f)
            continue;
        auto n = Point<float>(-(seg.getEndY() - seg.getStartY()), seg.getEndX() - seg.getStartX()) / len;
        auto d = (seg.getEnd() - seg.getStart()) / len;
        for (float t = 2.5f - acc; t < len; t += 2.5f) {
            auto q = seg.getPointAlongLine(t);
            g.setColour(Colour(0xffe3e6ea));
            g.drawLine(Line<float>(q - n * thick * 0.45f - d * 0.6f, q + n * thick * 0.45f + d * 0.6f), 1.0f);
            g.setColour(Colour(0xff1f2124));
            g.drawLine(Line<float>(q - n * thick * 0.45f + d * 0.9f, q + n * thick * 0.45f + d * 2.1f), 0.8f);
        }
        acc = std::fmod(acc + len, 2.5f);
    }
    g.setColour(Colours::white.withAlpha(0.25f));
    g.strokePath(p, PathStrokeType(thick * 0.15f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(0.0f, -thick * 0.25f));
}

void drawMesh(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    g.setColour(Colours::black.withAlpha(0.5f));
    g.fillRect(r.translated(1.5f, 2.5f));
    g.setColour(Colour(0xff15120a));
    g.fillRect(r);
    Graphics::ScopedSaveState s(g);
    g.reduceClipRegion(r.toNearestInt());
    for (float d = -r.getHeight(); d < r.getWidth(); d += 4.0f) {   /* brass wires, crossed */
        g.setColour(Colour(0xffb08d3c).withAlpha(0.9f));
        g.drawLine(r.getX() + d, r.getY(), r.getX() + d + r.getHeight(), r.getBottom(), 1.1f);
        g.setColour(Colour(0xff8a6a26).withAlpha(0.9f));
        g.drawLine(r.getX() + d + r.getHeight(), r.getY(), r.getX() + d, r.getBottom(), 1.1f);
    }
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.18f), r.getX(), r.getY(), Colours::black.withAlpha(0.25f), r.getRight(), r.getBottom(), false));
    g.fillRect(r);
    g.setColour(Colour(0xff6e5520));
    g.drawRect(r, 2.0f);
}

void drawLampKey(juce::Graphics &g, juce::Rectangle<float> r, bool lit, bool down, int seed)
{
    using namespace juce;
    Random rnd(seed * 733 + 3);
    const auto c = r.getCentre();
    const float s = jmin(r.getWidth(), r.getHeight()) * 0.52f;   /* the bezel's size (room left for the glow) */
    Graphics::ScopedSaveState st(g);
    g.addTransform(AffineTransform::rotation((rnd.nextFloat() - 0.5f) * 0.03f, c.x, c.y).translated((rnd.nextFloat() - 0.5f) * 0.6f, (rnd.nextFloat() - 0.5f) * 0.5f));
    if (lit) {
        ColourGradient gl(col::cyan.withAlpha(0.42f), c.x, c.y, col::cyan.withAlpha(0.0f), c.x + s * 0.95f, c.y, true);
        g.setGradientFill(gl);
        g.fillEllipse(Rectangle<float>(s * 1.9f, s * 1.9f).withCentre(c));
    }
    auto bez = Rectangle<float>(s, s).withCentre(c);
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(bez.translated(s * 0.06f, s * 0.1f), s * 0.12f);
    g.setGradientFill(ColourGradient(Colour(0xff3c3f43), bez.getX(), bez.getY(), Colour(0xff080809), bez.getRight(), bez.getBottom(), false));
    g.fillRoundedRectangle(bez, s * 0.12f);
    auto lens = bez.reduced(s * 0.13f).translated(0.0f, down ? s * 0.03f : 0.0f);
    if (lit) {                                         /* lit from inside: the middle nearly white, deeper at the rim */
        ColourGradient in(Colour(0xffeafcff), lens.getCentreX(), lens.getCentreY(), col::cyan.darker(0.35f), lens.getRight(), lens.getBottom(), true);
        in.addColour(0.45, col::cyan.interpolatedWith(Colours::white, 0.35f));
        g.setGradientFill(in);
    } else
        g.setGradientFill(ColourGradient(Colour(0xff3f5357), lens.getX(), lens.getY(), Colour(0xff142023), lens.getRight(), lens.getBottom(), false));
    g.fillRoundedRectangle(lens, s * 0.07f);
    for (float y = lens.getY() + 1.5f; y < lens.getBottom(); y += 1.6f) {   /* the frosted lens's fine ribs */
        g.setColour(Colours::white.withAlpha(lit ? 0.06f : 0.04f));
        g.drawLine(lens.getX() + 1.0f, y, lens.getRight() - 1.0f, y, 0.4f);
    }
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.22f), lens.getX(), lens.getY(), Colours::white.withAlpha(0.0f), lens.getX(), lens.getCentreY(), false));
    g.fillRoundedRectangle(lens.withHeight(lens.getHeight() * 0.45f), s * 0.07f);
    const float used = rnd.nextFloat();                /* its own wear: a thumb's shine, grime at its foot */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f + 0.06f * used), lens.getCentreX(), lens.getCentreY(), Colours::white.withAlpha(0.0f),
                                     lens.getCentreX() + lens.getWidth() * 0.4f, lens.getCentreY(), true));
    g.fillEllipse(lens.reduced(lens.getWidth() * 0.15f));
    g.setColour(Colours::black.withAlpha(0.25f * used));
    g.drawLine(bez.getX() + 2.0f, bez.getBottom() - 1.0f, bez.getRight() - 2.0f, bez.getBottom() - 1.0f, 1.2f);
}

void drawSeg7(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &text)
{
    using namespace juce;
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(r.expanded(4.0f).translated(1.0f, 2.0f), 4.0f);
    g.setGradientFill(ColourGradient(Colour(0xff2b2e32), r.getX(), r.getY() - 4.0f, Colour(0xff0a0b0c), r.getX(), r.getBottom() + 4.0f, false));
    g.fillRoundedRectangle(r.expanded(4.0f), 4.0f);
    g.setColour(Colour(0xff020607));
    g.fillRect(r);
    /* the segments: a-g, as unit polygons in a 1 x 2 cell */
    static const float SEG[7][4] = {{0.15f, 0.0f, 0.85f, 0.0f}, {1.0f, 0.1f, 1.0f, 0.9f}, {1.0f, 1.1f, 1.0f, 1.9f}, {0.15f, 2.0f, 0.85f, 2.0f},
                                    {0.0f, 1.1f, 0.0f, 1.9f},   {0.0f, 0.1f, 0.0f, 0.9f}, {0.15f, 1.0f, 0.85f, 1.0f}};
    auto mask = [](juce_wchar ch) -> int {
        switch (ch) {
        case '0': return 0x3f; case '1': return 0x06; case '2': return 0x5b; case '3': return 0x4f; case '4': return 0x66;
        case '5': return 0x6d; case '6': return 0x7d; case '7': return 0x07; case '8': return 0x7f; case '9': return 0x6f;
        case 'P': return 0x73; case 'U': return 0x3e; case 'A': return 0x77; case 'b': return 0x7c; case 'C': return 0x39;
        case 'd': return 0x5e; case 'E': return 0x79; case 'F': return 0x71; case '-': return 0x40; default: return 0;
        }
    };
    const int n = jmax(1, text.length());
    const float cw = r.getWidth() / (float)n, dh = r.getHeight() * 0.72f, dw = dh * 0.5f, th = dh * 0.11f;
    for (int i = 0; i < n; i++) {
        int m = mask(text[i]);
        float ox = r.getX() + cw * ((float)i + 0.5f) - dw * 0.5f, oy = r.getCentreY() - dh * 0.5f;
        for (int k = 0; k < 7; k++) {
            Path seg;
            const float *q = SEG[k];
            Point<float> a(ox + q[0] * dw + q[1] * dw * -0.06f, oy + q[1] * dh * 0.5f), b(ox + q[2] * dw + q[3] * dw * -0.06f, oy + q[3] * dh * 0.5f);
            seg.startNewSubPath(a);
            seg.lineTo(b);
            bool on = (m >> k) & 1;
            if (on) {
                for (int L = 3; L >= 1; L--) {           /* the analog glow: soft layers, round ends */
                    g.setColour(col::cyan.withAlpha(0.09f));
                    g.strokePath(seg, PathStrokeType(th * (1.0f + 1.1f * (float)L), PathStrokeType::curved, PathStrokeType::rounded));
                }
                g.setColour(col::cyan.interpolatedWith(Colours::white, 0.25f));
                g.strokePath(seg, PathStrokeType(th, PathStrokeType::curved, PathStrokeType::rounded));
                g.setColour(Colours::white.withAlpha(0.75f));
                g.strokePath(seg, PathStrokeType(th * 0.35f, PathStrokeType::curved, PathStrokeType::rounded));
            } else {
                g.setColour(col::cyan.withAlpha(0.07f));  /* the dark segments shimmer through */
                g.strokePath(seg, PathStrokeType(th, PathStrokeType::curved, PathStrokeType::rounded));
            }
        }
    }
    drawOledGlass(g, r);
}

void drawSticker(juce::Graphics &g, juce::Rectangle<float> r, int seed)
{
    using namespace juce;
    Random rnd(seed);
    const auto c = r.getCentre();
    Graphics::ScopedSaveState st(g);
    g.addTransform(AffineTransform::rotation(-0.012f, c.x, c.y));
    g.setColour(Colours::black.withAlpha(0.28f));       /* its thin shadow, more under the lifting corner */
    g.fillRoundedRectangle(r.translated(0.6f, 1.0f), 3.0f);
    Path lift;
    lift.addTriangle(r.getRight() - 14.0f, r.getBottom(), r.getRight(), r.getBottom(), r.getRight(), r.getBottom() - 10.0f);
    g.setColour(Colours::black.withAlpha(0.35f));
    g.fillPath(lift, AffineTransform::translation(1.5f, 2.5f));
    g.setGradientFill(ColourGradient(Colour(0xff17181a), r.getX(), r.getY(), Colour(0xff0d0e0f), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(Colours::white.withAlpha(0.22f));       /* the cut edge catches the lamp */
    g.drawRoundedRectangle(r.reduced(0.4f), 3.0f, 0.7f);
    g.setGradientFill(ColourGradient(Colour(0xff4a4d52), r.getRight() - 14.0f, r.getBottom(), Colour(0xff222326), r.getRight(), r.getBottom() - 10.0f, false));
    g.fillPath(lift);                                   /* the lifted corner, its underside lighter */
    for (int i = 0; i < 10; i++) {                      /* dust caught at its rim */
        auto p = Point<float>(r.getX() + rnd.nextFloat() * r.getWidth(), rnd.nextBool() ? r.getY() : r.getBottom());
        g.setColour(Colour(0xffd8d6cf).withAlpha(0.3f + 0.3f * rnd.nextFloat()));
        g.fillEllipse(p.x, p.y - 0.5f, 0.9f, 0.9f);
    }
}

} // namespace drui
