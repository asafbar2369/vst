#include "Pages.h"

using namespace theme;
namespace prog = kv::prog;
namespace effect = kv::effect;

namespace {

constexpr float kStep = 1.f;
const char* const kSections[] = {"Pitch", "F1", "F2", "F3", "F4", "Output", "Keymap", "Layer", "Amp Env", "Env 2", "Env 3", "LFOs", "ASRs", "FUNs", "Program"};

int envelopeOf(const juce::String& section) {
    return section == "Amp Env" ? prog::AMPENV : section == "Env 2" ? prog::ENV2 : section == "Env 3" ? prog::ENV3 : 0;
}

void heading(std::vector<Setting>& to, const juce::String& text) {
    Setting s;
    s.kind = Setting::Heading;
    s.key = s.label = text;
    s.text = [](int) { return juce::String(); };
    to.push_back(std::move(s));
}

void sources(juce::PopupMenu& menu, prog::Scope scope, int now, const std::function<void(int)>& chosen) {
    for (const auto& g : prog::sourceGroups()) {
        juce::PopupMenu sub;
        for (int v : g.sources)
            if (prog::sourceAllowed(scope, v)) sub.addItem(juce::String(prog::sourceName(v)), true, v == now, [chosen, v] { chosen(v); });
        if (sub.getNumItems()) menu.addSubMenu(juce::String(g.name), sub);
    }
}

}  // namespace

// --------------------------------------------------------------------------------------------------------------- the algorithm

void AlgorithmView::show(const Librarian::Program& p, int layer, int block) {
    program_ = p;
    layer_ = layer;
    block_ = block;
    blocks_ = p ? prog::blocks(*p, layer) : std::vector<prog::Block>();
    repaint();
}

juce::Rectangle<float> AlgorithmView::area(int block) const {
    const float width = float(getWidth()) / 5.4f, gap = 26, h = 56, y = float(getHeight()) / 2 - h / 2;
    const auto at = [&](int b) { return 10 + float(b) * width; };
    if (block == 0) return {at(0), y, width - gap, h};
    for (const auto& b : blocks_)
        if (b.block == block) return {at(block), y, width * float(b.width) - gap, h};
    return {};
}

void AlgorithmView::paint(juce::Graphics& g) {
    section(g, getLocalBounds().toFloat());
    if (!program_) return;
    const int number = prog::get(*program_, layer_, prog::algorithmField());
    const auto whole = [&](int b) {  // the block that a position belongs to
        for (const auto& x : blocks_)
            if (b >= x.block && b < x.block + x.width) return x.block;
        return b;
    };
    const auto port = [&](int block, char p, bool out) {
        const auto r = area(whole(block));
        return juce::Point<float>(out ? r.getRight() : r.getX(), p == 't' ? r.getY() + 12 : p == 'b' ? r.getBottom() - 12 : r.getCentreY());
    };
    g.setColour(second.withAlpha(.9f));
    for (const auto& w : prog::wiring(number)) {
        const auto a = port(w.from, w.fromPort, true), b = port(w.to, w.toPort, false);
        if (whole(w.from) == whole(w.to)) continue;
        juce::Path line;
        line.startNewSubPath(a);
        if (w.route == '>') {
            line.lineTo(b);
        } else {
            const float y = w.route == '^' ? area(0).getY() - 11 : area(0).getBottom() + 11;
            const float x1 = w.fromPort == 'm' && w.from == 0 ? a.x + 8 : a.x + 5, x2 = b.x - 8;
            line.lineTo(x1, a.y);
            line.lineTo(x1, y);
            line.lineTo(x2, y);
            line.lineTo(x2, b.y);
            line.lineTo(b);
        }
        g.strokePath(line, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved));
        juce::Path head;
        head.addTriangle(b.x, b.y, b.x - 7, b.y - 4, b.x - 7, b.y + 4);
        g.fillPath(head);
    }
    const auto last = area(whole(4));
    const float end = float(getWidth()) - 12;
    for (float y : prog::doubleOutput(number) ? std::vector<float>{last.getY() + 12, last.getBottom() - 12} : std::vector<float>{last.getCentreY()}) {
        g.drawLine(last.getRight(), y, end - 26, y, 1.8f);
        g.fillEllipse(end - 28, y - 3, 6, 6);
    }
    g.setColour(dim);
    g.setFont(letters_->regular(12));
    g.drawText("OUT", juce::Rectangle<float>(end - 20, last.getCentreY() - 8, 30, 16), juce::Justification::centredLeft);
    const auto box = [&](int block, const juce::String& name, const juce::String& below, bool choose) {
        const auto r = area(block);
        const bool on = block == block_;
        g.setGradientFill(juce::ColourGradient::vertical(on ? accent.darker(.05f) : raised.brighter(.12f), r.getY(), on ? accent.darker(.3f) : raised.darker(.1f), r.getBottom()));
        g.fillRoundedRectangle(r, 6);
        g.setColour(on ? accent.brighter(.4f) : rim.brighter(.25f));
        g.drawRoundedRectangle(r.reduced(.5f), 6, 1.2f);
        g.setColour(on ? chassis : ivory);
        g.setFont(letters_->bold(19));
        g.drawFittedText(name, r.reduced(16, 0).withTrimmedTop(6).withHeight(26).toNearestInt(), juce::Justification::centred, 1, .7f);
        g.setColour(on ? chassis.withAlpha(.75f) : dim);
        g.setFont(letters_->regular(12));
        g.drawFittedText(below, r.reduced(6, 0).withTrimmedTop(33).withHeight(16).toNearestInt(), juce::Justification::centred, 1, .7f);
        if (!choose) return;
        juce::Path arrow;
        arrow.addTriangle(r.getRight() - 15, r.getY() + 16, r.getRight() - 6, r.getY() + 16, r.getRight() - 10.5f, r.getY() + 22);
        g.fillPath(arrow);
    };
    box(0, "PITCH", prog::usesKeymap(number) ? "keymap" : "sync oscillators", false);
    for (const auto& b : blocks_) {
        juce::String pages;
        for (const auto& p : b.pages) pages << (pages.isEmpty() ? "" : "  ") << juce::String(prog::pageName(p.page));
        box(b.block, juce::String(prog::functionName(b.code)), b.width > 1 ? "F" + juce::String(b.block) + "-F" + juce::String(b.block + b.width - 1) + "  " + pages : "F" + juce::String(b.block) + "  " + pages, b.choices.size() > 1);
    }
}

void AlgorithmView::mouseDown(const juce::MouseEvent& e) {
    if (!program_) return;
    if (area(0).contains(e.position) && onBlock) return onBlock(0);
    for (const auto& b : blocks_) {
        const auto r = area(b.block);
        if (!r.contains(e.position)) continue;
        const bool menu = b.choices.size() > 1 && (e.mods.isPopupMenu() || e.position.x > r.getRight() - 24 || b.block == block_);
        if (onBlock) onBlock(b.block);
        if (!menu) return;
        juce::PopupMenu all;
        const juce::Component::SafePointer<AlgorithmView> self(this);
        for (int c : b.choices)
            all.addItem(juce::String(prog::functionName(c)), true, c == b.code, [self, block = b.block, c] {
                if (self && self->onFunction) self->onFunction(block, c);
            });
        all.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(r.toNearestInt())).withMaximumNumColumns(3));
        return;
    }
}

// ---------------------------------------------------------------------------------------------------------------- the envelope

void EnvelopeView::show(const Librarian::Program& p, int layer, int tag) {
    program_ = p;
    layer_ = layer;
    tag_ = tag;
    repaint();
}

int EnvelopeView::level(int i) const {
    const auto& points = prog::envelope(tag_).points;
    return i >= 0 && points[size_t(i)].level ? prog::get(*program_, layer_, *points[size_t(i)].level) : 0;
}
int EnvelopeView::time(int i) const { return prog::get(*program_, layer_, prog::envelope(tag_).points[size_t(i)].time); }

juce::Point<float> EnvelopeView::point(int i) const {
    const auto r = getLocalBounds().toFloat().reduced(14, 16);
    const bool both = tag_ != prog::AMPENV;
    const float segment = r.getWidth() / 7.6f;  // as wide as its time, on a scale that shows short ones
    float x = r.getX();
    for (int k = 0; k <= i; ++k) x += 6 + (segment - 6) * float(time(k)) / 255 + (k == 3 ? segment * .6f : 0);  // after the decay it holds
    const float v = float(level(i)) / 100;
    return {x, both ? r.getCentreY() - juce::jlimit(-1.f, 1.f, v) * r.getHeight() / 2 : r.getBottom() - juce::jlimit(0.f, 1.5f, v) / 1.5f * r.getHeight()};
}

void EnvelopeView::paint(juce::Graphics& g) {
    section(g, getLocalBounds().toFloat());
    if (!program_ || !tag_) return;
    if (tag_ == prog::AMPENV && prog::get(*program_, layer_, prog::ampModeField()) == 1) {
        g.setColour(dim);
        g.setFont(letters_->regular(15));
        g.drawText("Natural: the envelope of the sample itself. Choose User below to draw one.", getLocalBounds(), juce::Justification::centred);
        return;
    }
    juce::Path line;
    line.startNewSubPath(point(-1));
    for (int i = 0; i < 7; ++i) {
        if (i == 4) line.lineTo(point(4).x - (point(4).x - point(3).x), point(3).y);
        line.lineTo(point(i));
    }
    juce::Path below = line;
    const float base = tag_ == prog::AMPENV ? float(getHeight() - 16) : float(getHeight()) / 2;
    below.lineTo(point(6).x, base);
    below.lineTo(point(-1).x, base);
    below.closeSubPath();
    g.setColour(rim);
    g.fillRect(14.f, base, float(getWidth() - 28), 1.f);
    g.setGradientFill(juce::ColourGradient::vertical(accent.withAlpha(.35f), 0, accent.withAlpha(.03f), float(getHeight())));
    g.fillPath(below);
    g.setColour(accent);
    g.strokePath(line, juce::PathStrokeType(2, juce::PathStrokeType::curved));
    g.setFont(letters_->regular(11.5f));
    for (int i = 0; i < 7; ++i) {
        const auto p = point(i);
        g.setColour(i == held_ ? ivory : accent);
        g.fillEllipse(juce::Rectangle<float>(9, 9).withCentre(p));
        g.setColour(dim);
        g.drawText(juce::String(prog::envelope(tag_).points[size_t(i)].name), juce::Rectangle<float>(40, 12).withCentre({p.x, p.y < 24 ? p.y + 14 : p.y - 12}), juce::Justification::centred);
    }
}

void EnvelopeView::mouseDown(const juce::MouseEvent& e) {
    held_ = -1;
    if (!program_ || !tag_) return;
    float nearest = 22;
    for (int i = 0; i < 7; ++i)
        if (const float d = point(i).getDistanceFrom(e.position); d < nearest) nearest = d, held_ = i;
    if (held_ >= 0) fromLevel_ = level(held_), fromTime_ = time(held_);
    repaint();
}

void EnvelopeView::mouseDrag(const juce::MouseEvent& e) {
    if (held_ < 0 || !program_) return;
    const auto points = prog::envelope(tag_).points;
    const auto& p = points[size_t(held_)];
    const int i = held_, layer = layer_;
    const auto moved = e.getOffsetFromDragStart().toFloat();
    const float height = float(getHeight() - 32) / (tag_ == prog::AMPENV ? 1.5f : 2.f);
    if (onChange) onChange(p.time, juce::jlimit(0, 255, fromTime_ + juce::roundToInt(moved.x / float(getWidth()) * 7.6f * 255)));
    if (p.level && onChange && program_) {
        const auto [lo, hi] = prog::limits(*program_, layer, *p.level);
        onChange(*p.level, juce::jlimit(lo, hi, fromLevel_ - juce::roundToInt(moved.y / height * 100 * kStep)));
    }
    held_ = i;
}

// ------------------------------------------------------------------------------------------------------------- the VAST editor

VastPage::VastPage(Librarian& l) : Page(l) {
    for (const char* name : kSections) {
        auto* b = sections_.add(new juce::TextButton(name));
        addAndMakeVisible(b);
        b->onClick = [this, name] { open(name); };
    }
    for (auto* b : {&layerMenu_, &undo_, &redo_, &less_, &more_}) addAndMakeVisible(b);
    undo_.onClick = [this] { librarian_.undo(); };
    redo_.onClick = [this] { librarian_.redo(); };
    layerMenu_.onClick = [this] { layerMenu(); };
    const auto turn = [this](int by) {
        if (!librarian_.program()) return;
        const int now = prog::get(*librarian_.program(), layer_, prog::algorithmField());
        librarian_.edit(prog::setAlgorithm(librarian_.program(), layer_, 1 + (now - 1 + by + 31) % 31));
    };
    less_.onClick = [turn] { turn(-1); };
    more_.onClick = [turn] { turn(1); };
    algorithm_.onBlock = [this](int block) { open(block ? "F" + juce::String(block) : juce::String("Pitch")); };
    algorithm_.onFunction = [this](int block, int code) { librarian_.edit(prog::setFunction(librarian_.program(), layer_, block, code)); };
    envelope_.onChange = [this](const prog::Field& f, int v) { change(layer_, f, v); };
    addAndMakeVisible(algorithm_);
    addChildComponent(envelope_);
    addAndMakeVisible(grid_);
}

void VastPage::change(int layer, const prog::Field& f, int value) {
    if (librarian_.program()) librarian_.edit(prog::set(librarian_.program(), layer, f, value), juce::String(layer) + "." + juce::String(f.tag) + "." + juce::String(f.id));
}

void VastPage::showLayer(int layer) {
    layer_ = layer;
    refresh();
}

void VastPage::open(const juce::String& name) {
    section_ = name;
    refresh();
}

void VastPage::add(std::vector<Setting>& to, int layer, const prog::Fields& fields, const juce::String& prefix) {
    const auto& p = *librarian_.program();
    for (const auto& f : fields) {
        if (f.when == "stereo" && !prog::get(p, layer, prog::field("keymap", "stereo"))) continue;
        Setting s;
        s.key = prefix + "." + juce::String(f.id);
        s.label = juce::String(f.label);
        s.hint = juce::String(f.hint);
        s.value = prog::get(p, layer, f);
        std::tie(s.min, s.max) = prog::limits(p, layer, f);
        s.text = [f](int v) { return juce::String(f.text(v)); };
        s.parse = [f](const juce::String& t) { return f.parse(t.toStdString()); };
        s.change = [this, layer, f](int v) { change(layer, f, v); };
        const int now = s.value;
        if (f.kind == prog::Kind::Flag) {
            s.kind = Setting::Switch;
            s.on = f.on;
        } else if (f.kind == prog::Kind::Source) {
            s.kind = Setting::Choice;
            s.control = true;
            s.choices = [f, now](juce::PopupMenu& m, std::function<void(int)> chosen) { sources(m, f.scope, now, chosen); };
        } else if (f.kind == prog::Kind::List) {
            s.kind = Setting::Choice;
            s.choices = [f, now](juce::PopupMenu& m, std::function<void(int)> chosen) {
                for (int v = 0; v < int(f.options.size()); ++v)
                    if (!f.options[size_t(v)].empty()) m.addItem(juce::String(f.options[size_t(v)]), true, v == now, [chosen, v] { chosen(v); });
            };
        } else if (f.kind == prog::Kind::Keymap) {
            s.text = [](int v) {
                const auto name = v == 0 ? std::string("None") : prog::romKeymapName(v);
                return juce::String(v) + (name.empty() ? "" : " " + juce::String(name));
            };
            s.kind = Setting::Choice;
            s.parse = nullptr;
            s.choices = [now](juce::PopupMenu& m, std::function<void(int)> chosen) {
                m.addItem("0 None", true, now == 0, [chosen] { chosen(0); });
                juce::PopupMenu part;
                int count = 0;
                juce::String first;
                const auto& all = prog::romKeymaps();
                for (const auto& [id, name] : all) {
                    if (!count) first = juce::String(name);
                    part.addItem(juce::String(id) + " " + juce::String(name), true, id == now, [chosen, id = id] { chosen(id); });
                    if (++count == 24 || id == all.rbegin()->first) {
                        m.addSubMenu(first + " - " + juce::String(name), part);
                        part = {};
                        count = 0;
                    }
                }
                juce::PopupMenu own;
                for (int id = 200; id < 260; ++id) own.addItem(juce::String(id), true, id == now, [chosen, id] { chosen(id); });
                m.addSubMenu("The user's, by number", own);
            };
        }
        to.push_back(std::move(s));
    }
}

void VastPage::refresh() {
    const auto& p = librarian_.program();
    const int count = p ? p->layers() : 0;
    layer_ = juce::jlimit(0, juce::jmax(0, count - 1), layer_);
    while (layers_.size() > count) layers_.removeLast();
    while (layers_.size() < count) {
        const int i = layers_.size();
        auto* b = layers_.add(new juce::TextButton(juce::String(i + 1)));
        addAndMakeVisible(b);
        b->onClick = [this, i] { showLayer(i); };
    }
    for (int i = 0; i < layers_.size(); ++i) layers_[i]->setToggleState(i == layer_, juce::dontSendNotification);
    resized();

    // A function that takes two blocks has its pages under the first.
    int block = section_ == "Pitch" ? 0 : section_.startsWith("F") && section_.length() == 2 ? section_.getLastCharacter() - '0' : -1;
    std::vector<prog::Block> blocks;
    if (p) {
        blocks = prog::blocks(*p, layer_);
        for (const auto& b : blocks)
            if (block > b.block && block < b.block + b.width) block = b.block;
    }
    if (block > 0) section_ = "F" + juce::String(block);
    for (auto* b : sections_) {
        b->setToggleState(b->getButtonText() == section_, juce::dontSendNotification);
        b->setEnabled(p != nullptr);
    }
    algorithm_.show(p, layer_, block);
    for (auto* b : {&layerMenu_, &less_, &more_}) b->setEnabled(p != nullptr);
    undo_.setEnabled(librarian_.canUndo());
    redo_.setEnabled(librarian_.canRedo());

    std::vector<Setting> all;
    envelopeTag_ = p ? envelopeOf(section_) : 0;
    if (p) {
        if (section_ == "Pitch") {
            add(all, layer_, prog::group("pitch"), "pitch");
        } else if (block > 0) {
            for (const auto& b : blocks)
                if (b.block == block)
                    for (const auto& page : b.pages) {
                        heading(all, "F" + juce::String(page.block) + " " + juce::String(prog::pageName(page.page)));
                        add(all, layer_, prog::inputFields(page.block, page.page), "f" + juce::String(page.block));
                    }
            if (all.empty()) heading(all, "No function here. Click the block again to choose one");
        } else if (section_ == "Output") {
            const bool two = prog::doubleOutput(prog::get(*p, layer_, prog::algorithmField()));
            for (int b : two ? std::vector<int>{3, 4} : std::vector<int>{4}) {
                heading(all, two ? "Output of F" + juce::String(b) + (b == 3 ? ", the lower wire" : ", the upper wire") : juce::String("Output"));
                add(all, layer_, prog::outputFields(b), "out" + juce::String(b));
            }
            heading(all, "Crossfade");
            add(all, layer_, prog::group("crossfade"), "crossfade");
        } else if (section_ == "Keymap") {
            add(all, layer_, prog::group("keymap"), "keymap");
        } else if (section_ == "Layer") {
            for (const auto& [id, name] : {std::pair<const char*, const char*>{"range", "Range"}, {"playing", "Playing"}, {"enable", "Enable"}, {"pedals", "Pedals"}, {"vtrig", "Velocity triggers"}}) {
                heading(all, name);
                add(all, layer_, prog::group(id), id);
            }
        } else if (envelopeTag_) {
            const auto& e = prog::envelope(envelopeTag_);
            if (envelopeTag_ == prog::AMPENV) add(all, layer_, {prog::ampModeField()}, "env");
            prog::Fields fields;
            for (const auto& point : e.points) {
                fields.push_back(point.time);
                if (point.level) fields.push_back(*point.level);
            }
            fields.push_back(e.loop);
            fields.push_back(e.count);
            add(all, layer_, fields, "env");
            if (envelopeTag_ == prog::AMPENV)
                for (const auto& g : prog::envctlGroups()) {
                    heading(all, "Envelope control: " + juce::String(g.id));
                    add(all, layer_, g.fields, "ctl" + juce::String(g.id));
                }
        } else if (section_ == "Program") {
            for (const auto& [id, name] : {std::pair<const char*, const char*>{"common", "Common"}, {"effect", "Effect"}, {"fxmodA", "Effect modulation A"}, {"fxmodB", "Effect modulation B"}}) {
                heading(all, name);
                add(all, prog::Global, prog::group(id), id);
            }
        } else {
            // With Globals on, the program's own GLFO2 and so on stand in for the LFO2, ASR2, FUN2 and FUN4 of each layer.
            const auto& globals = prog::field("common", "globals");
            const bool shared = prog::get(*p, prog::Global, globals) == globals.on;
            for (const auto& m : prog::modulators(false)) {
                if (section_.dropLastCharacters(1) != juce::String(m.name).dropLastCharacters(1)) continue;
                const auto* use = &m;
                for (const auto& g : prog::modulators(true))
                    if (shared && g.tag == m.tag) use = &g;
                heading(all, juce::String(use->name) + (use == &m ? "" : ", shared by all layers"));
                add(all, use == &m ? layer_ : int(prog::Global), use->fields, juce::String(use->name));
            }
        }
    }
    envelope_.setVisible(envelopeTag_ != 0);
    if (envelopeTag_) envelope_.show(p, layer_, envelopeTag_);
    resized();
    grid_.show(std::move(all));
    repaint();
}

void VastPage::layerMenu() {
    const auto p = librarian_.program();
    if (!p) return;
    juce::PopupMenu m;
    const int count = p->layers(), at = layer_;
    const auto edit = [this](Librarian::Program next, int layer) {
        librarian_.edit(next);
        layer_ = layer;
        refresh();
    };
    m.addItem("Add a new layer", count < prog::MaxLayers, false, [=] { edit(prog::addLayer(p), count); });
    m.addItem("Duplicate layer " + juce::String(at + 1), count < prog::MaxLayers, false, [=] { edit(prog::duplicateLayer(p, at), at + 1); });
    m.addItem("Move up", at > 0, false, [=] { edit(prog::moveLayer(p, at, at - 1), at - 1); });
    m.addItem("Move down", at < count - 1, false, [=] { edit(prog::moveLayer(p, at, at + 1), at + 1); });
    m.addSeparator();
    m.addItem("Delete layer " + juce::String(at + 1), count > 1, false, [=] { edit(prog::deleteLayer(p, at), juce::jmax(0, at - 1)); });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&layerMenu_).withDeletionCheck(*this));
}

void VastPage::resized() {
    auto r = getLocalBounds().reduced(10, 8);
    auto top = r.removeFromTop(26);
    top.removeFromLeft(48);
    const int width = juce::jmin(34, 690 / juce::jmax(1, layers_.size()));
    for (auto* b : layers_) b->setBounds(top.removeFromLeft(width).reduced(2, 0));
    top.removeFromLeft(6);
    layerMenu_.setBounds(top.removeFromLeft(80));
    more_.setBounds(top.removeFromRight(32));
    top.removeFromRight(124);
    less_.setBounds(top.removeFromRight(32));
    top.removeFromRight(16);
    redo_.setBounds(top.removeFromRight(60).reduced(2, 0));
    undo_.setBounds(top.removeFromRight(60).reduced(2, 0));
    r.removeFromTop(6);
    algorithm_.setBounds(r.removeFromTop(108));
    r.removeFromTop(6);
    auto tabs = r.removeFromTop(24);
    const int each = tabs.getWidth() / sections_.size();
    for (auto* b : sections_) b->setBounds(tabs.removeFromLeft(each).reduced(1, 0));
    r.removeFromTop(6);
    if (envelopeTag_) {
        envelope_.setBounds(r.removeFromTop(80));
        r.removeFromTop(4);
    }
    grid_.setBounds(r);
}

void VastPage::paint(juce::Graphics& g) {
    section(g, getLocalBounds().toFloat());
    g.setColour(dim);
    g.setFont(letters_->regular(13));
    g.drawText("LAYER", 12, 8, 50, 26, juce::Justification::centredLeft);
    const auto& p = librarian_.program();
    if (!p) {
        g.setFont(letters_->regular(16));
        g.drawText(librarian_.trouble().isEmpty() ? juce::String("Reading the program...") : librarian_.trouble(), getLocalBounds().withTrimmedTop(180), juce::Justification::centredTop);
        return;
    }
    g.setColour(ivory);
    g.setFont(letters_->bold(16));
    g.drawText("Algorithm " + juce::String(prog::get(*p, layer_, prog::algorithmField())), less_.getRight(), 8, more_.getX() - less_.getRight(), 26, juce::Justification::centred);
}

// ----------------------------------------------------------------------------------------------------------------- the effects

EffectsPage::EffectsPage(Librarian& l) : Page(l) {
    addAndMakeVisible(program_);
    addAndMakeVisible(effect_);
    addAndMakeVisible(type_);
    addAndMakeVisible(copy_);
    copy_.setTooltip("Makes an effect of your own from this one, for this program");
    copy_.onClick = [this] { librarian_.createEffect(); };
    type_.onClick = [this] {
        const auto e = librarian_.effect();
        if (!e) return;
        juce::PopupMenu m;
        for (int t = 1; t <= effect::Types; ++t)
            m.addItem(juce::String(effect::typeName(t)), true, t == effect::type(*e), [this, t] { if (librarian_.effect()) librarian_.editEffect(effect::setType(librarian_.effect(), t)); });
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&type_).withMaximumNumColumns(2).withDeletionCheck(*this));
    };
}

void EffectsPage::refresh() {
    std::vector<Setting> all, values;
    if (const auto& p = librarian_.program()) {
        for (const auto& [id, name] : {std::pair<const char*, const char*>{"effect", "This program"}, {"fxmodA", "Modulation A"}, {"fxmodB", "Modulation B"}}) {
            heading(all, name);
            for (const auto& f : prog::group(id)) {
                Setting s;
                s.key = juce::String(id) + "." + juce::String(f.id);
                s.label = juce::String(f.label);
                s.value = prog::get(*p, prog::Global, f);
                std::tie(s.min, s.max) = prog::limits(*p, prog::Global, f);
                s.text = [f](int v) { return juce::String(f.text(v)); };
                s.parse = [f](const juce::String& t) { return f.parse(t.toStdString()); };
                s.change = [this, f](int v) { if (librarian_.program()) librarian_.edit(prog::set(librarian_.program(), prog::Global, f, v), "fx." + juce::String(f.id)); };
                const int now = s.value;
                if (f.kind == prog::Kind::Source) {
                    s.kind = Setting::Choice;
                    s.control = true;
                    s.choices = [f, now](juce::PopupMenu& m, std::function<void(int)> chosen) { sources(m, f.scope, now, chosen); };
                } else if (f.kind == prog::Kind::List) {
                    s.kind = Setting::Choice;
                    s.choices = [f, now](juce::PopupMenu& m, std::function<void(int)> chosen) {
                        for (int v = 0; v < int(f.options.size()); ++v)
                            if (!f.options[size_t(v)].empty()) m.addItem(juce::String(f.options[size_t(v)]), true, v == now, [chosen, v] { chosen(v); });
                    };
                } else if (f.kind == prog::Kind::Effect) {
                    s.kind = Setting::Choice;
                    s.text = [](int v) {
                        const auto name = prog::romEffectName(v);
                        return juce::String(kv::prog::effectID(v)) + (name.empty() ? "" : " " + juce::String(name));
                    };
                    s.choices = [now](juce::PopupMenu& m, std::function<void(int)> chosen) {
                        juce::PopupMenu part;
                        int count = 0;
                        juce::String first;
                        const auto& effects = prog::romEffects();
                        for (const auto& [stored, name] : effects) {
                            const auto line = juce::String(kv::prog::effectID(stored)) + " " + juce::String(name);
                            if (!count) first = line;
                            part.addItem(line, true, stored == now, [chosen, v = stored] { chosen(v); });
                            if (++count == 20 || stored == effects.rbegin()->first) m.addSubMenu(first + " - " + line, part), part = {}, count = 0;
                        }
                    };
                }
                all.push_back(std::move(s));
            }
        }
    }
    const auto& e = librarian_.effect();
    type_.setButtonText(e ? juce::String(effect::typeName(effect::type(*e))) : juce::String());
    type_.setEnabled(e != nullptr);
    copy_.setEnabled(librarian_.program() != nullptr);
    copy_.setButtonText(e ? "Copy to a new effect" : "New effect");
    if (e) {
        std::string group;
        for (const auto& f : effect::fields(effect::type(*e))) {
            if (f.group != group) heading(values, juce::String(group = f.group));
            Setting s;
            s.key = "e" + juce::String(effect::type(*e)) + "." + juce::String(f.index);
            s.label = juce::String(f.label);
            s.value = effect::get(*e, f);
            s.max = effect::maximum(f);
            s.text = [e, f](int v) { return juce::String(effect::text(*e, f, v)); };
            s.parse = [e, f](const juce::String& t) { return effect::parse(*e, f, t.toStdString()); };
            s.change = [this, f](int v) { if (librarian_.effect()) librarian_.editEffect(effect::set(librarian_.effect(), f, v)); };
            if (f.list()) {
                s.kind = Setting::Choice;
                s.choices = [e, f, most = s.max, now = s.value](juce::PopupMenu& m, std::function<void(int)> chosen) {
                    for (int v = 0; v <= most; ++v) m.addItem(juce::String(effect::text(*e, f, v)), true, v == now, [chosen, v] { chosen(v); });
                };
            }
            values.push_back(std::move(s));
        }
    }
    program_.show(std::move(all));
    effect_.show(std::move(values));
    repaint();
}

void EffectsPage::resized() {
    auto r = getLocalBounds().reduced(10, 8);
    program_.setBounds(r.removeFromLeft(4 * Cell::kWidth + 14));
    r.removeFromLeft(20);
    auto top = r.removeFromTop(28);
    type_.setBounds(top.removeFromLeft(200));
    top.removeFromLeft(6);
    copy_.setBounds(top.removeFromLeft(140));
    r.removeFromTop(8);
    effect_.setBounds(r);
}

void EffectsPage::paint(juce::Graphics& g) {
    section(g, getLocalBounds().toFloat());
    const int x = copy_.getRight() + 14, y = type_.getY();
    const auto& e = librarian_.effect();
    g.setColour(ivory);
    g.setFont(letters_->regular(15));
    const auto name = e ? juce::String(e->id()) + " " + juce::String(e->name) + "   -   for every program that uses it" : librarian_.program() ? juce::String("This program's effect is not in the machine") : juce::String("Reading the program...");
    g.drawFittedText(name, x, y, getWidth() - x - 10, 28, juce::Justification::centredLeft, 1, .8f);
}

// ----------------------------------------------------------------------------------------------------------------- the browser

struct BrowserPage::Row : juce::Component {
    explicit Row(BrowserPage& p) : page(p) {}
    BrowserPage& page;
    int row = 0;
    int idAt(int x) const {
        const size_t i = size_t(row * kColumns + juce::jlimit(0, kColumns - 1, x * kColumns / juce::jmax(1, getWidth())));
        return i < page.shown_.size() ? page.shown_[i] : 0;
    }
    void paint(juce::Graphics& g) override {
        const auto& all = page.librarian_.programs();
        for (int c = 0; c < kColumns; ++c) {
            const size_t i = size_t(row * kColumns + c);
            if (i >= page.shown_.size()) return;
            const int id = page.shown_[i];
            const auto found = all.find(id);
            if (found == all.end()) continue;
            const auto r = juce::Rectangle<int>(c * getWidth() / kColumns, 0, getWidth() / kColumns, getHeight()).reduced(3, 2);
            const bool on = id == page.librarian_.selected();
            g.setColour(on ? accent : raised);
            g.fillRoundedRectangle(r.toFloat(), 4);
            g.setColour(on ? chassis.withAlpha(.7f) : dim);
            g.setFont(page.letters_->regular(13));
            g.drawText(juce::String(id), r.withWidth(34), juce::Justification::centredRight);
            g.setColour(on ? chassis : ivory);
            g.setFont(page.letters_->regular(16));
            g.drawFittedText(found->second.name, r.withTrimmedLeft(42).withTrimmedRight(34), juce::Justification::centredLeft, 1, .8f);
            if (found->second.ram) {
                g.setColour(on ? chassis : second);
                g.fillEllipse(float(r.getRight() - 34), float(r.getCentreY() - 3), 6, 6);
            }
            juce::Path star;
            star.addStar({float(r.getRight() - 13), float(r.getCentreY())}, 5, 3, 7);
            g.setColour(page.favourite(id) ? (on ? chassis : accent) : (on ? chassis.withAlpha(.3f) : faint));
            if (page.favourite(id)) g.fillPath(star);
            else g.strokePath(star, juce::PathStrokeType(1));
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int id = idAt(e.x), right = (e.x * kColumns / juce::jmax(1, getWidth()) + 1) * getWidth() / kColumns;
        if (!id) return;
        if (e.x < right - 26) return page.librarian_.select(id);
        auto marks = juce::StringArray::fromTokens(page.settings_.getValue("favourites"), " ", {});
        if (const int at = marks.indexOf(juce::String(id)); at >= 0) marks.remove(at);
        else marks.add(juce::String(id));
        page.settings_.setValue("favourites", marks.joinIntoString(" "));
        page.filter();
    }
};

BrowserPage::BrowserPage(Librarian& l, juce::PropertiesFile& settings) : Page(l), settings_(settings) {
    search_.setTextToShowWhenEmpty("Search", faint);
    search_.setFont(letters_->regular(16));
    search_.onTextChange = [this] { filter(); };
    search_.onEscapeKey = [this] { search_.clear(); };
    addAndMakeVisible(search_);
    const char* names[] = {"All", "Favourites", "User", "1-99", "100", "200", "300", "400", "500", "600", "700", "800", "900"};
    const int banks[] = {-1, -3, -2, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    for (size_t i = 0; i < std::size(names); ++i) {
        auto* b = banks_.add(new juce::TextButton(names[i]));
        b->getProperties().set("bank", banks[i]);
        b->onClick = [this, bank = banks[i]] { choose(bank); };
        addAndMakeVisible(b);
    }
    list_.setModel(this);
    list_.setRowHeight(32);
    addAndMakeVisible(list_);
    const auto name = [this](const juce::String& title, bool withNumber, std::function<void(const juce::String&, int)> done) {
        if (!librarian_.program()) return;
        ask_ = std::make_unique<juce::AlertWindow>(title, juce::String(), juce::MessageBoxIconType::NoIcon, this);
        ask_->addTextEditor("name", juce::String(librarian_.program()->name), "Name, 16 letters at most");
        ask_->getTextEditor("name")->setInputRestrictions(16);
        if (withNumber) {
            ask_->addTextEditor("id", juce::String(librarian_.freeId()), "Number, 1 to 999. One that is taken is replaced");
            ask_->getTextEditor("id")->setInputRestrictions(3, "0123456789");
        }
        ask_->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
        ask_->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        const juce::Component::SafePointer<BrowserPage> self(this);
        ask_->enterModalState(true, juce::ModalCallbackFunction::create([self, withNumber, done](int good) {
            if (!self) return;
            const auto window = std::move(self->ask_);
            if (good) done(window->getTextEditorContents("name"), withNumber ? window->getTextEditorContents("id").getIntValue() : 0);
        }));
    };
    create_.onClick = [this] { librarian_.create(); };
    copy_.onClick = [this, name] { name("Save this program as", true, [this](const juce::String& n, int id) { librarian_.saveAs(id, n); }); };
    rename_.onClick = [this, name] { name("Rename this program", false, [this](const juce::String& n, int) { librarian_.rename(n); }); };
    remove_.onClick = [this] {
        const int id = librarian_.selected();
        const juce::Component::SafePointer<BrowserPage> self(this);
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Delete program " + juce::String(id),
                                           librarian_.nameOf(id) + " goes out of the K2000's memory. If a factory program has this number, it is back then.", "Delete", "Cancel", this,
                                           juce::ModalCallbackFunction::create([self, id](int good) { if (good && self) self->librarian_.remove(id); }));
    };
    import_.onClick = [this] {
        chooser_ = std::make_unique<juce::FileChooser>("Import programs", juce::File(settings_.getValue("diskFolder")), "*.krz;*.k25;*.k26;*.KRZ");
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& c) {
            if (c.getResult() != juce::File()) filed(librarian_.importFile(c.getResult()));
        });
    };
    export_.onClick = [this] {
        if (!librarian_.program()) return;
        chooser_ = std::make_unique<juce::FileChooser>("Export this program", juce::File(settings_.getValue("diskFolder")).getChildFile(juce::File::createLegalFileName(librarian_.nameOf(librarian_.selected())) + ".krz"), "*.krz");
        chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this](const juce::FileChooser& c) {
            if (c.getResult() != juce::File()) filed(librarian_.exportProgram(c.getResult().withFileExtension("krz")));
        });
    };
    for (auto* b : {&create_, &copy_, &rename_, &remove_, &import_, &export_}) addAndMakeVisible(b);
    choose(-1);
}

void BrowserPage::filed(const juce::String& err) {
    if (err.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "KURZWEIL K2000", err, {}, this);
}

bool BrowserPage::favourite(int id) const { return juce::StringArray::fromTokens(settings_.getValue("favourites"), " ", {}).contains(juce::String(id)); }

void BrowserPage::choose(int bank) {
    bank_ = bank;
    for (auto* b : banks_) b->setToggleState(int(b->getProperties()["bank"]) == bank, juce::dontSendNotification);
    filter();
}

void BrowserPage::filter() {
    shown_.clear();
    const auto words = juce::StringArray::fromTokens(search_.getText(), " ", {});
    const auto marks = juce::StringArray::fromTokens(settings_.getValue("favourites"), " ", {});
    for (const auto& [id, entry] : librarian_.programs()) {
        if (bank_ >= 0 && id / 100 != bank_) continue;
        if (bank_ == -2 && !entry.ram) continue;
        if (bank_ == -3 && !marks.contains(juce::String(id))) continue;
        const auto line = juce::String(id) + " " + entry.name;
        bool all = true;
        for (const auto& w : words) all = all && line.containsIgnoreCase(w);
        if (all) shown_.push_back(id);
    }
    list_.updateContent();
    list_.repaint();
    repaint();
}

void BrowserPage::refresh() {
    filter();
    const auto& all = librarian_.programs();
    const auto i = all.find(librarian_.selected());
    const bool loaded = librarian_.program() != nullptr;
    for (auto* b : {&copy_, &rename_, &export_}) b->setEnabled(loaded);
    remove_.setEnabled(i != all.end() && i->second.ram);
}

juce::Component* BrowserPage::refreshComponentForRow(int row, bool, juce::Component* old) {
    if (row >= getNumRows()) {
        delete old;
        return nullptr;
    }
    auto* r = old ? static_cast<Row*>(old) : new Row(*this);
    r->row = row;
    r->repaint();
    return r;
}

void BrowserPage::resized() {
    auto r = getLocalBounds().reduced(10, 8);
    auto top = r.removeFromTop(28);
    search_.setBounds(top.removeFromLeft(220));
    top.removeFromLeft(10);
    const int each = top.getWidth() / banks_.size();
    for (auto* b : banks_) b->setBounds(top.removeFromLeft(each).reduced(2, 1));
    auto end = r.removeFromBottom(28);
    for (auto* b : {&create_, &copy_, &rename_, &remove_, &import_, &export_}) b->setBounds(end.removeFromLeft(120).reduced(2, 1));
    r.removeFromTop(6);
    r.removeFromBottom(6);
    list_.setBounds(r);
}

void BrowserPage::paint(juce::Graphics& g) {
    section(g, getLocalBounds().toFloat());
    g.setColour(dim);
    g.setFont(letters_->regular(13));
    g.drawText(juce::String(shown_.size()) + " programs.  A dot: in the user's memory", getLocalBounds().reduced(14, 8).removeFromBottom(28), juce::Justification::centredRight);
}
