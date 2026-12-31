#include "Panel.h"

#include <cmath>

#include "k2/buttons.h"

namespace {

using juce::Colour;
using juce::Rectangle;

enum Kind { Main, Second, Bold };
struct Label {
    const char* text;
    float x, y;  // the middle of the baseline
    Kind kind;
};

constexpr PanelItem kItems[] = {
    {"chan+", 40, 84, 38, 18}, {"chan-", 40, 120, 38, 18}, {"edit", 40, 232, 38, 18}, {"exit", 676, 232, 38, 18},
    {"soft1", 148, 232, 38, 18}, {"soft2", 238, 232, 38, 18}, {"soft3", 328, 232, 38, 18},
    {"soft4", 418, 232, 38, 18}, {"soft5", 508, 232, 38, 18}, {"soft6", 598, 232, 38, 18},
    {"program", 122, 268, 38, 18}, {"setup", 190, 268, 38, 18}, {"quickaccess", 258, 268, 38, 18},
    {"effects", 326, 268, 38, 18}, {"midi", 394, 268, 38, 18}, {"master", 462, 268, 38, 18},
    {"song", 530, 268, 38, 18}, {"disk", 598, 268, 38, 18}, {"up", 773, 70, 38, 18}, {"left", 744, 98, 38, 18},
    {"right", 802, 98, 38, 18}, {"down", 773, 126, 38, 18}, {"minus", 883, 180, 38, 18}, {"plus", 939, 180, 38, 18},
    {"1", 1010, 56, 38, 18}, {"2", 1068, 56, 38, 18}, {"3", 1126, 56, 38, 18}, {"4", 1010, 96, 38, 18},
    {"5", 1068, 96, 38, 18}, {"6", 1126, 96, 38, 18}, {"7", 1010, 136, 38, 18}, {"8", 1068, 136, 38, 18},
    {"9", 1126, 136, 38, 18}, {"plusminus", 1010, 176, 38, 18}, {"0", 1068, 176, 38, 18},
    {"clear", 1126, 176, 38, 18}, {"cancel", 1010, 222, 56, 20}, {"enter", 1108, 222, 56, 20},
    {"hideKeyboard", 1006, 276, 74, 18}, {"settings", 1090, 276, 74, 18}, {"volume", 20, 330, 32, 20}, {"dataSlider", 66, 490, 32, 20},
    {"pitchWheel", 112, 406, 24, 28}, {"modWheel", 150, 476, 24, 28}, {"pressure", 188, 490, 32, 20}, {"controlPedal", 234, 490, 32, 20},
    {"footSwitch1", 282, 362, 44, 22}, {"footSwitch2", 282, 420, 44, 22},
    {"floppy", 390, 530, 220, 20}, {"scsi0", 662, 530, 230, 20}, {"scsi1", 944, 530, 230, 20},
};

constexpr Label kLabels[] = {
    {"Chan/Bank", 59, 76, Main}, {"Edit", 59, 226, Main}, {"Exit", 695, 226, Main}, {"Program", 141, 299, Main},
    {"Setup", 209, 299, Main}, {"Q Access", 277, 299, Main}, {"Effects", 345, 299, Main},
    {"MIDI", 413, 299, Bold}, {"Master", 481, 299, Main}, {"Song", 549, 299, Main}, {"Disk", 617, 299, Main},
    {"\xe2\x88\x92", 902, 193, Bold}, {"+", 958, 193, Bold}, {"1", 1029, 69, Bold}, {"ABC", 1029, 86, Second},
    {"2", 1087, 69, Bold}, {"DEF", 1087, 86, Second}, {"3", 1145, 69, Bold}, {"GHI", 1145, 86, Second},
    {"4", 1029, 109, Bold}, {"JKL", 1029, 126, Second}, {"5", 1087, 109, Bold}, {"MNO", 1087, 126, Second},
    {"6", 1145, 109, Bold}, {"PQR", 1145, 126, Second}, {"7", 1029, 149, Bold}, {"STU", 1029, 166, Second},
    {"8", 1087, 149, Bold}, {"VWX", 1087, 166, Second}, {"9", 1145, 149, Bold}, {"YZ", 1145, 166, Second},
    {"+/\xe2\x88\x92", 1029, 189, Bold}, {"UPPER/lower", 1029, 206, Second}, {"0", 1087, 189, Bold},
    {"0-9", 1087, 206, Second}, {"CLR", 1145, 189, Bold}, {"Space", 1145, 206, Second}, {"Cancel", 1038, 236.5f, Main},
    {"Enter", 1136, 236.5f, Main}, {"Keyboard", 1043, 289.5f, Main}, {"Settings", 1127, 289.5f, Main}, {"Volume", 36, 532, Main},
    {"Data", 82, 532, Main}, {"Pitch", 124, 532, Main}, {"Mod", 162, 532, Main}, {"Pressure", 204, 532, Main}, {"Pedal", 250, 532, Main},
    {"1", 304, 377, Bold}, {"2", 304, 435, Bold}, {"Switch", 304, 356, Main}, {"Pedals", 304, 532, Main},
    {"Floppy", 367, 544, Main}, {"SCSI 0", 639, 544, Main}, {"SCSI 1", 921, 544, Main},
};

// The sections of the panel: left, top, right and end of each. The display and its buttons, the arrows, the wheel, the numbers.
constexpr float kSections[][4] = {{20, 44, 730, 304}, {736, 44, 868, 252}, {874, 44, 988, 252}, {994, 44, 1184, 252}};

constexpr float kSliderTop = 330, kSliderEnd = 510, kTravelTop = 336, kTravelEnd = 504;  // of the sliders, and the wheels
struct Look {
    Colour paper, ink;
};
const Look kLooks[] = {{Colour(0xffb9cfe8), Colour(0xff14233f)}, {Colour(0xff2f51b4), Colour(0xfff4eedd)}};  // light, dark
// The two looks of this emulator: slate with amber, and an indigo one like the K2VX's case.
struct Skin {
    Colour back, panel, rim;       // the case, the panel in it, and its edge
    Colour line, second, letters;  // the accent, the second lettering, and the other
    Colour slot, slider, wheel, mark;  // where a slider or wheel moves, these two, and the line on them
    Colour recess, button, pressed;
    Colour ring, ringEnd, dimple, dimpleEnd, hollow, hollowEnd;  // of the Alpha Wheel, from above to below
};
const Skin kSkins[] = {
    {Colour(0xff10141a), Colour(0xff1b222b), Colour(0xff2b3541), Colour(0xffe9a13b), Colour(0xffe0b26c), Colour(0xffe9eef4),
     Colour(0xff080b0f), Colour(0xffaab4c0), Colour(0xff8793a1), Colour(0xff10141a), Colour(0xff070a0d), Colour(0xff323d4a), Colour(0xffb87a22),
     Colour(0xffe9a13b), Colour(0xff8a5a17), Colour(0xfff0b862), Colour(0xffd8902c), Colour(0xff9a6519), Colour(0xfff3c57d)},
    {Colour(0xff2e2c72), Colour(0xff1f2950), Colour(0xff151838), Colour(0xff3c8f80), Colour(0xff62b5a4), Colour(0xffeef0f4),
     Colour(0xff12152f), Colour(0xff1c1d22), Colour(0xff1c1d22), Colour(0xffe4e6ea), Colour(0xff0b0e20), Colour(0xff1b1c21), Colour(0xff666c7c),
     Colour(0xff34363c), Colour(0xff1a1b1f), Colour(0xff5a5d64), Colour(0xff34363c), Colour(0xff08090a), Colour(0xff2a2c31)},
};
constexpr const char* kDisclaimer = "An unofficial emulator of the Kurzweil K2000. Not made or endorsed by Kurzweil.";
constexpr float kPress = 8, kPressed = 80;  // from where a key was struck, downward: pressure begins, and is full

const k2::ButtonName* button(const char* id) {
    for (const auto& b : k2::kButtons)
        if (!std::strcmp(b.name, id)) return &b;
    return nullptr;
}

const PanelItem* itemAt(juce::Point<float> p) {
    for (const auto& i : kItems)
        if (i.area().expanded(3).contains(p)) return &i;
    return nullptr;
}

bool is(const PanelItem& i, const char* id) { return !std::strcmp(i.id, id); }
int driveOf(const PanelItem& i) { return is(i, "floppy") ? 0 : is(i, "scsi0") ? 1 : is(i, "scsi1") ? 2 : -1; }
bool isWheel(const PanelItem& i) { return is(i, "pitchWheel") || is(i, "modWheel"); }
bool isSwitch(const PanelItem& i) { return is(i, "footSwitch1") || is(i, "footSwitch2"); }
bool isSlider(const PanelItem& i) { return is(i, "volume") || is(i, "dataSlider") || is(i, "pressure") || is(i, "controlPedal"); }

// The whole column that a slider or wheel moves in.
Rectangle<float> column(const PanelItem& i) {
    return isWheel(i) ? Rectangle<float>(i.x, kTravelTop, i.w, kTravelEnd - kTravelTop) : Rectangle<float>(i.x, kSliderTop, i.w, kSliderEnd - kSliderTop);
}

// Keys 36 to 96. White ones first in width, black ones on their edges.
bool isBlack(int key) { return 0x54A >> key % 12 & 1; }
Rectangle<float> keyArea(int key) {
    const auto all = Panel::keys();
    const float width = all.getWidth() / 36;
    int white = 0;
    for (int k = 36; k < key; ++k) white += !isBlack(k);
    const float x = all.getX() + float(white) * width;
    return isBlack(key) ? Rectangle<float>(x - .3f * width, all.getY(), .6f * width, 118) : Rectangle<float>(x, all.getY(), width, all.getHeight());
}

int keyAt(juce::Point<float> p) {
    for (bool black : {true, false})
        for (int k = 36; k <= 96; ++k)
            if (isBlack(k) == black && keyArea(k).contains(p)) return k;
    return -1;
}

}  // namespace

const std::vector<PanelItem>& Panel::items() {
    static const std::vector<PanelItem> all(std::begin(kItems), std::end(kItems));
    return all;
}

Panel::Panel(K2Processor& p) : AudioProcessorEditor(p), processor_(p), settings_(p) {
    post = [this](const k2::app::PanelEvent& e) { processor_.withEngine([&](k2::app::Engine& engine) { engine.post(e); }); };
    setOpaque(true);
    addChildComponent(settings_);
    setResizable(true, true);
    hidden_ = p.settings().getBoolValue("hideKeyboard");
    fit(juce::jlimit(int(kWidth * .6f), int(kWidth * 2), p.settings().getIntValue("panelWidth", int(kWidth))));
    settings_.onVisibility = [this] { fit(getWidth()); };
    startTimerHz(30);
    timerCallback();
}

Panel::~Panel() {
    release();
    auto& s = processor_.settings();
    if (s.getIntValue("panelWidth", int(kWidth)) != getWidth()) {
        processor_.reloadSettings();
        s.setValue("panelWidth", getWidth());
    }
}

void Panel::fit(int width) {
    auto& c = *getConstrainer();
    c.setFixedAspectRatio(double(kWidth) / double(height()));
    c.setSizeLimits(int(kWidth * .6f), int(height() * .6f), int(kWidth * 2), int(height() * 2));
    setSize(width, juce::roundToInt(float(width) * height() / kWidth));
}

void Panel::redraw(Rectangle<float> r) { repaint(onScreen(r).getSmallestIntegerContainer().expanded(2)); }

void Panel::timerCallback() {
    k2::app::Picture p;
    bool fresh = false;
    const bool dark = processor_.settings().getBoolValue("darkDisplay"), turned = dark != dark_;
    dark_ = dark;
    if (turned) redraw(display());
    if (const bool indigo = processor_.settings().getBoolValue("indigo"); indigo != indigo_) {
        indigo_ = indigo;
        repaint();
    }
    const bool on = processor_.withEngine([&](k2::app::Engine& e) { fresh = e.picture(p, turned || !image_.isValid()); });
    if (fresh) {
        if (p.leds != picture_.leds) redraw({122, 268, 540, 20});
        picture_ = p;
        const Colour paper = kLooks[dark].paper, ink = paper.interpolatedWith(kLooks[dark].ink, juce::jlimit(.1f, 1.f, float(p.contrast) / 64));
        constexpr int n = 6;  // each pixel of the K2000 is n x n here, so that scaling leaves it sharp
        image_ = juce::Image(juce::Image::RGB, 240 * n, 64 * n, false);
        juce::Image::BitmapData bits(image_, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 64 * n; ++y)
            for (int x = 0; x < 240 * n; ++x) {
                const int column = x / n;
                bits.setPixelColour(x, y, p.pixels[size_t(y / n * 30 + column / 8)] >> (7 - column % 8) & 1 ? ink : paper);
            }
        redraw(display());
    }
    const auto message = processor_.message();
    const auto os = processor_.os();
    if (on != on_ || message != message_ || os != os_) {
        on_ = on;
        os_ = os;
        message_ = message;
        repaint();
    }
    for (size_t d = 0; d < disks_.size(); ++d)
        if (auto text = processor_.drives().text(k2::Drive(d)); text != disks_[d]) {
            disks_[d] = std::move(text);
            redraw({340, 525, 850, 30});
        }
    const auto& parameters = processor_.getParameters();
    for (int i = 0; i < parameters.size(); ++i)
        if (const float v = parameters[i]->getValue(); v != shown_[size_t(i)]) {
            shown_[size_t(i)] = v;
            redraw({20, 325, 320, 190});
        }
}

Rectangle<float> Panel::handle(const PanelItem& i) const {
    if (!isWheel(i) && !isSlider(i)) return i.area();
    const auto c = column(i);
    return i.area().withY(c.getY() + (1 - parameter(i.id)->getValue()) * (c.getHeight() - i.h));
}

void Panel::paint(juce::Graphics& g) {
    g.addTransform(juce::AffineTransform::scale(float(getWidth()) / kWidth));
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    if (!cut()) return paintDrawing(g);
    g.fillAll(kSkins[indigo_].back);
    {
        const juce::Graphics::ScopedSaveState whole(g);
        g.reduceClipRegion(0, 0, int(kWidth), int(kCutTop));
        paintDrawing(g);
    }
    g.addTransform(juce::AffineTransform::translation(0, kCutTop - kCutEnd));
    g.reduceClipRegion(336, int(kCutEnd), int(kWidth) - 336, int(kHeight - kCutEnd));  // the drives, without the sliders' names
    paintDrawing(g);
}

void Panel::paintDrawing(juce::Graphics& g) {
    const Skin& skin = kSkins[indigo_];
    g.fillAll(skin.back);
    g.setColour(skin.rim);
    g.fillRoundedRectangle(8, 8, 1184, 300, 6);
    g.setColour(skin.panel);
    g.fillRoundedRectangle(9, 9, 1182, 298, 5);
    for (const auto& [left, top, right, end] : kSections) {
        const Rectangle<float> section(left, top, right - left, end - top);
        g.setColour(skin.panel.brighter(.06f));
        g.fillRoundedRectangle(section, 8);
        g.setColour(skin.rim.brighter(.15f));
        g.drawRoundedRectangle(section.reduced(.5f), 8, 1);
        g.setColour(skin.line);
        g.fillRoundedRectangle(section.withHeight(2).reduced(12, 0), 1);
    }
    g.setColour(skin.line);
    g.fillRoundedRectangle(22, 17, 4, 20, 2);
    g.setColour(skin.letters);
    g.setFont(letters_->bold(24));
    g.drawSingleLineText("K2000", 34, 35);
    g.setColour(skin.line);
    g.drawSingleLineText("UNOFFICIAL", 104, 35);
    g.setColour(skin.second);
    g.setFont(letters_->regular(12));
    if (!(on_ && message_.isNotEmpty())) g.drawSingleLineText(kDisclaimer, 1178, 32, juce::Justification::right);
    if (os_.isNotEmpty()) {
        g.setColour(skin.second);
        g.setFont(letters_->regular(14));
        g.drawSingleLineText("OS v" + os_, 226, 34);
    }

    g.setColour(Colour(0xff08090a));
    g.fillRoundedRectangle(110, 50, 564, 168, 4);
    if (on_ && image_.isValid()) {
        g.drawImage(image_, display());
    } else {
        g.setColour(kLooks[dark_].paper);
        g.fillRect(display());
        g.setColour(kLooks[dark_].ink);
        g.setFont(letters_->regular(17));
        g.drawFittedText(message_, display().reduced(16).toNearestInt(), juce::Justification::centred, 5);
    }
    if (on_ && message_.isNotEmpty()) {
        g.setColour(Colour(0xffffc060));
        g.setFont(letters_->regular(14));
        g.drawFittedText(message_, 340, 9, 836, 32, juce::Justification::centredLeft, 2);
    }

    for (const auto& i : kItems) {
        const auto* b = button(i.id);
        if (isSlider(i) || isWheel(i)) {
            const auto c = column(i);
            g.setColour(skin.slot);
            if (isWheel(i)) g.fillRoundedRectangle(c.expanded(3, 0), 8);
            else g.fillRoundedRectangle(c.withSizeKeepingCentre(6, c.getHeight()), 3);
            const auto h = handle(i);
            g.setColour(isWheel(i) ? skin.wheel : skin.slider);
            g.fillRoundedRectangle(h, 4);
            g.setColour(skin.mark);
            g.fillRect(h.withSizeKeepingCentre(h.getWidth() - 6, 1.5f));
            continue;
        }
        if (const int d = driveOf(i); d >= 0) {
            const auto& name = disks_[size_t(d)];
            g.setColour(skin.slot);
            g.fillRoundedRectangle(i.area(), 3);
            g.setColour(name.isEmpty() ? Colour(0xff6d737d) : skin.letters);
            g.setFont(letters_->regular(13));
            g.drawText(name.isEmpty() ? "Empty" : name, i.area().reduced(8, 0), juce::Justification::centredLeft);
            continue;
        }
        const bool down = b ? std::find(pressed_.begin(), pressed_.end(), int(b->code)) != pressed_.end() : isSwitch(i) && parameter(i.id)->getValue() > .5f;
        g.setColour(skin.recess);  // the recess, the button in it, and the light on its upper edge
        g.fillRoundedRectangle(i.area().expanded(1), 4);
        const Colour face = down ? skin.pressed : skin.button;
        g.setGradientFill(juce::ColourGradient::vertical(face.brighter(.12f), i.y, face.darker(.15f), i.y + i.h));
        g.fillRoundedRectangle(i.area().reduced(.5f), 3);
        g.setColour(face.brighter(.45f));
        g.fillRect(i.x + 3, i.y + 1, i.w - 6, 1.f);
        if (b && int(b->code) >> 3 == 8) {
            g.setColour(on_ && picture_.leds >> (int(b->code) & 7) & 1 ? Colour(0xffff4030) : Colour(0xff4a1712));
            g.fillEllipse(i.x + 45, i.y + 5, 8, 8);
        }
        const auto c = i.area().getCentre();
        const int turn = is(i, "up") || is(i, "chan+") ? 0 : is(i, "right") ? 1 : is(i, "down") || is(i, "chan-") ? 2 : is(i, "left") ? 3 : -1;
        if (turn < 0) continue;
        const auto place = juce::AffineTransform::rotation(float(turn) * juce::MathConstants<float>::halfPi).translated(c);
        juce::Path arrow;
        g.setColour(skin.letters);
        if (is(i, "chan+") || is(i, "chan-")) {  // wide and hollow
            arrow.addTriangle(0, -4, 9, 4, -9, 4);
            g.strokePath(arrow, juce::PathStrokeType(1.4f), place);
        } else {
            arrow.addTriangle(0, -5, 5.5f, 4.5f, -5.5f, 4.5f);
            g.fillPath(arrow, place);
        }
    }
    for (const auto& l : kLabels) {
        const juce::String words = juce::CharPointer_UTF8(l.text);
        g.setColour(l.kind == Second ? skin.second : skin.letters);
        if (l.kind == Main) {
            letters_->draw(g, words, l.x, l.y, 13);
            continue;
        }
        g.setFont(l.kind == Bold ? letters_->bold(13) : letters_->regular(11.5f));
        g.drawSingleLineText(words, juce::roundToInt(l.x), juce::roundToInt(l.y), juce::Justification::horizontallyCentred);
    }

    const auto disc = [&](Rectangle<float> r, Colour top, Colour bottom) {
        g.setGradientFill(juce::ColourGradient::vertical(top, r.getY(), bottom, r.getBottom()));
        g.fillEllipse(r);
    };
    disc(wheel(), Colour(0xff060708), Colour(0xff0e1013));                // its side
    disc(wheel().reduced(3), skin.ring, skin.ringEnd);
    disc(wheel().reduced(6.5f), Colour(0xff1d2024), Colour(0xff131518));  // the face
    const auto dimple = Rectangle<float>(33, 33).withCentre(wheel().getCentre().getPointOnCircumference(28, dial_));
    disc(dimple, skin.dimple, skin.dimpleEnd);
    disc(dimple.reduced(1.2f), skin.hollow, skin.hollowEnd);  // with the light from above

    for (bool black : {false, true})
        for (int k = 36; k <= 96; ++k) {
            if (isBlack(k) != black) continue;
            const auto r = keyArea(k);
            g.setColour(k == key_ ? Colour(0xffe9a13b) : black ? Colour(0xff15161a) : Colour(0xfff3f1ea));
            g.fillRect(r);
            if (!black) {
                g.setColour(Colour(0xff333333));
                g.drawRect(r, 1);
            }
        }
}

void Panel::resized() {
    settings_.setBounds(0, 0, int(kWidth), int(kHeight));
    settings_.setTransform(juce::AffineTransform::scale(float(getWidth()) / kWidth));
}

void Panel::playKey(juce::Point<float> p) {
    const int key = keyAt(p);
    if (key < 0 || key == key_) return;  // past the end of the keyboard the last one stays held
    if (key_ >= 0) post({k2::app::PanelEvent::Key, uint8_t(key_), 0});
    key_ = key;
    const auto r = keyArea(key);
    post({k2::app::PanelEvent::Key, uint8_t(key), int16_t(juce::jlimit(1, 127, 1 + int(127 * (p.y - r.getY()) / r.getHeight())))});
    redraw(keys());
}

void Panel::release() {
    if (code_ >= 0) post({k2::app::PanelEvent::Button, uint8_t(code_), 0});
    if (key_ >= 0) post({k2::app::PanelEvent::Key, uint8_t(key_), 0});
    if (held_) {
        const auto id = held_->paramID;
        if (id == "pressure" && key_ >= 0) held_->setValueNotifyingHost(from_);
        if (id == "pitchWheel") held_->setValueNotifyingHost(.5f);
        if (id.startsWith("footSwitch")) held_->setValueNotifyingHost(0);
        held_->endChangeGesture();
    }
    code_ = key_ = -1;
    held_ = nullptr;
    turning_ = false;
    pressed_.clear();
    repaint();
}

void Panel::mouseDown(const juce::MouseEvent& e) {
    release();  // of a second mouse button
    const auto p = uncut(at(e));
    const bool right = e.mods.isPopupMenu();
    if (wheel().contains(p) && !right) {
        turning_ = true;
        angle_ = wheel().getCentre().getAngleToPoint(p);
        turned_ = 0;
        return;
    }
    if (keys().contains(p) && !right) {
        fromY_ = p.y;
        return playKey(p);
    }
    const PanelItem* hit = itemAt(p);
    for (const auto& i : kItems)
        if ((isSlider(i) || isWheel(i)) && column(i).contains(p)) hit = &i;
    if (!hit) return;
    if (is(*hit, "settings")) {
        settings_.open();
    } else if (is(*hit, "hideKeyboard")) {
        auto& s = processor_.settings();
        processor_.reloadSettings();
        s.setValue("hideKeyboard", hidden_ = !hidden_);
        fit(getWidth());
    } else if (const int d = driveOf(*hit); d >= 0) {
        diskMenu(*hit, k2::Drive(d));
    } else if (const auto* b = button(hit->id)) {
        const int pair = k2::pairCode(b->code);
        if (right && pair < 0) return;
        code_ = right ? pair : int(b->code);
        for (const auto& other : k2::kButtons)
            if (other.code == b->code || (right && k2::pairCode(other.code) == pair)) pressed_.push_back(int(other.code));
        post({k2::app::PanelEvent::Button, uint8_t(code_), 1});
        redraw({0, 50, kWidth, 250});
    } else if (auto* parameterHit = parameter(hit->id)) {
        parameterHit->beginChangeGesture();
        if (isSwitch(*hit) && right) {  // stays as it is
            parameterHit->setValueNotifyingHost(parameterHit->getValue() > .5f ? 0.f : 1.f);
            parameterHit->endChangeGesture();
            return;
        }
        held_ = parameterHit;
        if (isSwitch(*hit)) held_->setValueNotifyingHost(1);
        from_ = held_->getValue();
        fromY_ = p.y;
    }
}

void Panel::mouseDrag(const juce::MouseEvent& e) {
    const auto p = at(e);
    if (key_ >= 0) {
        playKey({p.x, juce::jlimit(keys().getY(), keys().getBottom() - 1, p.y)});
        if (!held_ && p.y > fromY_ + kPress) {
            held_ = parameter("pressure");
            held_->beginChangeGesture();
            from_ = held_->getValue();
        }
        if (held_) held_->setValueNotifyingHost(juce::jlimit(from_, 1.f, from_ + (1 - from_) * (p.y - fromY_ - kPress) / kPressed));
        return;
    }
    if (turning_) {
        const float angle = wheel().getCentre().getAngleToPoint(p), pi = juce::MathConstants<float>::pi;
        const float moved = std::remainder(angle - angle_, 2 * pi);
        angle_ = angle;
        turned_ += moved;
        dial_ += moved;
        constexpr float click = juce::MathConstants<float>::twoPi / 36;  // the real wheel has 36 in a turn
        const int clicks = int(turned_ / click + (turned_ > 0 ? .01f : -.01f));
        turned_ -= float(clicks) * click;
        if (clicks) post({k2::app::PanelEvent::Wheel, 0, int16_t(clicks)});
        return redraw(wheel());
    }
    if (!held_ || held_->paramID.startsWith("footSwitch")) return;
    for (const auto& i : kItems)
        if (held_->paramID == i.id) held_->setValueNotifyingHost(juce::jlimit(0.f, 1.f, from_ + (fromY_ - p.y) / (column(i).getHeight() - i.h)));
}

void Panel::mouseUp(const juce::MouseEvent&) { release(); }

void Panel::tell(const juce::String& text) {
    if (text.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "K2000 Unofficial", text, {}, this);
}

void Panel::choose(const juce::String& title, const juce::String& pattern, int mode, std::function<bool(const juce::Array<juce::File>&, juce::String&)> use) {
    auto& s = processor_.settings();
    chooser_ = std::make_unique<juce::FileChooser>(title, juce::File(s.getValue("diskFolder", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getFullPathName())), pattern);
    chooser_->launchAsync(mode, [this, use = std::move(use)](const juce::FileChooser& c) {
        const auto files = c.getResults();
        if (files.isEmpty()) return;
        auto& settings = processor_.settings();
        processor_.reloadSettings();
        settings.setValue("diskFolder", files[0].getParentDirectory().getFullPathName());
        juce::String err;
        use(files, err);
        tell(err);
    });
}

void Panel::diskMenu(const PanelItem& item, k2::Drive d) {
    using Browser = juce::FileBrowserComponent;
    using Files = juce::Array<juce::File>;
    auto& drives = processor_.drives();
    const bool floppy = d == k2::Drive::Floppy;
    juce::PopupMenu menu;
    menu.addItem(floppy ? "Open a floppy image..." : "Open a hard disk or CD image...", [this, d, &drives] {
        choose("Open a disk image", "*", Browser::openMode | Browser::canSelectFiles, [d, &drives](const Files& f, juce::String& err) { return drives.insert(d, f[0], err); });
    });
    if (d == k2::Drive::Scsi1)
        menu.addItem("Open K2000 files...", [this, &drives] {
            choose("Open K2000 files", "*.krz;*.k25;*.k26;*.mid;*.wav;*.aif;*.aiff;*.KRZ;*.K25;*.K26;*.MID;*.WAV;*.AIF", Browser::openMode | Browser::canSelectFiles | Browser::canSelectMultipleItems,
                   [&drives](const Files& f, juce::String& err) { return drives.insertFiles(f, err); });
        });
    menu.addItem(floppy ? "New floppy..." : "New hard disk (32 MB)...", [this, d, &drives] {
        choose("Name of the new disk image", "*.img", Browser::saveMode | Browser::canSelectFiles, [d, &drives](const Files& f, juce::String& err) {
            return drives.createEmpty(d, f[0].getFileExtension().isEmpty() ? f[0].withFileExtension("img") : f[0], err);
        });
    });
    menu.addSeparator();
    menu.addItem("Eject", drives.text(d).isNotEmpty() || drives.problem().isNotEmpty(), false, [this, d, &drives] {
        juce::String err;
        if (!drives.eject(d, err)) tell(err);
    });
    const auto area = onScreen(item.area()).getSmallestIntegerContainer();
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(area)).withDeletionCheck(*this));
}

// On a drive: into that one. Elsewhere it goes by what it is.
void Panel::filesDropped(const juce::StringArray& names, int x, int y) {
    juce::Array<juce::File> files;
    for (const auto& n : names) files.add(juce::File(n));
    const PanelItem* hit = itemAt(uncut(juce::Point<int>(x, y).toFloat() / (float(getWidth()) / kWidth)));
    const int d = hit ? driveOf(*hit) : -1;
    auto& drives = processor_.drives();
    juce::String err;
    if (d >= 0 && files.size() == 1 && !files[0].isDirectory() && !Drives::isK2000File(files[0])) drives.insert(k2::Drive(d), files[0], err);
    else drives.drop(files, err);
    tell(err);
}

// Over the wheel or the display: one click a notch, down for the next program, as in any list. A touchpad's small steps are added up.
void Panel::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    const auto p = at(e);
    if (!wheel().contains(p) && !display().contains(p)) return;
    int clicks = w.deltaY > 0 ? -1 : w.deltaY < 0 ? 1 : 0;
    if (w.isSmooth) {
        turned_ -= w.deltaY * 10;
        clicks = int(turned_);
        turned_ -= float(clicks);
    }
    if (!clicks) return;
    post({k2::app::PanelEvent::Wheel, 0, int16_t(clicks)});
    dial_ += float(clicks) * juce::MathConstants<float>::twoPi / 36;
    redraw(wheel());
}
