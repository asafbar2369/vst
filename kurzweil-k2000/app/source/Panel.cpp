#include "Panel.h"

#include <cmath>

#include "RomFolder.h"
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
    {"front", 846, 16, 78, 28}, {"vast", 928, 16, 78, 28}, {"effectsPage", 1010, 16, 78, 28}, {"browser", 1092, 16, 78, 28}, {"settings", 1174, 16, 82, 28},
    {"presetLess", 392, 14, 30, 32}, {"preset", 424, 14, 330, 32}, {"presetMore", 756, 14, 30, 32},
    {"chan+", 52, 118, 52, 24}, {"chan-", 52, 158, 52, 24}, {"edit", 52, 322, 52, 24}, {"exit", 896, 322, 44, 24},
    {"soft1", 184, 322, 52, 24}, {"soft2", 304, 322, 52, 24}, {"soft3", 424, 322, 52, 24},
    {"soft4", 544, 322, 52, 24}, {"soft5", 664, 322, 52, 24}, {"soft6", 784, 322, 52, 24},
    {"program", 169, 374, 52, 24}, {"setup", 259, 374, 52, 24}, {"quickaccess", 349, 374, 52, 24},
    {"effects", 439, 374, 52, 24}, {"midi", 529, 374, 52, 24}, {"master", 619, 374, 52, 24},
    {"song", 709, 374, 52, 24}, {"disk", 799, 374, 52, 24}, {"up", 1158, 104, 52, 24}, {"left", 1126, 140, 52, 24},
    {"right", 1190, 140, 52, 24}, {"down", 1158, 176, 52, 24}, {"minus", 988, 238, 52, 24}, {"plus", 1050, 238, 52, 24},
    {"1", 988, 290, 72, 26}, {"2", 1078, 290, 72, 26}, {"3", 1168, 290, 72, 26}, {"4", 988, 332, 72, 26},
    {"5", 1078, 332, 72, 26}, {"6", 1168, 332, 72, 26}, {"7", 988, 374, 72, 26}, {"8", 1078, 374, 72, 26},
    {"9", 1168, 374, 72, 26}, {"plusminus", 988, 416, 72, 26}, {"0", 1078, 416, 72, 26},
    {"clear", 1168, 416, 72, 26}, {"cancel", 988, 460, 117, 26}, {"enter", 1123, 460, 117, 26},
    {"volume", 24, 530, 32, 20}, {"dataSlider", 70, 690, 32, 20},
    {"pitchWheel", 118, 606, 26, 30}, {"modWheel", 158, 690, 26, 30}, {"pressure", 200, 690, 32, 20}, {"controlPedal", 246, 690, 32, 20},
    {"footSwitch1", 294, 552, 44, 24}, {"footSwitch2", 294, 622, 44, 24},
    {"macro1", 372, 516, 44, 44}, {"macro2", 484, 516, 44, 44}, {"macro3", 596, 516, 44, 44}, {"macro4", 708, 516, 44, 44},
    {"macro5", 820, 516, 44, 44}, {"macro6", 932, 516, 44, 44}, {"macro7", 1044, 516, 44, 44}, {"macro8", 1156, 516, 44, 44},
    {"hideKeyboard", 24, 760, 100, 22}, {"floppy", 410, 760, 210, 22}, {"scsi0", 712, 760, 230, 22}, {"scsi1", 1026, 760, 230, 22},
};

constexpr Label kLabels[] = {
    {"Chan/Bank", 78, 110, Main}, {"Edit", 78, 314, Main}, {"Exit", 918, 314, Main}, {"Program", 195, 414, Main},
    {"Setup", 285, 414, Main}, {"Q Access", 375, 414, Main}, {"Effects", 465, 414, Main},
    {"MIDI", 555, 414, Bold}, {"Master", 645, 414, Main}, {"Song", 735, 414, Main}, {"Disk", 825, 414, Main},
    {"\xe2\x88\x92", 1014, 255, Bold}, {"+", 1076, 255, Bold}, {"1", 1008, 308, Bold}, {"ABC", 1036, 307, Second},
    {"2", 1098, 308, Bold}, {"DEF", 1126, 307, Second}, {"3", 1188, 308, Bold}, {"GHI", 1216, 307, Second},
    {"4", 1008, 350, Bold}, {"JKL", 1036, 349, Second}, {"5", 1098, 350, Bold}, {"MNO", 1126, 349, Second},
    {"6", 1188, 350, Bold}, {"PQR", 1216, 349, Second}, {"7", 1008, 392, Bold}, {"STU", 1036, 391, Second},
    {"8", 1098, 392, Bold}, {"VWX", 1126, 391, Second}, {"9", 1188, 392, Bold}, {"YZ", 1216, 391, Second},
    {"+/\xe2\x88\x92", 1006, 434, Bold}, {"UPPER", 1038, 433, Second}, {"0", 1098, 434, Bold},
    {"0-9", 1126, 433, Second}, {"CLR", 1188, 434, Bold}, {"Space", 1218, 433, Second}, {"Cancel", 1046, 478, Main},
    {"Enter", 1181, 478, Main}, {"Volume", 40, 736, Main},
    {"Data", 86, 736, Main}, {"Pitch", 131, 736, Main}, {"Mod", 171, 736, Main}, {"Pressure", 216, 736, Main}, {"Pedal", 262, 736, Main},
    {"1", 316, 568, Bold}, {"2", 316, 638, Bold}, {"Switch", 316, 545, Main}, {"Pedals", 316, 736, Main},
    {"Keyboard", 74, 775, Main}, {"Floppy", 384, 775, Main}, {"SCSI 0", 684, 775, Main}, {"SCSI 1", 998, 775, Main},
};

constexpr float kSliderTop = 524, kSliderEnd = 720, kTravelTop = 530, kTravelEnd = 714;  // of the sliders, and the wheels
struct DisplayLook {
    Colour paper, ink;
};
const DisplayLook kLooks[] = {{Colour(0xffb9cfe8), Colour(0xff14233f)}, {Colour(0xff17316b), Colour(0xfff3f6ff)}};  // light, dark
struct Skin {
    Colour letters = theme::ivory, second = theme::dim, slot = theme::well, recess = theme::well, button = Colour(0xff2f3643), pressed = Colour(0xffb87a10);
};
const Skin skin;
constexpr const char* kDisclaimer = "Unofficial emulator. Not made or endorsed by Kurzweil.";
constexpr float kPress = 8, kPressed = 80;  // from where a key was struck, downward: pressure begins, and is full

const k2::ButtonName* button(const char* id) {
    for (const auto& b : k2::kButtons)
        if (!std::strcmp(b.name, id)) return &b;
    return nullptr;
}

const PanelItem* itemAt(juce::Point<float> p) {
    for (const auto& i : kItems)
        if (i.area().expanded(2).contains(p)) return &i;
    return nullptr;
}

bool is(const PanelItem& i, const char* id) { return !std::strcmp(i.id, id); }
int driveOf(const PanelItem& i) { return is(i, "floppy") ? 0 : is(i, "scsi0") ? 1 : is(i, "scsi1") ? 2 : -1; }
bool isMacro(const PanelItem& i) { return !std::strncmp(i.id, "macro", 5); }
int tabOf(const PanelItem& i) { return is(i, "front") ? 0 : is(i, "vast") ? 1 : is(i, "effectsPage") ? 2 : is(i, "browser") ? 3 : is(i, "settings") ? 4 : -1; }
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
    return isBlack(key) ? Rectangle<float>(x - .3f * width, all.getY(), .6f * width, 88) : Rectangle<float>(x, all.getY(), width, all.getHeight());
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

const char* Panel::disclaimer() { return kDisclaimer; }

Panel::Panel(K2Processor& p) : AudioProcessorEditor(p), processor_(p), librarian_(p), vast_(librarian_), effects_(librarian_), browser_(librarian_, p.settings()), settings_(p) {
    post = [this](const k2::app::PanelEvent& e) { processor_.withEngine([&](k2::app::Engine& engine) { engine.post(e); }); };
    setLookAndFeel(&look_);
    setOpaque(true);
    for (Tab t : {Vast, Effects, Browser, Setup}) addChildComponent(pageOf(t));
    setResizable(true, true);
    hidden_ = p.settings().getBoolValue("hideKeyboard");
    fit(juce::jlimit(int(kWidth * .6f), int(kWidth * 2), p.settings().getIntValue("windowWidth", int(kWidth))));
    startTimerHz(30);
    timerCallback();
}

juce::Component* Panel::pageOf(Tab t) {
    juce::Component* const all[] = {nullptr, &vast_, &effects_, &browser_, &settings_};
    return all[t];
}

void Panel::show(Tab t) {
    release();
    tab_ = t;
    changes_ = 0;  // what a page shows is worked out only while it is seen
    for (Tab other : {Vast, Effects, Browser, Setup}) pageOf(other)->setVisible(other == t);
    if (t == Setup) settings_.open();
    timerCallback();
    repaint();
}

Panel::~Panel() {
    release();
    setLookAndFeel(nullptr);
    auto& s = processor_.settings();
    if (s.getIntValue("windowWidth", int(kWidth)) != getWidth()) {
        processor_.reloadSettings();
        s.setValue("windowWidth", getWidth());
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
    const bool dark = processor_.settings().getBoolValue("darkDisplay", true), turned = dark != dark_;
    dark_ = dark;
    if (turned) redraw(display());
    uint32_t voices = 0;
    const bool on = processor_.withEngine([&](k2::app::Engine& e) {
        fresh = e.picture(p, turned || !image_.isValid());
        voices = e.voices();
    });
    if (const int machine = processor_.machine(); machine != machine_) {
        machine_ = machine;
        librarian_.reset();
    }
    if (fresh) {
        if (p.leds != picture_.leds) redraw({150, 366, 730, 40});
        picture_ = p;
        librarian_.screen(p);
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
    if (on) librarian_.tick();
    if (librarian_.changes() != changes_) {
        changes_ = librarian_.changes();
        if (tab_ == Vast) vast_.refresh();
        if (tab_ == Effects) effects_.refresh();
        if (tab_ == Browser) browser_.refresh();
        redraw({380, 8, 420, 44});
    }
    const float left = processor_.level(0), right = processor_.level(1);
    if (voices != voices_ || std::abs(left - level_[0]) + std::abs(right - level_[1]) > .002f) {
        voices_ = voices;
        level_[0] = left;
        level_[1] = right;
        redraw({40, 428, 900, 66});
    }
    const auto message = processor_.message();
    const auto os = processor_.os();
    const auto missing = processor_.missing();
    if (on != on_ || message != message_ || os != os_ || missing != missing_) {
        on_ = on;
        missing_ = missing;
        os_ = os;
        message_ = message;
        repaint();
    }
    for (size_t d = 0; d < disks_.size(); ++d)
        if (auto text = processor_.drives().text(k2::Drive(d)); text != disks_[d]) {
            disks_[d] = std::move(text);
            redraw({360, 750, 910, 40});
        }
    const auto& parameters = processor_.getParameters();
    for (int i = 0; i < parameters.size(); ++i)
        if (const float v = parameters[i]->getValue(); v != shown_[size_t(i)]) {
            shown_[size_t(i)] = v;
            redraw({12, 508, 1250, 220});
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
    g.fillAll(theme::chassis);
    {
        const juce::Graphics::ScopedSaveState whole(g);
        g.reduceClipRegion(0, 0, int(kWidth), int(kCutTop));
        paintDrawing(g);
    }
    g.addTransform(juce::AffineTransform::translation(0, kCutTop - kCutEnd));
    g.reduceClipRegion(0, int(kCutEnd), int(kWidth), int(kHeight - kCutEnd));
    paintDrawing(g);
}

void Panel::paintDrawing(juce::Graphics& g) {
    g.fillAll(theme::chassis);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff232833), 0, theme::chassis, 60));
    g.fillRect(0.f, 0.f, kWidth, 60.f);
    g.setColour(theme::amber);
    g.fillRect(0.f, 59.f, kWidth, 1.5f);
    g.setColour(theme::ivory);
    g.setFont(letters_->bold(27));
    g.drawSingleLineText("KURZWEIL", 22, 35);
    const int wide = juce::roundToInt(juce::GlyphArrangement::getStringWidth(letters_->bold(27), "KURZWEIL "));
    g.setColour(theme::amber);
    g.drawSingleLineText("K2000", 22 + wide, 35);
    g.setColour(theme::dim);
    g.setFont(letters_->regular(12));
    g.drawSingleLineText(kDisclaimer, 23, 51);

    // The preset, and the arrows to the next ones.
    const juce::Rectangle<float> preset(424, 14, 330, 32);
    g.setColour(theme::well);
    g.fillRoundedRectangle(preset, 5);
    g.setColour(theme::rim);
    g.drawRoundedRectangle(preset.reduced(.5f), 5, 1);
    if (const int id = librarian_.selected(); on_ && id) {
        g.setColour(theme::amber);
        g.setFont(letters_->regular(18));
        g.drawText(juce::String(id), preset.withWidth(50), juce::Justification::centredRight);
        g.setColour(theme::ivory);
        g.setFont(letters_->bold(19));
        g.drawText(librarian_.nameOf(id), preset.withTrimmedLeft(62), juce::Justification::centredLeft);
    }
    for (const char* id : {"presetLess", "presetMore"}) {
        const auto r = std::find_if(std::begin(kItems), std::end(kItems), [&](const PanelItem& i) { return is(i, id); })->area();
        juce::Path arrow;
        if (is(kItems[0], id)) continue;
        const float d = !std::strcmp(id, "presetLess") ? -1.f : 1.f;
        arrow.addTriangle(r.getCentreX() + 6 * d, r.getCentreY(), r.getCentreX() - 5 * d, r.getCentreY() - 8, r.getCentreX() - 5 * d, r.getCentreY() + 8);
        g.setColour(theme::amber);
        g.fillPath(arrow);
    }
    constexpr const char* kTabs[] = {"FRONT", "VAST", "EFFECTS", "PRESETS", "SETUP"};
    for (const auto& i : kItems)
        if (const int t = tabOf(i); t >= 0) {
            const bool on = t == tab_;
            g.setColour(on ? theme::amber : theme::raised);
            g.fillRoundedRectangle(i.area(), 5);
            g.setColour(on ? theme::chassis : theme::ivory);
            g.setFont(letters_->bold(15));
            g.drawText(kTabs[t], i.area(), juce::Justification::centred);
        }

    theme::section(g, {12, 66, 946, 434});
    theme::section(g, {966, 66, 302, 434});
    paintStatus(g);

    g.setColour(Colour(0xff08090a));
    g.fillRoundedRectangle(display().expanded(16, 14), 8);
    g.setColour(theme::rim);
    g.drawRoundedRectangle(display().expanded(16, 14), 8, 1);
    if (on_ && image_.isValid()) {
        g.drawImage(image_, display());
    } else {
        g.setColour(kLooks[dark_].paper);
        g.fillRect(display());
        g.setColour(kLooks[dark_].ink);
        g.setFont(letters_->regular(21));
        g.drawFittedText(message_, display().reduced(30).toNearestInt(), juce::Justification::centred, 5);
    }

    for (const auto& i : kItems) {
        if (tabOf(i) >= 0 || !std::strncmp(i.id, "preset", 6)) continue;
        if (isMacro(i)) {
            const float v = parameter(i.id)->getValue();
            theme::knob(g, i.area(), v, 0, held_ && held_->paramID == i.id);
            g.setColour(theme::ivory);
            g.setFont(letters_->regular(14));
            g.drawSingleLineText("Macro " + juce::String(i.id + 5), int(i.x + 50), int(i.y + 20));
            g.setColour(theme::aqua);
            g.setFont(letters_->regular(12));
            g.drawSingleLineText("MIDI " + juce::String(21 + juce::String(i.id + 5).getIntValue()) + ": " + juce::String(juce::roundToInt(v * 127)), int(i.x + 50), int(i.y + 36));
            continue;
        }
        const auto* b = button(i.id);
        if (isSlider(i) || isWheel(i)) {
            const auto c = column(i);
            g.setColour(skin.slot);
            if (isWheel(i)) g.fillRoundedRectangle(c.expanded(3, 0), 8);
            else g.fillRoundedRectangle(c.withSizeKeepingCentre(6, c.getHeight()), 3);
            const auto h = handle(i);
            g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff565f70), h.getY(), Colour(0xff272c36), h.getBottom()));
            g.fillRoundedRectangle(h, 4);
            g.setColour(theme::amber);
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
            g.fillEllipse(i.x + 60, i.y + 8, 8, 8);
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
    disc(wheel().reduced(3), theme::amber, Colour(0xff7a4f08));
    disc(wheel().reduced(6), Colour(0xff363d4b), Colour(0xff15181f));  // the face
    const auto dimple = Rectangle<float>(38, 38).withCentre(wheel().getCentre().getPointOnCircumference(34, dial_));
    disc(dimple, Colour(0xff4b5464), Colour(0xff272c36));
    disc(dimple.reduced(1.5f), Colour(0xff0c0e12), Colour(0xff2b313d));  // with the light from above

    for (bool black : {false, true})
        for (int k = 36; k <= 96; ++k) {
            if (isBlack(k) != black) continue;
            const auto r = keyArea(k);
            const Colour top = k == key_ ? theme::amber : black ? Colour(0xff2c3038) : Colour(0xffd9d5ca), end = k == key_ ? theme::amber.darker(.2f) : black ? Colour(0xff0c0d10) : Colour(0xfff7f4ec);
            g.setGradientFill(juce::ColourGradient::vertical(top, r.getY(), end, r.getY() + r.getHeight() * .4f));
            g.fillRect(r);
            if (!black) {
                g.setColour(Colour(0xff333333));
                g.drawRect(r, 1);
            }
        }
}

// Below the display: which voices sound, how loud it is, and what the machine is made of.
void Panel::paintStatus(juce::Graphics& g) {
    g.setFont(letters_->regular(12));
    g.setColour(theme::dim);
    g.drawSingleLineText("VOICES", 40, 447);
    for (int n = 0; n < 24; ++n) {
        g.setColour(voices_ >> n & 1 ? theme::aqua : theme::well.brighter(.08f));
        g.fillRoundedRectangle(90 + float(n) * 13, 438, 10, 10, 2);
    }
    g.setColour(theme::dim);
    g.drawSingleLineText("MIX", 428, 447);
    for (int side = 0; side < 2; ++side) {
        const juce::Rectangle<float> r(456, 437 + float(side) * 7, 220, 5);
        g.setColour(theme::well.brighter(.08f));
        g.fillRoundedRectangle(r, 2);
        const float db = juce::Decibels::gainToDecibels(level_[side], -60.f), at = juce::jlimit(0.f, 1.f, (db + 60) / 60);
        g.setColour(db > -1 ? theme::red : theme::amber);
        g.fillRoundedRectangle(r.withWidth(r.getWidth() * at), 2);
    }
    if (on_) {
        const auto has = [&](const char* start) {
            for (const auto& m : missing_)
                if (m.startsWith(start)) return false;
            return true;
        };
        const struct { const char* name; bool there; } chips[] = {{"OS v3.87C", true}, {"Setup ROM", has("su")}, {"Sample ROMs", has("pcm")}, {"Effects ROM", has("fx")}, {"Display font", has("lcd")}};
        float x = 40;
        for (const auto& c : chips) {
            const juce::String text = juce::String(c.name) + (c.there ? "" : ": empty socket");
            const float w = juce::GlyphArrangement::getStringWidth(letters_->regular(12), text) + 24;
            g.setColour(c.there ? theme::aqua : theme::faint);
            g.fillEllipse(x, 466, 7, 7);
            g.setColour(c.there ? theme::ivory : theme::dim);
            g.drawSingleLineText(text, int(x + 11), 474);
            x += w;
        }
    }
    if (on_ && message_.isNotEmpty()) {
        g.setColour(theme::amber);
        g.drawFittedText(message_, 40, 478, 900, 18, juce::Justification::centredLeft, 1, .7f);
    }
}

void Panel::resized() {
    for (Tab t : {Vast, Effects, Browser, Setup}) {
        pageOf(t)->setBounds(page());
        pageOf(t)->setTransform(juce::AffineTransform::scale(float(getWidth()) / kWidth));
    }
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
    if (const int t = tabOf(*hit); t >= 0) {
        show(Tab(t));
    } else if (is(*hit, "presetLess") || is(*hit, "presetMore")) {
        librarian_.step(is(*hit, "presetMore") ? 1 : -1);
    } else if (is(*hit, "preset")) {
        show(tab_ == Browser ? Front : Browser);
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
        redraw({0, 66, kWidth, 434});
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
        if (held_->paramID == i.id && isMacro(i)) held_->setValueNotifyingHost(juce::jlimit(0.f, 1.f, from_ + (fromY_ - p.y) / 160));
        else if (held_->paramID == i.id) held_->setValueNotifyingHost(juce::jlimit(0.f, 1.f, from_ + (fromY_ - p.y) / (column(i).getHeight() - i.h)));
}

void Panel::mouseUp(const juce::MouseEvent&) { release(); }

void Panel::tell(const juce::String& text) {
    if (text.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "KURZWEIL K2000", text, {}, this);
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
    if (d < 0 && !RomFolder::scan(files).found.empty()) {
        processor_.importRoms(files, err);
        return tell(err);
    }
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
