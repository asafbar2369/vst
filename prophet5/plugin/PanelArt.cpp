// SPDX-License-Identifier: AGPL-3.0-only
#include "PanelArt.h"
#include "P5Assets.h"

using namespace juce;

namespace panel {

constexpr float r1 = Y (339), r2 = Y (435.3f), r3 = Y (531.5f); // the three rows
constexpr int tune = kNumKnobs, volume = kNumKnobs + 1;
constexpr auto S = Scale::zeroToTen, C = Scale::centreZero;

const KnobPlace kKnobPlaces[26] = {
    { 0, X (1322.2f), r1, S, false }, { 1, X (1407.1f), r1, S, false }, { 2, X (1407.8f), r2, S, false }, { 3, X (1324.3f), r3, C, false },
    { 4, X (1670), r1, S, false }, { 5, X (1861.4f), r1, S, false },
    { 6, X (1670), r2, S, false }, { 7, X (1754.1f), r2, S, false }, { 8, X (1994), r2, S, false }, { 23, X (1670), r3, S, false },
    { 9, X (2029.8f), r1, S, false }, { 10, X (2112.8f), r1, S, false }, { 11, X (2196.3f), r1, S, false },
    { 12, X (2319.4f), r1, S, false }, { 13, X (2403.6f), r1, S, false }, { 14, X (2487.6f), r1, S, false },
    { 15, X (2319.4f), r2, S, false }, { 16, X (2403.6f), r2, S, false }, { 17, X (2487.6f), r2, S, false }, { 18, X (2572.6f), r2, S, false },
    { 19, X (2693), r2, S, false }, { 20, X (2777.5f), r2, S, false }, { 21, X (2861), r2, S, false }, { 22, X (2944.5f), r2, S, false },
    { tune, X (2692.5f), r1, C, true }, { volume, X (2818.7f), r3, S, true },
};
const SwitchPlace kSwitchPlaces[37] = {
    { "swPmodFreqA", X (1478.5f), r1, Cap::black }, { "swPmodPwA", X (1525.5f), r1, Cap::black }, { "swPmodFilt", X (1573.5f), r1, Cap::black },
    { "swLfoSaw", X (1478.5f), r2, Cap::black }, { "swLfoTri", X (1525.5f), r2, Cap::black }, { "swLfoSqr", X (1573.5f), r2, Cap::black },
    { "swWmodFreqA", X (1385.5f), r3, Cap::black }, { "swWmodFreqB", X (1432), r3, Cap::black }, { "swWmodPwA", X (1478.5f), r3, Cap::black }, { "swWmodPwB", X (1525.5f), r3, Cap::black }, { "swWmodFilt", X (1573.5f), r3, Cap::black },
    { "swOscASaw", X (1742), r1, Cap::black }, { "swOscASqr", X (1790.5f), r1, Cap::black }, { "swOscASync", X (1935.5f), r1, Cap::black },
    { "swOscBSaw", X (1826), r2, Cap::black }, { "swOscBTri", X (1874.5f), r2, Cap::black }, { "swOscBSqr", X (1922.5f), r2, Cap::black }, { "swOscBLo", X (2065.5f), r2, Cap::black }, { "swOscBKbd", X (2111), r2, Cap::black },
    { "swFiltKbd", X (2573), r1, Cap::black }, { "swRelease", X (2692), r3, Cap::black }, { "swUnison", X (1790.5f), r3, Cap::black },
    { "swA440", X (2776.5f), r1, Cap::grey }, { "swTune", X (2944.5f), r3, Cap::grey },
    { "swPs1", X (2268), r3, Cap::grey }, { "swPs2", X (2316), r3, Cap::grey }, { "swPs3", X (2364), r3, Cap::grey }, { "swPs4", X (2412), r3, Cap::grey },
    { "swPs5", X (2460), r3, Cap::grey }, { "swPs6", X (2508), r3, Cap::grey }, { "swPs7", X (2556), r3, Cap::grey }, { "swPs8", X (2604), r3, Cap::grey },
    { "swBank", X (2126.5f), r3, Cap::grey }, { "swPreset", X (1934), r3, Cap::grey }, { "swRecord", X (2030.5f), r3, Cap::orange },
    { "swToCass", X (2862), r1, Cap::grey }, { "swFromCass", X (2945.5f), r1, Cap::grey },
};

static float capRatio (const Typeface::Ptr& t)
{
    GlyphArrangement a;
    a.addLineOfText (Font (FontOptions (t).withHeight (100)), "H", 0, 0);
    Path p; a.createPath (p);
    return p.getBounds().getHeight() / 100;
}

Print Art::word (const String& text, float x, float y, float cap, const Typeface::Ptr& face, float tracking) const
{
    const float h = cap / capRatio (face);
    GlyphArrangement a;
    a.addLineOfText (Font (FontOptions (face).withHeight (h)).withExtraKerningFactor (tracking), text, 0, 0);
    Print w { text, {}, {} };
    a.createPath (w.path);
    const auto b = w.path.getBounds();
    w.path.applyTransform (AffineTransform::translation (x - b.getCentreX(), y + cap * 0.5f)); // the baseline is at 0
    w.ink = w.path.getBounds();
    return w;
}
void Art::add (const String& t, float x, float y, float cap, float tracking) { words.push_back (word (t, x, y, cap, narrow, tracking)); }

void Art::box (float x, float y, float w, float h, const char* title, float titleX)
{
    const Rectangle<float> r { X (x), Y (y), w * kScale, h * kScale };
    words.push_back (word (title, titleX > 0 ? X (titleX) : r.getCentreX(), r.getY(), 6.9f, wide, 0.05f));
    const auto ink = words.back().ink;
    boxes.push_back ({ r, ink.getX() - 7, ink.getRight() + 7 });
}
void Art::ruled (const char* text, float from, float to, float y)
{
    words.push_back (word (text, (from + to) / 2, y, 6.9f, narrow, 0.06f));
    const auto ink = words.back().ink;
    rules.push_back ({ from, y, ink.getX() - 6, y });
    rules.push_back ({ ink.getRight() + 6, y, to, y });
}
void Art::wave (int shape, float x, float y)
{
    Path p;
    if (shape == 0)      { p.startNewSubPath (x - 7, y + 4); p.lineTo (x + 4.5f, y - 5); p.lineTo (x + 4.5f, y + 4.6f); }
    else if (shape == 1) { p.startNewSubPath (x - 8, y + 4); p.lineTo (x, y - 5); p.lineTo (x + 8, y + 4); }
    else                 { p.startNewSubPath (x - 9, y + 4); p.lineTo (x - 5, y + 4); p.lineTo (x - 5, y - 5); p.lineTo (x + 5, y - 5); p.lineTo (x + 5, y + 4); p.lineTo (x + 9, y + 4); }
    PathStrokeType (1.5f, PathStrokeType::mitered).createStrokedPath (p, p);
    waves.addPath (p);
}

Art::Art()
{
    wide   = Typeface::createSystemTypefaceFor (P5Assets::P5PanelWide_ttf, P5Assets::P5PanelWide_ttfSize);
    narrow = Typeface::createSystemTypefaceFor (P5Assets::P5PanelNarrow_ttf, P5Assets::P5PanelNarrow_ttfSize);
    uncial = Typeface::createSystemTypefaceFor (P5Assets::UncialAntiqua_ttf, P5Assets::UncialAntiqua_ttfSize);
    walnut = ImageFileFormat::loadFrom (P5Assets::walnut_jpg, size_t (P5Assets::walnut_jpgSize));

    // Scales: eleven marks, 30 degrees apart. Zero sits at the lower left.
    for (const auto& k : kKnobPlaces)
        for (int i = 0; i <= 10; ++i)
        {
            const float a = knobAngle (float (i) / 10), s = std::sin (a), c = -std::cos (a);
            ticks.push_back ({ k.x + s * 18.2f, k.y + c * 18.2f, k.x + s * 22.4f, k.y + c * 22.4f });
            add (String (k.scale == Scale::centreZero ? std::abs (i - 5) : i), k.x + s * kDigitR, k.y + c * kDigitR, 6.0f);
        }

    const auto under = [this] (const char* t, float x, float row, float dy = 35.2f) { add (t, x, row + dy, 6.9f); };
    constexpr float top = -21.6f, low = 26.0f;

    box (1277, 298, 323, 90, "POLY-MOD");
    add ("FILT ENV", X (1322.2f) + 38.4f, r1 + 25.4f, 6.0f, 0.0f);
    add ("OSC B", X (1407.1f) + 32.5f, r1 + 25.2f, 6.2f);
    ruled ("SOURCE AMOUNT", X (1291), X (1440), r1 + 37.2f);
    add ("FREQ A", X (1478.5f), r1 + top); add ("PW A", X (1525.5f), r1 + top); add ("FILTER", X (1573.5f), r1 + top);
    ruled ("DESTINATION", X (1478.5f) - 10, X (1573.5f) + 10, r1 + low);

    box (1361, 394.5f, 240, 90, "LFO");
    under ("FREQUENCY", X (1407.8f), r2);
    wave (0, X (1478.5f), r2 - 22.5f); wave (1, X (1525.5f), r2 - 22.5f); wave (2, X (1573.5f), r2 - 22.5f);
    ruled ("SHAPE", X (1478.5f) - 10, X (1573.5f) + 10, r2 + low);

    box (1277, 490.8f, 324, 91, "WHEEL-MOD");
    add ("LFO", X (1324.3f) - 27.5f, r3 + 25.2f, 6.2f);
    add ("NOISE", X (1324.3f) + 30.5f, r3 + 25.2f, 6.2f);
    under ("SOURCE MIX", X (1324.3f) + 1, r3, 37.0f);
    add ("FREQ A", X (1385.5f), r3 + top); add ("FREQ B", X (1432), r3 + top); add ("PW A", X (1478.5f), r3 + top); add ("PW B", X (1525.5f), r3 + top); add ("FILTER", X (1573.5f), r3 + top);
    ruled ("DESTINATION", X (1385.5f) - 1, X (1573.5f) + 10, r3 + low);

    rules.push_back ({ X (1612.5f), Y (298), X (1612.5f), Y (582) });

    box (1624, 298, 335, 90, "OSCILLATOR A");
    under ("FREQUENCY", X (1670), r1);
    wave (0, X (1742), r1 - 22.5f); wave (2, X (1790.5f), r1 - 22.5f);
    ruled ("SHAPE", X (1742) - 10, X (1790.5f) + 10, r1 + low);
    under ("PULSE WIDTH", X (1861.4f), r1);
    add ("SYNC", X (1935.5f), r1 + low);

    box (1624, 394.5f, 514, 90, "OSCILLATOR B");
    under ("FREQUENCY", X (1670), r2);
    under ("FINE", X (1754.1f), r2);
    wave (0, X (1826), r2 - 22.5f); wave (1, X (1874.5f), r2 - 22.5f); wave (2, X (1922.5f), r2 - 22.5f);
    ruled ("SHAPE", X (1826) - 10, X (1922.5f) + 10, r2 + low);
    under ("PULSE WIDTH", X (1994), r2);
    add ("LO FREQ", X (2065.5f) - 1.5f, r2 + low, 6.3f, 0.0f);
    add ("KEYBOARD", X (2111) + 0.5f, r2 + low, 6.3f, 0.0f);
    under ("GLIDE", X (1670), r3);
    add ("UNISON", X (1790.5f), r3 + low);

    box (1984, 298, 259, 90, "MIXER");
    under ("OSC A", X (2029.8f), r1); under ("OSC B", X (2112.8f), r1); under ("NOISE", X (2196.3f), r1);

    box (2266, 298, 364, 186.5f, "FILTER", 2445.6f);
    under ("CUTOFF", X (2319.4f), r1); add ("RESONANCE", X (2403.6f) - 1, r1 + 35.2f, 6.9f, 0.01f); add ("ENVELOPE AMOUNT", X (2487.6f) + 3, r1 + 35.2f, 6.9f, 0.0f);
    add ("KEYBOARD", X (2573), r1 + low);
    under ("ATTACK", X (2319.4f), r2); under ("DECAY", X (2403.6f), r2); under ("SUSTAIN", X (2487.6f), r2); under ("RELEASE", X (2572.6f), r2);

    box (1908, 490.8f, 722, 91, "PROGRAMMER");
    add ("PRESET", X (1934), r3 + low); add ("RECORD", X (2030.5f), r3 + low);
    add ("BANK", X (2126.5f), r3 + low); add ("SELECT", X (2126.5f), r3 + low + 9.6f);
    add ("BANK", X (2176), r3 + low, 6.6f, 0.01f); add ("PROGRAM", X (2222.5f), r3 + low, 6.6f, 0.01f);
    for (int i = 0; i < 8; ++i) add (String (i + 1), X (2268 + 48 * float (i)), r3 + top);
    ruled ("PROGRAM SELECT", X (2268) - 10, X (2604) + 10, r3 + low);

    under ("MASTER TUNE", X (2692.5f), r1);
    add ("A-440", X (2776.5f), r1 + low);
    box (2831, 298, 158, 90, "CASSETTE");
    add ("SAVE", X (2862), r1 + top); add ("LOAD", X (2945.5f), r1 + top);
    add ("TO TAPE", X (2862), r1 + low); add ("FROM TAPE", X (2945.5f) - 2, r1 + low);
    box (2648, 394.5f, 341, 90, "AMPLIFIER");
    under ("ATTACK", X (2693), r2); under ("DECAY", X (2777.5f), r2); under ("SUSTAIN", X (2861), r2); under ("RELEASE", X (2944.5f), r2);
    add ("RELEASE", X (2692), r3 + low);
    under ("VOLUME", X (2818.7f), r3);
    add ("TUNE", X (2944.5f), r3 + low);

    add ("PITCH", kPitchWheel.x, 610); add ("MOD", kModWheel.x, 610);

    badge = word ("prophet-5", 0, 0, 27, uncial, 0.0f);
    badge.path.applyTransform (AffineTransform::translation (1408 - badge.ink.getCentreX(), 377 - badge.ink.getCentreY()));

    // The fine grain of the painted metal, one pixel to one pixel of the screen.
    grain = Image (Image::ARGB, 256, 256, true);
    Random r (3);
    const Image::BitmapData d (grain, Image::BitmapData::writeOnly);
    for (int y = 0; y < 256; ++y) for (int x = 0; x < 256; ++x)
    {
        const float v = r.nextFloat() + r.nextFloat() - 1;
        d.setPixelColour (x, y, (v > 0 ? Colours::white : Colours::black).withAlpha (std::fabs (v) * (v > 0 ? 0.045f : 0.20f)));
    }
}

// ------------------------------------------------------------------------------------ materials

static void shade (Graphics& g, Rectangle<float> r, Colour a, Colour b, bool across = false)
{
    g.setGradientFill (across ? ColourGradient::horizontal (a, r.getX(), b, r.getRight()) : ColourGradient::vertical (a, r.getY(), b, r.getBottom()));
    g.fillRect (r);
}

void Art::paintWood (Graphics& g) const
{
    constexpr float px = 4096.0f / kWidth;
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    const auto plank = [&] (Rectangle<float> to, float srcX, float srcY, bool upright)
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (to.getSmallestIntegerContainer());
        g.setFillType (FillType (walnut, upright
            ? AffineTransform::translation (-srcX, -srcY - 120).scaled (1 / px).rotated (MathConstants<float>::halfPi).translated (to.getX(), to.getY())
            : AffineTransform::translation (-srcX, -srcY).scaled (1 / px).translated (to.getX(), to.getY())));
        g.fillRect (to);
    };
    const Colour k = Colours::black, w = Colours::white;

    plank ({ 0, 0, kWidth, kPanelTop }, 0, 330, false);
    shade (g, { 0, 0, kWidth, kPanelTop }, w.withAlpha (0.05f), k.withAlpha (0.38f));
    plank ({ 0, kKeysBottom, kWidth, kHeight - kKeysBottom }, 0, 345, false);
    shade (g, { 0, kKeysBottom, kWidth, kHeight - kKeysBottom }, k.withAlpha (0.18f), k.withAlpha (0.62f));

    plank ({ 0, 0, kCheek, kHeight }, 30, 420, true);
    shade (g, { 0, 0, kCheek, kHeight }, k.withAlpha (0.06f), k.withAlpha (0.34f), true);
    plank ({ kWidth - kCheek, 0, kCheek, kHeight }, 2090, 420, true);
    shade (g, { kWidth - kCheek, 0, kCheek, kHeight }, k.withAlpha (0.05f), k.withAlpha (0.42f), true);
    for (const float x : { kCheek, kWidth - kCheek }) { g.setColour (k.withAlpha (0.75f)); g.fillRect (x - 0.5f, 0.0f, 1.0f, kHeight); }

    const Rectangle<float> front { kCheek, kPanelBottom, kWidth - 2 * kCheek, kKeysTop - kPanelBottom };
    plank (front, 26, 6, false);
    // The board leans towards the player: brightest a little below its upper edge, darker at the keys.
    ColourGradient lean (w.withAlpha (0.05f), 0, front.getY(), k.withAlpha (0.55f), 0, front.getBottom(), false);
    lean.addColour (0.18, w.withAlpha (0.03f)); lean.addColour (0.6, k.withAlpha (0.14f));
    g.setGradientFill (lean); g.fillRect (front);
    ColourGradient lamp (Colour (0xffffc89a).withAlpha (0.10f), 560, 330, Colour (0xffffc89a).withAlpha (0.0f), 1180, 400, true);
    g.setGradientFill (lamp); g.fillRect (front);
    shade (g, front.withHeight (7), k.withAlpha (0.65f), k.withAlpha (0.0f));
    g.setColour (w.withAlpha (0.10f)); g.fillRect (front.getX(), front.getBottom() - 1.6f, front.getWidth(), 0.8f);

    // Whole case: a little light from the upper left.
    ColourGradient side (w.withAlpha (0.04f), 0, 0, k.withAlpha (0.20f), kWidth, kHeight, false);
    g.setGradientFill (side); g.fillRect (kCheek, 0.0f, kWidth - 2 * kCheek, kPanelTop); g.fillRect (front); g.fillRect (kCheek, kKeysBottom, kWidth - 2 * kCheek, kHeight - kKeysBottom);
}

// A ring of metal: brightness goes round with the angle, as on a turned part under two lamps.
static void metal (Graphics& g, float x, float y, float outer, float inner, int parts, float low, float high, float fine)
{
    const Rectangle<float> r (x - outer, y - outer, outer * 2, outer * 2);
    for (int i = 0; i < parts; ++i)
    {
        const float a = MathConstants<float>::twoPi * float (i) / float (parts), b = MathConstants<float>::twoPi * (float (i) + 1.6f) / float (parts);
        const float m = 0.5f + 0.5f * std::cos (2 * (a + 0.75f)), up = 0.5f + 0.5f * std::cos (a + 0.7f);
        const float v = jlimit (0.0f, 1.0f, low + (high - low) * (0.62f * m * m * m + 0.38f * up) + fine * std::sin (float (i * i) * 12.9898f));
        g.setColour (Colour::fromFloatRGBA (v, v * 0.995f, v * 0.975f, 1));
        Path p; p.addPieSegment (r, a, b, inner / outer);
        g.fillPath (p);
    }
}

void Art::paintKnob (Graphics& g, float x, float y, bool silver) const
{
    const auto disc = [&] (float rad, float dx = 0, float dy = 0) { return Rectangle<float> (x + dx - rad, y + dy - rad, 2 * rad, 2 * rad); };
    // Shadow: a soft one from the room, a darker one where the skirt meets the panel.
    ColourGradient sh (Colours::black.withAlpha (0.85f), x + 2.5f, y + 4, Colours::black.withAlpha (0.0f), x + 2.5f + 23, y + 4, true);
    sh.addColour (0.66, Colours::black.withAlpha (0.72f));
    g.setGradientFill (sh); g.fillEllipse (disc (23, 2.5f, 4));
    if (! silver)
    {
        g.setGradientFill (ColourGradient (Colour (0xff474849), x - 10, y - 12, Colour (0xff060607), x + 9, y + 12, false));
        g.fillEllipse (disc (kKnobR));
        g.setGradientFill (ColourGradient (Colour (0xff1d1d1f), x - 9, y - 11, Colour (0xff0b0b0c), x + 9, y + 11, false));
        g.fillEllipse (disc (kKnobR - 0.8f));
        metal (g, x, y, 14.0f, 12.3f, 60, 0.34f, 1.0f, 0.0f);
        g.setColour (Colours::black.withAlpha (0.8f)); g.drawEllipse (disc (12.3f), 0.7f);
        g.setGradientFill (ColourGradient (Colour (0xff3a3b3e), x - 8, y - 9, Colour (0xff0c0c0d), x + 6, y + 8, false));
        g.fillEllipse (disc (12.2f));
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), x - 5, y - 7, Colours::white.withAlpha (0.0f), x + 1, y + 1, true));
        g.fillEllipse (disc (12.0f));
    }
    else
    {
        g.setGradientFill (ColourGradient (Colour (0xfff3f1ea), x - 10, y - 12, Colour (0xff55534e), x + 9, y + 12, false));
        g.fillEllipse (disc (kKnobR - 0.6f));
        metal (g, x, y, 14.3f, 0.0f, 120, 0.58f, 0.99f, 0.022f);
        g.setColour (Colours::black.withAlpha (0.05f));
        for (float q = 2.5f; q < 14; q += 1.15f) g.drawEllipse (disc (q), 0.3f);
        g.setColour (Colours::white.withAlpha (0.55f)); g.drawEllipse (disc (14.3f), 0.5f);
    }
}

void Art::paintPanel (Graphics& g) const
{
    const Rectangle<float> r { kCheek, kPanelTop, kWidth - 2 * kCheek, kPanelBottom - kPanelTop };
    shade (g, r, Colour (0xff1c1c1d), Colour (0xff101011));
    ColourGradient lamp (Colours::white.withAlpha (0.050f), 480, 60, Colours::white.withAlpha (0.0f), 1260, 240, true);
    g.setGradientFill (lamp); g.fillRect (r);
    {
        Graphics::ScopedSaveState s (g);
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        g.setFillType (FillType (grain, AffineTransform::scale (1 / scale)));
        g.fillRect (r);
    }
    shade (g, r.withHeight (9), Colours::black.withAlpha (0.75f), Colours::black.withAlpha (0.0f));
    shade (g, r.withWidth (5), Colours::black.withAlpha (0.6f), Colours::black.withAlpha (0.0f), true);
    g.setColour (Colours::white.withAlpha (0.10f)); g.fillRect (r.getX(), r.getBottom() - 1.4f, r.getWidth(), 0.7f);

    // Silk-screened white.
    g.setColour (Colour (0xffeeece4));
    const PathStrokeType line (1.7f);
    for (const auto& b : boxes)
    {
        constexpr float c = 9;
        const auto& q = b.box;
        Path p;
        p.startNewSubPath (b.gapTo, q.getY()); p.lineTo (q.getRight() - c, q.getY());
        p.quadraticTo (q.getRight(), q.getY(), q.getRight(), q.getY() + c); p.lineTo (q.getRight(), q.getBottom() - c);
        p.quadraticTo (q.getRight(), q.getBottom(), q.getRight() - c, q.getBottom()); p.lineTo (q.getX() + c, q.getBottom());
        p.quadraticTo (q.getX(), q.getBottom(), q.getX(), q.getBottom() - c); p.lineTo (q.getX(), q.getY() + c);
        p.quadraticTo (q.getX(), q.getY(), q.getX() + c, q.getY()); p.lineTo (b.gapFrom, q.getY());
        g.strokePath (p, line);
    }
    for (const auto& l : rules) g.drawLine (l.x1, l.y1, l.x2, l.y2, l.x1 == l.x2 ? 1.7f : 1.0f);
    for (const auto& l : ticks) g.drawLine (l.x1, l.y1, l.x2, l.y2, 1.05f);
    g.fillPath (waves);
}

void Art::paint (Graphics& g) const
{
    g.fillAll (Colours::black);
    paintWood (g);
    paintPanel (g);

    // Holes for the push buttons and the display window.
    for (const auto& s : kSwitchPlaces)
    {
        const Rectangle<float> r (s.x - kCapW / 2 - 1.3f, s.y - kCapH / 2 - 1.3f, kCapW + 2.6f, kCapH + 2.6f);
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (1.5f, 2.5f).expanded (1), 3);
        g.setColour (Colour (0xff030303)); g.fillRoundedRectangle (r, 2);
        g.setColour (Colours::white.withAlpha (0.10f)); g.drawLine (r.getX() + 2, r.getBottom() + 0.2f, r.getRight() - 2, r.getBottom() + 0.2f, 0.5f);
    }
    g.setColour (Colours::black); g.fillRoundedRectangle (kDisplay.expanded (1.5f), 2);

    // Keyboard bed and the plate of the wheels.
    const Rectangle<float> bed { kCheek, kKeysTop, kWidth - 2 * kCheek, kKeysBottom - kKeysTop };
    shade (g, bed, Colour (0xff060606), Colour (0xff111111));
    const Rectangle<float> plate { 29, 440, 123, 214 };
    g.setGradientFill (ColourGradient (Colour (0xff1d1d1e), 30, 440, Colour (0xff0f0f10), 150, 654, false));
    g.fillRoundedRectangle (plate, 7);
    g.setColour (Colour (0xffeeece4)); g.drawRoundedRectangle (plate, 7, 1.7f);
    for (const auto w : { kPitchWheel, kModWheel })
    {
        const auto slot = Rectangle<float> (kWheelW + 5, kWheelH + 6).withCentre (w);
        g.setColour (Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (slot.expanded (0.6f).translated (0.4f, 0.6f), 3, 0.7f);
        g.setColour (Colour (0xff020202)); g.fillRoundedRectangle (slot, 3);
    }
    for (const auto& k : kKnobPlaces) paintKnob (g, k.x, k.y, k.silver);
    g.setColour (Colour (0xfff1efe8));
    for (const auto& w : words) g.fillPath (w.path);

    // The badge: brushed aluminium on the front board, set in an open-licensed uncial.
    const Rectangle<float> b { 1312, 354, 192, 45 };
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (b.translated (1.2f, 2.2f).expanded (0.8f), 7);
    ColourGradient m (Colour (0xffd9d6cc), b.getX(), b.getY(), Colour (0xffaeaba2), b.getRight(), b.getBottom(), false);
    m.addColour (0.35, Colour (0xffe9e6dd)); m.addColour (0.6, Colour (0xffc4c1b8));
    g.setGradientFill (m); g.fillRoundedRectangle (b, 6);
    {
        Graphics::ScopedSaveState s (g);
        Path clip; clip.addRoundedRectangle (b.reduced (0.6f), 5.5f); g.reduceClipRegion (clip);
        Random q (7);
        for (float y = b.getY(); y < b.getBottom(); y += 0.55f) { g.setColour ((q.nextBool() ? Colours::white : Colours::black).withAlpha (q.nextFloat() * 0.07f)); g.fillRect (b.getX(), y, b.getWidth(), 0.5f); }
    }
    g.setColour (Colours::white.withAlpha (0.6f)); g.drawRoundedRectangle (b.reduced (0.4f), 5.6f, 0.6f);
    g.setColour (Colour (0xff151413)); g.fillPath (badge.path);
}

} // namespace panel
