// Settings window: the user's assets, model, size and information. Stock controls on purpose.
#include "Gui.h"
using namespace juce;
namespace {
class Settings final : public Component, private Timer {
public:
    Settings(WsProcessor& x, std::function<void()> close, std::function<void(int)> resize) : p(x) {
        setOpaque(true); auto button = [this](TextButton& b, const char* t, std::function<void()> f) { b.setButtonText(t); b.onClick = std::move(f); addAndMakeVisible(b); };
        head.setText("Settings", dontSendNotification); note.setText("Unofficial, independent software. Not affiliated with or endorsed by KORG Inc. KORG and WAVESTATION are trademarks of KORG Inc.", dontSendNotification); note.setFont(Font(FontOptions(12.5f))); note.setMinimumHorizontalScale(1.0f); addAndMakeVisible(head); addAndMakeVisible(note); button(done, "Close", std::move(close));
        const int open = FileBrowserComponent::openMode, file = open | FileBrowserComponent::canSelectFiles, dir = open | FileBrowserComponent::canSelectDirectories;
        button(syx, "Import SysEx...", [this, file] { pick("SysEx or zip", "*.syx;*.zip", file, [this](const File& f) { say(p.importSysexFile(f)); }); }); button(rom, "ROM folder...", [this, dir] { pick("Folder with your ROM files", "*", dir, [this](const File& f) { say(p.loadRomFolder(f)); }); });
        button(map, "Wave map...", [this, file] { pick("Wave map", "*.csv", file, [this](const File& f) { say(p.loadWaveMapFile(f)); }); }); button(wav, "WAV folder...", [this, dir] { pick("Folder with numbered WAV files", "*", dir, [this](const File& f) { say(p.loadWaveFolder(f)); }); });
        model.addItemList(StringArray(ws::kModelNames, 4), 1); addAndMakeVisible(model); link = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.params, "model", model); missing.addItemList(StringArray{ "Missing waves: substitute", "Missing waves: silent (strict)" }, 1); addAndMakeVisible(missing); link2 = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.params, "missing", missing); size.setTextWhenNothingSelected("Window size"); for (int w : { 1200, 1500, 1800, 2000, 2500, 3000 }) size.addItem(String(w) + " px wide", w); size.onChange = [this, resize] { resize(size.getSelectedId()); }; addAndMakeVisible(size);
        log.setMultiLine(true); log.setReadOnly(true); log.setFont(FontOptions(Font::getDefaultMonospacedFontName(), 13.0f, Font::plain)); addAndMakeVisible(log); startTimerHz(3); timerCallback();
    }
    void paint(Graphics& g) override { g.fillAll(Colour(0xff1b1b1d)); g.setColour(Colour(0xff6a6a6c)); g.drawRect(getLocalBounds()); }
    void resized() override { auto r = getLocalBounds().reduced(10); auto t = r.removeFromTop(26); done.setBounds(t.removeFromRight(90)); head.setBounds(t); note.setBounds(r.removeFromTop(22)); auto a = r.removeFromTop(30); const int w = a.getWidth() / 4; for (auto* b : { &syx, &rom, &map, &wav }) b->setBounds(a.removeFromLeft(w).reduced(2)); auto c = r.removeFromTop(30); model.setBounds(c.removeFromLeft(w).reduced(2)); missing.setBounds(c.removeFromLeft(2 * w).reduced(2)); size.setBounds(c.reduced(2)); log.setBounds(r.withTrimmedTop(4)); }
private:
    void pick(const String& t, const String& pat, int mode, std::function<void(const File&)> fn) { chooser = std::make_unique<FileChooser>(t, WsProcessor::assetFolder(), pat); chooser->launchAsync(mode, [s = SafePointer<Settings>(this), fn](const FileChooser& c) { if (s && c.getResult() != File()) fn(c.getResult()); }); }
    void say(const String& s) { last = s; timerCallback(); } void timerCallback() override { const auto s = (last.isEmpty() ? String() : last + "\n") + p.status(); if (s != text) { text = s; log.setText(s, false); } }
    WsProcessor& p; Label head, note; TextButton done, syx, rom, map, wav; ComboBox model, missing, size; std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> link, link2; TextEditor log; std::unique_ptr<FileChooser> chooser; String last, text;
};
}
std::unique_ptr<Component> makeSettings(WsProcessor& p, std::function<void()> c, std::function<void(int)> r) { return std::make_unique<Settings>(p, std::move(c), std::move(r)); }
AudioProcessorEditor* WsProcessor::createEditor() { return new Gui(*this); }
