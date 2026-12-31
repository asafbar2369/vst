#include "Panel.h"

#include <cmath>

#include "RomFolder.h"
#include "k2/buttons.h"

namespace {

using juce::Colour;
using juce::Rectangle;
using P = PanelItem;

constexpr float kTabTop = 806, kTabHeight = 48;
constexpr P kItems[] = {
    {"back", 17, 13, 27, 31, P::Always, "Back to the front panel"},
    {"presetLess", 608, 10, 45, 38, P::Always, "The program before"}, {"preset", 655, 10, 431, 38, P::Always, "Choose a program"}, {"presetMore", 1088, 10, 45, 38, P::Always, "The next program"},
    {"save", 1153, 10, 92, 38, P::Always, "Save this program in the K2000's memory, under a name and number"},
    {"load", 1254, 10, 92, 38, P::Always, "Load programs, disks and other K2000 files"},
    {"browse", 1355, 10, 94, 38, P::Always, "All programs"},
    {"gear", 1533, 10, 58, 38, P::Always, "Setup: ROMs, display, about"},
    {"minimise", 1632, 12, 34, 34, P::Always, "Minimise"}, {"maximise", 1680, 12, 34, 34, P::Always, "Larger or smaller"}, {"close", 1728, 12, 34, 34, P::Always, "Close"},
    {"tabProgram", 40, kTabTop, 144.5f, kTabHeight, P::Always, "The front panel, in Program mode"}, {"tabVast", 193.5f, kTabTop, 137.5f, kTabHeight, P::Always, "Edit layers, algorithms and their functions"},
    {"tabMod", 341.5f, kTabTop, 138, kTabHeight, P::Always, "Edit envelopes, LFOs, ASRs and FUNs"}, {"tabFx", 491.5f, kTabTop, 138, kTabHeight, P::Always, "Edit effects"},
    {"tabMidi", 641.5f, kTabTop, 138, kTabHeight, P::Always, "The K2000's MIDI mode"}, {"tabSeq", 792.5f, kTabTop, 138.5f, kTabHeight, P::Always, "The K2000's sequencer: Song mode"},
    {"tabDisk", 943.5f, kTabTop, 138, kTabHeight, P::Always, "The K2000's Disk mode"}, {"tabGlobal", 1094.5f, kTabTop, 144.5f, kTabHeight, P::Always, "The K2000's Master mode"},

    {"volume", 318, 229, 39, 184}, {"dataSlider", 392, 229, 39, 184, P::Front, "The data slider: MIDI controller 6"},
    {"program", 479.3f, 232.3f, 28, 17}, {"setup", 479.3f, 279.3f, 28, 17}, {"quickaccess", 479.3f, 326.3f, 28, 17}, {"effects", 479.3f, 373.3f, 28, 17},
    {"midi", 584.3f, 232.3f, 28, 17}, {"master", 584.3f, 279.3f, 28, 17}, {"song", 584.3f, 326.3f, 28, 17}, {"disk", 584.3f, 373.3f, 28, 17},
    {"chan+", 706.7f, 249, 32, 25.7f}, {"chan-", 706.7f, 296.7f, 32, 25.3f}, {"edit", 713, 395, 37.3f, 20.7f}, {"exit", 1167, 395, 37.7f, 20.7f},
    {"soft1", 791.7f, 387.7f, 38.5f, 24.6f}, {"soft2", 847, 387.7f, 38.5f, 24.6f}, {"soft3", 902, 387.7f, 38.5f, 24.6f},
    {"soft4", 957.3f, 387.7f, 38.5f, 24.6f}, {"soft5", 1013.3f, 387.7f, 38.5f, 24.6f}, {"soft6", 1068.3f, 387.7f, 38.5f, 24.6f},
    {"contrast", 761, 413, 19, 24, P::Front, "The display: dark on light, or light on dark"},
    {"up", 1184.7f, 231, 33, 26.7f}, {"left", 1154.3f, 270, 33, 26.3f}, {"right", 1215.3f, 270, 33.4f, 26.3f}, {"down", 1185, 308.7f, 33, 26},
    {"minus", 1283.7f, 387.3f, 38, 25.4f, P::Front, "\xe2\x88\x92 of the K2000: one down"}, {"plus", 1328.7f, 387.3f, 38, 25.4f, P::Front, "+ of the K2000: one up"},
    {"7", 1416, 221.3f, 33, 28.7f}, {"8", 1455.7f, 221.3f, 33.6f, 28.7f}, {"9", 1495.7f, 221.3f, 33.6f, 28.7f},
    {"4", 1416, 258.3f, 33, 28.4f}, {"5", 1455.7f, 258.3f, 33.6f, 28.4f}, {"6", 1495.7f, 258.3f, 33.6f, 28.4f},
    {"1", 1416, 294.3f, 33, 28.7f}, {"2", 1455.7f, 294.3f, 33.6f, 28.7f}, {"3", 1495.7f, 294.3f, 33.6f, 28.7f},
    {"plusminus", 1416, 330.3f, 33, 29}, {"0", 1455.7f, 330.3f, 33.6f, 29}, {"clear", 1495.7f, 330.3f, 33.6f, 29, P::Front, "Clear of the K2000; a space in names"},
    {"cancel", 1411.3f, 371, 57.7f, 29}, {"enter", 1477.3f, 371, 56.4f, 29},
    {"pitchWheel", 89, 510.7f, 34, 166.6f}, {"modWheel", 153.6f, 510.7f, 33, 166.6f}, {"drives", 62, 380, 184, 80},

    {"pressure", 34, 622, 34, 140, P::Page, "Pressure of the keyboard"}, {"controlPedal", 92, 622, 34, 140, P::Page, "The control pedal"},
    {"footSwitch1", 156, 634, 76, 36, P::Page, "Foot switch 1. Right click: stays down"}, {"footSwitch2", 156, 712, 76, 36, P::Page, "Foot switch 2. Right click: stays down"},
    {"macro1", 1322, 622, 52, 52, P::Page}, {"macro2", 1429, 622, 52, 52, P::Page}, {"macro3", 1536, 622, 52, 52, P::Page}, {"macro4", 1643, 622, 52, 52, P::Page},
    {"macro5", 1322, 706, 52, 52, P::Page}, {"macro6", 1429, 706, 52, 52, P::Page}, {"macro7", 1536, 706, 52, 52, P::Page}, {"macro8", 1643, 706, 52, 52, P::Page},
};

// The keys as they are in the picture: the edges of the white ones, and the left sides of the black ones.
constexpr float kWhiteEdges[] = {257.5f, 301.5f, 342.8f, 384.5f, 426.0f, 467.0f, 508.2f, 549.2f, 590.0f, 630.8f, 671.0f, 712.5f, 753.2f, 794.0f, 835.2f, 876.0f, 917.2f, 958.5f, 999.2f,
                                 1040.2f, 1081.2f, 1122.8f, 1164.0f, 1204.8f, 1246.0f, 1287.2f, 1328.5f, 1369.5f, 1410.8f, 1452.0f, 1492.8f, 1534.0f, 1575.2f, 1616.5f, 1657.8f, 1699.5f, 1744.2f};
constexpr float kBlackLeft[] = {284.5f, 334.0f, 408.0f, 455.0f, 501.0f, 573.5f, 622.5f, 694.5f, 741.5f, 787.0f, 859.0f, 908.0f, 979.0f, 1025.0f, 1072.0f, 1145.5f, 1194.0f, 1267.0f, 1314.0f,
                                1361.0f, 1434.0f, 1483.5f, 1555.0f, 1601.5f, 1649.0f};
constexpr float kBlackWidth = 27.5f, kBlackEnd = 635.7f;
constexpr float kPageKeys = .69f;             // the keyboard's size below a page
constexpr float kCapTop = 26, kCapTravel = 126;  // of the faders: the cap's middle in its image, and how far it goes; 258 is the upper end
const Rectangle<float> kMeter(1580, 819, 147, 25);

constexpr const char* kDisclaimer = "Unofficial emulator. Not made or endorsed by Kurzweil.";
constexpr float kPress = 8, kPressed = 80;  // from where a key was struck, downward: pressure begins, and is full

const k2::ButtonName* button(const char* id) {
    for (const auto& b : k2::kButtons)
        if (!std::strcmp(b.name, id)) return &b;
    return nullptr;
}

const PanelItem& item(const char* id) {
    for (const auto& i : kItems)
        if (!std::strcmp(i.id, id)) return i;
    jassertfalse;
    return kItems[0];
}

bool is(const PanelItem& i, const char* id) { return !std::strcmp(i.id, id); }
bool isTab(const PanelItem& i) { return !std::strncmp(i.id, "tab", 3); }
bool isMacro(const PanelItem& i) { return !std::strncmp(i.id, "macro", 5); }
bool isWheel(const PanelItem& i) { return is(i, "pitchWheel") || is(i, "modWheel"); }
bool isSwitch(const PanelItem& i) { return is(i, "footSwitch1") || is(i, "footSwitch2"); }
bool isFader(const PanelItem& i) { return is(i, "volume") || is(i, "dataSlider"); }
float travel(const PanelItem& i) { return isFader(i) ? kCapTravel : isMacro(i) ? 160 : i.h - 24; }  // of the mouse, from one end to the other
bool isBlack(int key) { return 0x54A >> key % 12 & 1; }

}  // namespace

const std::vector<PanelItem>& Panel::items() {
    static const std::vector<PanelItem> all(std::begin(kItems), std::end(kItems));
    return all;
}

const char* Panel::disclaimer() { return kDisclaimer; }

bool Panel::isModulation(const juce::String& s) { return s.startsWith("Env") || s == "Amp Env" || s == "LFOs" || s == "ASRs" || s == "FUNs"; }

Panel::Panel(K2Processor& p) : AudioProcessorEditor(p), processor_(p), librarian_(p), vast_(librarian_), effects_(librarian_), browser_(librarian_, p.settings()), settings_(p) {
    post = [this](const k2::app::PanelEvent& e) { processor_.withEngine([&](k2::app::Engine& engine) { engine.post(e); }); };
    setLookAndFeel(&look_);
    setOpaque(true);
    for (Tab t : {Vast, Effects, Browser, Setup}) addChildComponent(pageOf(t));
    setResizable(true, true);
    int width = int(kWidth);  // the picture's own size, or what the screen has room for
    if (const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
        const auto room = screen->userBounds.toFloat() * .94f;
        width = int(juce::jmin(kWidth, room.getWidth(), room.getHeight() * kWidth / kHeight));
    }
    first_ = juce::jlimit(int(kWidth * .5f), int(kWidth * 2), p.settings().getIntValue("faceWidth", width));
    fit(first_);
    startTimerHz(30);
    timerCallback();
}

juce::Component* Panel::pageOf(Tab t) {
    juce::Component* const all[] = {nullptr, &vast_, &effects_, &browser_, &settings_};
    return all[t];
}

juce::DocumentWindow* Panel::standalone() const {
    return processor_.wrapperType == juce::AudioProcessor::wrapperType_Standalone ? findParentComponentOfClass<juce::DocumentWindow>() : nullptr;
}

// The program's window has the picture's title bar, and no other.
void Panel::parentHierarchyChanged() {
    auto* w = standalone();
    if (!w || w == window_.getComponent()) return;
    window_ = w;
    juce::LookAndFeel::setDefaultLookAndFeel(&look_);  // for its menus and dialogs
    w->setUsingNativeTitleBar(false);
    w->setTitleBarHeight(0);
    w->setTitleBarButtonsRequired(0, false);
    w->setBackgroundColour(juce::Colours::black);
    const juce::Component::SafePointer<Panel> self(this);
    juce::MessageManager::callAsync([self] {  // when the window is done: it has made the panel small
        if (!self || !self->window_) return;
        self->window_->setResizable(false, false);  // the panel has a corner of its own
        self->fit(self->first_);
        const auto* screen = juce::Desktop::getInstance().getDisplays().getDisplayForRect(self->getScreenBounds());
        if (screen && !screen->userBounds.toNearestInt().contains(self->window_->getScreenBounds())) self->centre();
    });
}

void Panel::centre() {
    const auto* screen = juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds());
    if (screen && window_) window_->setTopLeftPosition(screen->userBounds.toNearestInt().withSizeKeepingCentre(window_->getWidth(), window_->getHeight()).getPosition());
}

void Panel::show(Tab t) {
    release();
    if (folded_) window("minimise");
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
    if (&juce::LookAndFeel::getDefaultLookAndFeel() == &look_) juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    auto& s = processor_.settings();
    if (s.getIntValue("faceWidth") != getWidth()) {
        processor_.reloadSettings();
        s.setValue("faceWidth", getWidth());
    }
}

void Panel::fit(int width) {
    auto& c = *getConstrainer();
    const float height = folded_ ? kFolded : kHeight;
    c.setFixedAspectRatio(double(kWidth) / double(height));
    c.setSizeLimits(int(kWidth * .5f), int(height * .5f), int(kWidth * 2), int(height * 2));
    setSize(width, juce::roundToInt(float(width) * height / kWidth));
}

void Panel::redraw(Rectangle<float> r) { repaint(onScreen(r).getSmallestIntegerContainer().expanded(2)); }

juce::AffineTransform Panel::keyboard() const {
    const auto k = frontKeys();
    return tab_ == Front ? juce::AffineTransform() : juce::AffineTransform::translation(-k.getX(), -k.getY()).scaled(kPageKeys).translated(268, 613);
}

Rectangle<float> Panel::keyArea(int key) const {
    int white = 0, black = 0;
    for (int k = 36; k < key; ++k) ++(isBlack(k) ? black : white);
    const auto k = frontKeys();
    const auto r = isBlack(key) ? Rectangle<float>(kBlackLeft[black], k.getY(), kBlackWidth, kBlackEnd - k.getY())
                                : Rectangle<float>::leftTopRightBottom(kWhiteEdges[white], k.getY(), kWhiteEdges[white + 1], k.getBottom());
    return r.transformedBy(keyboard());
}

int Panel::keyAt(juce::Point<float> p) const {
    for (bool black : {true, false})
        for (int k = 36; k <= 96; ++k)
            if (isBlack(k) == black && keyArea(k).contains(p)) return k;
    return -1;
}

const PanelItem* Panel::itemAt(juce::Point<float> p) const {
    for (float more : {0.f, 2.f})
        for (const auto& i : kItems)
            if (shows(i) && (!folded_ || i.y < kFolded) && i.area().expanded(more).contains(p)) return &i;
    return nullptr;
}

int Panel::litTab() const {
    if (tab_ == Vast) return isModulation(vast_.shownSection()) ? 2 : 1;
    if (tab_ == Effects) return 3;
    if (tab_ != Front) return -1;
    constexpr int kTabOf[] = {0, -1, -1, 7, 4, 6, 5, 3};  // of the lights of Program, Setup, Q Access, Master, MIDI, Disk, Song, Effects
    if (!on_) return 0;
    for (int n = 0; n < 8; ++n)
        if (picture_.leds >> n & 1) return kTabOf[n];
    return -1;
}

void Panel::timerCallback() {
    k2::app::Picture p;
    bool fresh = false;
    const bool dark = processor_.settings().getBoolValue("darkDisplay", false), turned = dark != dark_;
    dark_ = dark;
    if (turned) screen_ = {}, redraw(display().expanded(8));
    uint32_t voices = 0;
    const bool on = processor_.withEngine([&](k2::app::Engine& e) {
        fresh = e.picture(p, turned || !on_);
        voices = e.voices();
    });
    if (const int machine = processor_.machine(); machine != machine_) {
        machine_ = machine;
        librarian_.reset();
    }
    if (fresh) {
        if (p.leds != picture_.leds) {
            redraw({470, 224, 150, 174});
            redraw({30, 798, 1220, 64});
        }
        picture_ = p;
        librarian_.screen(p);
        screen_ = {};
        redraw(display());
    }
    if (on) librarian_.tick();
    if (librarian_.changes() != changes_) {
        changes_ = librarian_.changes();
        if (tab_ == Vast) vast_.refresh();
        if (tab_ == Effects) effects_.refresh();
        if (tab_ == Browser) browser_.refresh();
        redraw(item("preset").area());
    }
    const float left = processor_.level(0), right = processor_.level(1);
    if (voices != voices_ || std::abs(left - level_[0]) + std::abs(right - level_[1]) > .001f) {
        voices_ = voices;
        level_[0] = left;
        level_[1] = right;
        redraw({1441, 808, 296, 46});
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
    for (size_t d = 0; d < disks_.size(); ++d) disks_[d] = processor_.drives().text(k2::Drive(d));
    const auto& parameters = processor_.getParameters();
    for (int i = 0; i < parameters.size(); ++i)
        if (const float v = parameters[i]->getValue(); v != shown_[size_t(i)]) {
            shown_[size_t(i)] = v;
            const auto* named = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameters[i]);
            for (const auto& k : kItems)
                if (named && shows(k) && named->paramID == k.id) redraw(k.area().expanded(8, 8).withTrimmedRight(isMacro(k) ? -56.f : 0.f));
        }
}

void Panel::paint(juce::Graphics& g) {
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    art_->panel(g, getWidth(), juce::roundToInt(float(getWidth()) * kHeight / kWidth));
    g.addTransform(juce::AffineTransform::scale(scale()));

    // The title bar: which program it is, and in the gap beside the name what there is to tell.
    if (const int id = librarian_.selected(); on_ && id) {
        g.setGradientFill(juce::ColourGradient::vertical(Colour(0xffc4f27a), 18, Colour(0xffa3dc4c), 40));
        g.setFont(art_->name(30).withHorizontalScale(.93f));
        g.drawText("P" + juce::String(id).paddedLeft('0', 3) + "  " + librarian_.nameOf(id), Rectangle<float>(657, 10, 429, 38), juce::Justification::centred, false);
    }
    if (on_ && message_.isNotEmpty()) {
        g.setColour(theme::accent);
        g.setFont(letters_->regular(13));
        g.drawFittedText(message_, 390, 8, 208, 42, juce::Justification::centredLeft, 3, .7f);
    }

    if (const int lit = litTab(); lit >= 0) {
        const auto& t = kItems[size_t(&item("tabProgram") - kItems) + size_t(lit)];
        art_->part(g, ("tab" + juce::String(lit)).toRawUTF8(), {t.x - 4, 802});
        art_->keyNames(g, t.area(), {});
    }
    g.setColour(Colour(0xfff0f0f0));
    g.setFont(art_->readout(20.5f));
    int voices = 0;
    for (auto v = voices_; v; v &= v - 1) ++voices;
    juce::GlyphArrangement count;
    count.addLineOfText(g.getCurrentFont(), "Voices:  " + juce::String(voices) + " / 24", 1456.5f, 836.5f);
    count.draw(g);
    const float db = juce::Decibels::gainToDecibels(juce::jmax(level_[0], level_[1]), -60.f);
    if (const int lit = juce::jlimit(0, 26, juce::roundToInt((db + 60) / 60 * 26)); lit > 0) art_->part(g, "meterOn", kMeter.getPosition(), kMeter.withWidth(1.5f + 5.5f * float(lit)));

    if (tab_ == Front) paintFront(g);
    else paintStrip(g);
    paintKeys(g);
    for (const auto* i : {hover_, down_})
        if (i && i->where == P::Always && !is(*i, "preset") && !(isTab(*i) && litTab() >= 0 && i == &kItems[size_t(&item("tabProgram") - kItems) + size_t(litTab())])) paintKey(g, i->area(), i == down_);
}

// Down, it is darker and a little lower; under the mouse a little lighter.
void Panel::paintKey(juce::Graphics& g, Rectangle<float> r, bool down) {
    const auto face = r.reduced(2);
    if (!down) {
        g.setColour(Colour(0x10ffffff));
        g.fillRoundedRectangle(r.reduced(1), 3);
        return;
    }
    const juce::Graphics::ScopedSaveState state(g);
    juce::Path shape;
    shape.addRoundedRectangle(r.reduced(1), 3);
    g.reduceClipRegion(shape);
    art_->piece(g, face, face.translated(0, 1));
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0x90000000), r.getY(), Colour(0x38000000), r.getBottom()));
    g.fillRect(r);
    art_->keyNames(g, r, {0, 1});
}

void Panel::paintFront(juce::Graphics& g) {
    paintDisplay(g);
    const auto& first = item("program");
    for (const auto& i : kItems) {
        if (i.where != P::Front) continue;
        const auto* b = button(i.id);
        if (b && std::find(pressed_.begin(), pressed_.end(), int(b->code)) != pressed_.end()) paintKey(g, i.area(), true);
        else if (&i == hover_ && b) paintKey(g, i.area(), false);
        if (b && int(b->code) >> 3 == 8 && on_ && picture_.leds >> (int(b->code) & 7) & 1) art_->part(g, "ledOn", {478 + i.x - first.x, 231 + i.y - first.y});
        if (isFader(i)) art_->part(g, is(i, "volume") ? "capVolume" : "capController", {is(i, "volume") ? 319 : 393.5f, 258 + (1 - parameter(i.id)->getValue()) * kCapTravel - kCapTop});
        if (isWheel(i) && g.getClipBounds().toFloat().intersects(i.area())) {
            const float v = parameter(i.id)->getValue() - (is(i, "pitchWheel") ? .5f : 0);
            if (v != 0) art_->wheel(g, i.area(), v * 1.4f);
        }
    }
    art_->part(g, "dimple", wheel().getCentre().getPointOnCircumference(38.4f, dial_) - juce::Point<float>(16, 16));
}

void Panel::paintDisplay(juce::Graphics& g) {
    const auto area = display();
    const Colour ink = dark_ ? Colour(0xffa5e02a) : Colour(0xff13200a);
    if (dark_) {
        g.setGradientFill(juce::ColourGradient::vertical(Colour(0xf00c1405), 243, Colour(0xf0121c08), 340));
        g.fillRoundedRectangle(788.5f, 242.5f, 321, 98, 2);
    }
    if (!on_) {
        g.setColour(ink);
        g.setFont(letters_->regular(17));
        g.drawFittedText(message_, area.reduced(12, 4).toNearestInt(), juce::Justification::centred, 5);
        return;
    }
    // The K2000's own 240 x 64 pixels. Each is as wide on the screen as it should be to a fraction, and with a line between them where there is room.
    const float s = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int w = juce::jmax(1, juce::roundToInt(area.getWidth() * s)), h = juce::jmax(1, juce::roundToInt(area.getHeight() * s));
    if (screen_.getWidth() != w || screen_.getHeight() != h) {
        const auto spans = [](int size, int dots) {
            std::vector<std::array<float, 3>> all;  // the dot here, how much of it, and how much of the next one
            const float dot = float(size) / float(dots), gap = dot >= 3 ? .09f * dot : 0;
            for (int i = 0; i < size; ++i) {
                const int first = juce::jmin(dots - 1, int(float(i) / dot));
                const auto covered = [&](int n) { return juce::jmax(0.f, juce::jmin(float(i + 1), float(n + 1) * dot - gap / 2) - juce::jmax(float(i), float(n) * dot + gap / 2)); };
                all.push_back({float(first), covered(first), first + 1 < dots ? covered(first + 1) : 0});
            }
            return all;
        };
        const auto columns = spans(w, 240), rows = spans(h, 64);
        const auto lit = [&](int x, int y) { return x < 240 && y < 64 && picture_.pixels[size_t(y * 30 + x / 8)] >> (7 - x % 8) & 1 ? 1.f : 0.f; };
        const float strength = juce::jlimit(.15f, 1.f, float(picture_.contrast) / 64);
        screen_ = juce::Image(juce::Image::SingleChannel, w, h, true);
        juce::Image::BitmapData bits(screen_, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const auto& c = columns[size_t(x)];
                const auto& r = rows[size_t(y)];
                const int dx = int(c[0]), dy = int(r[0]);
                const float v = r[1] * (c[1] * lit(dx, dy) + c[2] * lit(dx + 1, dy)) + r[2] * (c[1] * lit(dx, dy + 1) + c[2] * lit(dx + 1, dy + 1));
                *bits.getPixelPointer(x, y) = juce::uint8(juce::jlimit(0.f, 255.f, 255 * strength * std::pow(v, .85f)));
            }
    }
    g.setColour(ink);
    const juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::scale(area.getWidth() / float(w), area.getHeight() / float(h)).translated(area.getPosition()));
    g.drawImageAt(screen_, 0, 0, true);
}

void Panel::paintKeys(juce::Graphics& g) {
    if (key_ < 0) return;
    const auto r = keyArea(key_);
    const float s = tab_ == Front ? 1 : kPageKeys;
    const juce::Graphics::ScopedSaveState state(g);
    juce::Path shape;
    shape.addRectangle(isBlack(key_) ? r : r.reduced(1.2f * s, 0));
    if (!isBlack(key_)) {  // without the black keys that lie over it
        juce::RectangleList<float> over;
        for (int k = juce::jmax(36, key_ - 1); k <= juce::jmin(96, key_ + 1); ++k)
            if (isBlack(k)) over.add(keyArea(k).expanded(1.2f * s, 1));
        juce::RectangleList<float> free(r.reduced(1.2f * s, 0));
        for (const auto& o : over) free.subtract(o);
        shape = free.toPath();
    }
    g.reduceClipRegion(shape);
    if (isBlack(key_)) {
        g.setColour(Colour(0x70000000));
        g.fillRect(r);
        g.setGradientFill(juce::ColourGradient::vertical(Colour(0x00a6e43a), r.getCentreY(), Colour(0x50a6e43a), r.getBottom()));
        g.fillRect(r);
        return;
    }
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0x78000000), r.getY(), Colour(0x20000000), r.getBottom()));
    g.fillRect(r);
    const auto side = [&](float x, float end) {
        g.setGradientFill(juce::ColourGradient::horizontal(Colour(0x70000000), x, Colour(0x00000000), end));
        g.fillRect(Rectangle<float>::leftTopRightBottom(juce::jmin(x, end), r.getY(), juce::jmax(x, end), r.getBottom()));
    };
    side(r.getX() + 1, r.getX() + 9 * s);
    side(r.getRight() - 1, r.getRight() - 5 * s);
}

// Below a page: what a keyboard has beside its keys, in small.
void Panel::paintStrip(juce::Graphics& g) {
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff0d0d0d), 60, Colour(0xff050505), 790));
    g.fillRect(4.f, 60.f, kWidth - 8, 732.f);
    theme::section(g, {12, 604, 236, 182});
    theme::section(g, {1310, 604, 452, 182});
    g.setColour(Colour(0xff000000));
    g.fillRoundedRectangle(keys().expanded(6, 7), 4);
    art_->piece(g, frontKeys(), keys());
    for (const auto& i : kItems) {
        if (i.where != P::Page) continue;
        const float v = parameter(i.id)->getValue();
        if (isMacro(i)) {
            const juce::String n(i.id + 5);
            theme::knob(g, i.area(), v, 0, held_ && held_->paramID == i.id);
            g.setColour(theme::ivory);
            g.setFont(letters_->regular(15));
            g.drawText("Macro " + n, Rectangle<float>(i.x + 56, i.y + 6, 60, 18), juce::Justification::left);
            g.setColour(theme::dim);
            g.setFont(letters_->regular(12.5f));
            g.drawText("CC" + juce::String(21 + n.getIntValue()) + "  " + juce::String(juce::roundToInt(v * 127)), Rectangle<float>(i.x + 56, i.y + 25, 60, 16), juce::Justification::left);
        } else if (isSwitch(i)) {
            const bool down = v > .5f;
            g.setColour(theme::well);
            g.fillRoundedRectangle(i.area().expanded(1.5f), 5);
            const Colour face = down ? Colour(0xff3c5a14) : theme::raised;
            g.setGradientFill(juce::ColourGradient::vertical(face.brighter(.12f), i.y, face.darker(.25f), i.y + i.h));
            g.fillRoundedRectangle(i.area(), 4);
            g.setColour(down ? theme::accent : theme::rim);
            g.drawRoundedRectangle(i.area().reduced(.5f), 4, 1);
            g.setColour(theme::ivory);
            g.setFont(letters_->regular(15));
            g.drawText(is(i, "footSwitch1") ? "Switch 1" : "Switch 2", i.area(), juce::Justification::centred);
        } else {
            g.setColour(theme::well);
            g.fillRoundedRectangle(i.area().withSizeKeepingCentre(7, i.h - 6), 3.5f);
            const Rectangle<float> cap(i.x, i.y + (1 - v) * (i.h - 24), i.w, 24);
            g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff565656), cap.getY(), Colour(0xff1f1f1f), cap.getBottom()));
            g.fillRoundedRectangle(cap, 4);
            g.setColour(theme::accent);
            g.fillRect(cap.withSizeKeepingCentre(cap.getWidth() - 8, 1.6f));
            g.setColour(theme::ivory);
            g.setFont(letters_->regular(13));
            g.drawText(is(i, "pressure") ? "Pressure" : "Pedal", Rectangle<float>(i.x - 14, i.y + i.h + 3, i.w + 28, 16), juce::Justification::centred);
        }
    }
}

void Panel::resized() {
    for (Tab t : {Vast, Effects, Browser, Setup}) {
        pageOf(t)->setTransform(juce::AffineTransform::scale(scale() * kPageScale));
        pageOf(t)->setBounds((page() / kPageScale).toNearestInt());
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
    turning_ = dragging_ = false;
    down_ = nullptr;
    pressed_.clear();
    repaint();
}

void Panel::mode(const char* id) {
    if (tab_ != Front) show(Front);
    const auto code = uint8_t(button(id)->code);
    post({k2::app::PanelEvent::Button, code, 1});
    post({k2::app::PanelEvent::Button, code, 0});
}

void Panel::window(const char* id) {
    if (auto* w = standalone()) {
        if (!std::strcmp(id, "minimise")) return w->setMinimised(true);
        if (!std::strcmp(id, "close")) return w->closeButtonPressed();
    }
    if (!std::strcmp(id, "minimise")) {
        folded_ = !folded_;
        if (tab_ != Front) pageOf(tab_)->setVisible(!folded_);
        fit(getWidth());
        return;
    }
    if (!std::strcmp(id, "close")) return tell("The host owns this window: close it there. The K2000 goes on playing.");
    if (folded_) return window("minimise");
    const auto* screen = juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds());
    if (!screen) return;
    const auto area = screen->userBounds.toFloat().reduced(8, 8);
    const int most = juce::jlimit(int(kWidth * .5f), int(kWidth * 2), int(juce::jmin(area.getWidth(), area.getHeight() * kWidth / kHeight)));
    const int now = getWidth(), next = now < most - 2 ? most : before_ ? before_ : int(kWidth * .75f);
    before_ = now < most - 2 ? now : 0;
    fit(next);
    centre();
}

void Panel::act(const PanelItem& i) {
    if (is(i, "back")) return show(Front);
    if (is(i, "presetLess") || is(i, "presetMore")) return librarian_.step(is(i, "presetMore") ? 1 : -1);
    if (is(i, "preset") || is(i, "browse")) return show(tab_ == Browser ? Front : Browser);
    if (is(i, "gear")) return show(tab_ == Setup ? Front : Setup);
    if (is(i, "save")) return librarian_.program() ? browser_.saveAs() : tell("The program on the display has to be read first. Is the K2000 in Program mode?");
    if (is(i, "load")) return fileMenu();
    if (is(i, "minimise") || is(i, "maximise") || is(i, "close")) return window(i.id);
    if (is(i, "tabProgram")) return mode("program");
    if (is(i, "tabMidi")) return mode("midi");
    if (is(i, "tabSeq")) return mode("song");
    if (is(i, "tabDisk")) return mode("disk");
    if (is(i, "tabGlobal")) return mode("master");
    if (is(i, "tabFx")) return show(Effects);
    if (is(i, "tabVast") || is(i, "tabMod")) {
        const bool modulation = is(i, "tabMod");
        if (isModulation(vast_.shownSection()) != modulation) vast_.open(modulation ? "LFOs" : "F1");
        return show(Vast);
    }
}

void Panel::mouseDown(const juce::MouseEvent& e) {
    release();  // of a second mouse button
    const auto p = at(e);
    const bool right = e.mods.isPopupMenu();
    if (tab_ == Front && wheel().contains(p) && !right) {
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
    if (!hit) {
        if (auto* w = standalone(); w && p.y < kFolded && !right) {
            dragging_ = true;
            dragger_.startDraggingComponent(w, e.getEventRelativeTo(w));
        }
        return;
    }
    if (const auto* b = button(hit->id)) {
        const int pair = k2::pairCode(b->code);
        if (right && pair < 0) return;
        code_ = right ? pair : int(b->code);
        for (const auto& other : k2::kButtons)
            if (other.code == b->code || (right && k2::pairCode(other.code) == pair)) pressed_.push_back(int(other.code));
        post({k2::app::PanelEvent::Button, uint8_t(code_), 1});
        redraw({470, 215, 1070, 205});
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
    } else if (right) {
        return;
    } else if (is(*hit, "drives")) {
        diskMenu(*hit);
    } else if (is(*hit, "contrast")) {
        processor_.reloadSettings();
        processor_.settings().setValue("darkDisplay", !dark_);
        timerCallback();
    } else {
        down_ = hit;  // acts when it is let go
        redraw(hit->area());
    }
}

void Panel::mouseDrag(const juce::MouseEvent& e) {
    const auto p = at(e);
    if (dragging_) {
        if (auto* w = standalone()) dragger_.dragComponent(w, e.getEventRelativeTo(w), nullptr);
        return;
    }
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
    held_->setValueNotifyingHost(juce::jlimit(0.f, 1.f, from_ + (fromY_ - p.y) / travel(item(held_->paramID.toRawUTF8()))));
}

void Panel::mouseUp(const juce::MouseEvent& e) {
    const auto* hit = down_;
    const bool there = hit && hit->area().expanded(6).contains(at(e));
    release();
    if (there) act(*hit);
}

void Panel::setHover(const PanelItem* i) {
    if (i == hover_) return;
    for (const auto* one : {hover_, i})
        if (one) redraw(one->area());
    hover_ = i;
    setMouseCursor(i ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void Panel::mouseMove(const juce::MouseEvent& e) { setHover(itemAt(at(e))); }
void Panel::mouseExit(const juce::MouseEvent&) { setHover(nullptr); }

void Panel::mouseDoubleClick(const juce::MouseEvent& e) {
    const auto p = at(e);
    if (standalone() && p.y < kFolded && !itemAt(p)) window("maximise");
    if (const auto* hit = itemAt(p))
        if (auto* q = dynamic_cast<juce::RangedAudioParameter*>(parameter(hit->id)); q && !isSwitch(*hit) && !button(hit->id)) {  // where it is after a start
            release();
            q->beginChangeGesture();
            q->setValueNotifyingHost(q->getDefaultValue());
            q->endChangeGesture();
        }
}

juce::String Panel::getTooltip() {
    if (juce::Component::isMouseButtonDownAnywhere()) return {};
    const auto p = getMouseXYRelative().toFloat() / scale();
    const auto* hit = itemAt(p);
    if (!hit) return p.y < kFolded && p.x < 385 ? juce::String(kDisclaimer) : juce::String();
    if (is(*hit, "drives")) {
        const auto name = [this](size_t n) { return disks_[n].isEmpty() ? juce::String("empty") : disks_[n]; };
        return "Floppy: " + name(0) + "\nSCSI 0: " + name(1) + "\nSCSI 1: " + name(2);
    }
    if (hit->tip[0]) return juce::String(juce::CharPointer_UTF8(hit->tip));
    if (const auto* q = parameter(hit->id)) return q->getName(64) + ": " + juce::String(juce::roundToInt(q->getValue() * 127));
    return {};
}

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

void Panel::openFiles() {
    using Browser = juce::FileBrowserComponent;
    choose("Open K2000 files", "*.krz;*.k25;*.k26;*.mid;*.wav;*.aif;*.aiff;*.KRZ;*.K25;*.K26;*.MID;*.WAV;*.AIF", Browser::openMode | Browser::canSelectFiles | Browser::canSelectMultipleItems,
           [this](const juce::Array<juce::File>& f, juce::String& err) { return processor_.drives().insertFiles(f, err); });
}

void Panel::fileMenu() {
    juce::PopupMenu menu;
    menu.addItem("Load programs (.krz) into the memory...", on_, false, [this] { browser_.load(); });
    menu.addItem("Open K2000 files as a disk, with their samples...", [this] { openFiles(); });
    menu.addSeparator();
    for (auto d : {k2::Drive::Floppy, k2::Drive::Scsi0, k2::Drive::Scsi1}) addDrive(menu, d);
    const auto area = onScreen(item("load").area()).getSmallestIntegerContainer();
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(area)).withDeletionCheck(*this));
}

void Panel::addDrive(juce::PopupMenu& to, k2::Drive d) {
    using Browser = juce::FileBrowserComponent;
    using Files = juce::Array<juce::File>;
    auto& drives = processor_.drives();
    const bool floppy = d == k2::Drive::Floppy;
    juce::PopupMenu menu;
    menu.addItem(floppy ? "Open a floppy image..." : "Open a hard disk or CD image...", [this, d, &drives] {
        choose("Open a disk image", "*", Browser::openMode | Browser::canSelectFiles, [d, &drives](const Files& f, juce::String& err) { return drives.insert(d, f[0], err); });
    });
    if (d == k2::Drive::Scsi1) menu.addItem("Open K2000 files...", [this] { openFiles(); });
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
    const auto name = drives.text(d);
    to.addSubMenu(juce::String(floppy ? "Floppy" : d == k2::Drive::Scsi0 ? "SCSI 0" : "SCSI 1") + ": " + (name.isEmpty() ? "empty" : name), menu);
}

void Panel::diskMenu(const PanelItem& i) {
    juce::PopupMenu menu;
    for (auto d : {k2::Drive::Floppy, k2::Drive::Scsi0, k2::Drive::Scsi1}) addDrive(menu, d);
    const auto area = onScreen(i.area()).getSmallestIntegerContainer();
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(area)).withDeletionCheck(*this));
}

// ROMs go into their sockets, everything else into the drive for it.
void Panel::filesDropped(const juce::StringArray& names, int, int) {
    juce::Array<juce::File> files;
    for (const auto& n : names) files.add(juce::File(n));
    juce::String err;
    if (!RomFolder::scan(files).found.empty()) processor_.importRoms(files, err);
    else processor_.drives().drop(files, err);
    tell(err);
}

// Over the wheel or the display: one click a notch, down for the next program, as in any list. A touchpad's small steps are added up.
void Panel::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    const auto p = at(e);
    if (tab_ != Front) return;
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
