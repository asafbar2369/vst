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

// With the setup and sample ROMs the tests play the factory's programs; without them the K2000 runs with empty sockets and 199
// plain programs of the tests' own, all oscillators, stand in its memory. What is about the factory's programs is then BLOCKED.
bool factoryThere() {
    static const bool all = [] {
        k2::Roms r = loadRoms(K2_ROM_DIR, "3.87C");
        const auto empty = k2::app::emptySockets(r);
        return !empty.setup && !empty.pcm;
    }();
    return all;
}
const char* const kNew = factoryThere() ? "3.87C-1.2TS" : kNoSetup;
juce::String nv(const char* kind, const char* os = kNew) { return juce::String(kind) + "-" + os + ".nv"; }
int firstProgram() { return factoryThere() ? 1 : k2::app::kFirstOwn; }  // of a memory that the emulator made itself

const std::vector<uint8_t>& appRam() {
    static const std::vector<uint8_t> ram = [] {
        if (factoryThere()) return savedRam387();
        const char* saved = std::getenv("K2_SAVED_RAM");  // tools/run_tests.sh: made by the first test, for all
        const juce::File file(saved ? juce::String(saved) + ".app" : juce::String());
        if (saved && file.existsAsFile()) return readFile(file.getFullPathName().toStdString());
        auto m = firmwareMachine("3.87C");
        if (!m || !hardReset(*m) || !k2::app::setReceivePage(*m, false)) return std::vector<uint8_t>();
        vast::Loader l(*m);
        bool good = l.write(*kv::keymap::newKeymap(vast::kOwnKeymap, "Empty"));  // there must be one; a program that plays it is silent
        for (int id = 1; id < 200 && good; ++id) {
            auto p = vast::plainEnvelope(kv::prog::setAlgorithm(kv::prog::newProgram(id, "Test " + std::to_string(id)), 0, 8), 0, 10 + id % 20);
            for (const auto& b : kv::prog::blocks(*p, 0))
                for (int c : b.choices)
                    if (b.block == 1 && kv::prog::functionName(c) == std::array<const char*, 3>{"SAW", "SQUARE", "SINE"}[size_t(id % 3)]) p = kv::prog::setFunction(p, 0, 1, c);
            good = l.write(*p);
        }
        CHECK(good);
        m->run(500 * kMs);
        m->powerOn();
        m->run(5000 * kMs);
        CHECK(m->midi(kv::sysex::selectProgram(0, 1).data(), 4));
        m->run(1500 * kMs);
        const auto made = m->ram();
        if (saved && good) {
            const juce::File part(file.getFullPathName() + juce::Uuid().toString());
            if (part.replaceWithData(made.data(), made.size())) part.moveFileTo(file);
        }
        return made;
    }();
    return ram;
}

// The ROMs of v3.87C with setup ROM v1.2TS, as far as they are there; the other setup ROMs have a test of their own.
const juce::File& testRoms() {
    static const struct Copy {
        const juce::File dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("k2_app_roms_" + juce::Uuid().toString());
        Copy() {
            dir.createDirectory();
            for (const auto& r : juce::File(K2_ROM_DIR).findChildFiles(juce::File::findFiles, false)) {
                const char* name = k2::app::romName(readFile(r.getFullPathName().toStdString()));  // by content: they can have any name
                const juce::String n(name ? name : "");
                if (n.isEmpty() || n.startsWith("su1") || n.startsWith("su6") || n.startsWith("suvx") || n.startsWith("rm") || (n.startsWith("su") && !factoryThere())) continue;
                r.copyFileTo(dir.getChildFile(r.getFileName()));
            }
        }
        ~Copy() { dir.deleteRecursively(); }
    } copy;
    return copy.dir;
}

// A fresh settings folder, thrown away at the end. ready: with the ROMs imported and factory memory made.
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
        roms();
        factories();
    }
    void roms() { testRoms().copyDirectoryTo(dir.getChildFile("ROMs")); }
    void factories() { dir.getChildFile(nv("factory")).replaceWithData(appRam().data(), appRam().size()); }
    ~Folder() { dir.deleteRecursively(); }
    juce::File dir;
};

bool noRoms() { return !need(V3, "3.87C"); }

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
    CHECK(ids.joinIntoString(" ") == "volume pitchWheel modWheel dataSlider pressure controlPedal footSwitch1 footSwitch2 boost converters macro1 macro2 macro3 macro4 macro5 macro6 macro7 macro8");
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
    CHECK(loud[1] > .001 && wrong < 1e-6);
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
    CHECK(!p.importRoms({f.dir}, err) && err.contains("No K2000 ROM"));
    CHECK(p.importRoms({testRoms()}, err) && err.contains("eng387_hi"));
    CHECK(juce::Time::getMillisecondCounter() - t < 1000);
    CHECK(p.message().contains("First start"));
    CHECK(waitUntil([&] { return started(p); }, 60000));
    CHECK(p.os() == kNew && p.message().isEmpty() && f.dir.getChildFile(nv("factory")).getSize() == 0x102000);
    CHECK_EQ(std::atoi(chosen(p).c_str()), firstProgram());
    const auto names = p.factoryNames();
    CHECK(names.size() == (factoryThere() ? size_t(199) : size_t(3)) && names.count(firstProgram()));
    CHECK(loudest(play(p, 50, {{0, note(true)}})) > .003f);
    t = juce::Time::getMillisecondCounter();
    K2Processor again(false);
    again.prepareToPlay(44100, 512);
    CHECK(started(again) && juce::Time::getMillisecondCounter() - t < 2000);
}

TEST(app_rom_names_dont_matter) {  // any name, any folder, inside a .zip; stored once, and there for every instance from then on
    if (noRoms()) return;
    Folder f(false);
    const auto from = f.dir.getChildFile("download");
    from.getChildFile("deep").createDirectory();
    juce::ZipFile::Builder zip;
    int n = 0;
    for (const auto& r : testRoms().findChildFiles(juce::File::findFiles, false)) {
        if (++n % 2) zip.addFile(r, 9, "inside/y" + juce::String(n));
        else r.copyFileTo(from.getChildFile("deep/x" + juce::String(n)));
    }
    {
        juce::FileOutputStream out(from.getChildFile("some.zip"));
        CHECK(zip.writeToStream(out, nullptr));
    }
    K2Processor a(false), b(false);
    for (auto* p : {&a, &b}) p->prepareToPlay(48000, 480);
    CHECK(!started(a) && !started(b) && a.message().contains("ROM"));
    juce::String err;
    CHECK(a.importRoms({from}, err));
    CHECK_EQ(a.romStore().getNumberOfChildFiles(juce::File::findFiles), n);
    CHECK(from.deleteRecursively());  // not needed any more
    CHECK(waitUntil([&] { return started(a); }, 60000));
    b.timerCallback();  // the other instance finds them by itself
    CHECK(waitUntil([&] { return started(b); }, 60000) && b.message().isEmpty());
    K2Processor c(false);
    c.prepareToPlay(48000, 480);
    CHECK(started(c) && c.message().isEmpty());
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
    CHECK(memoryIn(good).startsWith(juce::String(kNew) + ":") && memoryIn(good).length() > 1000);
    {
        Folder empty(false);
        K2Processor b(false);
        load(b, good);
        CHECK(!started(b) && b.message().contains("ROM"));
        CHECK(memoryIn(stateOf(b)) == memoryIn(good));
        b.prepareToPlay(48000, 480);
        CHECK(memoryIn(stateOf(b)) == memoryIn(good));
        juce::String err;
        CHECK(b.importRoms({testRoms()}, err));  // now the project's memory is used, not the factory's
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
    for (const auto& x : out) std::printf("  out: %s\n", x.getDescription().toRawUTF8());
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
    const auto file = f.dir.getChildFile(nv("memory"));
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
    CHECK(f.dir.getChildFile(nv("memory") + ".old").loadFileAsString() == "short" && file.getSize() == 0x102000);
}

TEST(app_memory_file_bad_with_samples) {  // the samples that belong to it are kept with it
    if (noRoms()) return;
    Folder f;
    f.dir.getChildFile(nv("memory")).replaceWithText("short");
    f.dir.getChildFile(nv("samples")).replaceWithText("the user's own samples");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(started(p) && p.message().contains(".old"));
    }
    CHECK(f.dir.getChildFile(nv("samples") + ".old").loadFileAsString() == "the user's own samples");
}

TEST(app_erase_without_factory_file) {  // it is made again first; meanwhile the old memory must not be saved once more
    if (noRoms()) return;
    Folder f;
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    }
    f.dir.getChildFile(nv("factory")).deleteFile();
    K2Processor p(true);
    p.prepareToPlay(48000, 480);
    CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
    p.eraseMemory();
    CHECK(p.message().contains("First start"));
    for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
    CHECK(waitUntil([&] { return p.message().isEmpty(); }, 300000));
    CHECK_EQ(std::atoi(chosen(p).c_str()), firstProgram());
}

TEST(app_never_goes_to_sleep) {  // the machine runs, and its panel works, without notes too
    Folder f(false);
    CHECK(std::isinf(K2Processor(false).getTailLengthSeconds()));
}

#ifdef _WIN32
TEST(app_second_window) {
    if (noRoms()) return;
    Folder f;
    const auto file = f.dir.getChildFile(nv("memory"));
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
    const auto file = f.dir.getChildFile(nv("memory"));
    auto mine = appRam();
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
    const auto factory = f.dir.getChildFile(nv("factory"));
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
    CHECK(p.message().contains("damaged") && memoryIn(stateOf(p)) == juce::String(kNew) + ":nonsense");
}

namespace {

void loadsAndPlays(juce::AudioPluginFormat& format, const juce::String& file) {
    Folder f;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, file);
    CHECK_EQ(types.size(), 1);
    if (types.isEmpty()) return;
    CHECK(types[0]->name == "KURZWEIL K2000" && types[0]->manufacturerName == "K2000 Unofficial Emulator Project" && types[0]->isInstrument);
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
    CHECK(types[0]->name == "KURZWEIL K2000" && types[0]->manufacturerName == "K2000 Unofficial Emulator Project" && types[0]->isInstrument);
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

TEST(app_vst3_rates_and_blocks) {  // every usual rate with every usual block size: the same pitch, level and delay
    if (noRoms()) return;
    if (factoryThere()) {
        SKIP("needs the tests' own sine, which is there without the setup ROM only");
        return;
    }
    Folder f;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, juce::SystemStats::getEnvironmentVariable("K2_VST3", K2_VST3_PATH));
    CHECK_EQ(types.size(), 1);
    if (types.isEmpty()) return;
    juce::String err;
    auto a = format.createInstanceFromDescription(*types[0], 48000, 512, err);
    CHECK(a != nullptr);
    if (!a) return;
    a->disableNonMainBuses();
    a->prepareToPlay(48000, 512);
    play(*a, 60, {{0, juce::MidiMessage::programChange(1, 2)}}, 512);  // a sine
    double firstHz = 0, firstLevel = 0, worstHz = 0, worstLevel = 0, early = 1e9, late = -1e9;
    for (double rate : {44100., 48000., 88200., 96000., 192000.}) {
        for (int size : {64, 128, 256, 512, 1024, 2048}) {
            a->releaseResources();
            a->prepareToPlay(rate, size);
            CHECK_EQ(a->getLatencySamples(), k2::app::Engine::latency(rate));
            const int half = int(std::ceil(.5 * rate / size));
            CHECK_EQ(a->getTotalNumOutputChannels(), 2);
            const auto both = play(*a, 2 * half, {{0, note(true)}, {half, note(false)}}, size);
            std::vector<float> v;  // the left side
            for (size_t b = 0; b < both.size(); b += size_t(2 * size)) v.insert(v.end(), both.begin() + std::ptrdiff_t(b), both.begin() + std::ptrdiff_t(b) + size);
            const auto from = size_t(.2 * rate), to = size_t(.45 * rate);
            double sum = 0, start = 0, end = 0;
            int waves = -1;
            for (size_t i = from; i < to; ++i) {
                sum += double(v[i]) * v[i];
                if (v[i - 1] < 0 && v[i] >= 0) {
                    end = double(i) - v[i] / (v[i] - v[i - 1]);
                    if (waves++ < 0) start = end;
                }
            }
            const double hz = waves * rate / (end - start), level = std::sqrt(sum / double(to - from));
            if (firstHz == 0) firstHz = hz, firstLevel = level;
            worstHz = std::max(worstHz, std::abs(1200 * std::log2(hz / firstHz)));
            worstLevel = std::max(worstLevel, std::abs(20 * std::log10(level / firstLevel)));
            const auto heard = double(std::find_if(v.begin(), v.end(), [&](float x) { return std::abs(x) > .05 * level; }) - v.begin());
            const double ms = 1000 * (heard - a->getLatencySamples()) / rate;
            early = std::min(early, ms), late = std::max(late, ms);
        }
    }
    std::printf("  %.3f Hz; pitch within %.3f cents, level within %.4f dB; a note is heard after %.2f to %.2f ms\n", firstHz, worstHz, worstLevel, early, late);
    CHECK(worstHz < .1 && worstLevel < .02 && firstLevel > .001 && early > 0 && late < 6);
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
            // K2000 Reborn asked for 25 % here, on its author's computer. One block in 1000 may be late: other programs run too.
            CHECK(percent <= 50 && late * 1000 <= blocks);
            if (factoryThere()) CHECK(after < percent * 50 / 2 || program == 2);  // finished voices sleep; 2 fades for 10 s
        }
}

namespace {

using k2::app::PanelEvent;

// The panel with a mouse, in the drawing's coordinates, whatever the size.
struct Mouse {
    explicit Mouse(Panel& p, bool natural = true) : panel(p) {
        if (natural) p.setSize(int(Panel::kWidth), int(Panel::kHeight));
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
    for (float scale : {.6f, 1.f, 1.7f}) {
        panel.setSize(int(Panel::kWidth * scale), int(Panel::kHeight * scale));
        Mouse m(panel, false);
        for (const auto& b : k2::kButtons) {
            m.down(middle(b.name));
            CHECK(m.take() == (Sent{{0, int(b.code), 1}}));
            m.up();
            CHECK(m.take() == (Sent{{0, int(b.code), 0}}));
        }
    }
    for (const auto& a : Panel::items()) CHECK(juce::Rectangle<float>(0, 0, Panel::kWidth, Panel::kHeight).contains(a.area()));
    for (const auto& a : Panel::items())
        for (const auto& b : Panel::items())
            CHECK(&a == &b || !a.area().intersects(b.area()) || (a.where != b.where && a.where != PanelItem::Always && b.where != PanelItem::Always));
}

TEST(app_panel_wheel) {  // its dimple goes round with it
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const auto centre = Panel::wheel().getCentre();
    const auto there = [&](float angle) {  // the shade across the dimple
        const auto image = painted(panel);
        const auto c = centre.getPointOnCircumference(38.4f, angle).toInt();
        return brightness(image, {c.x - 5, c.y + 6, 10, 5}) - brightness(image, {c.x - 5, c.y - 11, 10, 5});
    };
    const float start = 1.427f, pi = juce::MathConstants<float>::pi, before = there(start), opposite = there(start + pi);
    CHECK(std::abs(before - opposite) > .2f);
    const auto half = [&] {
        m.down(centre.getPointOnCircumference(30, 1));
        for (int i = 1; i <= 4; ++i) m.drag(centre.getPointOnCircumference(30, 1 + float(i) * pi / 4));
        m.up();
    };
    half();
    std::printf("  dimple %.3f, opposite %.3f; half a turn on %.3f, %.3f\n", before, opposite, there(start), there(start + pi));
    CHECK(std::abs(there(start + pi) - before) < .05f && std::abs(there(start) - before) > .2f);
    half();
    CHECK(std::abs(there(start) - before) < .01f && std::abs(there(start + pi) - opposite) < .01f);
}

// The panel's own fonts, not whatever the system puts in their place, and every sign on the panel is in them.
TEST(app_lettering) {
    const juce::SharedResourcePointer<Lettering> letters;
    const juce::SharedResourcePointer<Art> art;
    for (const auto& font : {letters->regular(13), letters->bold(13), art->name(30), art->readout(20)}) {
        CHECK(font.getTypefaceName().startsWith("Sofia Sans"));
        for (juce::juce_wchar c : {juce::juce_wchar('A'), juce::juce_wchar('/'), juce::juce_wchar(0x2212)}) CHECK(font.getTypefacePtr()->getNominalGlyphForCodepoint(c).value_or(0) != 0);
    }
    CHECK(letters->bold(13).getTypefacePtr() != letters->regular(13).getTypefacePtr());
}

TEST(app_panel_pairs) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const auto look = [&](const char* id) {
        const auto r = juce::Rectangle<int>(20, 8).withCentre(middle(id).toInt());
        return brightness(painted(panel), r);
    };
    const float rest = look("soft2");
    for (const char* id : {"soft1", "soft2"}) {
        m.down(middle(id), true);
        CHECK(look("soft1") < rest - .02f && look("soft2") < rest - .02f && look("soft3") > rest - .02f);
        m.up();
        CHECK(m.take() == (Sent{{0, 0x28, 1}, {0, 0x28, 0}}));
        CHECK(look("soft1") > rest - .02f);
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
        {"volume", 63, .5f}, {"dataSlider", -31.5f, .25f}, {"modWheel", -71.3f, .5f}, {"modWheel", 500, 0}, {"controlPedal", -500, 1}, {"pressure", -58, .5f}, {"macro3", -80, .5f}};
    set(p, "volume", 1);
    int n = 0;
    for (const auto& d : drags) {
        for (const auto& i : Panel::items())
            if (!std::strcmp(i.id, d.id)) panel.show(i.where == PanelItem::Page ? Panel::Effects : Panel::Front);
        m.down(middle(d.id));
        m.drag(middle(d.id) + juce::Point<float>(5, d.by));
        CHECK(std::abs(get(p, d.id) - d.value) < .001f);
        CHECK(gestures.begun == ++n && gestures.ended == n - 1);
        m.up();
        CHECK(std::abs(get(p, d.id) - d.value) < .001f && gestures.ended == n);
        set(p, d.id, std::string(d.id) == "volume" ? 1.f : 0.f);
    }
    panel.show(Panel::Front);
    m.down(middle("pitchWheel"));
    m.drag(middle("pitchWheel") + juce::Point<float>(0, -77));
    CHECK(get(p, "pitchWheel") == 1);
    m.up();
    CHECK(get(p, "pitchWheel") == .5f);
    panel.show(Panel::Effects);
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
    panel.show(Panel::Front);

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
    const auto keys = Panel::frontKeys();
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
        const float white = keys.getWidth() / 36;
        const auto black = panel.keyArea(37);
        m.down(black.getCentre());  // the first black key, at half its length
        m.drag({keys.getX() + 1.5f * white, keys.getY() + keys.getHeight() * .8f});
        m.drag({keys.getX() + 1.6f * white, keys.getY() + keys.getHeight() * .9f});
        const auto sent = m.take();
        CHECK(sent.size() == 3 && sent[0][1] == 37 && std::abs(sent[0][2] - 64) < 2 && sent[1] == (std::array<int, 3>{2, 37, 0}) && sent[2][1] == 38);
        panel.post = [&](const PanelEvent& e) { end.push_back({int(e.kind), int(e.code), int(e.value)}); };
    }
    CHECK(end == (Sent{{2, 38, 0}}));  // the panel closed with a key down
    Panel panel(p);
    Mouse m(panel);
    const auto key = juce::Point<float>(keys.getX() + 8, keys.getBottom() - 14);
    m.down(key);
    m.drag(key.translated(0, 6));
    CHECK(get(p, "pressure") == 0);  // a hand that is not quite still
    m.drag(key.translated(0, 48));
    CHECK(std::abs(get(p, "pressure") - .5f) < .01f);
    m.drag(key.translated(50, 200));  // on to the next key, still pressed
    CHECK(get(p, "pressure") == 1);
    m.up();
    CHECK(get(p, "pressure") == 0);
    CHECK(m.take() == (Sent{{2, 36, 120}, {2, 36, 0}, {2, 38, 127}, {2, 38, 0}}));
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
    const auto key = juce::Point<float>(Panel::frontKeys().getX() + 2, Panel::frontKeys().getBottom() - 60);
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
    panel.show(Panel::Setup);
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

juce::Image keep(juce::Component& panel, const juce::String& name) {  // for the eye: build-app/panels
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
    dir.createDirectory();
    const auto image = panel.createComponentSnapshot(panel.getLocalBounds(), false, 2);
    const auto file = dir.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream out(file);
    CHECK(juce::PNGImageFormat().writeImageToStream(image, out));
    return image;
}

TEST(app_panel_says_unofficial) {  // the product's name, and whose it is not; the panel is drawn without ROMs too
    Folder f(false);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK_EQ(p.getName(), juce::String("KURZWEIL K2000"));
    Panel panel(p);
    keep(panel, "without-roms");
    panel.show(Panel::Setup);
    keep(panel, "setup-without-roms");
    CHECK(juce::String(Panel::disclaimer()).contains("Unofficial"));
}

TEST(app_panel_like_the_design) {  // in the design picture's state, for tools/gui/compare.py; and at other sizes, for the eye
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    set(p, "volume", .365f);
    set(p, "dataSlider", 1);
    Panel panel(p);
    for (int i = 0; i < 60; ++i) play(p, 1), panel.timerCallback();
    for (int percent : {50, 75, 100, 200}) {
        panel.setSize(int(Panel::kWidth) * percent / 100, juce::roundToInt(float(Panel::kHeight) * float(percent) / 100));
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
        dir.createDirectory();
        const auto file = dir.getChildFile("front-" + juce::String(percent) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        CHECK(juce::PNGImageFormat().writeImageToStream(painted(panel), out));
    }
    panel.setSize(int(Panel::kWidth), int(Panel::kHeight));
    Mouse m(panel);
    set(p, "modWheel", .3f);
    m.down(panel.keyArea(60).getCentre());
    keep(panel, "front-key");
    m.up();
    for (const char* id : {"tabVast", "tabMod", "tabFx", "browse", "gear"}) {
        m.down(middle(id));
        m.up();
        for (int i = 0; i < 300; ++i) play(p, 1), panel.timerCallback();
        keep(panel, juce::String("shown-") + id);
    }
}

TEST(app_rom_folder) {  // nothing is taken for a ROM that it isn't: another OS, a broken .zip, a text
    Folder f(false);
    const auto dir = f.dir.getChildFile("roms");
    CHECK(dir.createDirectory().wasOk());
    CHECK(RomFolder::scan(dir).found.empty() && RomFolder::scan(dir.getChildFile("none")).found.empty());
    std::vector<uint8_t> image(0x100000);
    image[1] = 2, image[6] = 4;  // stack and start
    juce::MemoryBlock halves[2];
    for (size_t i = 0; i < image.size(); ++i) halves[i & 1].append(&image[i], 1);
    juce::ZipFile::Builder zip;
    zip.addEntry(std::make_unique<juce::MemoryInputStream>(halves[0], false), 9, "K2000/HI.BIN", juce::Time());
    zip.addEntry(std::make_unique<juce::MemoryInputStream>(halves[1], false), 9, "K2000/LO.BIN", juce::Time());
    {
        juce::FileOutputStream out(dir.getChildFile("k2000 other.zip"));
        CHECK(zip.writeToStream(out, nullptr));
    }
    CHECK(dir.getChildFile("broken.zip").replaceWithText("PK nonsense") && dir.getChildFile("notes.txt").replaceWithText("not a ROM"));
    CHECK(RomFolder::scan(dir).found.empty());
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    juce::String err;
    CHECK(!p.importRoms({dir}, err) && err.contains("v3.87C") && !started(p));
}

namespace {
int wrongPixels(K2Processor& p, Panel& panel, bool dark) {
    panel.setSize(int(2 * Panel::kWidth), int(2 * Panel::kHeight));
    const auto image = painted(panel);
    int wrong = 0;
    p.withEngine([&](k2::app::Engine& e) {
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 240; ++x) {
                const auto d = Panel::display();
                const auto c = image.getPixelAt(int(2 * (d.getX() + (float(x) + .5f) * d.getWidth() / 240)), int(2 * (d.getY() + (float(y) + .5f) * d.getHeight() / 64)));
                wrong += (dark ? c.getGreen() > 125 : c.getGreen() < 115) != e.machine().lcd.pixel(x, y);
            }
    });
    return wrong;
}
bool click(juce::Component& page, const char* text) {
    for (auto* c : page.getChildren())
        if (auto* b = dynamic_cast<juce::TextButton*>(c); b && b->getButtonText() == text) return b->onClick(), true;
    return false;
}
}  // namespace

TEST(app_panel_screen) {  // every one of the 15360 pixels is the K2000's, in both looks, and the look is remembered
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    {
        Panel panel(p);  // before any sound was asked for
        CHECK_EQ(wrongPixels(p, panel, false), 0);
        float level[2];
        for (int i : {0, 1}) {
            p.withEngine([&](k2::app::Engine& e) { for (int b : {0xB1, 0x00, i ? 0x60 : 0x20}) e.machine().scanner.fromOs(uint8_t(b)); });
            play(p, 10);
            panel.timerCallback();
            level[i] = brightness(painted(panel), (Panel::display() * 2).toNearestInt());
        }
        CHECK(std::abs(level[0] - level[1]) > .003f);  // the contrast
        CHECK(click(panel.settingsPage(), "Dark"));
        panel.timerCallback();
        CHECK_EQ(wrongPixels(p, panel, true), 0);
        for (int percent : {60, 100, 150, 200}) {
            panel.setSize(int(Panel::kWidth) * percent / 100, int(Panel::kHeight) * percent / 100);
            painted(panel);
        }
    }
    Panel again(p);
    CHECK_EQ(wrongPixels(p, again, true), 0);
    Mouse m(again);
    m.down(middle("contrast"));  // the sign beside the display
    m.up();
    CHECK_EQ(wrongPixels(p, again, false), 0);
    CHECK(click(again.settingsPage(), "+18 dB") && get(p, "boost") == 1);
}

TEST(app_thunder) {  // 129 PressForThunder! of v3.87C: the panel's pressure brings the rumble
    if (!need(Factory, "3.87C")) return;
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
    const auto led = [&](const char* id) { return painted(panel).getPixelAt(int(middle(id).x), int(middle(id).y)).getGreen(); };
    panel.timerCallback();
    CHECK(led("setup") > 180 && led("program") < 100);
}

TEST(app_without_a_sound_card) {  // the app says why the K2000 is off, and stops saying so once there is an output
    Folder f(false);
    K2Processor app(true), plugin(false);
    CHECK(!app.message().contains("sound output"));
    juce::Thread::sleep(2100);
    CHECK(app.message().contains("sound output") && !plugin.message().contains("sound output"));
    app.prepareToPlay(48000, 480);
    CHECK(!app.message().contains("sound output"));
}

TEST(app_panel_messages) {
    Folder f(false);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    panel.setSize(int(Panel::kWidth), int(Panel::kHeight));
    const auto image = painted(panel);
    const auto d = Panel::display().toNearestInt();
    bool text = false;
    const float paper = image.getPixelAt(d.getX() + 1, d.getY() + 1).getBrightness();
    for (int x = d.getX(); x < d.getRight(); ++x)
        for (int y = d.getY(); y < d.getBottom(); ++y) text = text || image.getPixelAt(x, y).getBrightness() < paper - .3f;
    CHECK(text && p.message().contains("ROM"));
    Mouse m(panel);
    juce::String err;
    CHECK(p.drives().insertFiles({write(f, "x.krz", {1})}, err));
    const struct { const char* id; Panel::Tab tab; juce::Component* page; } tabs[] = {
        {"tabVast", Panel::Vast, &panel.vastPage()}, {"tabMod", Panel::Vast, &panel.vastPage()}, {"tabFx", Panel::Effects, &panel.effectsPage()}, {"browse", Panel::Browser, &panel.browserPage()},
        {"gear", Panel::Setup, &panel.settingsPage()}};
    for (const auto& t : tabs) {
        m.down(middle(t.id));
        CHECK(panel.shownTab() != t.tab || t.tab == Panel::Vast);  // when it is let go
        m.up();
        CHECK(panel.shownTab() == t.tab && t.page->isVisible());
        for (const auto& other : tabs) CHECK(other.tab == t.tab || !other.page->isVisible());
        if (t.tab == Panel::Vast) CHECK(Panel::isModulation(panel.vastPage().shownSection()) == !std::strcmp(t.id, "tabMod"));
    }
    m.down(middle("back"));
    m.up();
    CHECK(panel.shownTab() == Panel::Front && !panel.settingsPage().isVisible() && m.take().empty());
    const struct { const char *tab, *mode; } modes[] = {{"tabProgram", "program"}, {"tabMidi", "midi"}, {"tabSeq", "song"}, {"tabDisk", "disk"}, {"tabGlobal", "master"}};
    for (const auto& t : modes) {  // to the front, and the K2000 into that mode
        panel.show(Panel::Effects);
        m.down(middle(t.tab));
        m.up();
        int code = -1;
        for (const auto& b : k2::kButtons)
            if (!std::strcmp(b.name, t.mode)) code = int(b.code);
        CHECK(panel.shownTab() == Panel::Front && m.take() == (Sent{{0, code, 1}, {0, code, 0}}));
    }
}

TEST(app_panel_window_buttons) {  // in a host: minimise leaves the title bar, maximise goes to the screen's size and back
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    panel.setSize(887, 444);
    Mouse m(panel, false);
    const auto press = [&](const char* id) { m.down(middle(id)); m.up(); };
    press("minimise");
    CHECK(panel.folded() && panel.getWidth() == 887 && panel.getHeight() == 29);
    press("minimise");
    CHECK(!panel.folded() && panel.getWidth() == 887 && std::abs(panel.getHeight() - 444) <= 1);
    press("minimise");
    press("tabFx");  // below the window now
    press("browse");  // a page opens the window again
    CHECK(!panel.folded() && panel.shownTab() == Panel::Browser);
    press("maximise");
    const int large = panel.getWidth();
    press("maximise");
    CHECK(large > 887 && panel.getWidth() == 887);
    CHECK(m.take().empty());
}

TEST(app_panel_remembers_its_size) {
    Folder f(false);
    K2Processor p(false);
    { Panel(p).setSize(960, 480); }
    Panel again(p);
    CHECK(again.getWidth() == 960 && again.getHeight() == 480);
}

namespace {

// Plays and lets the window work until it is done or some 20 s of the machine's time are over.
bool works(K2Processor& p, Panel& panel, const std::function<bool()>& done, int blocks = 2000) {
    for (int i = 0; i < blocks; ++i) {
        if (done()) return true;
        play(p, 1);
        panel.timerCallback();
    }
    if (!done()) std::printf("  programs %d, selected %d, %s\n%s", int(panel.librarian().programs().size()), panel.librarian().selected(), panel.librarian().trouble().toRawUTF8(), screen(p).c_str());
    return done();
}
bool loaded(K2Processor& p, Panel& panel, int id) {
    auto& l = panel.librarian();
    return works(p, panel, [&] { return l.selected() == id && l.program() && l.program()->id() == id && l.idle(); });
}
kv::prog::Ptr inMachine(K2Processor& p, Panel& panel, int id) {  // read anew
    panel.librarian().reset();
    panel.librarian().select(id);
    return loaded(p, panel, id) ? panel.librarian().program() : nullptr;
}

}  // namespace

// The browser is filled by itself, shows what is in the K2000, and a click there selects the program.
TEST(app_browser) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    auto& l = panel.librarian();
    panel.show(Panel::Browser);
    CHECK(works(p, panel, [&] { return l.programs().size() >= 199 && l.idle(); }));
    CHECK_EQ(l.selected(), 1);
    auto& page = panel.browserPage();
    page.choose(-1);
    CHECK_EQ(page.shown().size(), l.programs().size());
    keep(panel, "browser");
    page.choose(1);
    CHECK(page.shown().size() == 100 && page.shown()[0] == 100);
    page.choose(-1);
    page.search().setText(l.nameOf(84), true);
    CHECK(page.shown().size() >= 1 && std::count(page.shown().begin(), page.shown().end(), 84) == 1);
    l.select(84);
    CHECK(loaded(p, panel, 84) && std::atoi(chosen(p).c_str()) == 84);
    CHECK(juce::String(chosen(p)).contains(l.nameOf(84)));
    l.step(1);
    CHECK(loaded(p, panel, 85) && std::atoi(chosen(p).c_str()) == 85);
    // Chosen on the K2000 itself: the window follows.
    press(p, Button::Digit9);
    press(p, Button::Enter);
    CHECK(loaded(p, panel, 9));
    // Saved as, renamed, deleted.
    const int id = l.freeId();
    CHECK(id == 200);
    l.saveAs(id, "My Copy");
    CHECK(loaded(p, panel, id) && l.nameOf(id) == "My Copy" && l.programs().at(id).ram);
    l.rename("Other Name");
    CHECK(works(p, panel, [&] { return l.idle() && l.nameOf(id) == "Other Name"; }));
    CHECK(works(p, panel, [&] { return juce::String(chosen(p)).contains("Other Name"); }, 300));
    const auto file = f.dir.getChildFile("export.krz");
    CHECK(l.exportProgram(file).isEmpty() && file.getSize() > 100);
    l.remove(id);
    CHECK(works(p, panel, [&] { return l.idle() && !l.programs().count(id); }));
    CHECK(l.importFile(file).isEmpty());
    CHECK(works(p, panel, [&] { return l.idle() && l.programs().count(id) == 1; }) && l.nameOf(id) == "Other Name");
    CHECK(l.importFile(write(f, "no.krz", {1, 2, 3})).isNotEmpty());
    l.create();
    CHECK(loaded(p, panel, id + 1));
    play(p, 50);
    CHECK(loudest(play(p, 50, {{0, note(true)}})) > .003f);
}

// Every setting of the VAST page changes the program in the K2000, and is heard.
TEST(app_vast_editor) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    auto& l = panel.librarian();
    l.select(200);  // none there: a new one
    CHECK(works(p, panel, [&] { return l.programs().size() >= 199 && l.idle(); }));
    l.create();
    CHECK(loaded(p, panel, 200));
    panel.show(Panel::Vast);
    auto& page = panel.vastPage();
    namespace prog = kv::prog;
    const auto turn = [&](const juce::String& key, int value) {
        auto* cell = page.grid().find(key);
        CHECK(cell);
        if (!cell) std::printf("  no %s\n", key.toRawUTF8());
        else cell->setting().change(value);
        CHECK(works(p, panel, [&] { return l.idle(); }));
    };
    // Each page of each section shows something, and a value set there is the one the K2000 has afterwards.
    int fields = 0;
    for (const char* section : {"Pitch", "F1", "F2", "F3", "F4", "Output", "Keymap", "Layer", "Amp Env", "Env 2", "Env 3", "LFOs", "ASRs", "FUNs", "Program"}) {
        page.open(section);
        CHECK(page.grid().count() > 0);
        fields += page.grid().count();
        keep(panel, "vast " + juce::String(section).toLowerCase());
    }
    std::printf("  %d settings\n", fields);
    // LFO2 is the layer's; with Globals on there is one for all layers in its place.
    const auto shape = [&](int layer) {
        for (const auto& m : prog::modulators(layer == prog::Global))
            if (m.tag == prog::LFO2) return prog::get(*l.program(), layer, m.fields[0]);
        return -1;
    };
    page.open("LFOs");
    turn("LFO2.shape", 3);
    CHECK(shape(0) == 3 && !prog::hasSeg(*l.program(), prog::Global, prog::LFO2));
    page.open("Program");
    turn("common.globals", 1);
    page.open("LFOs");
    turn("GLFO2.shape", 5);
    CHECK(shape(0) == 3 && shape(prog::Global) == 5);
    page.open("F1");
    const auto pitch = [&] {  // of the note
        play(p, 60, {{0, note(false)}});
        const auto x = play(p, 50, {{0, note(true)}});
        std::vector<float> left;
        for (size_t b = 10; b < 50; ++b) left.insert(left.end(), x.begin() + std::ptrdiff_t(b * 960), x.begin() + std::ptrdiff_t(b * 960 + 480));
        int best = 0;
        double most = 0;
        for (int lag = 60; lag < 800; ++lag) {
            double sum = 0;
            for (size_t i = 0; i + size_t(lag) < left.size(); ++i) sum += double(left[i]) * double(left[i + size_t(lag)]);
            if (sum > most * 1.02) most = sum, best = lag;
        }
        return best;
    };
    const int before = pitch();
    const auto keys = page.grid().find("f1.coarse");
    CHECK(keys);
    if (keys) {
        turn("f1.coarse", keys->setting().value + 12);
        const int after = pitch();
        std::printf("  period %d, an octave up %d\n", before, after);
        CHECK(before > 0 && std::abs(double(before) / after - 2) < .03);
    }
    CHECK(l.canUndo());
    l.undo();
    CHECK(works(p, panel, [&] { return l.idle(); }) && std::abs(pitch() - before) <= 1);
    l.redo();
    CHECK(works(p, panel, [&] { return l.idle(); }));
    const auto expected = l.program();
    // Algorithm, function, layers.
    page.algorithm().onBlock(1);
    const auto all = prog::blocks(*l.program(), 0);
    CHECK(!all.empty());
    page.algorithm().onFunction(all[0].block, all[0].choices.back());
    CHECK(works(p, panel, [&] { return l.idle(); }));
    CHECK_EQ(prog::blocks(*l.program(), 0)[0].code, all[0].choices.back());
    l.edit(prog::duplicateLayer(l.program(), 0));
    l.edit(prog::addLayer(l.program()));
    CHECK(works(p, panel, [&] { return l.idle(); }));
    page.showLayer(2);
    CHECK(page.layer() == 2 && l.program()->layers() == 3);
    keep(panel, "vast three layers");
    l.edit(prog::deleteLayer(l.program(), 2));
    CHECK(works(p, panel, [&] { return l.idle(); }));
    page.refresh();
    CHECK_EQ(page.layer(), 1);
    page.open("Amp Env");
    turn("env." + juce::String(prog::ampModeField().id), 0);
    const auto from = page.envelope().point(0), to = from.translated(30, 10);
    const auto now = juce::Time::getCurrentTime();
    const auto event = [&](juce::Point<float> at) { return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &page.envelope(), &page.envelope(), now, from, now, 1, false); };
    const int time = prog::get(*l.program(), 1, prog::envelope(prog::AMPENV).points[0].time);
    page.envelope().mouseDown(event(from));
    page.envelope().mouseDrag(event(to));
    CHECK(prog::get(*l.program(), 1, prog::envelope(prog::AMPENV).points[0].time) > time);
    CHECK(works(p, panel, [&] { return l.idle(); }));
    keep(panel, "vast drawn envelope");
    const auto mine = l.program();
    const auto there = inMachine(p, panel, 200);
    // The OS leaves out what nothing uses: the second LFO, ASR and FUNs that Globals switches from the layers to the program.
    const auto kept = [](const kv::prog::Ptr& x) {
        std::vector<kv::Segment> v;
        bool head = true;
        for (const auto& s : x->segments) {
            head = head && s.tag != prog::LYR;
            if (s.tag == prog::LFO2 ? head : s.tag != prog::ASR2 && s.tag != prog::FUN2 && s.tag != prog::FUN4) v.push_back(s);
        }
        return v;
    };
    CHECK(there && kept(there) == kept(mine));
    // In the project, like everything in the memory.
    K2Processor q(false);
    load(q, stateOf(p));
    q.prepareToPlay(44100, 512);
    Panel other(q);
    const auto again = inMachine(q, other, 200);
    CHECK(again && there && again->segments == there->segments);
}

TEST(app_effects_editor) {  // the effect of the program: which, how much, its type and its settings
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    auto& l = panel.librarian();
    CHECK(loaded(p, panel, 1));
    panel.show(Panel::Effects);
    auto& page = panel.effectsPage();
    CHECK(page.program().count() > 3);
    auto* wet = page.program().find("effect.wetDry");
    CHECK(wet);
    if (wet) wet->setting().change(37);
    CHECK(works(p, panel, [&] { return l.idle(); }));
    const auto before = kv::prog::effectID(l.effectStored());
    l.createEffect();  // one of the user's own, and this program has it
    CHECK(works(p, panel, [&] { return l.idle() && l.effect() && l.effect()->id() >= 200; }));
    std::printf("  effect %d, now %d\n", before, kv::prog::effectID(l.effectStored()));
    CHECK(page.effect().count() > 0);
    if (l.effect()) {
        l.editEffect(kv::effect::setType(l.effect(), 4));
        CHECK(works(p, panel, [&] { return l.idle(); }));
        const auto field = kv::effect::fields(4)[0];
        auto* cell = page.effect().find("e4." + juce::String(field.index));
        CHECK(cell);
        if (cell) cell->setting().change(kv::effect::maximum(field) / 2);
        CHECK(works(p, panel, [&] { return l.idle(); }));
        const auto set = l.effect();
        const auto mine = l.program();
        const auto there = inMachine(p, panel, 1);
        CHECK(there && there->segments == mine->segments);
        CHECK(works(p, panel, [&] { return l.idle() && l.effect(); }) && l.effect()->data == set->data);
    }
    keep(panel, "effects page");
}

TEST(app_macros) {  // automation reaches the K2000 as MIDI 22 to 29, a source for every modulation
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    auto& l = panel.librarian();
    CHECK(works(p, panel, [&] { return l.programs().size() >= 199 && l.idle(); }));
    l.create();
    CHECK(loaded(p, panel, 200));
    namespace prog = kv::prog;
    auto next = l.program();
    for (const auto& x : prog::inputFields(1, "PCH")) {  // an oscillator has its pitch there
        if (x.id == "src1") next = prog::set(next, 0, x, vast::sourceNumber("MIDI24"));
        if (x.id == "depth") next = prog::set(next, 0, x, *x.parse("1200"));
    }
    l.edit(next);
    CHECK(works(p, panel, [&] { return l.idle(); }));
    const auto crossings = [&] {
        play(p, 60, {{0, note(false)}});
        const auto x = play(p, 60, {{0, note(true)}});
        int n = 0;
        float last = 0;
        for (size_t b = 20; b < 60; ++b)
            for (size_t i = 0; i < 480; ++i) {
                const float v = x[b * 960 + i];
                n += last < 0 && v >= 0;
                last = v;
            }
        return n;
    };
    const int low = crossings();
    set(p, "macro3", 1);
    const int high = crossings();
    std::printf("  %d, with macro 3 %d\n", low, high);
    CHECK(low > 10 && std::abs(double(high) / low - 2) < .12);
    set(p, "macro3", 0);
    CHECK(std::abs(crossings() - low) <= 2);
}

// A project of the versions before 2.0.0, and one of an OS that this version does not run: nothing in it is lost.
TEST(app_old_project) {
    if (noRoms()) return;
    Folder f;
    juce::MemoryBlock state;
    {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        state = stateOf(p);
    }
    for (const char* tag : {"K2000Unofficial", "K2000Reborn"})
        for (const char* os : {kNew, "1.0C"}) {
            auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
            xml->setTagName(tag);
            xml->deleteAllChildElementsWithTagName("DISKS");
            auto* parameters = xml->getChildByName("PARAMETERS");
            for (auto* e : parameters->getChildIterator())
                if (e->getStringAttribute("id") == "volume") e->setAttribute("value", 1.0);
            parameters->removeChildElement(parameters->getChildByAttribute("id", "boost"), true);  // came later
            xml->getChildByName("MEMORY")->setAttribute("os", os);
            juce::MemoryBlock old;
            juce::AudioProcessor::copyXmlToBinary(*xml, old);
            K2Processor p(false);
            load(p, old);
            p.prepareToPlay(48000, 480);
            play(p, 50);
            CHECK(p.os() == kNew && get(p, "volume") == 1 && get(p, "boost") == 0);
            if (juce::String(os) == kNew) CHECK(p.message().isEmpty() && std::atoi(chosen(p).c_str()) == 84);
            else CHECK(p.message().contains("OS 1.0C") && p.message().contains("stays in the project") && memoryIn(stateOf(p)) == memoryIn(old));
        }
}

// Every setup ROM is a choice with a memory of its own, in the standalone app and in a project.
TEST(app_setup_roms) {
    const juce::File roms(K2_ROM_DIR);
    for (const char* name : {"eng387_hi", "su_hi", "su6_hi", "su6_lo", "su1_hi", "su1_lo", "suvx_hi", "suvx_lo"})
        if (!roms.getChildFile(juce::String(name) + ".bin").existsAsFile()) {
            BLOCKED("all setup ROMs");
            return;
        }
    Folder f(false);
    roms.copyDirectoryTo(f.dir.getChildFile("ROMs"));
    const bool silent = !factoryThere();  // without the sample ROMs it starts on an Init program, which sounds, and says why
    const auto number = [](K2Processor& p) { return std::atoi(chosen(p).c_str()); };
    const std::pair<const char*, const char*> first[] = {{"3.87C-1.0", "3rd World Order"}, {"3.87C-VX", "Acoustic Piano"}, {"3.87C-6.0", "Acoustic Piano"}, {"3.87C-1.2TS", "3rd World Order"}};
    for (bool standalone : {true, false}) {
        juce::MemoryBlock project;
        {
            K2Processor p(standalone);
            p.prepareToPlay(48000, 480);
            CHECK(waitUntil([&] { return started(p); }, 60000) && p.os() == "3.87C-1.2TS");  // the default; until then no other can be chosen
            int n = 10;
            for (const auto& [os, name] : first) {
                p.setOs(os);
                CHECK(waitUntil([&] { return p.os() == os; }, 300000) && p.message().contains("sample ROMs are missing") == silent);
                CHECK(p.factoryNames().size() >= 199);
                if (silent) {
                    CHECK(chosen(p).find("Init Saw") != std::string::npos && loudest(play(p, 50, {{0, note(true)}})) > .003f);
                    play(p, 100, {{0, note(false)}, {1, juce::MidiMessage::controllerEvent(1, 0, 0)}, {1, juce::MidiMessage::controllerEvent(1, 32, 0)}, {1, juce::MidiMessage::programChange(1, 1)}});
                }
                CHECK(chosen(p).find(name) != std::string::npos);
                if (juce::String(os) == "3.87C-1.2TS" && !standalone) {
                    Panel panel(p);
                    panel.setSize(int(Panel::kWidth), int(Panel::kHeight));
                    panel.timerCallback();
                    keep(panel, "factory");
                    panel.show(Panel::Browser);
                    CHECK(works(p, panel, [&] { return panel.librarian().programs().size() >= 199 && panel.librarian().idle(); }));
                    CHECK(panel.librarian().nameOf(98).isNotEmpty());
                    keep(panel, "factory-browser");
                }
                play(p, 150, {{0, juce::MidiMessage::programChange(1, n++)}});
            }
            project = stateOf(p);
        }
        K2Processor q(standalone);
        if (!standalone) load(q, project);
        q.prepareToPlay(48000, 480);
        CHECK(q.os() == "3.87C-1.2TS" && number(q) == 13);
        for (int i : {2, 1, 0}) {
            q.setOs(first[i].first);
            CHECK_EQ(number(q), 10 + i);
        }
    }
}

TEST(app_roms_come_and_go) {  // while it runs: nothing is lost
    if (noRoms()) return;
    Folder f;
    const auto store = f.dir.getChildFile("ROMs"), away = f.dir.getChildFile("away");
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    const auto number = [&] { return std::atoi(chosen(p).c_str()); };
    CHECK(store.moveFileTo(away));
    p.timerCallback();
    CHECK(p.os() == kNew && number() == 84);
    p.restartMachine();
    CHECK(p.os() == kNew && number() == 84 && p.message().contains("not there any more"));
    p.eraseMemory();
    CHECK(p.os() == kNew && number() == 84);
    CHECK(away.moveFileTo(store));
    p.restartMachine();
    CHECK(p.os() == kNew && number() == 84 && p.message().isEmpty());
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
                const float x = float(dice(1774)), y = float(dice(887));  // the size of the panel's drawing
                const juce::Point<float> at{x, y};
                bool menu = false;  // these open a window
                for (const auto& item : Panel::items())
                    for (const char* id : {"save", "load", "close", "drives"}) menu = menu || (!std::strcmp(item.id, id) && item.area().expanded(10).contains(at));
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
        if (p.hasOs("3.87C-1.2TS")) {  // another setup ROM, another memory
            p.setOs(kNoSetup);
            CHECK(waitUntil([&] { return p.os() == kNoSetup; }, 60000) && samplesIn(stateOf(p)).isEmpty());
            p.setOs(kNew);
        }
        CHECK(std::abs(sound(p) / before - 1) < .02f);
    }
    CHECK_EQ(f.dir.getChildFile(nv("samples")).getSize() / 2, 40002);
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
    const auto kept = f.dir.getChildFile(nv("samples"));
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
