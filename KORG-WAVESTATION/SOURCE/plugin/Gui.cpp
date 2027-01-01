#include "Gui.h"
#include "BinaryData.h"
using namespace juce; using namespace map;
static Colour grey(int v, float a = 1) { return Colour::greyLevel(float(v) / 255).withAlpha(a); }
static const Colour kInk(0xffe9e9ea);

Font Gui::font(float size) { static Typeface::Ptr t = Typeface::createSystemTypefaceFor(BinaryData::ArchivoNarrowSemiBold_ttf, BinaryData::ArchivoNarrowSemiBold_ttfSize); return Font(FontOptions(t)).withPointHeight(size); }
float Gui::textWidth(const char* s, float size) { GlyphArrangement a; a.addLineOfText(font(size), String(CharPointer_UTF8(s)), 0, 0); return a.getBoundingBox(0, -1, true).getWidth(); }

Gui::Gui(WsProcessor& x) : AudioProcessorEditor(x), panel(x.control), p(x) {
    panel.onSelect = [this](int b, int n) { p.choosePerformance(b, n); }; panel.onGlobals = [this] { p.pushGlobals(); }; panel.onTestNote = [this](bool on) { midi(on ? 0x90 : 0x80, 60, 100); }; panel.onImport = [this] { importFile(); }; panel.onExport = [this] { exportFile(); }; panel.joystick = [this] { return std::pair(param("joyx"), param("joyy")); };
    setLookAndFeel(&look); setOpaque(true); setWantsKeyboardFocus(true); setResizable(true, true); getConstrainer()->setFixedAspectRatio(double(W / H)); setResizeLimits(1200, 403, 4000, 1344); setSize(p.editorWidth, roundToInt(float(p.editorWidth) * H / W)); panel.refresh(); startTimerHz(30);
}
Gui::~Gui() { settings.reset(); setLookAndFeel(nullptr); if (note >= 0) midi(0x80, note, 0); }
void Gui::resized() { bg = {}; p.editorWidth = getWidth(); if (settings) settings->setBounds(getLocalBounds().withSizeKeepingCentre(jmin(getWidth() - 20, 820), getHeight() - 16)); }
void Gui::rp(R r) { repaint((r.expanded(3) * scale()).getSmallestIntegerContainer()); }

// ---------------------------------------------------------------------------------------------- drawing
static Path korgPath(R r) {
    Path k; k.setUsingNonZeroWinding(false); auto poly = [&k](std::initializer_list<P> v) { bool first = true; for (auto& q : v) { if (first) k.startNewSubPath(q); else k.lineTo(q); first = false; } k.closeSubPath(); };
    k.startNewSubPath(900, 78); k.lineTo(966, 78); k.lineTo(966, 172); k.lineTo(1000, 78); k.lineTo(1068, 78); k.lineTo(1042, 160); k.quadraticTo(1036, 180, 1016, 187); k.quadraticTo(1036, 192, 1042, 212); k.lineTo(1072, 312); k.lineTo(1000, 312); k.lineTo(966, 212); k.lineTo(966, 312); k.lineTo(900, 312); k.closeSubPath();
    k.addRoundedRectangle(1085.f, 78.f, 158.f, 234.f, 40.f); k.addRoundedRectangle(1149.f, 130.f, 28.f, 131.f, 13.f);
    k.startNewSubPath(1268, 78); k.lineTo(1384, 78); k.quadraticTo(1422, 78, 1422, 116); k.lineTo(1422, 160); k.quadraticTo(1422, 184, 1394, 190); k.quadraticTo(1412, 196, 1417, 214); k.lineTo(1445, 312); k.lineTo(1366, 312); k.lineTo(1335, 200); k.lineTo(1335, 312); k.lineTo(1268, 312); k.closeSubPath(); k.addRoundedRectangle(1335.f, 127.f, 23.f, 42.f, 8.f);
    k.startNewSubPath(1615, 78); k.lineTo(1615, 132); k.lineTo(1536, 132); k.quadraticTo(1522, 132, 1522, 146); k.lineTo(1522, 262); k.lineTo(1546, 262); k.lineTo(1546, 165); k.lineTo(1615, 165); k.lineTo(1615, 312); k.lineTo(1495, 312); k.quadraticTo(1455, 312, 1455, 272); k.lineTo(1455, 118); k.quadraticTo(1455, 78, 1495, 78); k.closeSubPath(); (void) poly;
    k.applyTransform(AffineTransform::translation(-900, -78).scaled(r.getWidth() / 715, r.getHeight() / 234).translated(r.getX(), r.getY())); return k;
}
static void drawWordmark(Graphics& g, R r, Colour line, Colour inside) {
    using V = std::vector<P>; static const std::vector<V> s = { { { 55, 480 }, { 55, 557 }, { 177, 557 }, { 177, 480 } }, { { 116, 480 }, { 116, 557 } }, { { 220, 572 }, { 220, 495 }, { 323, 495 }, { 323, 572 } }, { { 220, 533 }, { 323, 533 } }, { { 370, 480 }, { 370, 557 }, { 394, 557 }, { 476, 480 } },
        { { 645, 495 }, { 525, 495 }, { 525, 557 }, { 645, 557 } }, { { 525, 526 }, { 645, 526 } }, { { 800, 495 }, { 690, 495 }, { 774, 557 }, { 660, 557 } }, { { 815, 495 }, { 950, 495 } }, { { 882, 495 }, { 882, 572 } }, { { 980, 572 }, { 980, 495 }, { 1090, 495 }, { 1090, 572 } }, { { 980, 533 }, { 1090, 533 } },
        { { 1122, 495 }, { 1255, 495 } }, { { 1188, 495 }, { 1188, 572 } }, { { 1286, 480 }, { 1286, 572 } }, { { 1335, 526 }, { 1335, 495 }, { 1440, 495 }, { 1440, 557 }, { 1335, 557 }, { 1335, 526 } }, { { 1487, 572 }, { 1487, 495 }, { 1500, 495 }, { 1585, 557 }, { 1598, 557 }, { 1598, 480 } } };
    const auto t = AffineTransform::translation(-40, -480).scaled(r.getWidth() / 1573, r.getHeight() / 92).translated(r.getX(), r.getY()); const float u = r.getWidth() / 1573;
    for (int pass = 0; pass < 2; ++pass) { Path q; for (auto v : s) { if (pass) { auto cut = [](P& a, P b) { const float d = a.getDistanceFrom(b); a += (b - a) * (7.0f / d); }; if (v.front() != v.back()) { cut(v.front(), v[1]); cut(v.back(), v[v.size() - 2]); } } q.startNewSubPath(v[0]); for (size_t i = 1; i < v.size(); ++i) q.lineTo(v[i]); if (v.front() == v.back()) q.closeSubPath(); } q.applyTransform(t); g.setColour(pass ? inside : line); g.strokePath(q, PathStrokeType((pass ? 16.0f : 30.0f) * u, PathStrokeType::mitered, PathStrokeType::butt)); }
}
static Path diamond(P c, float r) { Path d; d.startNewSubPath(c.x, c.y - r); d.lineTo(c.x + r, c.y); d.lineTo(c.x, c.y + r); d.lineTo(c.x - r, c.y); d.closeSubPath(); return d.createPathWithRoundedCorners(9); }
static void triangle(Graphics& g, P c, float s, int dir) { Path t; t.addTriangle(-s, s * 0.85f, s, s * 0.85f, 0, -s * 0.85f); t.applyTransform(AffineTransform::rotation(float(dir) * MathConstants<float>::halfPi).translated(c)); g.fillPath(t); }

void Gui::drawStatic(Graphics& g) {
    g.fillAll(grey(8)); g.setGradientFill(ColourGradient(grey(17), 0, 0, grey(11), 0, 40, false)); g.fillRect(bar);
    // chassis: side profiles, sloped panel, seam above the keys
    g.setGradientFill(ColourGradient(grey(24), 0, 42, grey(13), 0, 110, false)); g.fillRoundedRectangle(4, 42, 1992, 627, 12); g.setColour(grey(52, 0.6f)); g.drawRoundedRectangle(4.5f, 42.5f, 1991, 626, 12, 1);
    const R top(29, 46, 1942, 319); { ColourGradient q(grey(21), 0, 46, grey(35), 0, 365, false); q.addColour(0.10, Colour(0xff1d1d1f)); q.addColour(0.24, Colour(0xff2a2a2c)); q.addColour(0.55, Colour(0xff272729)); g.setGradientFill(q); g.fillRect(top); }
    { Image n(Image::ARGB, 256, 256, true, SoftwareImageType()); { Image::BitmapData d(n, Image::BitmapData::writeOnly); Random r(7); for (int y = 0; y < 256; ++y) { float s = 0; for (int x = 0; x < 256; ++x) { s = s * 0.18f + (r.nextFloat() - 0.5f); d.setPixelColour(x, y, s > 0 ? Colours::white.withAlpha(s * 0.045f) : Colours::black.withAlpha(-s * 0.13f)); } } } g.saveState(); g.reduceClipRegion(top.toNearestInt()); g.setTiledImageFill(n, 0, 0, 1); g.fillRect(top); g.restoreState(); }
    g.setColour(grey(5)); g.fillRect(27.5f, 46.0f, 1.5f, 618.0f); g.fillRect(1971.0f, 46.0f, 1.5f, 618.0f); g.setColour(grey(70, 0.5f)); g.fillRect(29.0f, 46.0f, 1942.0f, 1.0f);
    for (const R& c : { lower, R(1897, 366, 74, 294) }) { g.setGradientFill(ColourGradient(grey(26), 0, 366, grey(17), 0, 660, false)); g.fillRect(c); g.setColour(grey(74)); g.fillRect(c.withHeight(1.2f)); g.setColour(grey(4)); g.fillRect(c.withX(c.getX() < 100 ? c.getRight() - 1 : c.getX()).withWidth(1.5f)); }
    g.setColour(grey(5)); g.fillRect(R(238, 365, 1659, 296)); for (const R& w : { wheelL, wheelR }) { g.setColour(grey(2)); g.fillRect(w); g.setColour(grey(50)); g.fillRect(w.getX(), w.getBottom() - 5, w.getWidth(), 5.0f); g.setColour(grey(36)); g.drawRect(w.expanded(1), 1); }
    // vector position plate
    g.setColour(Colours::black.withAlpha(0.55f)); g.fillPath(diamond(stickC.translated(0, 2), stickR + 7)); g.setColour(grey(8)); g.fillPath(diamond(stickC, stickR + 4)); g.setGradientFill(ColourGradient(grey(150), stickC.x, stickC.y - 60, grey(66), stickC.x, stickC.y + 60, false)); g.strokePath(diamond(stickC, stickR - 1), PathStrokeType(1.6f)); g.setGradientFill(ColourGradient(grey(24), 0, stickC.y - 60, grey(60), 0, stickC.y + 60, false)); g.fillPath(diamond(stickC, stickR - 2.5f)); g.setColour(grey(5)); g.fillEllipse(ctr(stickC.x, stickC.y, 88, 88));
    // volume: slot and scale (bar at the top, pointed at the bottom, as on the keyboard)
    g.setColour(grey(6)); g.fillRoundedRectangle(slot, 3); g.setColour(grey(56)); g.drawRoundedRectangle(slot, 3, 1); g.setColour(grey(0)); g.fillRoundedRectangle(slot.withSizeKeepingCentre(6, 100), 2);
    g.setColour(kInk); g.drawRect(R(450.5f, 143, 8, 22), 1.4f); { Path t; t.startNewSubPath(450.5f, 246); t.lineTo(458.5f, 246); t.lineTo(454.5f, 266); t.closeSubPath(); g.strokePath(t, PathStrokeType(1.4f)); } for (int i = 0; i <= 10; ++i) g.fillRect(R(450, 170 + 7 * float(i) - (i % 5 ? 0.6f : 1.2f), 9, i % 5 ? 1.2f : 2.4f));
    // display module
    g.setColour(Colours::black.withAlpha(0.5f)); g.fillRoundedRectangle(bezel.expanded(2), 8); g.setGradientFill(ColourGradient(grey(11), 0, 138, grey(4), 0, 270, false)); g.fillRoundedRectangle(bezel, 6); g.setGradientFill(ColourGradient(grey(26), 0, 138, grey(105), 0, 270, false)); g.drawRoundedRectangle(bezel, 6, 1.3f); g.setColour(grey(2)); g.fillRect(lcdGlass.expanded(3));
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.6f), dialC.translated(2, 8), Colours::transparentBlack, dialC.translated(2, 66), true)); g.fillEllipse(ctr(dialC.x + 2, dialC.y + 8, 116, 116));
    g.setColour(kInk); triangle(g, { 623, 154 }, 5, 0); triangle(g, { 623, 254 }, 5, 2); triangle(g, { 562, 204 }, 5, 3); triangle(g, { 685, 204 }, 5, 1); g.fillEllipse(ctr(1580, 262.5f, 4, 4)); g.fillEllipse(ctr(1573, 276.5f, 4, 4)); g.fillEllipse(ctr(1580, 276.5f, 4, 4));
    for (const auto& l : labels()) { g.setFont(font(l.size)); g.drawText(String(CharPointer_UTF8(l.text)), l.r, l.just, false); }
    { const auto k = korgPath(korg); g.setGradientFill(ColourGradient(grey(214), 0, korg.getY(), grey(172), 0, korg.getBottom(), false)); g.fillPath(k); } drawWordmark(g, word, grey(225), Colour(0xff28282a));
    g.setColour(grey(188)); g.fillPath(korgPath({ 37, 9, 66, 22 })); drawWordmark(g, { 128, 12, 242, 14 }, grey(176), grey(14)); g.setColour(grey(170)); g.setFont(font(13)); g.drawText(p.wrapperType == AudioProcessor::wrapperType_Standalone ? "" : "VST3", R(1790, 12, 44, 16), Justification::centred, false);
}
void Gui::drawButton(Graphics& g, R r, bool down) {
    g.setColour(grey(3)); g.fillRoundedRectangle(r.expanded(1.5f), 4); g.setColour(grey(58, 0.7f)); g.drawLine(r.getX() + 2, r.getBottom() + 2, r.getRight() - 2, r.getBottom() + 2, 0.8f); auto f = r.reduced(2, 2); if (down) f = f.reduced(1).translated(0, 0.8f); ColourGradient q(grey(down ? 34 : 86), 0, f.getY(), grey(down ? 14 : 20), 0, f.getBottom(), false); q.addColour(0.22, grey(down ? 28 : 62)); q.addColour(0.5, grey(down ? 20 : 38)); g.setGradientFill(q); g.fillRoundedRectangle(f, 2); if (!down) { g.setColour(grey(170, 0.5f)); g.fillRect(f.getX() + 2, f.getY() + 1, f.getWidth() - 4, 1.0f); }
}
void Gui::drawKeys(Graphics& g, R clip) {
    auto on = [this](int n) { return n == note || ((keysOn[size_t(n >> 5)] >> (n & 31)) & 1); };
    for (int n = firstNote; n < firstNote + numKeys; ++n) if (!black(n)) { const auto k = key(n); if (!k.intersects(clip)) continue; const bool d = on(n); Path s; const auto b = k.withTrimmedLeft(0.8f).withTrimmedRight(0.8f).withTrimmedBottom(d ? 0 : 1.5f); s.addRoundedRectangle(b.getX(), b.getY(), b.getWidth(), b.getHeight(), 4, 4, false, false, true, true); ColourGradient q(Colour(d ? 0xffb9b6b2 : 0xffd9d7d4), 0, k.getY(), Colour(d ? 0xffd4d1cd : 0xffefedeb), 0, k.getBottom(), false); q.addColour(0.12, Colour(d ? 0xffc6c3bf : 0xffeae8e6)); g.setGradientFill(q); g.fillPath(s); g.setColour(Colour(0xff8f8a86)); g.fillRect(b.getRight() - 0.7f, b.getY(), 0.7f, b.getHeight() - 4); if (!d) { g.setColour(Colour(0xffa9a5a2)); g.fillRect(b.getX() + 4, b.getBottom() - 1.2f, b.getWidth() - 8, 1.2f); } }
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.45f), 0, keyBed.getY(), Colours::transparentBlack, 0, keyBed.getY() + 14, false)); g.fillRect(keyBed.withHeight(14));
    for (int n = firstNote; n < firstNote + numKeys; ++n) if (black(n)) { const auto k = key(n); if (!k.intersects(clip)) continue; const bool d = on(n); g.setColour(Colours::black.withAlpha(0.28f)); g.fillRect(k.translated(2.5f, 1.5f)); g.setColour(grey(5)); g.fillRect(k); auto f = k.reduced(4, 0).withTrimmedBottom(d ? 16.0f : 21.0f); g.setGradientFill(ColourGradient(grey(16), 0, f.getY(), grey(d ? 26 : 40), 0, f.getBottom(), false)); g.fillRect(f); g.setColour(grey(d ? 60 : 128, 0.8f)); g.fillRect(f.getRight() - 1.2f, f.getY(), 1.2f, f.getHeight()); g.fillRect(f.getX(), f.getBottom() - 1, f.getWidth(), 1.0f); g.setGradientFill(ColourGradient(grey(44), 0, f.getBottom(), grey(12), 0, k.getBottom() - 3, false)); g.fillRect(R(f.getX() - 1, f.getBottom(), f.getWidth() + 2, k.getBottom() - 4 - f.getBottom())); }
}
void Gui::drawWheel(Graphics& g, R w, float pos) {
    g.saveState(); g.reduceClipRegion(w.withTrimmedBottom(5).getSmallestIntegerContainer()); const float cy = w.getCentreY() - 1, R0 = 62;   // the visible arc of a ribbed drum
    for (int i = -40; i < 40; ++i) { const float a = (float(i) + 0.5f) * 0.075f - pos * 0.75f, a2 = a + 0.062f; if (a < -1.45f || a2 > 1.45f) continue; const float y1 = cy + R0 * std::sin(a), y2 = cy + R0 * std::sin(a2), c = std::cos(a), x = w.getX() + 1 + 5 * (1 - c); const int l = int(20 + 58 * c * c); g.setColour(grey(i == 0 ? jmin(255, l + 70) : l)); g.fillRect(R(x, y1, 18, jmax(0.6f, y2 - y1))); g.setColour(grey(6)); g.fillRect(R(x, y2 - 0.4f, 18, 0.8f)); }
    g.setGradientFill(ColourGradient(Colours::transparentBlack, w.getX() + 13, 0, Colours::black.withAlpha(0.65f), w.getX() + 21, 0, false)); g.fillRect(w.withTrimmedLeft(13).withWidth(9)); g.restoreState();
}
void Gui::drawLcd(Graphics& g, R d) {
    const auto& px = panel.dots(); const float dx = d.getWidth() / ws::FrontPanel::kW, dy = d.getHeight() / ws::FrontPanel::kH; const bool gaps = dx * scale() * g.getInternalContext().getPhysicalPixelScaleFactor() >= 3; const float grow = gaps ? 0 : 0.09f * dx; RectangleList<float> l; l.ensureStorageAllocated(4096);
    for (int y = 0; y < ws::FrontPanel::kH; ++y) for (int x = 0; x < ws::FrontPanel::kW;) { if (!px[size_t(y * ws::FrontPanel::kW + x)]) { ++x; continue; } int e = x + 1; if (!gaps) while (e < ws::FrontPanel::kW && px[size_t(y * ws::FrontPanel::kW + e)]) ++e; l.addWithoutMerging({ d.getX() + float(x) * dx - grow, d.getY() + float(y) * dy - grow, float(e - x) * dx + (gaps ? -dx * 0.08f : 2 * grow), dy + (gaps ? -dy * 0.08f : 2 * grow) }); x = e; }
    g.setColour(Colour(0xff080d04)); g.fillRectList(l);
}
static void glass(Graphics& g, R r) { ColourGradient q(Colour(0xffb9d67b), r.getCentre(), Colour(0xffa3c266), r.getTopLeft(), true); g.setGradientFill(q); g.fillRect(r); g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.22f), 0, r.getY(), Colours::transparentBlack, 0, r.getY() + 7, false)); g.fillRect(r.withHeight(7)); }
String Gui::presetText() const { auto& c = p.control; return String(ws::kBankNames[c.bank()]) + "  " + String(c.number()).paddedLeft('0', 2) + "   " + String(ws::getName(c.performance())); }
void Gui::drawBar(Graphics& g) {
    auto box = [&](R r, bool d) { g.setColour(grey(d ? 38 : 20)); g.fillRoundedRectangle(r, 3); g.setColour(grey(66)); g.drawRoundedRectangle(r, 3, 1); }; const std::pair<R, Id> b[] = { { prev, Prev }, { name, Name }, { next, Next }, { load, Load }, { save, Save }, { map::bank, Bank } }; for (auto& [r, i] : b) box(r, held == i);
    g.setColour(kInk); triangle(g, prev.getCentre(), 6.5f, 3); triangle(g, next.getCentre(), 6.5f, 1); g.setFont(font(17)); g.drawText(presetText(), name.reduced(11, 0), Justification::centredLeft, false); g.setFont(font(15)); g.drawText("LOAD", load, Justification::centred, false); g.drawText("SAVE", save, Justification::centred, false); g.drawText("BANK", map::bank.withTrimmedRight(16), Justification::centred, false); triangle(g, { map::bank.getRight() - 12, map::bank.getCentreY() }, 4, 2);
    Path c; const auto m = gear.getCentre(); for (int i = 0; i < 8; ++i) { Path t; t.addRectangle(-1.7f, -9.2f, 3.4f, 5.0f); t.applyTransform(AffineTransform::rotation(float(i) * MathConstants<float>::pi / 4).translated(m)); c.addPath(t); } g.setColour(held == Settings ? Colours::white : grey(196)); g.fillPath(c); g.drawEllipse(ctr(m.x, m.y, 11, 11), 3);
}
void Gui::paint(Graphics& g) {
    const float k = scale(), phys = jlimit(0.5f, 6.0f, k * g.getInternalContext().getPhysicalPixelScaleFactor());
    if (!bg.isValid() || std::abs(bgScale - phys) > 1e-3f) { bgScale = phys; bg = Image(Image::RGB, jmax(1, roundToInt(W * phys)), jmax(1, roundToInt(H * phys)), true, SoftwareImageType()); Graphics q(bg); q.addTransform(AffineTransform::scale(phys)); drawStatic(q); }
    const auto clip = g.getClipBounds().toFloat() / k; g.drawImage(bg, getLocalBounds().toFloat()); g.addTransform(AffineTransform::scale(k)); auto vis = [&](R r) { return r.intersects(clip); };
    if (vis(bar)) drawBar(g);
    for (const auto& b : buttons()) if (vis(b.r.expanded(3))) drawButton(g, b.r, held == b.id);
    if (vis(ctr(stickC.x, stickC.y, 130, 130))) { const P c = stickC.translated(param("joyx") * 21, -param("joyy") * 21); g.saveState(); g.reduceClipRegion(diamond(stickC, stickR - 1)); g.setGradientFill(ColourGradient(grey(38), c.x - 6, c.y - 16, grey(2), c.x + 6, c.y + 32, true)); g.fillEllipse(ctr(c.x, c.y, 80, 80)); g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.95f), c.x, c.y - 15, Colours::transparentWhite, c.x + 10, c.y - 15, true)); g.fillEllipse(ctr(c.x, c.y - 15, 19, 11)); g.setGradientFill(ColourGradient(grey(110, 0.32f), c.x + 9, c.y + 9, Colours::transparentWhite, c.x + 19, c.y + 9, true)); g.fillEllipse(ctr(c.x + 9, c.y + 9, 20, 16)); g.restoreState(); }
    if (vis(slot)) { const R c = ctr(slot.getCentreX(), slot.getBottom() - 21 - param("volume") * 82, 20, 40); g.setColour(Colours::black.withAlpha(0.6f)); g.fillRect(c.translated(0, 3)); ColourGradient q(grey(74), 0, c.getY(), grey(30), 0, c.getBottom(), false); q.addColour(0.45, grey(34)); q.addColour(0.55, grey(62)); g.setGradientFill(q); g.fillRoundedRectangle(c, 2); g.setColour(Colours::white); g.fillRect(c.withSizeKeepingCentre(18, 3.4f)); }
    if (vis(led.expanded(8))) { const bool on = panel.compareLed(); if (on) { g.setGradientFill(ColourGradient(Colour(0x90ff3020), led.getCentre(), Colours::transparentBlack, led.getCentre().translated(11, 0), true)); g.fillEllipse(led.expanded(6)); } g.setGradientFill(ColourGradient(Colour(on ? 0xffff8a70 : 0xff6a1a14), led.getX() + 3, led.getY() + 3, Colour(on ? 0xffe01808 : 0xff2c0806), led.getRight(), led.getBottom(), true)); g.fillEllipse(led); }
    if (vis(lcdGlass)) { glass(g, lcdGlass); drawLcd(g, lcdDots); }
    if (vis(ctr(dialC.x, dialC.y, 90, 90))) { g.setColour(grey(5)); g.fillEllipse(ctr(dialC.x, dialC.y, 88, 88)); g.setGradientFill(ColourGradient(grey(70), dialC.x - 20, dialC.y + 34, grey(33), dialC.x + 14, dialC.y - 34, false)); g.fillEllipse(ctr(dialC.x, dialC.y, 80, 80)); g.setColour(grey(112, 0.9f)); g.drawEllipse(ctr(dialC.x, dialC.y, 79, 79), 1.2f); const P f = dialC.translated(22 * std::cos(dialAngle), 22 * std::sin(dialAngle)); g.setGradientFill(ColourGradient(grey(70), f.x - 4, f.y - 5, grey(4), f.x + 6, f.y + 8, true)); g.fillEllipse(ctr(f.x, f.y, 26, 26)); g.setColour(grey(84, 0.8f)); g.drawEllipse(ctr(f.x, f.y, 26, 26), 0.8f); }
    if (vis(wheelL)) drawWheel(g, wheelL, bend); if (vis(wheelR)) drawWheel(g, wheelR, mod * 2 - 1);
    if (vis(keyBed)) drawKeys(g, clip);
    if (zoom && vis(zoomR())) { g.setColour(Colours::black.withAlpha(0.75f)); g.fillRoundedRectangle(zoomR().expanded(8), 10); g.setColour(grey(110)); g.drawRoundedRectangle(zoomR().expanded(8), 10, 1.5f); glass(g, zoomR()); drawLcd(g, zoomDots()); }
}

// ---------------------------------------------------------------------------------------------- behaviour
void Gui::setParam(const char* id, float v) { auto* q = p.params.getParameter(id); q->setValueNotifyingHost(q->convertTo0to1(v)); }
void Gui::gesture(const char* id, bool b) { auto* q = p.params.getParameter(id); if (b) q->beginChangeGesture(); else q->endChangeGesture(); }
void Gui::midi(int s, int a, int b) { p.control.link.send({ ws::Command::Midi, s | p.control.globals.basicChannel, a, b, nullptr }); }
Id Gui::hit(P q) const {
    if (zoom && zoomR().contains(q)) return Lcd;
    for (const auto& b : buttons()) if (b.r.expanded(3).contains(q)) return b.id;
    const std::pair<R, Id> a[] = { { prev, Prev }, { name, Name }, { next, Next }, { load, Load }, { save, Save }, { map::bank, Bank }, { gear, Settings }, { lcdGlass, Lcd }, { slot.expanded(4, 2), Volume }, { wheelL, Pitch }, { wheelR, Mod }, { keyBed, Keys } }; for (auto& [r, i] : a) if (r.contains(q)) return i;
    if (std::abs(q.x - stickC.x) + std::abs(q.y - stickC.y) <= stickR + 2) return Stick; if (q.getDistanceFrom(dialC) <= dialR) return Dial; return None;
}
String Gui::getTooltip() {
    const auto i = hit(getMouseXYRelative().toFloat() / scale()); for (const auto& b : buttons()) if (b.id == i) return b.tip;
    switch (i) { case Stick: return "Vector joystick. Double-click: centre"; case Volume: return "Master volume"; case Dial: return "Value. Turn, or use the mouse wheel"; case Lcd: return "Click a value, then use the wheel or type. Double-click: large display"; case Pitch: return "Pitch bend"; case Mod: return "Modulation"; case Prev: return "Previous performance (Up arrow)"; case Next: return "Next performance (Down arrow)"; case Name: return "Choose a performance"; case Load: return "Import SysEx (.syx, .zip)"; case Save: return "Store or export"; case Bank: return "Banks"; case Settings: return "Settings, ROMs and information"; default: return {}; }
}
void Gui::mouseMove(const MouseEvent& e) { const auto i = hit(e.position / scale()); setMouseCursor(i == None || i == Keys ? MouseCursor::NormalCursor : MouseCursor::PointingHandCursor); }
void Gui::press(Id i) {
    if (i >= Soft1 && i <= N9) { panel.key(ws::Key(int(i) - 1)); return; }
    switch (i) { case Prev: panel.stepPerformance(-1); break; case Next: panel.stepPerformance(1); break; case Name: performanceMenu(); break; case Load: importFile(); break; case Save: saveMenu(); break; case Bank: bankMenu(); break; case Settings: showSettings(settings == nullptr); break; default: break; }
}
void Gui::mouseDown(const MouseEvent& e) {
    grabKeyboardFocus(); const P q = e.position / scale(); last = q; held = hit(q);
    if (held == Jump) { if (e.getNumberOfClicks() < 2) press(Jump); }
    else if (held == Lcd) { const R d = zoom && zoomR().contains(q) ? zoomDots() : lcdDots; panel.click(jlimit(0, 239, int((q.x - d.getX()) / d.getWidth() * 240)), jlimit(0, 63, int((q.y - d.getY()) / d.getHeight() * 64))); }
    else if (held == Stick) { gesture("joyx", true); gesture("joyy", true); dragTo(q); } else if (held == Volume) { gesture("volume", true); dragTo(q); } else if (held == Keys) playKey(-1, 0), dragTo(q); else if (held == Name || held == Bank || held == Save || held == Load || held == Settings) { const auto i = held; held = None; press(i); } else press(held);
    repaint();
}
void Gui::dragTo(P q) {
    switch (held) {
        case Stick: { float x = (q.x - stickC.x) / (stickR - 4), y = (stickC.y - q.y) / (stickR - 4); if (const float m = std::abs(x) + std::abs(y); m > 1) { x /= m; y /= m; } setParam("joyx", x); setParam("joyy", y); break; }
        case Volume: setParam("volume", jlimit(0.0f, 1.0f, (slot.getBottom() - 21 - q.y) / 82)); break;
        case Dial: { const float a = (q - dialC).getAngleToPoint({}) - (last - dialC).getAngleToPoint({}); const float d = std::remainder(a, MathConstants<float>::twoPi); dialAngle += d; dialAcc += d; const int s = int(dialAcc / 0.26f); if (s) { dialAcc -= float(s) * 0.26f; panel.dial(s); } rp(ctr(dialC.x, dialC.y, 90, 90)); break; }
        case Pitch: { bend = jlimit(-1.0f, 1.0f, bend + (last.y - q.y) / 55); const int v = jlimit(0, 16383, 8192 + roundToInt(bend * 8192)); midi(0xE0, v & 127, v >> 7); rp(wheelL); break; }
        case Mod: mod = jlimit(0.0f, 1.0f, mod + (last.y - q.y) / 100); midi(0xB0, 1, roundToInt(mod * 127)); rp(wheelR); break;
        case Keys: { int n = -1; for (int k = firstNote; k < firstNote + numKeys; ++k) if (key(k).contains(q)) { n = k; if (black(k)) break; } if (n != note) playKey(n, q.y); break; }
        default: break;
    }
    last = q;
}
void Gui::playKey(int n, float y) { if (note >= 0) { midi(0x80, note, 0); rp(key(note).expanded(16, 0)); } note = n; if (n >= 0) { const auto k = key(n); midi(0x90, n, jlimit(20, 127, int(30 + 97 * (y - k.getY()) / k.getHeight()))); rp(k.expanded(16, 0)); } }
void Gui::mouseDrag(const MouseEvent& e) { dragTo(e.position / scale()); }
void Gui::mouseUp(const MouseEvent&) {
    if (held == Stick) { gesture("joyx", false); gesture("joyy", false); } else if (held == Volume) gesture("volume", false); else if (held == Pitch) { bend = 0; midi(0xE0, 0, 64); } else if (held == Keys) playKey(-1, 0); held = None; repaint();
}
void Gui::mouseDoubleClick(const MouseEvent& e) { const auto i = hit(e.position / scale()); if (i == Stick) { setParam("joyx", 0); setParam("joyy", 0); } else if (i == Lcd) showZoom(!zoom); else if (i == Jump) panel.jumpMark(true); }
void Gui::showZoom(bool z) { zoom = z; repaint(); }
void Gui::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) {
    const auto i = hit(e.position / scale()); wheelAcc += w.deltaY * (w.isReversed ? -1.0f : 1.0f); int s = 0; if (w.isSmooth) { s = int(wheelAcc / 0.12f); wheelAcc -= float(s) * 0.12f; } else { s = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0; wheelAcc = 0; } if (!s) return;
    if (i == Name || i == Prev || i == Next || i == Bank) panel.stepPerformance(-s); else if (i == Dial || i == Lcd) { dialAngle += float(s) * 0.26f; panel.dial(s); rp(ctr(dialC.x, dialC.y, 90, 90)); } else if (i == Volume) setParam("volume", jlimit(0.0f, 1.0f, param("volume") + float(s) * 0.02f)); else if (i == Mod) { mod = jlimit(0.0f, 1.0f, mod + float(s) * 0.04f); midi(0xB0, 1, roundToInt(mod * 127)); rp(wheelR); }
}
// Only keys that a host rarely uses are taken, and only while the plug-in window has the focus: arrows, page keys and the number pad.
// The main number row and the letters stay with the host (FL Studio's typing keyboard), except while a name is being typed.
bool Gui::keyPressed(const KeyPress& k) {
    if (k.getModifiers().isCommandDown() || k.getModifiers().isCtrlDown() || k.getModifiers().isAltDown() || settings) return false; const int c = k.getKeyCode();
    if (panel.nameEntry()) { if (c == KeyPress::leftKey) { panel.key(ws::Key::Left); return true; } if (c == KeyPress::rightKey) { panel.key(ws::Key::Right); return true; } if (c == KeyPress::escapeKey || c == KeyPress::returnKey) { panel.key(ws::Key::Exit); return true; } if (const auto t = k.getTextCharacter(); t >= 32 && t < 127) { panel.type(char(t)); return true; } }
    if (c == KeyPress::upKey) { panel.stepPerformance(-1); return true; } if (c == KeyPress::downKey) { panel.stepPerformance(1); return true; }
    if (c == KeyPress::pageUpKey || c == KeyPress::pageDownKey) { const uint32_t m = ws::modelInfo(p.control.globals.model).bankMask; int b = p.control.bank(); do b = (b + (c == KeyPress::pageDownKey ? 1 : ws::kNumBanks - 1)) % ws::kNumBanks; while (!((m >> b) & 1)); panel.selectPerformance(b, p.control.number()); panel.refresh(); return true; }
    if (c >= KeyPress::numberPad0 && c <= KeyPress::numberPad9) { panel.key(ws::Key(int(ws::Key::D0) + c - KeyPress::numberPad0)); return true; } if (c == KeyPress::numberPadSubtract) { panel.key(ws::Key::Minus); return true; }
    if (c == KeyPress::returnKey && (!panel.entry().empty() || panel.page() != ws::Page::Select)) { panel.key(ws::Key::Enter); return true; } if (c == KeyPress::escapeKey && (!panel.entry().empty() || panel.page() != ws::Page::Select)) { panel.key(ws::Key::Exit); return true; }
    return false;
}
void Gui::timerCallback() {
    panel.tick(33); if (const bool e = panel.page() != ws::Page::Select; e != editing) { editing = e; showZoom(e); }   // edit pages open in the large display
    if (panel.revision() != rev) { rev = panel.revision(); rp(lcdGlass); if (zoom) rp(zoomR()); }
    if (const auto s = presetText(); s != sName) { sName = s; rp(bar); } if (const bool l = panel.compareLed(); l != sLed) { sLed = l; rp(led.expanded(8)); }
    if (const float v = param("volume"); v != sVol) { sVol = v; rp(slot); } if (const float x = param("joyx"), y = param("joyy"); x != sX || y != sY) { sX = x; sY = y; rp(ctr(stickC.x, stickC.y, 136, 136)); }
    auto& l = p.control.link; if (held != Pitch) if (const float b = l.bend.load(); b != bend) { bend = b; rp(wheelL); } if (held != Mod) if (const float m = l.wheel.load(); m != mod) { mod = m; rp(wheelR); }
    for (size_t w = 0; w < 4; ++w) { const uint32_t n = l.keys[w].load(), d = n ^ keysOn[w]; keysOn[w] = n; for (int i = 0; d && i < 32; ++i) if ((d >> i) & 1) if (const int k = int(w) * 32 + i; k >= firstNote && k < firstNote + numKeys) rp(key(k).expanded(16, 0)); }
}

// ---------------------------------------------------------------------------------------------- menus and files
void Gui::performanceMenu() {
    PopupMenu m; const int b = p.control.bank(); const auto word = p.control.substitutes() ? "substitute" : "missing";
    auto lack = [&](int bank, int n) { int k = 0; for (const auto& d : p.control.dependencies({ ws::ItemKind::Performance, bank, n })) k += d.id.kind == ws::ItemKind::Wave && !d.available; return k ? "    (" + String(k) + " " + word + ")" : String(); };
    for (int i = 0; i < ws::kPerfs; ++i) { if (i == 25) m.addColumnBreak(); m.addItem(i + 1, String(i).paddedLeft('0', 2) + "  " + String(ws::getName(p.control.library().bank[b].perf[i])) + lack(b, i), true, i == p.control.number()); } m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal((name * scale()).toNearestInt())), [this, b, s = SafePointer<Gui>(this)](int r) { if (s && r) panel.selectPerformance(b, r - 1); }); }
void Gui::bankMenu() { PopupMenu m; auto& l = p.control.library(); const uint32_t mask = ws::modelInfo(p.control.globals.model).bankMask; for (int b = 0; b < ws::kNumBanks; ++b) if ((mask >> b) & 1) { PopupMenu q; for (int i = 0; i < ws::kPerfs; ++i) { if (i == 25) q.addColumnBreak(); q.addItem(1 + b * ws::kPerfs + i, String(i).paddedLeft('0', 2) + "  " + String(ws::getName(l.bank[b].perf[i]))); } m.addSubMenu(String(ws::kBankNames[b]) + (l.bank[b].present ? "" : l.bank[b].demo ? "  (demonstration, not KORG's)" : "  (no data loaded)"), q, true, nullptr, b == p.control.bank()); } m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal((map::bank * scale()).toNearestInt())), [this, s = SafePointer<Gui>(this)](int r) { if (s && r) panel.selectPerformance((r - 1) / ws::kPerfs, (r - 1) % ws::kPerfs); }); }
void Gui::saveMenu() { PopupMenu m; m.addItem(1, "Write performance..."); m.addItem(2, "Write patch..."); m.addSeparator(); m.addItem(3, String("Export bank ") + ws::kBankNames[p.control.bank()] + " as SysEx..."); m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal((save * scale()).toNearestInt())), [this, s = SafePointer<Gui>(this)](int r) { if (!s) return; if (r == 1) panel.openWrite(false); else if (r == 2) panel.openWrite(true); else if (r == 3) { panel.exportBank = p.control.bank(); exportFile(); } }); }
static void report(const String& s) { AlertWindow::showMessageBoxAsync(MessageBoxIconType::NoIcon, "KORG WAVESTATION", s.substring(0, 1500)); }
void Gui::importFile() { chooser = std::make_unique<FileChooser>("Import SysEx", WsProcessor::assetFolder(), "*.syx;*.zip"); chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, s = SafePointer<Gui>(this)](const FileChooser& c) { if (s && c.getResult() != File()) { report(p.importSysexFile(c.getResult())); panel.refresh(); } }); }
void Gui::exportFile() { const int b = panel.exportBank; chooser = std::make_unique<FileChooser>("Export bank", WsProcessor::assetFolder().getChildFile(String(ws::kBankNames[b]) + ".syx"), "*.syx"); chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this, b, s = SafePointer<Gui>(this)](const FileChooser& c) { if (s && c.getResult() != File()) report(p.exportSysexBank(c.getResult().withFileExtension("syx"), b)); }); }
void Gui::showSettings(bool on) { settings.reset(); if (on) { settings = makeSettings(p, [s = SafePointer<Gui>(this)] { MessageManager::callAsync([s] { if (s) s->showSettings(false); }); }, [s = SafePointer<Gui>(this)](int w) { if (s) s->setSize(w, roundToInt(float(w) * H / W)); }); addAndMakeVisible(*settings); resized(); } else grabKeyboardFocus(); repaint(); }
