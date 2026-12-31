#include "Art.h"

#include "Artwork.h"
#include "Fonts.h"

namespace {

using juce::Path;
using juce::Rectangle;

constexpr struct { const char* name; int x, y, w, h; } kParts[] = {
#include "ArtParts.inc"
};

Path arrow(Rectangle<float> r, int turn) {  // 0: up, then clockwise
    Path p;
    const auto c = r.getCentre();
    const float across = (turn % 2 ? r.getHeight() : r.getWidth()) / 2, along = (turn % 2 ? r.getWidth() : r.getHeight()) / 2;
    p.addTriangle(0, -along, across, along, -across, along);
    p.applyTransform(juce::AffineTransform::rotation(float(turn) * juce::MathConstants<float>::halfPi).translated(c));
    return p;
}

Path stroked(const Path& line, float width) {
    Path p;
    juce::PathStrokeType(width).createStrokedPath(p, line);
    return p;
}

Path gear(juce::Point<float> c, float outer, float inner, float hole) {
    Path p;
    constexpr int teeth = 8;
    constexpr float step = juce::MathConstants<float>::twoPi / teeth;
    bool first = true;
    for (int i = 0; i < teeth; ++i) {
        const float a = float(i) * step;
        for (auto [radius, off] : {std::pair{inner, -.31f}, {outer, -.17f}, {outer, .17f}, {inner, .31f}}) {
            const auto at = c.getPointOnCircumference(radius, a + off * step * 1.05f);
            if (std::exchange(first, false)) p.startNewSubPath(at);
            else p.lineTo(at);
        }
    }
    p.closeSubPath();
    p = p.createPathWithRoundedCorners(1);
    p.addEllipse(Rectangle<float>(2 * hole, 2 * hole).withCentre(c));
    p.setUsingNonZeroWinding(false);
    return p;
}

// Exactly as many pixels as on the screen, each the mean of what it covers.
juce::Image scaledTo(const juce::Image& from, int width, int height) {
    const int w = from.getWidth(), h = from.getHeight();
    if (w == width && h == height) return from;
    if (width > w || height > h) return from.rescaled(width, height, juce::Graphics::highResamplingQuality);
    struct Span { int first; std::vector<float> weights; };
    const auto spans = [](int source, int target) {
        std::vector<Span> all;
        for (int i = 0; i < target; ++i) {
            const double a = double(i) * source / target, b = double(i + 1) * source / target;
            Span s{int(a), {}};
            for (int k = int(a); k < std::min(source, int(std::ceil(b - 1e-9))); ++k) s.weights.push_back(float((std::min(b, k + 1.) - std::max(a, double(k))) / (b - a)));
            all.push_back(std::move(s));
        }
        return all;
    };
    const auto columns = spans(w, width), rows = spans(h, height);
    const auto format = from.hasAlphaChannel() ? juce::Image::ARGB : juce::Image::RGB;
    const auto source = from.convertedToFormat(format);
    juce::Image to(format, width, height, false);
    const int colours = from.hasAlphaChannel() ? 4 : 3;
    const juce::Image::BitmapData in(source, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData out(to, juce::Image::BitmapData::writeOnly);
    std::vector<float> line(size_t(w * colours));
    for (int y = 0; y < height; ++y) {
        std::fill(line.begin(), line.end(), 0.f);
        for (size_t k = 0; k < rows[size_t(y)].weights.size(); ++k) {
            const float weight = rows[size_t(y)].weights[k];
            const auto* p = in.getLinePointer(rows[size_t(y)].first + int(k));
            for (int x = 0; x < w; ++x)
                for (int c = 0; c < colours; ++c) line[size_t(x * colours + c)] += weight * float(p[x * in.pixelStride + c]);
        }
        auto* q = out.getLinePointer(y);
        for (int x = 0; x < width; ++x)
            for (int c = 0; c < colours; ++c) {
                float sum = 0;
                const auto& s = columns[size_t(x)];
                for (size_t k = 0; k < s.weights.size(); ++k) sum += s.weights[k] * line[(size_t(s.first) + k) * size_t(colours) + size_t(c)];
                q[x * out.pixelStride + c] = juce::uint8(juce::jlimit(0, 255, int(sum + .5f)));
            }
    }
    return to;
}

}  // namespace

const std::vector<Art::Print>& Art::prints() {
    static const std::vector<Print> all = {
#include "Printing.inc"
    };
    return all;
}

Art::Art() {
    panel_ = juce::ImageFileFormat::loadFrom(Artwork::panel_jpg, size_t(Artwork::panel_jpgSize)).convertedToFormat(juce::Image::RGB);
    parts_ = juce::ImageFileFormat::loadFrom(Artwork::parts_png, size_t(Artwork::parts_pngSize));
    const auto face = [this](Print::Kind k, const char* data, int size) { faces_[size_t(k)] = juce::Typeface::createSystemTypefaceFor(data, size_t(size)); };
    face(Print::Title, Fonts::BarlowSemiBold_ttf, Fonts::BarlowSemiBold_ttfSize);
    face(Print::Label, Fonts::BarlowCondensedSemiBold_ttf, Fonts::BarlowCondensedSemiBold_ttfSize);
    faces_[Print::Small] = faces_[Print::Label];
    face(Print::Button, Fonts::SofiaSansSemiCondensedSemiBold_ttf, Fonts::SofiaSansSemiCondensedSemiBold_ttfSize);
    face(Print::Enter, Fonts::SofiaSansCondensedBold_ttf, Fonts::SofiaSansCondensedBold_ttfSize);
    faces_[Print::Key] = faces_[Print::Enter];
    face(Print::Tab, Fonts::SofiaSansSemiCondensedMedium_ttf, Fonts::SofiaSansSemiCondensedMedium_ttfSize);
    face(Print::Vast, Fonts::SofiaSansCondensedRegular_ttf, Fonts::SofiaSansCondensedRegular_ttfSize);
    face(Print::Logo, Fonts::EncodeSansCondensedBlack_ttf, Fonts::EncodeSansCondensedBlack_ttfSize);
    face(Print::Thin, Fonts::FiraSansCondensedItalic_ttf, Fonts::FiraSansCondensedItalic_ttfSize);
    face(Print::Heavy, Fonts::ArimoSemiBoldItalic_ttf, Fonts::ArimoSemiBoldItalic_ttfSize);

    const auto add = [this](Path p, juce::uint32 colour = 0xffffffff) { symbols_.push_back({p.getBounds(), std::move(p), colour}); };
    add(arrow({21, 17, 18.5f, 22.5f}, 3), 0xffd4d4d4);
    add(arrow({624, 20.2f, 15.5f, 17.6f}, 3), 0xffd9d9d9);
    add(arrow({1101.5f, 20.2f, 15.5f, 17.6f}, 1), 0xffd9d9d9);
    add(gear({1562.3f, 29}, 11.4f, 8.4f, 3.9f), 0xffdcdcdc);
    Path line;
    line.addRectangle(1641, 30.2f, 16.5f, 1.8f);
    add(line, 0xffe6e6e6);
    line.clear();
    line.addRectangle(1690, 22.4f, 14.6f, 13.8f);
    add(stroked(line, 1.9f), 0xffe6e6e6);
    line.clear();
    line.startNewSubPath(1737.6f, 22.4f), line.lineTo(1751.4f, 36.2f), line.startNewSubPath(1751.4f, 22.4f), line.lineTo(1737.6f, 36.2f);
    add(stroked(line, 2), 0xffe6e6e6);
    add(arrow({717.3f, 255.8f, 11, 10}, 0));
    add(arrow({717.3f, 303.4f, 11, 10.2f}, 2));
    add(arrow({1196.2f, 238.2f, 11, 10}, 0));
    add(arrow({1164.8f, 277, 10.8f, 11}, 3));
    add(arrow({1227.8f, 277, 10.8f, 11}, 1));
    add(arrow({1196.2f, 316.5f, 11, 10}, 2));
    Path dot;
    dot.addEllipse(1511.3f, 346, 3.2f, 3.2f);
    add(dot);
    line.clear();  // light and dark, of the display
    line.addRoundedRectangle(766.9f, 418.9f, 6.8f, 12.8f, 3.3f);
    line.startNewSubPath(765.6f, 425.2f), line.lineTo(775, 425.2f);
    add(stroked(line, 1.35f), 0xffe8e8e8);
    dot.clear();
    for (float y : {239.7f, 263.6f, 287.f, 310.3f, 334.f, 357.2f}) dot.addEllipse(1561.6f, y - 1.6f, 3.2f, 3.2f);
    add(dot, 0xfff0f0f0);
    Path ticks;
    for (float y : {249.7f, 263.6f, 276.9f, 290.4f, 304.8f, 320.8f, 336.7f, 351.7f, 368.4f, 383.9f}) ticks.addRectangle(297.4f, y - .8f, 13.4f, 1.6f);
    for (float y : {250.8f, 266.9f, 276.7f, 290.4f, 304.8f, 320.7f, 337.7f, 353.7f, 368.7f, 383.9f}) ticks.addRectangle(372.2f, y - .8f, 13.2f, 1.6f);
    add(ticks, 0xffeeeeee);
    line.clear();
    line.addRectangle(486, 176.3f, 1056.5f, 1.85f);
    add(line, 0xffaaea9c);
}

void Art::panel(juce::Graphics& g, int width, int height) {
    const float scale = juce::jmax(.1f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w = juce::jmax(1, juce::roundToInt(float(width) * scale)), h = juce::jmax(1, juce::roundToInt(float(height) * scale));
    if (scaled_.getWidth() != w || scaled_.getHeight() != h) {
        scaled_ = scaledTo(panel_, w, h).createCopy();
        juce::Graphics to(scaled_);
        to.addTransform(juce::AffineTransform::scale(float(w) / kWidth, float(h) / kHeight));
        printing(to);
    }
    const juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::scale(1 / scale));
    g.drawImageAt(scaled_, 0, 0);
}

void Art::wheel(juce::Graphics& g, Rectangle<float> slot, float angle) const {
    constexpr float radius = 190, ridge = .0535f;  // in the picture's double size; the angle between two ridges
    const auto area = (slot * 2).toNearestInt();
    const auto from = panel_.getClippedImage(area).createCopy();
    const int w = from.getWidth(), h = from.getHeight();
    juce::Image to(juce::Image::RGB, w, h, false);
    const juce::Image::BitmapData in(from, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData out(to, juce::Image::BitmapData::writeOnly);
    const float turn = std::remainder(angle, ridge), middle = float(h) / 2;
    std::vector<float> soft(static_cast<size_t>(h)), sharp(static_cast<size_t>(h));
    for (int x = 0; x < w; ++x)
        for (int c = 0; c < 3; ++c) {
            const auto value = [&](int y) { return float(in.getPixelPointer(x, juce::jlimit(0, h - 1, y))[c]); };
            for (int y = 0; y < h; ++y) {
                float sum = 0, all = 0;
                for (int k = -12; k <= 12; ++k) {
                    const float weight = std::exp(-float(k * k) / 50.f);
                    sum += weight * value(y + k);
                    all += weight;
                }
                soft[size_t(y)] = sum / all;
                sharp[size_t(y)] = value(y) - sum / all;
            }
            for (int y = 0; y < h; ++y) {
                float v = value(y);
                if (y > 18 && y < h - 26 && std::abs(turn) > 1e-5f) {  // not the slot's own edges
                    const float a = middle + radius * std::sin(std::asin((float(y) - middle) / radius) + turn);
                    const int i = juce::jlimit(0, h - 2, int(a));
                    v = soft[size_t(y)] + sharp[size_t(i)] + (a - float(i)) * (sharp[size_t(i) + 1] - sharp[size_t(i)]);
                }
                out.getPixelPointer(x, y)[c] = juce::uint8(juce::jlimit(0.f, 255.f, v + .5f));
            }
        }
    const float s = juce::jmax(.01f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto at = area.toFloat() / 2 * s;
    const juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::scale(1 / s));
    g.drawImageAt(scaledTo(to, juce::jmax(1, juce::roundToInt(at.getWidth())), juce::jmax(1, juce::roundToInt(at.getHeight()))), juce::roundToInt(at.getX()), juce::roundToInt(at.getY()));
}

void Art::part(juce::Graphics& g, const char* name, juce::Point<float> at, Rectangle<float> clip) const {
    for (const auto& p : kParts) {
        if (std::strcmp(p.name, name)) continue;
        const juce::Graphics::ScopedSaveState state(g);
        if (!clip.isEmpty()) g.reduceClipRegion(clip.getSmallestIntegerContainer());
        place(g, parts_, {p.x, p.y, p.w, p.h}, {at.x, at.y, float(p.w) / 2, float(p.h) / 2});
    }
}

void Art::piece(juce::Graphics& g, Rectangle<float> from, Rectangle<float> to) const {
    place(g, panel_, (from * 2).toNearestInt(), to);
}

void Art::place(juce::Graphics& g, const juce::Image& from, juce::Rectangle<int> piece, Rectangle<float> to) const {
    const float s = juce::jmax(.01f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w = juce::jmax(1, juce::roundToInt(to.getWidth() * s)), h = juce::jmax(1, juce::roundToInt(to.getHeight() * s));
    auto it = std::find_if(pieces_.begin(), pieces_.end(), [&](const Scaled& p) { return p.from == &from && p.piece == piece && p.image.getWidth() == w && p.image.getHeight() == h; });
    if (it == pieces_.end()) {
        if (pieces_.size() > 80) pieces_.clear();
        pieces_.push_back({&from, piece, scaledTo(from.getClippedImage(piece).createCopy(), w, h)});
        it = pieces_.end() - 1;
    }
    const juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::scale(1 / s));
    g.drawImageAt(it->image, juce::roundToInt(to.getX() * s), juce::roundToInt(to.getY() * s));
}

void Art::draw(juce::Graphics& g, const Print& p) const {
    const auto font = juce::Font(juce::FontOptions(faces_[size_t(p.kind)]).withPointHeight(p.size).withHorizontalScale(p.wide));
    juce::GlyphArrangement line;
    const auto text = juce::String(juce::CharPointer_UTF8(p.text));
    for (int i = 0; i < text.length(); ++i)
        if (text[i] != ' ') line.addLineOfText(font, text.substring(i, i + 1), p.x[size_t(i)], p.base);
    g.setColour(juce::Colour(p.colour));
    line.draw(g);
}

void Art::printing(juce::Graphics& g) const {
    for (const auto& p : prints()) draw(g, p);
    for (const auto& s : symbols_) draw(g, s);
}

void Art::draw(juce::Graphics& g, const Symbol& s) const {
    const juce::Colour c(s.colour);
    if (s.area.getHeight() > 15 && s.area.getHeight() < 25 && s.area.getY() < 25)
        g.setGradientFill(juce::ColourGradient::vertical(c.brighter(.6f), s.area.getY(), c.darker(.12f), s.area.getBottom()));
    else g.setColour(c);
    g.fillPath(s.path);
}

void Art::keyNames(juce::Graphics& g, Rectangle<float> key, juce::Point<float> moved) const {
    const juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::translation(moved));
    for (const auto& p : prints())
        if (key.contains(p.x.front() + 2, p.base - 4)) draw(g, p);
    for (const auto& s : symbols_)
        if (key.contains(s.area.getCentre())) draw(g, s);
}

juce::Font Art::name(float size) const { return juce::Font(juce::FontOptions(faces_[Print::Button]).withPointHeight(size)); }
juce::Font Art::readout(float size) const { return juce::Font(juce::FontOptions(faces_[Print::Vast]).withPointHeight(size)); }
