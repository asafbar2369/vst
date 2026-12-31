#include "Cells.h"

using namespace theme;

void Cell::show(Setting s) {
    const bool other = s.value != s_.value || s.key != s_.key || s.label != s_.label || s.text(s.value) != (s_.text ? s_.text(s_.value) : juce::String());
    s_ = std::move(s);
    setTooltip(s_.hint);
    setTitle(s_.label);
    if (other) repaint();
}

void Cell::to(int value) {
    value = juce::jlimit(s_.min, s_.max, value);
    if (value == s_.value) return;
    const auto change = s_.change;  // the cell may be shown anew meanwhile
    s_.value = value;
    repaint();
    if (change) change(value);
}

void Cell::paint(juce::Graphics& g) {
    const auto all = getLocalBounds().toFloat();
    if (s_.kind == Setting::Heading) {
        g.setColour(accent);
        g.setFont(letters_->regular(13));
        g.drawText(s_.label.toUpperCase(), all.reduced(4, 2), juce::Justification::bottomLeft);
        g.setColour(rim);
        g.fillRect(all.getX() + 4, all.getBottom() - 1, all.getWidth() - 8, 1.f);
        return;
    }
    const bool over = isMouseOver(true) && isEnabled();
    g.setColour(over ? ivory : dim);
    g.setFont(letters_->regular(12));
    g.drawFittedText(s_.label, getLocalBounds().removeFromBottom(17), juce::Justification::centred, 1, .8f);
    const auto words = s_.text ? s_.text(s_.value) : juce::String(s_.value);
    if (s_.kind == Setting::Knob) {
        const auto r = juce::Rectangle<float>(38, 38).withCentre({all.getCentreX(), 21});
        const float range = float(juce::jmax(1, s_.max - s_.min));
        const float zero = s_.min < 0 && s_.max > 0 ? float(-s_.min) / range : 0;
        knob(g, r, float(s_.value - s_.min) / range, zero, over);
        g.setColour(ivory);
        g.setFont(letters_->regular(14));
        g.drawFittedText(words, 0, 42, getWidth(), 18, juce::Justification::centred, 1, .7f);
        return;
    }
    const auto box = juce::Rectangle<float>(4, 19, all.getWidth() - 8, 26);
    const bool on = s_.kind == Setting::Switch && s_.value == s_.on;
    g.setColour(on ? accent : well);
    g.fillRoundedRectangle(box, 4);
    g.setColour(over ? accent : rim);
    g.drawRoundedRectangle(box.reduced(.5f), 4, 1);
    g.setColour(on ? chassis : s_.control ? second : ivory);
    g.setFont(letters_->regular(14));
    g.drawFittedText(words, box.reduced(6, 0).toNearestInt(), juce::Justification::centred, 1, .7f);
}

void Cell::mouseDown(const juce::MouseEvent& e) {
    if (s_.kind == Setting::Heading) return;
    if (s_.kind == Setting::Switch) return to(s_.value == s_.min ? s_.max : s_.min);
    if (s_.kind == Setting::Choice || (e.mods.isPopupMenu() && s_.choices)) {
        juce::PopupMenu menu;
        const juce::Component::SafePointer<Cell> self(this);
        if (s_.choices) s_.choices(menu, [self](int v) { if (self) self->to(v); });
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMinimumWidth(140).withMaximumNumColumns(5));
        return;
    }
    from_ = s_.value;
}

void Cell::mouseDrag(const juce::MouseEvent& e) {
    if (s_.kind != Setting::Knob || e.mods.isPopupMenu()) return;
    const float range = float(s_.max - s_.min), travel = e.mods.isShiftDown() ? range * 6 : juce::jmax(160.f, juce::jmin(range * 2, 300.f));
    to(from_ + juce::roundToInt(float(-e.getDistanceFromDragStartY()) / travel * range));
}

void Cell::mouseDoubleClick(const juce::MouseEvent&) {
    if (s_.kind == Setting::Knob && s_.parse) type();
}

void Cell::type() {
    editor_ = std::make_unique<juce::TextEditor>();
    editor_->setFont(letters_->regular(14));
    editor_->setJustification(juce::Justification::centred);
    editor_->setText(s_.text(s_.value), false);
    editor_->setBounds(4, 38, getWidth() - 8, 22);
    addAndMakeVisible(*editor_);
    const juce::Component::SafePointer<Cell> self(this);
    const auto close = [self] {
        juce::MessageManager::callAsync([self] { if (self) self->editor_ = nullptr; });
    };
    editor_->onReturnKey = [this, close] {
        if (const auto v = s_.parse(editor_->getText().trim())) to(*v);
        close();
    };
    editor_->onEscapeKey = close;
    editor_->onFocusLost = close;
    editor_->selectAll();
    editor_->grabKeyboardFocus();
}

void Cell::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (s_.kind == Setting::Heading || !e.mods.isCtrlDown()) return juce::Component::mouseWheelMove(e, w);  // the page moves
    turned_ += w.isSmooth ? w.deltaY * 10 : w.deltaY > 0 ? 1.f : -1.f;
    const int clicks = int(turned_);
    turned_ -= float(clicks);
    if (clicks) to(s_.value + clicks);
}

CellGrid::CellGrid() {
    view_.setViewedComponent(&inside_, false);
    view_.setScrollBarsShown(true, false);
    view_.setScrollBarThickness(9);
    addAndMakeVisible(view_);
}

void CellGrid::show(std::vector<Setting> all) {
    bool same = all.size() == cells_.size();
    for (size_t i = 0; i < all.size() && same; ++i) same = all[i].key == cells_[i]->setting().key && all[i].kind == cells_[i]->setting().kind;
    if (!same) {
        cells_.clear();
        for (size_t i = 0; i < all.size(); ++i) {
            cells_.push_back(std::make_unique<Cell>());
            inside_.addAndMakeVisible(*cells_.back());
        }
    }
    for (size_t i = 0; i < all.size(); ++i) cells_[i]->show(std::move(all[i]));
    if (!same) {
        lay();
        view_.setViewPosition(0, 0);
    }
}

Cell* CellGrid::find(const juce::String& key) const {
    for (const auto& c : cells_)
        if (c->setting().key == key) return c.get();
    return nullptr;
}

void CellGrid::resized() {
    view_.setBounds(getLocalBounds());
    lay();
}

void CellGrid::lay() {
    const int width = juce::jmax(Cell::kWidth, getWidth() - 10);
    int x = 0, y = 0;
    for (auto& c : cells_) {
        if (c->setting().kind == Setting::Heading) {
            if (x) x = 0, y += Cell::kHeight;
            c->setBounds(0, y, width, 22);
            y += 26;
            continue;
        }
        if (x + Cell::kWidth > width) x = 0, y += Cell::kHeight;
        c->setBounds(x, y, Cell::kWidth, Cell::kHeight - 4);
        x += Cell::kWidth;
    }
    inside_.setSize(width, y + (x ? Cell::kHeight : 0));
}
