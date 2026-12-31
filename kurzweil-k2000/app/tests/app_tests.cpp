// The plugin without a window. Settings and memory files go to a folder of their own, never to the user's.
#include <atomic>
#include <functional>
#include <random>
#include <thread>
#ifdef _WIN32
#include <share.h>
#endif

#include "Panel.h"
#include "RomFolder.h"
#include "Processor.h"
#include "app/rom_id.h"
#include "check.h"
#include "k2_firmware.h"
#include "sample_file.h"

namespace {

constexpr const char* kNew = "3.87C-1.2TS";

// Which ROM a file is, whatever its name; empty: none.
juce::String romIn(const juce::File& file) {
    const char* name = k2::app::romName(readFile(file.getFullPathName().toStdString()));
    return name ? name : "";
}

// Both OS versions with setup ROM v1.2TS; the other setup ROMs have tests of their own.
const juce::File& bothRoms() {
    static const struct Copy {
        const juce::File dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("k2_app_roms_" + juce::Uuid().toString());
        Copy() {
            dir.createDirectory();
            for (const auto& r : juce::File(K2_ROM_DIR).findChildFiles(juce::File::findFiles, false))
                if (const auto n = romIn(r); !n.startsWith("su1") && !n.startsWith("su6") && !n.startsWith("suvx") && !n.startsWith("rm"))
                    r.copyFileTo(dir.getChildFile(r.getFileName()));  // by content: they can have any name
        }
        ~Copy() { dir.deleteRecursively(); }
    } copy;
    return copy.dir;
}

// A fresh settings folder, thrown away at the end. ready: with the ROM folder chosen and factory memory made.
struct Folder {
    explicit Folder(bool ready = true)
        : dir(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("k2_app_tests_" + juce::Uuid().toString())) {
        dir.createDirectory();
#ifdef _WIN32
        _putenv_s("K2_SETTINGS_DIR", dir.getFullPathName().toRawUTF8());
#else
        setenv("K2_SETTINGS_DIR", dir.getFullPathName().toRawUTF8(), 1);
#endif
        if (!ready) return;
        dir.getChildFile("settings.xml").replaceWithText("<PROPERTIES><VALUE name=\"romFolder\" val=\"" + bothRoms().getFullPathName() + "\"/></PROPERTIES>");
        factories();
    }
    void factories() {
        dir.getChildFile("factory-1.0C.nv").replaceWithData(savedRam().data(), savedRam().size());
        dir.getChildFile("factory-3.87C-1.2TS.nv").replaceWithData(savedRam387().data(), savedRam387().size());
    }
    ~Folder() { dir.deleteRecursively(); }
    juce::File dir;
};

bool noRoms() {
    if (!savedRam().empty()) return false;
    SKIP("no ROMs");
    return true;
}

using Event = std::pair<int, juce::MidiMessage>;  // block, message

// Plays blocks; returns every sample of every channel, one after the other.
std::vector<float> play(juce::AudioProcessor& p, int blocks, const std::vector<Event>& events = {}, int size = 480) {
    juce::AudioBuffer<float> audio(p.getTotalNumOutputChannels(), size);
    juce::MidiBuffer midi;
    std::vector<float> all;
    for (int b = 0; b < blocks; ++b) {
        if (b % 10 == 9) juce::Thread::sleep(1);  // a real callback leaves gaps too
        midi.clear();
        for (const auto& e : events)
            if (e.first == b) midi.addEvent(e.second, 0);
        const juce::ScopedLock lock(p.getCallbackLock());
        p.processBlock(audio, midi);
        for (int c = 0; c < audio.getNumChannels(); ++c) all.insert(all.end(), audio.getReadPointer(c), audio.getReadPointer(c) + size);
    }
    return all;
}

float loudest(const std::vector<float>& v) {
    float most = 0;
    for (float x : v) most = std::max(most, std::abs(x));
    return most;
}

std::string screen(K2Processor& p) {
    std::string s;
    p.withEngine([&](k2::app::Engine& e) { s = e.machine().screen(); });
    return s;
}
std::string chosen(K2Processor& p) { return screen(p).substr(3 * 41 + 20, 20); }  // the program's line on the page

bool started(K2Processor& p) { return p.withEngine([](k2::app::Engine&) {}); }

juce::MidiMessage note(bool on, int key = 60) { return on ? juce::MidiMessage::noteOn(1, key, juce::uint8(100)) : juce::MidiMessage::noteOff(1, key); }

juce::MemoryBlock stateOf(juce::AudioProcessor& p) {
    juce::MemoryBlock b;
    p.getStateInformation(b);
    return b;
}
juce::String memoryIn(const juce::MemoryBlock& state) {
    const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
    const auto* m = xml ? xml->getChildByName("MEMORY") : nullptr;
    return m ? m->getStringAttribute("os") + ":" + m->getAllSubText() : juce::String();
}
juce::MemoryBlock withMemory(const juce::MemoryBlock& state, const std::function<void(juce::XmlElement&)>& change) {
    auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
    change(*xml->getChildByName("MEMORY"));
    juce::MemoryBlock b;
    juce::AudioProcessor::copyXmlToBinary(*xml, b);
    return b;
}
void load(juce::AudioProcessor& p, const juce::MemoryBlock& state) { p.setStateInformation(state.getData(), int(state.getSize())); }

void set(K2Processor& p, const char* id, float v) { p.params().getParameter(id)->setValueNotifyingHost(v); }
float get(K2Processor& p, const char* id) { return p.params().getParameter(id)->getValue(); }

bool waitUntil(const std::function<bool()>& done, int ms) {
    for (const auto end = juce::Time::getMillisecondCounter() + juce::uint32(ms); juce::Time::getMillisecondCounter() < end;) {
        if (done()) return true;
        juce::Thread::sleep(20);
    }
    return done();
}

}  // namespace

namespace {

// A ROM folder with the files of one version only.
juce::File romsOf(const Folder& f, const juce::String& os) {
    const auto dir = f.dir.getChildFile("roms " + os);
    dir.createDirectory();
    for (const auto& r : bothRoms().findChildFiles(juce::File::findFiles, false))
        if (!r.getFileName().startsWith(os == "1.0C" ? "eng387" : "eng_")) r.copyFileTo(dir.getChildFile(r.getFileName()));
    return dir;
}
void useRoms(const Folder& f, const juce::File& dir) {
    f.dir.getChildFile("settings.xml").replaceWithText("<PROPERTIES><VALUE name=\"romFolder\" val=\"" + dir.getFullPathName() + "\"/></PROPERTIES>");
}

void press(K2Processor& p, Button b, int blocks = 20) {
    for (int down : {1, 0}) {
        p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(b), int16_t(down)}); });
        play(p, down ? 10 : blocks);
    }
}
bool shows(K2Processor& p, const char* text, int seconds = 10) {
    for (int i = 0; i < seconds * 10; ++i) {
        if (screen(p).find(text) != std::string::npos) return true;
        play(p, 10);
    }
    std::printf("  no \"%s\":\n%s", text, screen(p).c_str());
    return false;
}
void toDrive(K2Processor& p, int clicks) {  // on the Disk page of v3.87C: 0 floppy, 1 and 2 SCSI 0 and 1
    press(p, Button::Disk);
    if (clicks) p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Wheel, 0, int16_t(clicks)}); });
    play(p, 170);
}
void loadFirst(K2Processor& p, const char* name) {
    press(p, Button::Soft2);
    CHECK(shows(p, name));
    press(p, Button::Soft5);
    CHECK(shows(p, "Load this file as:"));
    press(p, Button::Soft5);
    CHECK(shows(p, "Append"));
    press(p, Button::Soft5);
    CHECK(shows(p, "DiskMode", 30));
    play(p, 100);
}
void program200(K2Processor& p) {
    press(p, Button::Program);
    for (Button b : {Button::Digit2, Button::Digit0, Button::Digit0, Button::Enter}) press(p, b);
    play(p, 50);
}
float sound(K2Processor& p, int key = 60) {
    play(p, 50, {{0, note(true, key)}});  // the first one after power-on is louder: the effects unit is still settling
    play(p, 100, {{0, note(false, key)}});
    const float peak = loudest(play(p, 50, {{0, note(true, key)}}));
    play(p, 100, {{0, note(false, key)}});
    return peak;
}
juce::File write(const Folder& f, const char* name, const std::vector<uint8_t>& data) {
    const auto file = f.dir.getChildFile(name);
    file.getParentDirectory().createDirectory();
    file.replaceWithData(data.data(), data.size());
    return file;
}
std::vector<uint8_t> disk(const std::vector<k2::app::DosFile>& files, uint32_t sectors = 0) {
    std::string err;
    return k2::app::dosDisk(files, sectors, err);
}
std::vector<uint8_t> read(const juce::File& f) { return readFile(f.getFullPathName().toStdString()); }

}  // namespace

TEST(app_parameters) {
    Folder f(false);
    K2Processor p(false);
    juce::StringArray ids;
    for (auto* x : p.getParameters()) ids.add(dynamic_cast<juce::AudioProcessorParameterWithID*>(x)->paramID);
    CHECK(ids.joinIntoString(" ") == "volume pitchWheel modWheel dataSlider pressure controlPedal footSwitch1 footSwitch2 boost converters");
    CHECK(std::abs(get(p, "boost") - 1 / 3.f) < 1e-6f);  // +6 dB
    CHECK(std::abs(get(p, "volume") - .8f) < 1e-6f && get(p, "pitchWheel") == .5f);
    for (int i = 2; i < 8; ++i) CHECK(p.getParameters()[i]->getValue() == 0);
}

TEST(app_buses) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    CHECK_EQ(p.getBusCount(false), 5);
    CHECK_EQ(p.getTotalNumOutputChannels(), 2);
    auto layout = p.getBusesLayout();
    layout.outputBuses.set(1, juce::AudioChannelSet::stereo());
    layout.outputBuses.set(3, juce::AudioChannelSet::stereo());
    CHECK(p.setBusesLayout(layout));
    CHECK_EQ(p.getTotalNumOutputChannels(), 6);
    p.prepareToPlay(48000, 480);
    for (int bus : {2, 4}) layout.outputBuses.set(bus, juce::AudioChannelSet::stereo());
    CHECK(p.setBusesLayout(layout));
    p.prepareToPlay(48000, 480);
    set(p, "volume", .5f);
    play(p, 4);
    const auto all = play(p, 50, {{0, note(true)}});
    double wrong = 0, loud[5] = {};
    for (size_t b = 1; b < 50; ++b)
        for (size_t i = 0; i < 480; ++i) {
            const float* x = &all[b * 10 * 480 + i];
            double sum = 0;
            for (size_t bus = 1; bus < 5; ++bus) {
                sum += double(x[bus * 2 * 480]);
                loud[bus] = std::max(loud[bus], std::abs(double(x[bus * 2 * 480])));
            }
            wrong = std::max(wrong, std::abs(double(x[0]) - sum / 8));  // Mix is all pairs, 6 dB up
        }
    std::printf("  A %g, B %g, C %g, D %g; the mix is off by %g\n", loud[1], loud[2], loud[3], loud[4], wrong);
    CHECK(loud[1] > .01 && wrong < 1e-6);
    layout.outputBuses.set(0, juce::AudioChannelSet::mono());
    CHECK(!p.checkBusesLayoutSupported(layout));
}

TEST(app_first_start) {
    if (noRoms()) return;
    Folder f(false);
    K2Processor p(false);
    auto t = juce::Time::getMillisecondCounter();
    p.prepareToPlay(44100, 512);
    CHECK(!started(p) && p.message().contains("ROM"));
    CHECK(loudest(play(p, 5, {{0, note(true)}})) == 0);
    juce::String err;
    CHECK(!p.setRomFolder(f.dir, err) && err.contains("eng_hi") && err.contains("fx"));
    CHECK(p.setRomFolder(bothRoms(), err));
    CHECK(juce::Time::getMillisecondCounter() - t < 1000);
    CHECK(p.message().contains("First start"));
    CHECK(waitUntil([&] { return started(p); }, 30000));
    CHECK(p.message().isEmpty() && f.dir.getChildFile("factory-3.87C-1.2TS.nv").getSize() == 0x102000);
    CHECK(loudest(play(p, 50, {{0, note(true)}})) > .003f);
    t = juce::Time::getMillisecondCounter();
    K2Processor again(false);
    again.prepareToPlay(44100, 512);
    CHECK(started(again) && juce::Time::getMillisecondCounter() - t < 2000);
}

TEST(app_rom_names_dont_matter) {
    if (noRoms()) return;
    Folder f(false);
    const auto roms = f.dir.getChildFile("some/where");
    roms.createDirectory();
    int n = 0;
    for (const auto& r : bothRoms().findChildFiles(juce::File::findFiles, false)) r.copyFileTo(roms.getChildFile("x" + juce::String(++n)));
    K2Processor p(false);
    juce::String err;
    CHECK(p.setRomFolder(roms.getParentDirectory(), err));
}

TEST(app_state_round_trip) {
    if (noRoms()) return;
    Folder f;
    K2Processor a(false), b(false);
    a.prepareToPlay(48000, 480);
    set(a, "modWheel", .5f);
    play(a, 150, {{0, juce::MidiMessage::programChange(1, 84)}, {0, juce::MidiMessage::programChange(10, 25)}});
    CHECK_EQ(std::atoi(chosen(a).c_str()), 84);
    const auto state = stateOf(a);
    std::printf("  %d bytes\n", int(state.getSize()));
    b.prepareToPlay(48000, 480);
    CHECK_EQ(std::atoi(chosen(b).c_str()), 1);
    load(b, state);
    play(b, 50);
    CHECK(chosen(b) == chosen(a));
    CHECK(std::abs(get(b, "modWheel") - .5f) < 1e-6);
    for (int i = 0; i < 9; ++i) {
        for (int down : {1, 0}) b.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(Button::ChanUp), int16_t(down)}); });
        play(b, 30);
    }
    CHECK(screen(b).find("Channel:10") != std::string::npos && std::atoi(chosen(b).c_str()) == 25);
}

TEST(app_state_that_cannot_be_used) {  // saved again, the memory is the same, letter for letter
    if (noRoms()) return;
    Folder f;
    K2Processor a(false);
    a.prepareToPlay(48000, 480);
    play(a, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    const auto good = stateOf(a);
    CHECK(memoryIn(good).startsWith("3.87C-1.2TS:") && memoryIn(good).length() > 1000);
    {
        Folder empty(false);
        K2Processor b(false);
        load(b, good);
        CHECK(!started(b) && b.message().contains("ROM"));
        CHECK(memoryIn(stateOf(b)) == memoryIn(good));
        b.prepareToPlay(48000, 480);
        CHECK(memoryIn(stateOf(b)) == memoryIn(good));
        juce::String err;
        CHECK(b.setRomFolder(bothRoms(), err));  // now the project's memory is used, not the factory's
        CHECK(waitUntil([&] { return started(b); }, 30000));
        play(b, 10);
        CHECK(b.message().isEmpty() && std::atoi(chosen(b).c_str()) == 84);
    }
    const Folder again;
    const auto other = withMemory(good, [](juce::XmlElement& m) { m.setAttribute("os", "9.99"); });
    const auto cut = withMemory(good, [](juce::XmlElement& m) {
        const auto text = m.getAllSubText();
        m.deleteAllTextElements();
        m.addTextElement(text.substring(0, text.length() / 2));
    });
    const auto junk = withMemory(good, [](juce::XmlElement& m) {
        m.deleteAllTextElements();
        m.addTextElement("not base64 at all!");
    });
    for (const auto& state : {other, cut, junk}) {
        K2Processor b(false);
        load(b, state);
        b.prepareToPlay(48000, 480);
        CHECK(started(b) && b.message().contains("stays in the project"));
        play(b, 50, {{0, juce::MidiMessage::programChange(1, 3)}});
        CHECK(memoryIn(stateOf(b)) == memoryIn(state));
        b.restartMachine();
        CHECK(memoryIn(stateOf(b)) == memoryIn(state));
        b.eraseMemory();
        CHECK(started(b) && b.message().isEmpty() && memoryIn(stateOf(b)) != memoryIn(state));
        load(b, good);
        CHECK(b.message().isEmpty() && std::atoi(chosen(b).c_str()) == 84);
        load(b, juce::MemoryBlock("rubbish", 7));
        load(b, {});
        CHECK(std::atoi(chosen(b).c_str()) == 84);
    }
}

TEST(app_state_while_playing) {
    if (noRoms()) return;
    Folder f;
    std::vector<Event> events;
    for (int i = 0; i < 60; ++i) events.push_back({i * 16, note(i % 3 != 2, 48 + i / 3)});
    events.push_back({500, juce::MidiMessage::programChange(1, 9)});
    std::vector<float> audio[2];
    for (bool saving : {false, true}) {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        std::atomic<bool> stop{false};
        int saves = 0;
        std::thread saver([&] {
            for (; saving && !stop; ++saves) stateOf(p), juce::Thread::sleep(20);
        });
        audio[saving] = play(p, 1000, events);
        stop = true;
        saver.join();
        if (saving) std::printf("  %d saves\n", saves);
        CHECK(!saving || saves > 10);
    }
    CHECK(audio[0] == audio[1]);
}

TEST(app_state_order) {
    if (noRoms()) return;
    Folder f;
    K2Processor a(false);
    a.prepareToPlay(48000, 480);
    play(a, 150, {{0, juce::MidiMessage::programChange(1, 5)}});
    const auto state = stateOf(a);
    K2Processor b(false);
    load(b, state);  // before prepareToPlay, and twice
    load(b, state);
    b.prepareToPlay(44100, 512);
    CHECK(chosen(b) == chosen(a) && loudest(play(b, 50, {{0, note(true)}})) > .003f);
    b.prepareToPlay(96000, 512);  // the note goes on, and stops on its key-up
    CHECK(loudest(play(b, 50)) > .003f);
    play(b, 1000, {{0, note(false)}});
    CHECK(loudest(play(b, 100)) < 1e-4f);
    play(b, 20, {{0, note(true)}});
    load(b, state);  // a held note is gone with the old machine
    CHECK(loudest(play(b, 300)) < 1e-4f);
}

TEST(app_odd_blocks) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(44100, 512);
    CHECK_EQ(p.getLatencySamples(), k2::app::Engine::latency(44100));
    for (int size : {1, 4096, 1024, 0, 513}) play(p, 5, {{0, note(true)}, {2, note(false)}}, size);
    CHECK(loudest(play(p, 20, {{0, note(true)}}, 1024)) > .003f);
    juce::AudioBuffer<float> audio(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(note(false), 5000);  // behind the block's end
    audio.setSample(0, 0, 1.f);
    p.processBlockBypassed(audio, midi);
    CHECK(audio.getMagnitude(0, 512) == 0);
    play(p, 600);
    CHECK(loudest(play(p, 20)) < 1e-4f);
}

TEST(app_midi_out) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    set(p, "modWheel", 1);
    std::vector<juce::MidiMessage> out;
    juce::AudioBuffer<float> audio(2, 480);
    for (int i = 0; i < 20; ++i) {
        juce::MidiBuffer midi;
        midi.addEvent(note(true), 0);  // the DAW's own notes don't come back
        p.processBlock(audio, midi);
        for (const auto m : midi) out.push_back(m.getMessage());
    }
    CHECK(out.size() == 1 && out[0].isControllerOfType(1) && out[0].getControllerValue() == 127);
}

TEST(app_daw_clock) {
    if (noRoms()) return;
    struct Head : juce::AudioPlayHead {
        double at = 0;
        juce::Optional<PositionInfo> getPosition() const override {
            PositionInfo i;
            i.setIsPlaying(true);
            i.setPpqPosition(at);
            i.setBpm(120);
            return i;
        }
    } head;
    Folder f;
    std::string page[2];
    for (bool playing : {false, true}) {  // the K2000's sequencer, set to external clock, follows it: here only that it is sent and harmless
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        if (playing) p.setPlayHead(&head);
        juce::AudioBuffer<float> audio(2, 480);
        juce::MidiBuffer midi;
        for (int i = 0; i < 200; ++i, head.at += .02) p.processBlock(audio, midi);
        page[playing] = screen(p);
        p.setPlayHead(nullptr);
    }
    CHECK(page[0] == page[1] && !page[0].empty());
}

TEST(app_memory_file) {
    if (noRoms()) return;
    Folder f;
    const auto file = f.dir.getChildFile("memory-3.87C-1.2TS.nv");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        CHECK(memoryIn(stateOf(p)).isEmpty());  // the file is its place
        CHECK(!file.exists());
    }
    CHECK_EQ(file.getSize(), 0x102000);
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
        p.eraseMemory();
        CHECK_EQ(std::atoi(chosen(p).c_str()), 1);
    }
    file.replaceWithText("short");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(started(p) && p.message().contains(".old"));
    }
    CHECK(f.dir.getChildFile("memory-3.87C-1.2TS.nv.old").loadFileAsString() == "short" && file.getSize() == 0x102000);
}

TEST(app_memory_file_bad_with_samples) {  // the samples that belong to it are kept with it
    if (noRoms()) return;
    Folder f;
    f.dir.getChildFile("memory-3.87C-1.2TS.nv").replaceWithText("short");
    f.dir.getChildFile("samples-3.87C-1.2TS.nv").replaceWithText("the user's own samples");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(started(p) && p.message().contains(".old"));
    }
    CHECK(f.dir.getChildFile("samples-3.87C-1.2TS.nv.old").loadFileAsString() == "the user's own samples");
}

TEST(app_erase_without_factory_file) {  // it is made again first; meanwhile the old memory must not be saved once more
    if (noRoms()) return;
    Folder f;
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    }
    f.dir.getChildFile("factory-3.87C-1.2TS.nv").deleteFile();
    K2Processor p(true);
    p.prepareToPlay(48000, 480);
    CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
    p.eraseMemory();
    CHECK(p.message().contains("First start"));
    for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
    CHECK(waitUntil([&] { return p.message().isEmpty(); }, 300000));
    CHECK_EQ(std::atoi(chosen(p).c_str()), 1);
}

TEST(app_folder_chosen_in_another_instance) {
    if (noRoms()) return;
    Folder f(false);
    f.factories();
    K2Processor a(false), b(false);
    for (auto* p : {&a, &b}) p->prepareToPlay(48000, 480);
    b.timerCallback();
    CHECK(!started(a) && !started(b));
    juce::String err;
    CHECK(a.setRomFolder(bothRoms(), err));
    b.timerCallback();
    CHECK(started(b) && b.message().isEmpty());
}

TEST(app_never_goes_to_sleep) {  // the machine runs, and its panel works, without notes too
    Folder f(false);
    CHECK(std::isinf(K2Processor(false).getTailLengthSeconds()));
}

#ifdef _WIN32
TEST(app_second_window) {
    if (noRoms()) return;
    Folder f;
    const auto file = f.dir.getChildFile("memory-3.87C-1.2TS.nv");
    std::string first, second;
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
        CHECK(file.exists());
        std::thread([&] {  // on Windows the lock belongs to a thread, so another one stands in for the other program
            {
                K2Processor q(true);
                q.prepareToPlay(48000, 480);
                CHECK(started(q) && q.message().contains("already open"));
                q.eraseMemory();
                play(q, 150, {{0, juce::MidiMessage::programChange(1, 5)}});
                CHECK_EQ(std::atoi(chosen(q).c_str()), 5);
                CHECK(file.exists());
            }
        }).join();
        CHECK(p.message().isEmpty());
    }
    K2Processor p(true);
    p.prepareToPlay(48000, 480);
    CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
}

TEST(app_memory_file_in_use) {  // by a backup program, say: it is not touched
    if (noRoms()) return;
    Folder f;
    const auto file = f.dir.getChildFile("memory-3.87C-1.2TS.nv");
    auto mine = savedRam387();
    mine[100] ^= 0xFF;
    file.replaceWithData(mine.data(), mine.size());
    {
        std::FILE* held = _fsopen(file.getFullPathName().toRawUTF8(), "rb", _SH_DENYRW);
        CHECK(held);
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(started(p) && p.message().contains("could not be read"));
        if (held) std::fclose(held);
        for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
    }
    juce::MemoryBlock now;
    file.loadFileAsData(now);
    CHECK(now == juce::MemoryBlock(mine.data(), mine.size()));
}
#endif

TEST(app_first_start_everything_wrong) {  // unreadable project memory arrives while the factory's is made, and that can't be saved
    if (noRoms()) return;
    Folder f;
    const auto factory = f.dir.getChildFile("factory-3.87C-1.2TS.nv");
    factory.deleteFile();
    factory.getChildFile("in the way").create();
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(p.message().contains("First start"));
    juce::XmlElement xml("K2000Unofficial");
    auto* m = xml.createNewChildElement("MEMORY");
    m->setAttribute("os", kNew);
    m->addTextElement("nonsense");
    juce::MemoryBlock state;
    juce::AudioProcessor::copyXmlToBinary(xml, state);
    load(p, state);
    CHECK(waitUntil([&] { return started(p); }, 30000));
    CHECK(p.message().contains("damaged") && memoryIn(stateOf(p)) == "3.87C-1.2TS:nonsense");
}

namespace {

void loadsAndPlays(juce::AudioPluginFormat& format, const juce::String& file) {
    Folder f;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, file);
    CHECK_EQ(types.size(), 1);
    if (types.isEmpty()) return;
    CHECK(types[0]->name == "K2000 Unofficial" && types[0]->manufacturerName == "K2000 Unofficial" && types[0]->isInstrument);
    juce::String err;
    auto a = format.createInstanceFromDescription(*types[0], 44100, 480, err);
    auto b = format.createInstanceFromDescription(*types[0], 44100, 480, err);
    CHECK(a && b);
    if (!a || !b) return std::printf("  %s\n", err.toRawUTF8()), void();
    for (auto* p : {a.get(), b.get()}) {
        p->disableNonMainBuses();
        p->prepareToPlay(44100, 480);
    }
    const auto first = play(*a, 60, {{0, juce::MidiMessage::programChange(1, 5)}, {40, note(true)}});
    CHECK(loudest(first) > .003f && a->getLatencySamples() == k2::app::Engine::latency(44100));
    play(*a, 100, {{0, note(false)}});
    load(*b, stateOf(*a));
    play(*b, 100);
    const auto x = play(*b, 40, {{0, note(true)}});
    CHECK(loudest(x) > .003f);
}

}  // namespace

TEST(app_vst3_without_roms) {  // loads, says who it is, is silent and in time, keeps its settings, in every usual block size
    Folder f(false);
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, juce::SystemStats::getEnvironmentVariable("K2_VST3", K2_VST3_PATH));
    CHECK_EQ(types.size(), 1);
    if (types.isEmpty()) return;
    CHECK(types[0]->name == "K2000 Unofficial" && types[0]->manufacturerName == "K2000 Unofficial" && types[0]->isInstrument);
    juce::String err;
    for (double rate : {44100., 48000., 96000.}) {
        auto a = format.createInstanceFromDescription(*types[0], rate, 512, err), b = format.createInstanceFromDescription(*types[0], rate, 512, err);
        CHECK(a && b);
        if (!a || !b) return std::printf("  %s\n", err.toRawUTF8()), void();
        CHECK_EQ(a->getBusCount(false), 5);
        for (int size : {32, 64, 512, 1024}) {
            a->releaseResources();
            a->prepareToPlay(rate, size);
            CHECK_EQ(a->getLatencySamples(), k2::app::Engine::latency(rate));
            CHECK(loudest(play(*a, 20, {{0, note(true)}, {5, juce::MidiMessage::programChange(1, 5)}}, size)) == 0);
        }
        a->getParameters()[0]->setValueNotifyingHost(.25f);
        play(*a, 4, {}, 512);
        b->prepareToPlay(rate, 512);
        load(*b, stateOf(*a));
        play(*b, 4, {}, 512);
        CHECK(std::abs(b->getParameters()[0]->getValue() - .25f) < .01f);
    }
}

TEST(app_vst3_loads) {
    if (noRoms()) return;
    juce::VST3PluginFormat format;
    loadsAndPlays(format, juce::SystemStats::getEnvironmentVariable("K2_VST3", K2_VST3_PATH));  // or that of a release
}

#if JUCE_MAC
TEST(app_au_loads) {  // macOS finds an Audio Unit only in a Components folder: copy it there first
    if (noRoms()) return;
    const juce::String id = "AudioUnit:Synths/aumu,K2uo,K2un";
    juce::AudioUnitPluginFormat format;
    if (!format.fileMightContainThisPluginType(id)) { SKIP("the Audio Unit is not installed"); return; }
    loadsAndPlays(format, id);
}
#endif

TEST(app_together) {  // four instances for a minute, with saves and restarts, sound as each does alone
    if (noRoms()) return;
    Folder f;
    const auto run = [](int which, bool save) {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        std::atomic<bool> done{false};
        std::thread saver([&] { while (save && !done) stateOf(p), juce::Thread::sleep(37); });
        std::vector<float> all;
        for (int part = 0; part < 6; ++part) {
            const auto more = play(p, 1000, {{0, juce::MidiMessage::programChange(1, 10 * which + part + 1)}, {30, note(true)}, {31, note(true, 64)}, {400, note(false)}, {500, note(true, 48)}});
            CHECK(loudest(more) > .001f);
            all.insert(all.end(), more.begin(), more.end());
            if (part % 2) p.restartMachine();  // with a key down
        }
        done = true;
        saver.join();
        return all;
    };
    std::vector<float> alone[4], together[4];
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i) threads.emplace_back([&, i] { together[i] = run(i, true); });
    for (auto& t : threads) t.join();
    for (int i = 0; i < 4; ++i) {
        alone[i] = run(i, false);
        CHECK(alone[i] == together[i]);
    }
}

TEST(speed) {  // by hand, on a quiet computer: k2_app_tests speed
    if (noRoms()) return;
    Folder f;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, juce::SystemStats::getEnvironmentVariable("K2_VST3", K2_VST3_PATH));  // or that of a release
    if (types.isEmpty()) return;
    for (int rate : {44100, 48000})
        for (int program : {2, 98, 24, 99}) {
            juce::String err;
            auto p = format.createInstanceFromDescription(*types[0], rate, 128, err);
            p->disableNonMainBuses();
            p->prepareToPlay(rate, 128);
            play(*p, 200, {{0, juce::MidiMessage::programChange(1, program)}}, 128);
            juce::AudioBuffer<float> audio(p->getTotalNumOutputChannels(), 128);
            const int held = 20 * rate / 128, again = 2 * rate / 128, blocks = held + 10 * rate / 128;
            double sum = 0, after = 0, worst = 0;
            int late = 0;
            for (int b = 0; b < blocks; ++b) {
                juce::MidiBuffer midi;
                for (int k = 0; k < 24; ++k) {  // 24 keys held, struck again every 2 s, when most voices sleep
                    if (b < held && b % again == 0) midi.addEvent(note(true, 40 + 2 * k), k);
                    if (b % again == again - 100) midi.addEvent(note(false, 40 + 2 * k), k);
                }
                const auto start = juce::Time::getHighResolutionTicks();
                p->processBlock(audio, midi);
                const double ms = 1000 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
                (b < held ? sum : after) += b < held || b >= held + 5 * rate / 128 ? ms : 0;
                worst = std::max(worst, ms);
                late += ms > 128000. / rate;
            }
            const double percent = sum / 200;
            std::printf("  %d Hz, program %d: %.1f %% of a core, %.1f %% after the notes, longest block %.2f ms, late %d of %d\n", rate, program, percent, after / 50, worst, late, blocks);
            CHECK(percent <= 25 && (after / 50 < 12 || program == 2) && late == 0);  // 2 fades for 10 s
        }
}

namespace {

using k2::app::PanelEvent;

// The panel with a mouse, in the drawing's coordinates, whatever the size.
struct Mouse {
    explicit Mouse(Panel& p) : panel(p) {
        p.post = [this](const PanelEvent& e) { sent.push_back({int(e.kind), int(e.code), int(e.value)}); };
    }
    juce::MouseEvent event(juce::Point<float> p, bool right) {
        const auto now = juce::Time::getCurrentTime();
        return {juce::Desktop::getInstance().getMainMouseSource(), p * (float(panel.getWidth()) / Panel::kWidth),
                right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &panel, &panel, now, p, now, 1, false};
    }
    void down(juce::Point<float> p, bool right = false) { panel.mouseDown(event(last = p, right)); }
    void drag(juce::Point<float> p) { panel.mouseDrag(event(last = p, false)); }
    void up() { panel.mouseUp(event(last, false)); }
    std::vector<std::array<int, 3>> take() { return std::exchange(sent, {}); }
    Panel& panel;
    juce::Point<float> last;
    std::vector<std::array<int, 3>> sent;
};
using Sent = std::vector<std::array<int, 3>>;

juce::Point<float> middle(const char* id) {
    for (const auto& i : Panel::items())
        if (std::string(i.id) == id) return i.area().getCentre();
    CHECK(false);
    return {};
}

juce::Image painted(Panel& p) { return p.createComponentSnapshot(p.getLocalBounds(), false, 1); }

float brightness(const juce::Image& image, juce::Rectangle<int> r) {
    double sum = 0;
    for (int y = r.getY(); y < r.getBottom(); ++y)
        for (int x = r.getX(); x < r.getRight(); ++x) sum += double(image.getPixelAt(x, y).getBrightness());
    return float(sum / (r.getWidth() * r.getHeight()));
}

}  // namespace

TEST(app_panel_buttons) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    const auto drawing = juce::parseXML(juce::File(K2_DOCS_DIR).getChildFile("2026-12-24-panel.svg"));
    for (float scale : {.6f, 1.f, 1.7f}) {
        panel.setSize(int(1200 * scale), int(560 * scale));
        Mouse m(panel);
        for (const auto& b : k2::kButtons) {
            m.down(middle(b.name));
            CHECK(m.take() == (Sent{{0, int(b.code), 1}}));
            m.up();
            CHECK(m.take() == (Sent{{0, int(b.code), 0}}));
        }
    }
    int found = 0;
    for (const auto* e : drawing->getChildIterator())
        for (const auto& i : Panel::items())
            if (e->getStringAttribute("id") == i.id) {
                ++found;
                CHECK(i.area() == juce::Rectangle<float>(float(e->getDoubleAttribute("x")), float(e->getDoubleAttribute("y")), float(e->getDoubleAttribute("width")), float(e->getDoubleAttribute("height"))));
            }
    CHECK_EQ(found, int(Panel::items().size()));
    for (const auto& a : Panel::items())
        for (const auto& b : Panel::items()) CHECK(&a == &b || !a.area().intersects(b.area()));
}

TEST(app_panel_indigo) {  // chosen on the settings page, seen at once, and remembered
    Folder f(false);
    K2Processor p(false);
    const auto click = [](Panel& panel, const char* text) {
        for (auto* c : panel.settingsPage().getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*>(c); b && b->getButtonText() == text) return b->onClick(), panel.timerCallback(), true;
        return false;
    };
    const auto isIndigo = [](Panel& panel) {  // the case, below the panel and left of the volume
        const auto c = painted(panel).getPixelAt(4, 400);
        return c.getBlue() > c.getRed() + 40 && c.getBlue() > c.getGreen() + 40;
    };
    {
        Panel panel(p);
        CHECK(!isIndigo(panel));
        CHECK(click(panel, "Indigo") && isIndigo(panel));
    }
    K2Processor other(false);
    Panel again(other);
    CHECK(isIndigo(again));
    CHECK(click(again, "Slate") && !isIndigo(again));
}

TEST(app_panel_arrows) {  // hollow for Chan/Bank, filled for the cursor, as on the real one
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    panel.setSize(2400, 1120);
    const auto image = painted(panel);
    const auto inside = [&](const char* id) { return image.getPixelAt(int(2 * middle(id).x), int(2 * middle(id).y)).getBrightness(); };
    for (const char* id : {"chan+", "chan-"}) CHECK(inside(id) < .4f);
    for (const char* id : {"up", "down", "left", "right"}) CHECK(inside(id) > .8f);
}

TEST(app_panel_wheel) {  // black, a silver ring, and a silver dimple that goes round with it
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const auto centre = Panel::wheel().getCentre();
    const auto at = [&](float radius, float angle) { return painted(panel).getPixelAt(int(centre.x + radius * std::sin(angle)), int(centre.y - radius * std::cos(angle))).getBrightness(); };
    const float start = 2.4f, on = start + juce::MathConstants<float>::pi;
    for (float turn : {0.f, juce::MathConstants<float>::pi}) {
        CHECK(at(0, 0) < .2f && at(45, turn) > .5f && at(45, turn + 1.5f) > .5f);
        CHECK(at(28, start + turn) > .5f && at(28, on + turn) < .2f);
        m.down(centre.getPointOnCircumference(30, 1));
        for (int i = 1; i <= 4; ++i) m.drag(centre.getPointOnCircumference(30, 1 + float(i) * juce::MathConstants<float>::pi / 4));
        m.up();
    }
}

// The panel's own fonts, not whatever the system puts in their place, and every sign on the panel is in them.
TEST(app_lettering) {
    const juce::SharedResourcePointer<Lettering> letters;
    for (const auto& font : {letters->regular(13), letters->slanted(13), letters->bold(13)}) {
        CHECK(font.getTypefaceName().startsWith("Nimbus Sans"));
        for (juce::juce_wchar c : {juce::juce_wchar('A'), juce::juce_wchar('/'), juce::juce_wchar(0x2212)}) CHECK(font.getTypefacePtr()->getNominalGlyphForCodepoint(c).value_or(0) != 0);
    }
    CHECK(letters->bold(13).getTypefacePtr() != letters->slanted(13).getTypefacePtr());
}

TEST(app_panel_pairs) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const auto look = [&](const char* id) {
        const auto r = juce::Rectangle<int>(8, 8).withCentre(middle(id).toInt()).translated(-12, 0);
        return brightness(painted(panel), r);
    };
    const float rest = look("soft2");
    for (const char* id : {"soft1", "soft2"}) {
        m.down(middle(id), true);
        CHECK(look("soft1") > rest + .1f && look("soft2") > rest + .1f && look("soft3") < rest + .1f);
        m.up();
        CHECK(m.take() == (Sent{{0, 0x28, 1}, {0, 0x28, 0}}));
        CHECK(look("soft1") < rest + .1f);
    }
    m.down(middle("enter"), true);
    m.up();
    CHECK(m.take().empty());
}

TEST(app_panel_controls) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    struct Gestures : juce::AudioProcessorListener {
        void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
        void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int) override { ++begun; }
        void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int) override { ++ended; }
        int begun = 0, ended = 0;
    } gestures;
    p.addListener(&gestures);
    const struct { const char* id; float by, value; } drags[] = {
        {"volume", 80, .5f}, {"dataSlider", -40, .25f}, {"modWheel", -70, .5f}, {"controlPedal", -500, 1}, {"modWheel", 500, 0}, {"pressure", -80, .5f}};
    set(p, "volume", 1);
    int n = 0;
    for (const auto& d : drags) {
        m.down(middle(d.id));
        m.drag(middle(d.id) + juce::Point<float>(5, d.by));
        CHECK(std::abs(get(p, d.id) - d.value) < .001f);
        CHECK(gestures.begun == ++n && gestures.ended == n - 1);
        m.up();
        CHECK(std::abs(get(p, d.id) - d.value) < .001f && gestures.ended == n);
        set(p, d.id, std::string(d.id) == "volume" ? 1.f : 0.f);
    }
    m.down(middle("pitchWheel"));
    m.drag(middle("pitchWheel") + juce::Point<float>(0, -70));
    CHECK(get(p, "pitchWheel") == 1);
    m.up();
    CHECK(get(p, "pitchWheel") == .5f);
    m.down(middle("footSwitch1"));
    CHECK(get(p, "footSwitch1") == 1);
    m.up();
    CHECK(get(p, "footSwitch1") == 0);
    m.down(middle("footSwitch2"), true);  // held
    m.up();
    CHECK(get(p, "footSwitch2") == 1);
    m.down(middle("footSwitch2"));
    m.up();
    CHECK(get(p, "footSwitch2") == 0 && gestures.begun == gestures.ended && m.take().empty());

    const auto centre = Panel::wheel().getCentre();
    juce::MouseWheelDetails notch{0, .47f, false, false, false};
    panel.mouseWheelMove(m.event(centre, false), notch);
    notch.deltaY = -.47f;
    panel.mouseWheelMove(m.event(Panel::display().getCentre(), false), notch);
    panel.mouseWheelMove(m.event(middle("enter"), false), notch);
    CHECK(m.take() == (Sent{{1, 0, -1}, {1, 0, 1}}));  // up goes back, as in any list
    notch.isSmooth = true;
    notch.deltaY = -.1f;
    panel.mouseWheelMove(m.event(centre, false), notch);
    CHECK(m.take() == (Sent{{1, 0, 1}}));
    int clicks = 0;
    m.down(centre.getPointOnCircumference(30, 3));  // over the point where angles jump
    for (int i = 1; i <= 36; ++i) {
        m.drag(centre.getPointOnCircumference(30, 3 + float(i) * juce::MathConstants<float>::pi / 18));
        for (const auto& s : m.take()) clicks += s[2];
        CHECK(std::abs(clicks - i) <= 1);
    }
    CHECK_EQ(clicks, 36);
    m.drag(centre.getPointOnCircumference(30, 3 - juce::MathConstants<float>::pi / 18));
    CHECK(m.take() == (Sent{{1, 0, -1}}));
    m.up();
    p.removeListener(&gestures);
}

TEST(app_panel_keys) {
    Folder f(false);
    K2Processor p(false);
    const auto keys = Panel::keys();
    Sent end;
    {
        Panel panel(p);
        Mouse m(panel);
        m.down({keys.getX() + 2, keys.getBottom() - 1});
        m.up();
        CHECK(m.take() == (Sent{{2, 36, 127}, {2, 36, 0}}));
        m.down({keys.getRight() - 2, keys.getY() + 1});
        m.up();
        CHECK(m.take() == (Sent{{2, 96, 1}, {2, 96, 0}}));
        m.down({keys.getX() + 23, keys.getY() + 59});  // the first black key
        m.drag({keys.getX() + 35, keys.getY() + 150});
        m.drag({keys.getX() + 36, keys.getY() + 160});
        const auto sent = m.take();
        CHECK(sent.size() == 3 && sent[0][1] == 37 && std::abs(sent[0][2] - 64) < 2 && sent[1] == (std::array<int, 3>{2, 37, 0}) && sent[2][1] == 38);
        panel.post = [&](const PanelEvent& e) { end.push_back({int(e.kind), int(e.code), int(e.value)}); };
    }
    CHECK(end == (Sent{{2, 38, 0}}));  // the panel closed with a key down
    Panel panel(p);
    Mouse m(panel);
    const auto key = juce::Point<float>(keys.getX() + 2, keys.getBottom() - 10);
    m.down(key);
    m.drag(key.translated(0, 6));
    CHECK(get(p, "pressure") == 0);  // a hand that is not quite still
    m.drag(key.translated(0, 48));
    CHECK(std::abs(get(p, "pressure") - .5f) < .01f);
    m.drag(key.translated(30, 200));  // on to the next key, still pressed
    CHECK(get(p, "pressure") == 1);
    m.up();
    CHECK(get(p, "pressure") == 0);
    CHECK(m.take() == (Sent{{2, 36, 121}, {2, 36, 0}, {2, 38, 127}, {2, 38, 0}}));
    set(p, "pressure", .25f);  // the slider's
    m.down(key);
    m.drag(key.translated(0, 80));
    m.up();
    CHECK(get(p, "pressure") == .25f);
}

TEST(app_panel_off_the_keys) {  // a pressed key, and the mouse goes past the end of the keyboard: the pressure must not stay
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const auto key = juce::Point<float>(Panel::keys().getX() + 2, Panel::keys().getBottom() - 60);
    for (int further : {0, 1}) {
        m.down(key);
        m.drag(key.translated(0, 48));
        CHECK(get(p, "pressure") > .4f);
        m.drag(key.translated(-40, 48));
        if (further) m.drag(key.translated(-40, -100));
        m.up();
        CHECK(get(p, "pressure") == 0);
        const auto sent = m.take();
        CHECK(sent.size() == 2 && sent[0][2] > 0 && sent[1] == (std::array<int, 3>{2, 36, 0}));
    }
}

TEST(app_settings_keep_the_wheel) {  // turned over the settings page, the mouse wheel must not work the panel below
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    panel.settingsPage().open();
    panel.settingsPage().mouseWheelMove(m.event(Panel::display().getCentre(), false).getEventRelativeTo(&panel.settingsPage()), {0, .47f, false, false, false});
    CHECK(m.take().empty());
}

TEST(app_settings_from_two_threads) {  // the DAW prepares the plugin while its window is open
    Folder f(false);
    f.dir.getChildFile("settings.xml").replaceWithText("<PROPERTIES><VALUE name=\"darkDisplay\" val=\"1\"/><VALUE name=\"romFolder\" val=\"\"/></PROPERTIES>");
    K2Processor p(false);
    std::atomic<bool> done{false};
    std::thread daw([&] {
        for (int i = 0; i < 1500; ++i) p.prepareToPlay(48000, 480);
        done = true;
    });
    int wrong = 0;
    while (!done) wrong += p.settings().getValue("darkDisplay") != "1";
    daw.join();
    CHECK_EQ(wrong, 0);
}

TEST(app_panel_says_unofficial) {  // the identity is on the panel, and the panel is drawn without ROMs too
    Folder f(false);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(p.getName().contains("Unofficial"));
    Panel panel(p);
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
    dir.createDirectory();
    const auto keep = [&](const char* name) {
        const auto image = panel.createComponentSnapshot(panel.getLocalBounds(), false, 2);
        const auto file = dir.getChildFile(name);
        file.deleteFile();
        juce::FileOutputStream out(file);
        CHECK(juce::PNGImageFormat().writeImageToStream(image, out));
        return image;
    };
    panel.setSize(1200, 560);
    auto image = keep("without-roms.png");
    int amber = 0;  // the word itself
    for (int x = 200; x < 440; ++x)
        for (int y = 30; y < 72; ++y) amber += image.getPixelAt(x, y).getHue() > .06f && image.getPixelAt(x, y).getHue() < .14f && image.getPixelAt(x, y).getBrightness() > .6f;
    CHECK(amber > 300);
    p.settings().setValue("indigo", true);
    panel.timerCallback();
    keep("indigo.png");
    panel.settingsPage().open();
    keep("settings.png");
}

TEST(app_rom_folder) {  // other engine ROMs are named, also inside a .zip, and nothing is taken for a ROM that it isn't
    Folder f(false);
    const auto dir = f.dir.getChildFile("roms");
    CHECK(dir.createDirectory().wasOk());
    CHECK(RomFolder::scan(dir).found.empty() && RomFolder::scan(dir).hint().isEmpty() && RomFolder::scan(dir.getChildFile("none")).found.empty());
    std::vector<uint8_t> image(0x100000);
    image[1] = 2, image[6] = 4;  // stack and start
    const char text[] = "K2000 v3.87J";
    std::copy(text, text + sizeof text, image.begin() + 0x7000);
    juce::MemoryBlock halves[2];
    for (size_t i = 0; i < image.size(); ++i) halves[i & 1].append(&image[i], 1);
    juce::ZipFile::Builder zip;
    zip.addEntry(std::make_unique<juce::MemoryInputStream>(halves[0], false), 9, "K2000/HI.BIN", juce::Time());
    zip.addEntry(std::make_unique<juce::MemoryInputStream>(halves[1], false), 9, "K2000/LO.BIN", juce::Time());
    {
        juce::FileOutputStream out(dir.getChildFile("k2000 387J.zip"));
        CHECK(zip.writeToStream(out, nullptr));
    }
    CHECK(dir.getChildFile("broken.zip").replaceWithText("PK nonsense") && dir.getChildFile("notes.txt").replaceWithText("not a ROM"));
    const auto scan = RomFolder::scan(dir);
    CHECK(scan.found.empty() && scan.others.size() == 1 && scan.others[0] == "v3.87J" && scan.hint().contains("Janis"));
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    juce::String err;
    CHECK(!p.setRomFolder(dir, err) && err.contains("pcm1h") && err.contains("v3.87J"));
    std::printf("  %s\n", err.toRawUTF8());
}

TEST(app_panel_screen) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);  // before any sound was asked for
    panel.setSize(2400, 1120);
    auto image = painted(panel);
    const auto paper = juce::Colour(0xffb9cfe8).getBrightness();
    int wrong = 0, lit = 0;
    p.withEngine([&](k2::app::Engine& e) {
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 240; ++x) {
                const auto c = image.getPixelAt(int(2 * (122 + (float(x) + .5f) * 2.25f)), int(2 * (62 + (float(y) + .5f) * 2.25f)));
                const bool dark = c.getBrightness() < paper / 2;
                wrong += dark != e.machine().lcd.pixel(x, y);
                lit += dark;
            }
    });
    CHECK(wrong == 0 && lit > 500);
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
    dir.createDirectory();
    for (int percent : {60, 100, 150, 200}) {
        panel.setSize(12 * percent, 28 * percent / 5);
        juce::MemoryOutputStream png;
        juce::PNGImageFormat().writeImageToStream(painted(panel), png);
        dir.getChildFile("panel-" + juce::String(percent) + ".png").replaceWithData(png.getData(), png.getDataSize());
    }
    for (bool hidden : {false, true}) {  // the same in indigo, and without the keyboard
        p.settings().setValue("indigo", true);
        p.settings().setValue("hideKeyboard", hidden);
        Panel other(p);
        juce::MemoryOutputStream png;
        juce::PNGImageFormat().writeImageToStream(painted(other), png);
        dir.getChildFile(hidden ? "indigo-hidden.png" : "indigo.png").replaceWithData(png.getData(), png.getDataSize());
        other.settingsPage().open();
        juce::MemoryOutputStream page;
        juce::PNGImageFormat().writeImageToStream(painted(other), page);
        dir.getChildFile("indigo-settings.png").replaceWithData(page.getData(), page.getDataSize());
        p.settings().setValue("indigo", false);
    }
    float level[2];
    for (int i : {0, 1}) {
        p.withEngine([&](k2::app::Engine& e) { for (int b : {0xB1, 0x00, i ? 0x60 : 0x20}) e.machine().scanner.fromOs(uint8_t(b)); });
        play(p, 10);
        panel.timerCallback();
        level[i] = brightness(painted(panel), (Panel::display() * 2).toNearestInt());
    }
    CHECK(level[0] > level[1] + .01f);
    panel.settingsPage().open();
    juce::MemoryOutputStream png;
    juce::PNGImageFormat().writeImageToStream(painted(panel), png);
    dir.getChildFile("settings.png").replaceWithData(png.getData(), png.getDataSize());
}

TEST(app_panel_dark_display) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    const auto rightPixels = [&](Panel& panel, bool dark) {
        panel.setSize(2400, 1120);
        const auto image = painted(panel);
        int wrong = 0;
        p.withEngine([&](k2::app::Engine& e) {
            for (int y = 0; y < 64; ++y)
                for (int x = 0; x < 240; ++x) {
                    const auto c = image.getPixelAt(int(2 * (122 + (float(x) + .5f) * 2.25f)), int(2 * (62 + (float(y) + .5f) * 2.25f)));
                    wrong += (dark ? c.getRed() > 160 : c.getRed() < 90) != e.machine().lcd.pixel(x, y);
                }
        });
        return wrong == 0;
    };
    const auto click = [](Panel& panel, const char* text) {
        for (auto* c : panel.settingsPage().getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*>(c); b && b->getButtonText() == text) return b->onClick(), true;
        return false;
    };
    {
        Panel panel(p);
        CHECK(rightPixels(panel, false));
        CHECK(click(panel, "Dark"));
        panel.timerCallback();
        CHECK(rightPixels(panel, true));
        juce::MemoryOutputStream png;
        juce::PNGImageFormat().writeImageToStream(painted(panel), png);
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
        dir.createDirectory();
        dir.getChildFile("dark.png").replaceWithData(png.getData(), png.getDataSize());
    }
    Panel again(p);
    CHECK(rightPixels(again, true));
    CHECK(click(again, "Light"));
    again.timerCallback();
    CHECK(rightPixels(again, false));
    CHECK(click(again, "+18 dB") && get(p, "boost") == 1);
}

TEST(app_thunder) {  // 129 PressForThunder! of v3.87C: the panel's pressure brings the rumble
    if (noRoms()) return;
    Folder f;
    float low[2];
    for (int pressed : {0, 1}) {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew);
        play(p, 50, {{0, juce::MidiMessage::controllerEvent(1, 0, 1)}, {0, juce::MidiMessage::controllerEvent(1, 32, 1)}, {1, juce::MidiMessage::programChange(1, 29)}});
        set(p, "pressure", float(pressed));
        const auto all = play(p, 300, {{0, note(true, 48)}});
        const size_t channels = size_t(p.getTotalNumOutputChannels());
        double pole[4] = {}, sum = 0;
        for (size_t block = 0; block < 300; ++block)
            for (size_t i = 0; i < 480; ++i) {
                double x = double(all[block * channels * 480 + i]);
                for (double& s : pole) x = s += (x - s) * .01;  // some 80 Hz, four times
                if (block >= 200) sum += x * x;
            }
        low[pressed] = float(std::sqrt(sum));
    }
    std::printf("  below 80 Hz: %.3f, pressed %.3f\n", double(low[0]), double(low[1]));
    CHECK(low[1] > 5 * low[0]);
}

TEST(app_panel_works_the_machine) {  // through the queue, down to the OS
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    Mouse events(panel);
    panel.post = [&](const PanelEvent& e) { p.withEngine([&](k2::app::Engine& engine) { CHECK(engine.post(e)); }); };
    events.down(middle("setup"));
    events.up();
    play(p, 40);
    CHECK(screen(p).find("SetupMode") != std::string::npos);
    const auto led = [&](const char* id) { return painted(panel).getPixelAt(int(middle(id).x) + 30, int(middle(id).y)).getRed(); };
    panel.timerCallback();
    CHECK(led("setup") > 200 && led("program") < 100);
}

TEST(app_panel_messages) {
    Folder f(false);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    const auto image = painted(panel);
    bool text = false;
    for (int x = 130; x < 650 && !text; ++x) text = image.getPixelAt(x, 134).getBrightness() < .5f;
    CHECK(text && p.message().contains("ROM"));
    Mouse m(panel);
    juce::String err;
    CHECK(p.drives().insertFiles({write(f, "x.krz", {1})}, err));
    const auto slot = [&] { return brightness(painted(panel), juce::Rectangle<int>(60, 12).withCentre({985, 540})); };
    const float empty = slot();
    panel.timerCallback();
    CHECK(slot() != empty);
    CHECK(!panel.settingsPage().isVisible());
    m.down(middle("settings"));
    m.up();
    CHECK(panel.settingsPage().isVisible());
}

TEST(app_panel_without_keyboard) {  // like the rack module: the drives move up under the buttons
    Folder f(false);
    K2Processor p(false);
    {
        Panel panel(p);
        Mouse m(panel);
        const auto whole = painted(panel);
        const auto press = [&](const char* id) { m.down(middle(id)); m.up(); };
        press("hideKeyboard");
        CHECK(panel.getWidth() == 1200 && panel.getHeight() == 348);
        const auto image = painted(panel);
        int wrong = 0;
        const auto differs = [&](int x, int y, int from) {  // more than by the rounding of an edge
            return std::abs(image.getPixelAt(x, y).getBrightness() - whole.getPixelAt(x, from).getBrightness()) > .01f;
        };
        for (int x = 0; x < 1200; ++x) {
            for (int y = 0; y < 309; ++y) wrong += differs(x, y, y);
            if (x > 340 && x < 1180)  // right of it the window has its resize corner
                for (int y = 314; y < 348; ++y) wrong += differs(x, y, y + 212);
        }
        CHECK_EQ(wrong, 0);
        m.take();
        m.down({350, 344});  // where a key was
        m.up();
        CHECK(m.take().empty());
        press("enter");
        CHECK_EQ(m.take().size(), size_t(2));
        const auto slot = middle("scsi0");
        panel.filesDropped({write(f, "disk.img", std::vector<uint8_t>(1 << 20)).getFullPathName()}, int(slot.x), int(slot.y) - 212);
        CHECK(p.drives().text(k2::Drive::Scsi0).isNotEmpty());
        press("settings");  // needs the whole height
        CHECK_EQ(panel.getHeight(), 560);
        panel.settingsPage().setVisible(false);
        CHECK_EQ(panel.getHeight(), 348);
        panel.setSize(900, 261);
    }
    Panel again(p);
    CHECK(again.getWidth() == 900 && again.getHeight() == 261);
    Mouse m(again);
    m.down(middle("hideKeyboard"));
    m.up();
    CHECK(again.getWidth() == 900 && again.getHeight() == 420);
}

TEST(app_panel_remembers_its_size) {
    Folder f(false);
    K2Processor p(false);
    { Panel(p).setSize(900, 420); }
    Panel again(p);
    CHECK(again.getWidth() == 900 && again.getHeight() == 420);
}

// Saved by the stage 4 build: version, parameters and MEMORY, nothing else.
TEST(app_old_project) {
    if (noRoms()) return;
    Folder f;
    juce::MemoryBlock old;
    std::string program;
    {
        useRoms(f, romsOf(f, "1.0C"));
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == "1.0C" && p.hasOs("1.0C") && !p.hasOs(kNew));
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        program = chosen(p);
        const auto now = stateOf(p);
        const auto xml = juce::AudioProcessor::getXmlFromBinary(now.getData(), int(now.getSize()));
        xml->deleteAllChildElementsWithTagName("DISKS");
        for (auto* e : xml->getChildByName("PARAMETERS")->getChildIterator())
            if (e->getStringAttribute("id") == "volume") e->setAttribute("value", 1.0);
        auto* parameters = xml->getChildByName("PARAMETERS");
        parameters->removeChildElement(parameters->getChildByAttribute("id", "boost"), true);  // came later
        CHECK(!xml->getChildByName("SAMPLES"));
        juce::AudioProcessor::copyXmlToBinary(*xml, old);
    }
    useRoms(f, bothRoms());  // both versions
    {
        K2Processor p(false);
        load(p, old);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == "1.0C" && p.message().isEmpty() && chosen(p) == program && get(p, "volume") == 1 && get(p, "boost") == 0);
        CHECK(memoryIn(stateOf(p)).startsWith("1.0C:"));
    }
    useRoms(f, romsOf(f, kNew));  // its version is missing
    {
        K2Processor p(false);
        load(p, old);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew && p.message().contains("OS 1.0C") && p.message().contains("stays in the project"));
        play(p, 50);
        CHECK(memoryIn(stateOf(p)) == memoryIn(old));
    }
}

TEST(app_os_choice) {
    if (noRoms()) return;
    Folder f;
    for (const char* os : {"1.0C", kNew}) {
        useRoms(f, romsOf(f, os));
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == os && started(p));
    }
    juce::String err;
    const auto none = f.dir.getChildFile("roms 1.0C");
    none.getChildFile("eng_hi.bin").deleteFile();
    none.getChildFile("fx.bin").deleteFile();
    {
        K2Processor p(false);
        CHECK(!p.setRomFolder(none, err));
        CHECK(err.contains("fx") && err.contains("eng387_hi, eng387_lo (for OS v3.87C) or eng_hi (for OS v1.0C)"));
    }
    useRoms(f, bothRoms());
    // The standalone app of stage 4 leaves memory-1.0C.nv behind.
    auto mine = savedRam();
    write(f, "memory-1.0C.nv", mine);
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        const auto newer = chosen(p);
        p.setOs("1.0C");
        CHECK(p.os() == "1.0C" && std::atoi(chosen(p).c_str()) == 1);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 5)}});
        const auto older = chosen(p);
        p.setOs(kNew);
        CHECK(p.os() == kNew && chosen(p) == newer);
        p.setOs("1.0C");
        CHECK(chosen(p) == older && p.message().isEmpty());
    }
    {
        K2Processor p(true);  // the choice stays
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == "1.0C" && std::atoi(chosen(p).c_str()) == 5);
    }
    K2Processor p(false);  // but not for new plugins; and their projects keep both memories
    p.prepareToPlay(48000, 480);
    CHECK(p.os() == kNew);
    play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    p.setOs("1.0C");
    CHECK(p.os() == "1.0C" && memoryIn(stateOf(p)).startsWith("1.0C:"));
    p.setOs(kNew);
    CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
    p.setOs("1.0C");
    play(p, 150, {{0, juce::MidiMessage::programChange(1, 7)}});
    K2Processor q(false);
    load(q, stateOf(p));
    q.prepareToPlay(48000, 480);
    CHECK(q.os() == "1.0C" && std::atoi(chosen(q).c_str()) == 7 && q.message().isEmpty());
    q.setOs(kNew);
    CHECK(q.os() == kNew && std::atoi(chosen(q).c_str()) == 84);
}

// One version is enough. The K2000s of v1.0C had no setup ROMs, so it must not ask for them; v3.87C has its programs there.
TEST(app_one_version) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto older = romsOf(f, "1.0C"), newer = romsOf(f, kNew);
    {
        useRoms(f, newer);
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew && p.addForOther() == "To use OS v1.0C as well, add eng_hi, eng_lo.");
        CHECK(p.setRomFolder(bothRoms(), err) && p.addForOther().isEmpty());
    }
    for (const auto& dir : {older, newer}) dir.getChildFile("su_lo.bin").deleteFile();
    f.dir.getChildFile("factory-1.0C.nv").deleteFile();
    f.dir.getChildFile("settings.xml").deleteFile();
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(!p.setRomFolder(newer, err) && err.contains("su_lo (for OS v3.87C) or eng_hi, eng_lo (for OS v1.0C)"));
    CHECK(p.setRomFolder(older, err));  // one of the two is as good as none
    CHECK(waitUntil([&] { return started(p); }, 300000) && p.os() == "1.0C" && p.message().isEmpty());
    CHECK(p.addForOther() == "To use OS v3.87C as well, add eng387_hi, eng387_lo, su_lo.");
    play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
}

// Every setup ROM is a choice with a memory of its own. A dump read as a larger chip works too.
TEST(app_setup_roms) {
    const juce::File roms(K2_ROM_DIR);
    for (const char* name : {"eng387_hi", "su_hi", "su6_hi", "su6_lo", "su1_hi", "su1_lo", "suvx_hi", "suvx_lo", "rm1_1", "rm2_1"})
        if (!roms.getChildFile(juce::String(name) + ".bin").existsAsFile()) { SKIP("not all setup ROMs"); return; }
    Folder f;
    const auto dir = f.dir.getChildFile("all");
    roms.copyDirectoryTo(dir);
    auto font = readFile((dir.getFullPathName() + "/lcd_font.bin").toStdString());
    const auto once = font;
    font.insert(font.end(), once.begin(), once.end());
    CHECK_EQ(font.size(), size_t(2048));
    dir.getChildFile("lcd_font.bin").replaceWithData(font.data(), font.size());
    useRoms(f, dir);
    const auto choose = [](K2Processor& p, int n) { play(p, 150, {{0, juce::MidiMessage::programChange(1, n)}}); };
    const auto number = [](K2Processor& p) { return std::atoi(chosen(p).c_str()); };
    const std::pair<const char*, const char*> first[] = {{"3.87C-1.0", "3rd World Order"}, {"3.87C-VX", "Acoustic Piano"}, {"3.87C-6.0", "Acoustic Piano"}, {kNew, "3rd World Order"}};
    for (bool standalone : {true, false}) {
        juce::MemoryBlock project;
        {
            K2Processor p(standalone);
            p.prepareToPlay(48000, 480);
            CHECK(waitUntil([&] { return started(p); }, 60000) && p.os() == kNew);  // v1.2TS is the default; until then no other can be chosen
            CHECK(p.hasOs("1.0C") && p.addForOther().isEmpty());
            int n = 10;
            for (const auto& [os, name] : first) {
                p.setOs(os);
                CHECK(waitUntil([&] { return p.os() == os; }, 300000) && p.message().isEmpty());
                CHECK(chosen(p).find(name) != std::string::npos);
                choose(p, n++);
            }
            project = stateOf(p);
        }
        K2Processor q(standalone);
        if (!standalone) load(q, project);
        q.prepareToPlay(48000, 480);
        CHECK(q.os() == kNew && number(q) == 13);
        q.setOs("3.87C-6.0");
        CHECK_EQ(number(q), 12);
        q.setOs("3.87C-VX");
        CHECK_EQ(number(q), 11);
        q.setOs("3.87C-1.0");
        CHECK_EQ(number(q), 10);
    }
    dir.getChildFile("su6_lo.bin").deleteFile();
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(p.addForOther() == "To use OS v3.87C with setup ROM v6.0 as well, add su6_lo.");
}

// Version 1.1.0 had one memory for v3.87C, whatever the setup ROM.
TEST(app_memory_of_1_1_0) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto number = [](K2Processor& p) { return std::atoi(chosen(p).c_str()); };
    const auto choose = [](K2Processor& p, int n) { play(p, 150, {{0, juce::MidiMessage::programChange(1, n)}}); };
    juce::MemoryBlock project;
    std::vector<uint8_t> mine;
    {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        choose(p, 84);
        p.withEngine([&](k2::app::Engine& e) { mine = e.ram(); });
        const auto now = stateOf(p);
        const auto xml = juce::AudioProcessor::getXmlFromBinary(now.getData(), int(now.getSize()));
        xml->getChildByName("MEMORY")->setAttribute("os", "3.87C");
        juce::AudioProcessor::copyXmlToBinary(*xml, project);
    }
    {
        K2Processor p(false);
        load(p, project);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew && number(p) == 84 && p.message().isEmpty() && memoryIn(stateOf(p)).startsWith("3.87C-1.2TS:"));
    }
    useRoms(f, romsOf(f, "1.0C"));  // no v3.87C at first
    {
        K2Processor p(false);
        load(p, project);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == "1.0C" && p.message().contains("OS 3.87C, whose ROM files") && memoryIn(stateOf(p)) == memoryIn(project));
        CHECK(p.setRomFolder(bothRoms(), err));
        CHECK(p.os() == kNew && number(p) == 84 && p.message().isEmpty());
    }
    // The standalone's files: samples too, and the old ones stay as they are.
    const auto old = write(f, "memory-3.87C.nv", mine), oldSamples = write(f, "samples-3.87C.nv", std::vector<uint8_t>(1000, 7));
    const auto all = f.dir.getChildFile("all");
    bothRoms().copyDirectoryTo(all);
    f.dir.getChildFile("settings.xml").replaceWithText("<PROPERTIES><VALUE name=\"os\" val=\"3.87C\"/><VALUE name=\"romFolder\" val=\"" + all.getFullPathName() + "\"/></PROPERTIES>");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew && number(p) == 84 && p.message().isEmpty());
        p.withEngine([](k2::app::Engine& e) { CHECK_EQ(e.machine().samples()[499], 0x0707); });
    }
    CHECK(f.dir.getChildFile("memory-3.87C-1.2TS.nv").getSize() == 0x102000 && f.dir.getChildFile("samples-3.87C-1.2TS.nv").getSize() >= 1000);
    CHECK(readFile(old.getFullPathName().toStdString()) == mine && oldSamples.getSize() == 1000);
    // Another setup ROM comes: the memory stays with its own.
    for (const char* name : {"suvx_hi.bin", "suvx_lo.bin"}) juce::File(K2_ROM_DIR).getChildFile(name).copyFileTo(all.getChildFile(name));
    write(f, "factory-3.87C-VX.nv", savedRam387());
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew && number(p) == 84);
        if (p.hasOs("3.87C-VX")) {
            p.setOs("3.87C-VX");
            CHECK(p.os() == "3.87C-VX" && number(p) == 1);
            p.setOs(kNew);
        }
        p.eraseMemory();
        CHECK_EQ(number(p), 1);
    }
    f.dir.getChildFile("memory-3.87C-1.2TS.nv").deleteFile();
    K2Processor p(true);  // erased is erased
    p.prepareToPlay(48000, 480);
    CHECK(p.os() == kNew && number(p) == 1 && old.existsAsFile());
}

// v1.2TS is only for who has no memory yet: the others stay with the setup ROM that their version chose.
TEST(app_update_keeps_the_setup_rom) {
    if (noRoms()) return;
    constexpr const char* kBefore = "3.87C-1.0";
    Folder f;
    const auto all = f.dir.getChildFile("all");
    bothRoms().copyDirectoryTo(all);
    int halves = 0;
    for (const auto& r : juce::File(K2_ROM_DIR).findChildFiles(juce::File::findFiles, false))
        if (romIn(r).startsWith("su1_")) halves += r.copyFileTo(all.getChildFile(r.getFileName()));
    if (halves != 2) { SKIP("no setup ROM v1.0"); return; }
    useRoms(f, all);
    const auto opens = [](K2Processor& p, const char* os, int program) {
        p.prepareToPlay(48000, 480);
        return waitUntil([&] { return started(p); }, 60000) && p.os() == os && std::atoi(chosen(p).c_str()) == program && p.message().isEmpty();
    };
    std::vector<uint8_t> mine;
    juce::MemoryBlock project;
    {
        K2Processor p(false);
        CHECK(opens(p, kNew, 1));
        p.setOs(kBefore);
        CHECK(waitUntil([&] { return p.os() == kBefore; }, 300000));
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        p.withEngine([&](k2::app::Engine& e) { mine = e.ram(); });
        const auto now = stateOf(p);
        const auto xml = juce::AudioProcessor::getXmlFromBinary(now.getData(), int(now.getSize()));
        while (auto* m = xml->getChildByName("MEMORY")) {
            if (m->getStringAttribute("os") == kBefore) {
                m->setAttribute("os", "3.87C");  // as 1.1.0 wrote it, and nothing else
                break;
            }
            xml->removeChildElement(m, true);
        }
        juce::AudioProcessor::copyXmlToBinary(*xml, project);
    }
    {
        K2Processor p(true);  // the very first start
        CHECK(opens(p, kNew, 1));
    }
    {
        write(f, "memory-3.87C-1.0.nv", mine);  // from 1.2.0; there is one for v1.2TS as well
        K2Processor p(true), plugin(false);
        CHECK(opens(p, kBefore, 84));
        CHECK(opens(plugin, kNew, 1));
        p.setOs(kNew);
    }
    {
        K2Processor p(true);  // a choice counts more
        CHECK(opens(p, kNew, 1));
    }
    for (const char* name : {"memory-3.87C-1.0.nv", "memory-3.87C-1.2TS.nv"}) f.dir.getChildFile(name).deleteFile();
    useRoms(f, all);
    write(f, "memory-3.87C.nv", mine);  // from 1.1.0
    K2Processor plugin(false), p(true);
    load(plugin, project);
    CHECK(opens(plugin, kBefore, 84));
    CHECK(opens(p, kBefore, 84));
}

// While the memory for one version is made, the other one is asked for, and that needs its own.
TEST(app_first_start_changes_os) {
    if (noRoms()) return;
    Folder f;
    for (const char* name : {"factory-1.0C.nv", "factory-3.87C-1.2TS.nv"}) f.dir.getChildFile(name).deleteFile();
    useRoms(f, romsOf(f, "1.0C"));
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    juce::String err;
    CHECK(p.message().contains("First start") && p.setRomFolder(bothRoms(), err));
    CHECK(waitUntil([&] { return started(p); }, 300000) && p.os() == kNew && p.message().isEmpty());
}

TEST(app_rom_folder_changes) {  // while it runs: nothing is lost, and what is new can be chosen
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const juce::File all(bothRoms()), older = romsOf(f, "1.0C"), newer = romsOf(f, kNew);
    const auto choose = [](K2Processor& p, int program) { play(p, 150, {{0, juce::MidiMessage::programChange(1, program)}}); };
    const auto number = [](K2Processor& p) { return std::atoi(chosen(p).c_str()); };
    useRoms(f, all);
    {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        choose(p, 84);
        CHECK(p.setRomFolder(newer, err) && !p.hasOs("1.0C"));
        p.setOs("1.0C");
        CHECK(p.os() == kNew && number(p) == 84);
        CHECK(p.setRomFolder(older, err));
        p.restartMachine();  // the ROMs of the one running are gone
        CHECK(p.os() == kNew && number(p) == 84 && p.message().contains("eng387"));
        p.eraseMemory();
        CHECK(p.os() == kNew && number(p) == 84);
        CHECK(p.setRomFolder(all, err));
        p.restartMachine();
        CHECK(p.os() == kNew && number(p) == 84 && p.message().isEmpty());
    }
    useRoms(f, older);
    juce::MemoryBlock project;
    {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        choose(p, 84);
        project = stateOf(p);
        CHECK(p.setRomFolder(all, err) && p.hasOs(kNew));
        p.restartMachine();
        CHECK(p.os() == "1.0C" && number(p) == 84);
        p.setOs(kNew);
        CHECK(p.os() == kNew && p.message().isEmpty());
    }
    useRoms(f, newer);
    K2Processor p(false);
    load(p, project);
    p.prepareToPlay(48000, 480);
    CHECK(p.os() == kNew && p.message().contains("1.0C"));
    choose(p, 3);
    CHECK(p.setRomFolder(all, err));  // what the message asks for
    CHECK(p.os() == "1.0C" && number(p) == 84 && p.message().isEmpty());
    choose(p, 5);
    K2Processor q(false);
    load(q, stateOf(p));
    q.prepareToPlay(48000, 480);
    CHECK(q.os() == "1.0C" && number(q) == 5 && q.message().isEmpty());
    q.setOs(kNew);
    CHECK(q.os() == kNew && number(q) == 3);
}

// The old version runs on while the other one's first memory is made, and its own must not end up under the new name.
TEST(app_os_first_start_while_running) {
    if (noRoms()) return;
    Folder f;
    f.dir.getChildFile("factory-1.0C.nv").deleteFile();
    K2Processor p(true);
    p.prepareToPlay(48000, 480);
    p.setOs("1.0C");
    CHECK(p.message().contains("First start") && p.os() == kNew);
    for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
    CHECK(!f.dir.getChildFile("memory-1.0C.nv").exists());
    CHECK(waitUntil([&] { return p.os() == "1.0C"; }, 300000) && p.message().isEmpty());
    p.setOs(kNew);
    CHECK(p.os() == kNew && f.dir.getChildFile("memory-1.0C.nv").getSize() == 0x42000);
}

TEST(app_drives) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto image = write(f, "one.img", disk({{"NEWFILE.KRZ", sampleFile()}}));
    const auto before = read(image);
    juce::MemoryBlock state;
    {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        auto& d = p.drives();
        CHECK(!d.insert(k2::Drive::Scsi0, f.dir.getChildFile("no.img"), err) && err.contains("no.img"));
        CHECK(!d.insert(k2::Drive::Floppy, image, err) && err.contains("not a floppy"));
        CHECK(!d.insert(k2::Drive::Scsi0, write(f, "bad.img", std::vector<uint8_t>(1000)), err) && err.contains("1000 bytes"));
        CHECK(d.text(k2::Drive::Scsi0).isEmpty());
        CHECK(d.insert(k2::Drive::Scsi0, image, err) && d.text(k2::Drive::Scsi0) == "one.img");
        CHECK(d.insert(k2::Drive::Scsi0, image, err) && d.text(k2::Drive::Scsi0) == "one.img");  // again: still for writing
        toDrive(p, 1);
        loadFirst(p, "NEWFILE");
        program200(p);
        CHECK(sound(p) > .01f);
        {
            K2Processor second(false);  // the same image in another instance
            second.drives().insert(k2::Drive::Scsi1, image, err);
            CHECK(second.drives().text(k2::Drive::Scsi1) == "one.img (read only)");
        }
        d.eject(k2::Drive::Scsi0, err);
        CHECK(d.text(k2::Drive::Scsi0).isEmpty());
        d.insert(k2::Drive::Scsi0, image, err);
        const auto floppy = f.dir.getChildFile("new.img");
        CHECK(d.createEmpty(k2::Drive::Floppy, floppy, err) && floppy.getSize() == 1474560);
        CHECK(!d.createEmpty(k2::Drive::Scsi1, floppy, err) && err.contains("exists"));
        // The OS saves on it, and the file has it.
        toDrive(p, -1);
        CHECK(shows(p, "Floppy"));
        press(p, Button::Soft3);
        CHECK(shows(p, "Save selection:"));
        press(p, Button::Soft5);
        for (int i = 0; i < 6 && screen(p).find("Save as:") == std::string::npos; ++i) press(p, Button::Soft5, 50);  // dependent objects?
        CHECK(shows(p, "Save as:"));
        press(p, Button::Soft5);
        CHECK(shows(p, "Use current directory"));
        const auto blank = read(floppy);
        press(p, Button::Soft5, 0);
        for (int i = 0; i < 6000 && read(floppy) == blank; ++i) play(p, 1);
        // Not now: the OS would write the rest on the next disk.
        CHECK(!d.eject(k2::Drive::Floppy, err) && err.contains("writing"));
        CHECK(!d.createEmpty(k2::Drive::Floppy, f.dir.getChildFile("other.img"), err) && err.contains("writing"));
        CHECK(d.text(k2::Drive::Floppy) == "new.img" && !f.dir.getChildFile("other.img").exists());
        CHECK(shows(p, "DiskMode", 60));
        CHECK(dosFiles(read(floppy)).count("NEWFILE KRZ") == 1);
        CHECK(waitUntil([&] { return d.eject(k2::Drive::Floppy, err); }, 5000) && d.insert(k2::Drive::Floppy, floppy, err));
        state = stateOf(p);
    }
    CHECK(read(image) == before);  // read only by the OS: not a byte changed
    image.moveFileTo(f.dir.getChildFile("moved.img"));
    K2Processor p(false);
    load(p, state);
    p.prepareToPlay(48000, 480);
    CHECK(started(p) && p.message().contains("one.img") && p.message().contains("not found"));
    CHECK(p.drives().text(k2::Drive::Floppy) == "new.img" && p.drives().text(k2::Drive::Scsi0).isEmpty());
    f.dir.getChildFile("moved.img").moveFileTo(image);
    K2Processor again(false);
    load(again, stateOf(p));  // saved meanwhile, it still knows the disk
    CHECK(again.drives().text(k2::Drive::Scsi0) == "one.img" && again.message().isEmpty() == started(again));
    again.drives().eject(k2::Drive::Scsi0, err);
    image.setReadOnly(true);
    CHECK(again.drives().insert(k2::Drive::Scsi0, image, err) && again.drives().text(k2::Drive::Scsi0) == "one.img (read only)");
    image.setReadOnly(false);
    again.drives().eject(k2::Drive::Scsi0, err);
#ifdef _WIN32
    std::FILE* held = _fsopen(image.getFullPathName().toRawUTF8(), "r+b", _SH_DENYRW);
    CHECK(held && !again.drives().insert(k2::Drive::Scsi0, image, err) && err.contains("could not be opened"));
    if (held) std::fclose(held);
#endif
}

// A CD as .iso, as raw sectors behind a .cue written elsewhere, and what isn't one.
TEST(app_cd) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    auto iso = disk({{"NEWFILE.KRZ", sampleFile()}});
    iso.resize((iso.size() + 2047) / 2048 * 2048);
    std::vector<uint8_t> raw;
    for (size_t s = 0; s < iso.size(); s += 2048) {
        std::vector<uint8_t> sector(2352, 0xFF);
        sector[0] = sector[11] = 0;
        sector[15] = 1;
        std::copy_n(iso.begin() + std::ptrdiff_t(s), 2048, sector.begin() + 16);
        raw.insert(raw.end(), sector.begin(), sector.end());
    }
    write(f, "Disc.BIN", raw);
    const auto cue = f.dir.getChildFile("disc.cue");
    cue.replaceWithText("FILE \"D:\\Rips\\disc.bin\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n");
    for (const auto& file : {write(f, "disc.iso", iso), cue}) {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.drives().insert(k2::Drive::Scsi1, file, err));
        CHECK(p.drives().text(k2::Drive::Scsi1) == file.getFileName());
        toDrive(p, 2);
        loadFirst(p, "NEWFILE");
        program200(p);
        CHECK(sound(p) > .01f);
    }
    K2Processor p(false);
    cue.replaceWithText("nothing");
    CHECK(!p.drives().insert(k2::Drive::Scsi1, cue, err) && err.contains("no image"));
    cue.replaceWithText("FILE \"gone.bin\" BINARY");
    CHECK(!p.drives().insert(k2::Drive::Scsi1, cue, err) && err.contains("gone.bin"));
    CHECK(!p.drives().insert(k2::Drive::Floppy, f.dir.getChildFile("disc.iso"), err));
}

TEST(app_folder_from_a_mac) {  // what macOS adds to a folder is no K2000 file, and not worth a message
    Folder f(false);
    juce::String err;
    Drives d([](k2::Drive) {});
    const auto dir = f.dir.getChildFile("sounds");
    dir.createDirectory();
    for (const char* name : {"ONE.KRZ", "._ONE.KRZ", ".DS_Store"}) dir.getChildFile(name).replaceWithText("PRAM");
    CHECK(d.insertFiles({dir}, err) && err.isEmpty());
    CHECK(d.text(k2::Drive::Scsi1) == "ONE.KRZ");
}

TEST(app_cue_without_quotes) {
    Folder f(false);
    juce::String err;
    Drives d([](k2::Drive) {});
    write(f, "My Disc 1.iso", std::vector<uint8_t>(2048 * 20));
    const auto cue = f.dir.getChildFile("disc.cue");
    cue.replaceWithText("FILE My Disc 1.iso BINARY\n  TRACK 01 MODE1/2048\n");
    CHECK(d.insert(k2::Drive::Scsi1, cue, err) && d.medium(k2::Drive::Scsi1).sectors == 80);
    // The same file again, but now it can't be used: the disk stays in.
    cue.replaceWithText("FILE \"gone.iso\" BINARY\n");
    CHECK(!d.insert(k2::Drive::Scsi1, cue, err) && err.contains("gone.iso"));
    CHECK(d.text(k2::Drive::Scsi1) == "disc.cue" && d.medium(k2::Drive::Scsi1).sectors == 80);
}

TEST(app_two_disks_at_once) {  // from two threads: the machine gets the one that the drive has
    Folder f(false);
    const auto one = write(f, "one.img", std::vector<uint8_t>(512 * 100)), two = write(f, "two.img", std::vector<uint8_t>(512 * 200));
    uint32_t sectors = 0;  // as the machine has it
    std::mutex state;  // the processor's stateLock_
    Drives* drives = nullptr;
    Drives d([&](k2::Drive drive) {
        const std::lock_guard<std::mutex> lock(state);
        if (drives->medium(drive).sectors == 100) juce::Thread::sleep(500);  // held up by something else
        sectors = drives->medium(drive).sectors;
    });
    drives = &d;
    std::thread first([&] { juce::String err; d.insert(k2::Drive::Scsi0, one, err); });
    CHECK(waitUntil([&] { return d.medium(k2::Drive::Scsi0).sectors == 100; }, 5000));
    juce::String err;
    CHECK(d.insert(k2::Drive::Scsi0, two, err));
    first.join();
    CHECK_EQ(sectors, d.medium(k2::Drive::Scsi0).sectors);
}

TEST(app_anything_goes) {  // sound on one thread; mouse, disks, projects, sample rates and both versions on another, as they come
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto a = write(f, "newfile.krz", sampleFile());
    for (unsigned seed = 1; seed <= 3; ++seed) {
        std::mt19937 random(seed);
        const auto dice = [&](int n) { return int(random() % unsigned(n)); };
        K2Processor p(seed == 2);
        p.prepareToPlay(48000, 480);
        std::atomic<bool> done{false};
        std::atomic<int> bad{0};
        std::thread audio([&, seed] {
            std::mt19937 r(seed + 100);
            juce::MidiBuffer midi;
            while (!done) {
                const int size = 1 + int(r() % 1024);
                juce::AudioBuffer<float> block(p.getTotalNumOutputChannels(), size);
                midi.clear();
                for (int i = int(r() % 4); i > 0; --i) {
                    const uint8_t m[3] = {uint8_t(0x80 | r() % 0x70), uint8_t(r() % 128), uint8_t(r() % 128)};
                    midi.addEvent(m, (m[0] & 0xE0) == 0xC0 ? 2 : 3, int(r() % unsigned(size)));
                }
                {
                    const juce::ScopedLock lock(p.getCallbackLock());
                    p.processBlock(block, midi);
                }
                for (int c = 0; c < block.getNumChannels(); ++c)
                    for (int i = 0; i < size; ++i) bad += !(std::abs(block.getSample(c, i)) < 100);
                juce::Thread::sleep(1);
            }
        });
        {
            Panel panel(p);
            const auto post = panel.post;
            Mouse m(panel);
            panel.post = post;
            juce::MemoryBlock state = stateOf(p);
            for (int i = 0; i < 400; ++i) {
                const juce::Point<float> at(float(dice(1200)), float(dice(560)));
                const bool menu = at.y > (panel.getHeight() * 1200 < panel.getWidth() * 500 ? 308 : 520) || middle("settings").getDistanceFrom(at) < 60;  // these open a window
                switch (dice(16)) {
                    case 0: p.drives().insertFiles({a}, err); break;
                    case 1: p.drives().eject(k2::Drive(dice(3)), err); break;
                    case 2: p.drives().createEmpty(k2::Drive(dice(3)), f.dir.getChildFile(juce::String(seed * 1000 + unsigned(i)) + ".img"), err); break;
                    case 3: if (!dice(4)) p.setOs(kOsVersions[dice(int(std::size(kOsVersions)))]); break;
                    case 4: if (!dice(4)) p.restartMachine(); break;
                    case 5: state = stateOf(p); break;
                    case 6: if (!dice(4)) load(p, state); break;
                    case 7: p.prepareToPlay(std::array<double, 4>{44100, 48000, 96000, 22050}[size_t(dice(4))], 1024); break;
                    case 8: p.timerCallback(); break;
                    default:
                        if (!menu) m.down(at, !dice(5));
                        for (int k = dice(4); k > 0; --k) m.drag(at + juce::Point<float>(float(dice(400) - 200), float(dice(400) - 200)));
                        if (dice(3)) m.up();
                }
                panel.timerCallback();
                juce::Thread::sleep(5);
            }
        }
        done = true;
        audio.join();
        CHECK_EQ(bad.load(), 0);
        CHECK(started(p) && get(p, "pitchWheel") == .5f);
        std::printf("  %u: OS v%s, \"%s\"\n", seed, p.os().toRawUTF8(), p.message().toRawUTF8());
    }
}

TEST(app_image_cut_short) {  // while it is in the drive: what is left can be read
    if (noRoms()) return;
    Folder f;
    juce::String err;
    std::vector<uint8_t> v(512 * 400);
    for (size_t i = 0; i < v.size(); ++i) v[i] = uint8_t(i / 512);
    const auto image = write(f, "disc.iso", v);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(p.drives().insert(k2::Drive::Scsi1, image, err));
    {
        juce::FileOutputStream out(image);
        CHECK(out.openedOk() && out.setPosition(512 * 110) && out.truncate().wasOk());
    }
    p.withEngine([&](k2::app::Engine& e) {
        auto& port = e.machine().port(k2::Drive::Scsi1);
        const auto id = p.drives().medium(k2::Drive::Scsi1).id;
        for (uint32_t sector : {100u, 120u}) {
            CHECK(port.read(id, sector));
            CHECK(waitUntil([&] { return port.state() != k2::SectorPort::State::Waiting; }, 5000));
            const auto* got = port.data(id, sector);
            CHECK(sector < 110 ? got && got[0] == 100 && port.data(id, 109) && !port.data(id, 110) : !got);
        }
    });
}

TEST(app_drop_files) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto a = write(f, "a.krz", sampleFile()), text = write(f, "notes.txt", {1, 2, 3});
    write(f, "sub/deep/b.KRZ", sampleFile(3000));
    write(f, "sub/c.krz", sampleFile(3000));
    const auto umlaut = f.dir.getChildFile(juce::String::fromUTF8("K\xc3\xa4se mit sehr langem Namen.krz"));
    a.copyFileTo(umlaut);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(!p.drives().drop({write(f, "x/readme.doc", {1})
                               .getParentDirectory()}, err) && err.contains("No K2000 files"));
    err = {};
    CHECK(p.drives().drop({umlaut, a, f.dir.getChildFile("sub"), text}, err));
    CHECK(err.contains("notes.txt") && !err.contains("b.KRZ"));
    CHECK(p.drives().text(k2::Drive::Scsi1) == "4 files");
    toDrive(p, 2);
    press(p, Button::Soft2);
    CHECK(shows(p, "/4") && shows(p, "A        .KRZ") && shows(p, "B        .KRZ"));
    err = {};
    const auto state = stateOf(p);
    CHECK(p.drives().drop({a}, err) && err.isEmpty() && p.drives().text(k2::Drive::Scsi1) == "a.krz");
    CHECK(p.drives().drop({write(f, "floppy.img", disk({}, 2880))}, err) && p.drives().text(k2::Drive::Floppy) == "floppy.img");
    K2Processor q(false);
    a.deleteFile();
    load(q, state);
    CHECK(q.drives().text(k2::Drive::Scsi1) == "3 files" && q.drives().problem().contains("a.krz"));
}

TEST(app_samples_in_project) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto a = write(f, "newfile.krz", sampleFile());
    const auto samplesIn = [](const juce::MemoryBlock& state) {
        const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
        const auto* m = xml->getChildByName("MEMORY");  // the first one is that of the OS now running
        const juce::XmlElement* s = nullptr;
        for (s = xml->getChildByName("SAMPLES"); s && s->getStringAttribute("os") != m->getStringAttribute("os");) s = s->getNextElementWithTagName("SAMPLES");
        return s ? s->getAllSubText() : juce::String();
    };
    float before = 0;
    juce::MemoryBlock state;
    for (bool standalone : {false, true}) {
        K2Processor p(standalone);
        p.prepareToPlay(48000, 480);
        play(p, 50);
        CHECK(samplesIn(stateOf(p)).isEmpty());
        CHECK(p.drives().insertFiles({a}, err));
        toDrive(p, 2);
        loadFirst(p, "NEWFILE");
        program200(p);
        before = sound(p);
        CHECK(before > .01f);
        if (standalone) break;
        state = stateOf(p);
        const auto packed = samplesIn(state);
        std::printf("  project of %d KB, %d of it samples\n", int(state.getSize() / 1024), int(packed.length() / 1024));
        CHECK(packed.length() > 1000 && samplesIn(stateOf(p)) == packed);
        p.restartMachine();
        CHECK(std::abs(sound(p) / before - 1) < .02f && samplesIn(stateOf(p)) == packed);
        p.setOs("1.0C");
        CHECK(samplesIn(stateOf(p)).isEmpty());
        p.setOs(kNew);
        CHECK(std::abs(sound(p) / before - 1) < .02f);
    }
    CHECK_EQ(f.dir.getChildFile("samples-3.87C-1.2TS.nv").getSize() / 2, 40002);
    {
        K2Processor q(false);
        load(q, state);
        q.prepareToPlay(48000, 480);
        CHECK(std::abs(sound(q) / before - 1) < .02f);
        CHECK(samplesIn(stateOf(q)) == samplesIn(state));
        auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
        auto* s = xml->getChildByName("SAMPLES");
        const auto text = s->getAllSubText();
        s->deleteAllTextElements();
        s->addTextElement("?" + text.substring(1, 300));
        juce::MemoryBlock damaged;
        juce::AudioProcessor::copyXmlToBinary(*xml, damaged);
        load(q, damaged);
        CHECK(started(q) && q.message().contains("damaged") && samplesIn(stateOf(q)) == samplesIn(damaged) && memoryIn(stateOf(q)) == memoryIn(damaged));
    }
    K2Processor q(true);  // from the files
    q.prepareToPlay(48000, 480);
    CHECK(q.message().isEmpty() && std::abs(sound(q) / before - 1) < .02f);
    const auto kept = f.dir.getChildFile("samples-3.87C-1.2TS.nv");
    const auto time = kept.getLastModificationTime();
    juce::Thread::sleep(20);
    for (int i = 0; i < 30; ++i) q.timerCallback();
    CHECK(kept.getLastModificationTime() == time);  // not written again
    q.eraseMemory();
    CHECK(!kept.exists() && sound(q) > .001f);
}

// 24 voices and a load at 128 frames; run by hand on a quiet computer too.
TEST(app_no_late_blocks) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    K2Processor p(false);
    p.prepareToPlay(48000, 128);
    CHECK(p.drives().insert(k2::Drive::Scsi0, write(f, "big.img", disk({{"NEWFILE.KRZ", sampleFile(700000)}})), err));
    toDrive(p, 1);
    press(p, Button::Soft2);
    CHECK(shows(p, "NEWFILE"));
    press(p, Button::Soft5);
    CHECK(shows(p, "Load this file as:"));
    press(p, Button::Soft5);
    CHECK(shows(p, "Append"));
    p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(Button::Soft5), 1}); });
    juce::AudioBuffer<float> audio(2, 128);
    std::vector<double> times;
    bool loaded = false;
    const auto from = juce::Time::getHighResolutionTicks();
    for (int b = 0; b < 40 * 375 && !loaded; ++b) {
        juce::MidiBuffer midi;
        if (b % 750 == 0)
            for (int k = 0; k < 24; ++k) midi.addEvent(note(true, 40 + 2 * k), 0);
        if (b == 40) p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(Button::Soft5), 0}); });
        if (b % 13 == 0) stateOf(p);  // the DAW saves meanwhile
        const auto start = juce::Time::getHighResolutionTicks();
        p.processBlock(audio, midi);
        times.push_back(1000 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start));
        while (juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - from) < b * 128 / 48000.) juce::Thread::yield();
        if (b > 400 && b % 50 == 0) loaded = screen(p).find("DiskMode") != std::string::npos;
    }
    CHECK(loaded && times.size() > 500);
    std::sort(times.begin(), times.end());
    std::printf("  %d blocks, half under %.2f ms, longest %.2f of 2.67\n", int(times.size()), times[times.size() / 2], times.back());
    CHECK(times[times.size() * 999 / 1000] < 2.67);  // other checks run beside this one
}

TEST(app_offline_render_waits) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto image = write(f, "big.img", disk({{"NEWFILE.KRZ", sampleFile(300000)}}));
    std::vector<float> audio[2];
    std::vector<uint32_t> progress[2];
    for (int run : {0, 1}) {
        K2Processor p(false);
        p.setNonRealtime(true);
        p.prepareToPlay(48000, run ? 480 : 4800);
        CHECK(p.drives().insert(k2::Drive::Scsi0, image, err));
        int b = 0;
        const auto go = [&](int blocks) { for (int i = 0; i < blocks; ++i, ++b) { const auto x = play(p, run ? 10 : 1, {}, run ? 480 : 4800); (void)x; } };
        const auto tap = [&](Button key) {
            for (int down : {1, 0}) {
                p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(key), int16_t(down)}); });
                go(4);
            }
        };
        tap(Button::Disk);
        p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Wheel, 0, 1}); });
        go(20);
        for (Button key : {Button::Soft2, Button::Soft5, Button::Soft5}) tap(key), go(10);
        CHECK(shows(p, "Append"));
        const auto written = [&] { uint32_t n = 0; p.withEngine([&](k2::app::Engine& e) { n = e.machine().sampleWrites(); }); return n; };
        const uint32_t before = written();
        tap(Button::Soft5);
        for (int i = 0; i < 40; ++i) go(1), progress[run].push_back(written() - before);
        audio[run] = play(p, run ? 100 : 10, {{0, note(true)}}, run ? 480 : 4800);
    }
    int apart = 0;  // in words; the OS loads some 300 in a millisecond
    for (size_t i = 0; i < progress[0].size(); ++i) apart = std::max(apart, std::abs(int(progress[0][i]) - int(progress[1][i])));
    std::printf("  %d words apart at most\n", apart);
    CHECK(apart < 600 && progress[0][4] < 300000 && progress[0].back() >= 300000);
    CHECK(loudest(audio[0]) > .001f);
}

int main(int argc, char** argv) {
    std::setbuf(stdout, nullptr);  // a crash keeps what was printed
    const juce::ScopedJuceInitialiser_GUI gui;  // the VST3 host needs the message manager
    return ens_test::run(argc, argv);
}
