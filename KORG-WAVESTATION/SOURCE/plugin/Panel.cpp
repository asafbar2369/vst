// Service panel: stock controls for loading the user's assets and picking a performance. NOT the instrument's GUI, which will be
// built from the user's design; it talks to the processor only through Control and WsProcessor's public functions.
#include "Processor.h"
using namespace juce;
namespace {
class Panel final : public AudioProcessorEditor, private Timer {
public:
    explicit Panel(WsProcessor& x) : AudioProcessorEditor(x), p(x) {
        note.setText("Unofficial, independent software. Not affiliated with or endorsed by KORG Inc.  Service panel - the final interface follows.", dontSendNotification); addAndMakeVisible(note);
        auto button = [this](TextButton& b, const char* t, std::function<void()> f) { b.setButtonText(t); b.onClick = std::move(f); addAndMakeVisible(b); };
        button(syx, "Import SysEx...", [this] { pick("SysEx or zip", "*.syx;*.zip", FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this](const File& f) { say(p.importSysexFile(f)); refill(); }); });
        button(exp, "Export bank...", [this] { const int b = std::max(0, bank.getSelectedId() - 1); pick("Export bank", "*.syx", FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this, b](const File& f) { say(p.exportSysexBank(f.withFileExtension("syx"), b)); }); });
        button(rom, "ROM folder...", [this] { pick("Folder with your ROM files", "*", FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this](const File& f) { say(p.loadRomFolder(f)); }); });
        button(map, "Wave map...", [this] { pick("Wave map", "*.csv", FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this](const File& f) { say(p.loadWaveMapFile(f)); }); });
        button(wav, "WAV folder...", [this] { pick("Folder with numbered WAV files", "*", FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this](const File& f) { say(p.loadWaveFolder(f)); }); });
        for (int b = 0; b < ws::kNumBanks; ++b) bank.addItem(ws::kBankNames[b], b + 1);
        bank.onChange = [this] { fillPerformances(); }; perf.onChange = [this] { if (perf.getSelectedId() > 0) p.choosePerformance(bank.getSelectedId() - 1, perf.getSelectedId() - 1); };
        for (auto* c : { &bank, &perf, &model }) addAndMakeVisible(c); model.addItemList(StringArray(ws::kModelNames, 4), 1); modelLink = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.params, "model", model);
        log.setMultiLine(true); log.setReadOnly(true); log.setFont(FontOptions(Font::getDefaultMonospacedFontName(), 13.0f, Font::plain)); addAndMakeVisible(log);
        setResizable(true, true); setResizeLimits(620, 360, 1600, 1200); setSize(760, 480); refill(); startTimerHz(4); timerCallback();
    }
    void paint(Graphics& g) override { g.fillAll(getLookAndFeel().findColour(ResizableWindow::backgroundColourId)); }
    void resized() override {
        auto r = getLocalBounds().reduced(8); note.setBounds(r.removeFromTop(24)); auto a = r.removeFromTop(28); const int w = a.getWidth() / 5; for (auto* b : { &syx, &exp, &rom, &map, &wav }) b->setBounds(a.removeFromLeft(w).reduced(2)); auto c = r.removeFromTop(30); model.setBounds(c.removeFromLeft(w + w / 2).reduced(2)); bank.setBounds(c.removeFromLeft(w).reduced(2)); perf.setBounds(c.reduced(2)); log.setBounds(r.withTrimmedTop(4));
    }
private:
    void pick(const String& t, const String& pattern, int flags, std::function<void(const File&)> fn) { chooser = std::make_unique<FileChooser>(t, WsProcessor::assetFolder(), pattern); chooser->launchAsync(flags, [safe = SafePointer<Panel>(this), fn](const FileChooser& c) { if (safe && c.getResult() != File()) fn(c.getResult()); }); }
    void say(const String& s) { last = s; timerCallback(); }
    void refill() { bank.setSelectedId(p.control.bank() + 1, dontSendNotification); fillPerformances(); }
    void fillPerformances() { perf.clear(dontSendNotification); const int b = bank.getSelectedId() - 1; for (int i = 0; i < ws::kPerfs; ++i) perf.addItem(String(i).paddedLeft('0', 2) + "  " + String(ws::getName(p.control.library().bank[b].perf[i])), i + 1); if (b == p.control.bank()) perf.setSelectedId(p.control.number() + 1, dontSendNotification); shown = p.control.bank() * 64 + p.control.number(); }
    void timerCallback() override { if (shown != p.control.bank() * 64 + p.control.number()) refill(); const auto s = p.status() + "\n" + last; if (s != text) { text = s; log.setText(s, false); } }
    WsProcessor& p; Label note; TextButton syx, exp, rom, map, wav; ComboBox bank, perf, model; std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> modelLink; TextEditor log; std::unique_ptr<FileChooser> chooser; String last, text; int shown = -1;
};
}
AudioProcessorEditor* createServicePanel(WsProcessor& p) { return new Panel(p); }
