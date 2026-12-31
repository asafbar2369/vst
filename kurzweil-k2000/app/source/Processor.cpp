#include "Processor.h"

#include <algorithm>
#include <cstring>

#include "Panel.h"
#include "RomFolder.h"
#include "app/rom_id.h"

namespace {

using Bytes = std::vector<uint8_t>;

Bytes load(const juce::File& file) {
    juce::MemoryBlock data;
    if (!file.existsAsFile() || !file.loadFileAsData(data)) return {};
    const auto* p = static_cast<const uint8_t*>(data.getData());
    return {p, p + data.getSize()};
}

bool save(const juce::File& file, const Bytes& data) {  // whole or not at all
    juce::TemporaryFile temporary(file);
    return file.getParentDirectory().createDirectory().wasOk() && temporary.getFile().replaceWithData(data.data(), data.size()) &&
           temporary.overwriteTargetFileWithTemporary();
}

juce::StringArray missingFor(const std::map<juce::String, Bytes>& found, const juce::String& os) {
    juce::StringArray missing;
    for (const char* name : k2::app::kRomNames)
        if (k2::app::romNeeded(name, os.toStdString()) && !found.count(name)) missing.add(name);
    return missing;
}

bool hasEngine(const std::map<juce::String, Bytes>& found) { return found.count("eng387_hi") && found.count("eng387_lo"); }

bool goodRam(const Bytes& ram) { return ram.size() == 0x42000 || ram.size() == 0x102000; }  // without and with the P/RAM option

juce::String pack(const void* data, size_t size, int level) {
    juce::MemoryOutputStream packed;
    juce::GZIPCompressorOutputStream(packed, level).write(data, size);
    return juce::Base64::toBase64(packed.getData(), packed.getDataSize());
}

juce::MemoryBlock unpack(const juce::String& text, size_t most) {  // empty when damaged; more than most is cut one byte later
    juce::MemoryOutputStream packed;
    juce::MemoryBlock data;
    if (!juce::Base64::convertFromBase64(packed, text)) return data;
    juce::MemoryInputStream in(packed.getData(), packed.getDataSize(), false);
    juce::GZIPDecompressorInputStream(in).readIntoMemoryBlock(data, int(most + 1));
    return data;
}

std::vector<int16_t> toSamples(const void* data, size_t bytes) {
    std::vector<int16_t> v(bytes / 2);
    if (!v.empty()) std::memcpy(v.data(), data, v.size() * 2);
    return v;
}
constexpr size_t kMostSamples = k2::Machine::kSampleWords * 2;  // bytes

juce::File settingsFolder() {
    const auto other = juce::SystemStats::getEnvironmentVariable("K2_SETTINGS_DIR", {});  // for the checks
    if (other.isNotEmpty()) return juce::File(other);
    auto folder = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    folder = folder.getChildFile("Application Support");  // JUCE gives ~/Library
#endif
    return folder.getChildFile("KURZWEIL K2000");
}

juce::PropertiesFile::Options settingsOptions() {
    juce::PropertiesFile::Options o;
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    o.millisecondsBeforeSaving = 0;
    return o;
}

constexpr const char* kControlIds[] = {"pitchWheel", "modWheel", "dataSlider", "pressure", "controlPedal", "footSwitch1", "footSwitch2"};
static_assert(std::size(kControlIds) == size_t(k2::kControls));  // in the order of k2::Control

juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    const char* const names[] = {"Pitch Wheel", "Mod Wheel", "Data Slider", "Pressure", "Control Pedal", "Foot Switch 1", "Foot Switch 2"};
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    // Not full up at first: the loudest demo song peaks 3.4 dB over full scale there.
    l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("volume", 1), "Volume", 0.f, 1.f, .8f));
    for (size_t i = 0; i < std::size(kControlIds); ++i) {
        const juce::ParameterID id(kControlIds[i], 1);
        if (i < size_t(k2::Control::FootSwitch1))
            l.add(std::make_unique<juce::AudioParameterFloat>(id, names[i], 0.f, 1.f, i ? 0.f : .5f));
        else
            l.add(std::make_unique<juce::AudioParameterBool>(id, names[i], false));
    }
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("boost", 1), "Level Boost", juce::StringArray{"0 dB", "+6 dB", "+12 dB", "+18 dB"}, 1));
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("converters", 1), "Converters", juce::StringArray{"Ideal", "18 bit"}, 0));
    for (int i = 0; i < K2Processor::kMacros; ++i)
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("macro" + juce::String(i + 1), 1), "Macro " + juce::String(i + 1) + " (MIDI " + juce::String(K2Processor::kFirstMacro + i) + ")", 0.f, 1.f, 0.f));
    return l;
}

constexpr int kMidiBuffer = 1 << 17;  // bytes set aside, so that a block's MIDI needs no memory

}  // namespace

juce::AudioProcessor::BusesProperties K2Processor::buses() {
    auto b = BusesProperties().withOutput("Mix", juce::AudioChannelSet::stereo(), true);
    for (const char* name : {"A", "B", "C", "D"}) b = b.withOutput(name, juce::AudioChannelSet::stereo(), false);
    return b;
}

K2Processor::K2Processor(bool standalone)
    : AudioProcessor(buses()), standalone_(standalone), folder_(settingsFolder()),
      settings_(folder_.getChildFile("settings.xml"), settingsOptions()), params_(*this, nullptr, "PARAMETERS", layout()),
      window_("KURZWEIL K2000 " + juce::String::toHexString(folder_.hashCode64())), first_(standalone && window_.enter(0)),
      drives_([this](k2::Drive d) {
          const std::lock_guard<std::recursive_mutex> state(stateLock_);  // not while an engine is being exchanged
          const auto m = drives_.medium(d);  // before the callback lock: the drives may be reading a file
          const juce::ScopedLock callback(getCallbackLock());
          if (engine_) engine_->machine().insert(d, m);
      }) {
    wantedOs_ = standalone_ ? settings_.getValue("os") : juce::String();
    for (size_t i = 0; i < controls_.size(); ++i) controls_[i] = params_.getRawParameterValue(kControlIds[i]);
    for (size_t i = 0; i < macros_.size(); ++i) macros_[i] = params_.getRawParameterValue("macro" + juce::String(int(i) + 1)), macroSent_[i] = 0;
    volume_ = params_.getRawParameterValue("volume");
    boost_ = params_.getRawParameterValue("boost");
    converters_ = params_.getRawParameterValue("converters");
    in_.ensureSize(kMidiBuffer);
    out_.ensureSize(kMidiBuffer);
    startTimer(2000);
}

K2Processor::~K2Processor() {
    stopTimer();
    if (worker_.joinable()) worker_.join();
    saveMemory();
}

juce::String K2Processor::message() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    if (message_.isNotEmpty() || note_.isNotEmpty()) return message_.isNotEmpty() ? message_ : note_;
    if (standalone_ && !prepared_ && juce::Time::getMillisecondCounter() - made_ > 2000)
        return "No sound output is open, so the K2000 is off. Choose one with the gear, then Audio and MIDI.";
    if (const auto project = projectNote(); project.isNotEmpty()) return project;
    if (const auto disks = drives_.problem(); disks.isNotEmpty()) return disks;
    if (standalone_ && !first_) return "KURZWEIL K2000 is already open. Changes to the memory are not saved in this window.";
    if (engine_ && os_ != kNoSetup && missing_.contains("pcm1h"))
        return "The sample ROMs are missing: factory programs that play them are silent. The Init programs, 200 to 202, sound.";
    return {};
}

juce::File K2Processor::romStore() const { return folder_.getChildFile("ROMs"); }

// The user's own folder, the installer's for everybody, and one that was chosen in an older version.
juce::Array<juce::File> K2Processor::romFolders() {
    juce::Array<juce::File> all{romStore()};
    if (juce::SystemStats::getEnvironmentVariable("K2_SETTINGS_DIR", {}).isEmpty())
        all.addIfNotAlreadyThere(juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory).getChildFile("KURZWEIL K2000/ROMs"));
    if (const auto path = settings_.getValue("romFolder"); juce::File::isAbsolutePath(path)) all.addIfNotAlreadyThere(juce::File(path));
    return all;
}

juce::String K2Processor::romStamp() {  // changes when a file comes or goes
    juce::String s;
    for (const auto& folder : romFolders()) s << folder.getFullPathName() << folder.getLastModificationTime().toMilliseconds() << ";";
    return s;
}

bool K2Processor::importRoms(const juce::Array<juce::File>& from, juce::String& report) {
    const auto scan = RomFolder::scan(from);
    juce::StringArray names;
    for (const auto& [name, data] : scan.found) {
        if (!save(romStore().getChildFile(name + ".bin"), data)) {
            report = "Could not write to " + romStore().getFullPathName();
            return false;
        }
        names.add(name);
    }
    if (names.isEmpty()) {
        report = "No K2000 ROM was found there. Every file is recognised by its content, also inside .zip files; this emulator uses OS v3.87C.";
        return false;
    }
    report = "Stored for good, for every instance: " + names.joinIntoString(", ") + ".";
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    romsChanged();
    return true;
}

// More ROMs than at the start: they go in, and the machine starts again with them.
void K2Processor::romsChanged() {
    stamp_ = romStamp();
    if (working_) return;
    const auto before = missing_;
    const bool plain = os_ == kNoSetup;
    look(RomFolder::scan(romFolders()).found);
    if (!engine_) return start({});
    if (plain && preferredOs() != kNoSetup) {
        note_ = {};
        return setOs(preferredOs());
    }
    if (missing_ != before && there_.contains(os_)) {
        saveMemory();
        start(current(true));
    }
}

void K2Processor::look(const Found& found) {
    there_ = {};
    if (hasEngine(found))
        for (const char* os : kOsVersions)
            if (juce::String(os) != kNoSetup && (found.count(setupName(os) + "_hi") && found.count(setupName(os) + "_lo"))) there_.add(os);
    if (hasEngine(found)) there_.add(kNoSetup);
    missing_ = missingFor(found, there_.isEmpty() || there_[0] == kNoSetup ? juce::String("3.87C-1.2TS") : there_.contains(os_) && os_ != kNoSetup ? os_ : there_[0]);
}

juce::String K2Processor::setupName(const juce::String& os) {
    return os == "3.87C-VX" ? "suvx" : os == "3.87C-1.0" ? "su1" : os == "3.87C-6.0" ? "su6" : "su";
}

juce::StringArray K2Processor::missing() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    return missing_;
}

juce::String K2Processor::preferredOs() const { return there_.isEmpty() ? juce::String() : there_[0]; }  // in the order of kOsVersions

bool K2Processor::haveRoms(const juce::String& os) {
    reloadSettings();
    look(RomFolder::scan(romFolders()).found);
    if (there_.contains(os)) {
        if (!unread_) note_ = {};
        return true;
    }
    note_ = "The ROM files of OS " + os + " are not there any more.";
    return false;
}

juce::String K2Processor::projectNote() const {
    if (!engine_ || working_) return {};
    if (held_.count(os_)) return "The memory in this project is damaged. It stays in the project as it is; changes are not saved until you erase the memory.";
    if (wantedOs_ == os_ || !held_.count(wantedOs_)) return {};
    const bool known = juce::StringArray(kOsVersions, int(std::size(kOsVersions))).contains(wantedOs_);
    return "The memory in this project is from OS " + wantedOs_ + (known ? ", whose ROM files are not there" : ", which this emulator does not run") + ". It stays in the project as it is.";
}

void K2Processor::timerCallback() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    if (++ticks_ % 30 == 0) saveMemory();
    if (working_) return;
    reloadSettings();  // another instance may have brought ROMs
    if (const auto now = romStamp(); stamp_.isNotEmpty() && now != stamp_) romsChanged();
}

K2Processor::Memory K2Processor::current(bool withSamples) {
    Memory m;
    if (!engine_) return m;
    m.os = os_;
    const k2::Machine& machine = engine_->machine();
    constexpr size_t kPiece = k2::Machine::kPieceWords;
    // The audio thread waits at the callback lock, so nothing allocates inside it. Filled once, so that the pages are there.
    m.ram.resize(k2::Machine::kRamBytes);
    for (int attempt = 0; attempt < 3; ++attempt) {  // the audio goes on; if the OS wrote meanwhile, once more
        m.writes = machine.sampleWrites();
        m.samples.clear();
        std::vector<int16_t> piece(withSamples ? kPiece : 0);
        for (size_t i = 0; withSamples && i < k2::Machine::kPieces; ++i) {
            {
                const juce::ScopedLock lock(getCallbackLock());
                if (!machine.samplePiece(i, piece.data())) continue;
            }
            size_t end = kPiece;
            while (end && !piece[end - 1]) --end;
            if (!end) continue;
            m.samples.resize(i * kPiece);
            m.samples.insert(m.samples.end(), piece.begin(), piece.begin() + std::ptrdiff_t(end));
        }
        const juce::ScopedLock lock(getCallbackLock());
        engine_->copyRam(m.ram);
        if (machine.sampleWrites() == m.writes) break;
    }
    return m;
}

bool K2Processor::saveMemory() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    if (!first_ || unread_ || !engine_ || working_) return true;  // working: the memory of this engine is on its way out
    const bool fresh = engine_->machine().sampleWrites() != packedAt_;
    const Memory m = current(fresh);
    const auto ramFile = file("memory", os_), samplesFile = file("samples", os_);
    bool good = true;
    if (fresh) {  // before the memory: the OS drops what it finds without its samples
        const auto* p = reinterpret_cast<const uint8_t*>(m.samples.data());
        good = m.samples.size() <= 2 ? !samplesFile.exists() || samplesFile.deleteFile()  // the OS's own two words, of its test for RAM
                                     : save(samplesFile, {p, p + m.samples.size() * 2});
        if (good) packedAt_ = m.writes;
    }
    good = save(ramFile, m.ram) && good;
    const juce::String problem = "The memory could not be saved to " + ramFile.getFullPathName();
    if (!good) note_ = problem;
    else if (note_ == problem) note_ = {};
    return good;
}

juce::String K2Processor::os() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    return engine_ ? os_ : juce::String();
}

bool K2Processor::hasOs(const juce::String& os) {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    return there_.contains(os);
}

void K2Processor::setOs(const juce::String& os) {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    if (!engine_ || working_ || os == os_ || !haveRoms(os)) return;
    if (standalone_) {
        if (!saveMemory()) return;  // the message says why
        reloadSettings();
        settings_.setValue("os", os);
        note_ = {};
        unread_ = false;
    } else {
        if (!held_.count(os_)) held_[os_] = packed();
    }
    wantedOs_ = os;
    start({});
}

void K2Processor::restartMachine() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    if (!engine_ || working_) return;
    if (wantedOs_ != os_ && haveRoms(wantedOs_)) return setOs(wantedOs_);
    if (!haveRoms(os_)) return;
    saveMemory();
    start(current(true));
}

void K2Processor::eraseMemory() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    if (!engine_ || working_ || !haveRoms(os_)) return;
    held_.erase(os_);
    wantedOs_ = os_;
    note_ = {};
    unread_ = false;
    if (first_)
        for (const char* kind : {"memory", "samples"}) file(kind, os_).deleteFile();
    start({os_, factoryRam(os_), {}, 0});
}

K2Processor::Memory K2Processor::fromProject(const juce::String& os) {
    Memory m;
    const auto held = held_.find(os);
    if (held == held_.end()) return m;
    const auto ram = unpack(held->second.memory, 0x102000), samples = unpack(held->second.samples, kMostSamples);
    const auto* p = static_cast<const uint8_t*>(ram.getData());
    m.ram.assign(p, p + ram.getSize());
    if (!goodRam(m.ram) || (held->second.samples.isNotEmpty() && (samples.isEmpty() || samples.getSize() > kMostSamples))) return {};
    m.samples = toSamples(samples.getData(), samples.getSize());
    return m;
}

K2Processor::Memory K2Processor::fromFile(const juce::String& os) {
    Memory m;
    if (!standalone_) return m;
    const auto f = file("memory", os), s = file("samples", os);
    m.ram = load(f);
    const Bytes samples = load(s);
    unread_ = (m.ram.empty() && f.getSize() > 0) || (samples.empty() && s.getSize() > 0);
    if (unread_) {
        note_ = (m.ram.empty() ? f : s).getFullPathName() + " could not be read. Changes are not saved until you start the app again or erase the memory.";
        return {};
    }
    if (f.existsAsFile() && !goodRam(m.ram)) {
        const auto aside = [](const juce::File& x) { return x.getSiblingFile(x.getFileName() + ".old").getNonexistentSibling(); };
        const auto old = aside(f);
        unread_ = first_ && ((s.existsAsFile() && !s.moveFileTo(aside(s))) || !f.moveFileTo(old));  // the samples belong to it
        if (unread_) note_ = f.getFullPathName() + " could not be read. Changes are not saved until you start the app again or erase the memory.";
        else note_ = "The memory file was not usable. It is kept as " + (first_ ? old : f).getFileName();
        return {};
    }
    if (!m.ram.empty()) m.samples = toSamples(samples.data(), std::min(samples.size(), kMostSamples));
    return m;
}

K2Processor::Bytes K2Processor::factoryRam(const juce::String& os) {
    if (const auto made = factory_.find(os); made != factory_.end()) return made->second;
    const Bytes ram = load(file("factory", os));
    return goodRam(ram) ? ram : Bytes{};
}

void K2Processor::start(Memory memory) {
    if (working_) return;  // the worker starts it
    reloadSettings();
    stamp_ = romStamp();
    const auto found = RomFolder::scan(romFolders()).found;
    look(found);
    if (there_.isEmpty()) {
        message_ = "The K2000's engine ROMs (OS v3.87C) are not installed. Drop your ROM files or their .zip here: they are stored once, for every instance.";
        return;
    }
    const juce::String os = there_.contains(memory.os) ? memory.os : there_.contains(wantedOs_) ? wantedOs_ : preferredOs();
    if (!memory.ram.empty() && memory.os != os) return;  // its ROMs went in this moment; the engine goes on
    k2::Roms roms;
    for (const auto& [name, data] : found)
        if (auto* slot = k2::app::romSlot(roms, name.toStdString(), os == kNoSetup ? "3.87C-1.2TS" : os.toStdString())) *slot = data;
    if (os == kNoSetup) roms.setupHi.clear(), roms.setupLo.clear();
    k2::app::emptySockets(roms);
    bool ofProject = false, ofFile = false;
    if (memory.ram.empty()) {
        memory = fromProject(os);
        ofProject = !memory.ram.empty();
    }
    if (memory.ram.empty()) {
        memory = fromFile(os);
        ofFile = !memory.ram.empty();
    }
    if (memory.ram.empty()) memory.ram = factoryRam(os);
    if (memory.ram.empty()) {
        message_ = "First start: setting up the memory. This takes a few seconds.";
        working_ = true;
        if (worker_.get_id() == std::this_thread::get_id()) {
            next_.emplace(std::move(roms), os);
            return;
        }
        if (worker_.joinable()) worker_.join();
        worker_ = std::thread([this, roms = std::move(roms), os]() mutable { makeFactoryRam(std::move(roms), os); });
        return;
    }
    std::string err;
    auto fresh = k2::app::Engine::create(roms, memory.ram, memory.samples, err);
    if (!fresh) {
        message_ = juce::String(err);
        return;
    }
    // What the project or the file has need not be saved again until the OS writes.
    packed_ = ofProject ? held_[os].samples : juce::String();
    packedAt_ = fresh->machine().sampleWrites() - (ofProject || ofFile ? 0 : 1);
    if (ofProject) held_.erase(os);  // the engine holds it now
    if (wantedOs_.isEmpty()) wantedOs_ = os;
    message_ = {};
    os_ = os;
    fresh->prepare(rate_);
    drives_.attach(fresh->machine());
    {
        const std::lock_guard<std::mutex> names(namesLock_);
        names_.clear();
        juce::StringArray lines;
        folder_.getChildFile("programs-" + os + ".txt").readLines(lines);
        for (const auto& line : lines)
            if (const int id = line.getIntValue(); id > 0) names_[id] = line.fromFirstOccurrenceOf(" ", false, false).trimEnd();
    }
    const juce::ScopedLock engine(engineLock_), callback(getCallbackLock());
    macroSent_.fill(0);  // the new machine knows of no controller
    engine_.swap(fresh);
    ++machine_;
}

void K2Processor::makeFactoryRam(k2::Roms roms, juce::String os) {
    for (;;) {
        std::string err;
        k2::app::Engine::Names programs;
        Bytes ram = k2::app::Engine::factoryRam(roms, err, &programs);
        juce::StringArray lines;
        for (const auto& [id, name] : programs) lines.add(juce::String(id) + " " + name);
        folder_.getChildFile("programs-" + os + ".txt").replaceWithText(lines.joinIntoString("\n"));
        if (!ram.empty()) save(file("factory", os), ram);  // if it can't be saved, the next start of the app makes it again
        const std::lock_guard<std::recursive_mutex> lock(stateLock_);
        working_ = false;
        if (ram.empty()) {
            message_ = juce::String(err);
            return;
        }
        factory_[os] = std::move(ram);
        start({});
        if (!next_) return;
        roms = std::move(next_->first);  // the other version was asked for meanwhile
        os = next_->second;
        next_.reset();
    }
}

void K2Processor::prepareToPlay(double rate, int) {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    prepared_ = true;
    {
        const juce::ScopedLock callback(getCallbackLock());  // some hosts still play
        rate_ = rate > 0 ? rate : 48000;
    }
    setLatencySamples(k2::app::Engine::latency(rate_));
    if (engine_) {
        const juce::ScopedLock callback(getCallbackLock());
        engine_->prepare(rate_);
    } else {
        start({});
    }
}

bool K2Processor::isBusesLayoutSupported(const BusesLayout& l) const {
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (const auto& set : l.outputBuses)
        if (!set.isDisabled() && set != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void K2Processor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    const juce::ScopedNoDenormals noDenormals;
    const juce::ScopedLock lock(getCallbackLock());  // the host's wrapper holds it already
    const int frames = audio.getNumSamples();
    if (!engine_) {
        audio.clear();
        midi.clear();
        return;
    }
    in_.clear();
    out_.clear();
    if (!standalone_)
        if (auto* head = getPlayHead())
            if (const auto at = head->getPosition())
                clock_.run(at->getIsPlaying() && at->getPpqPosition() && at->getBpm(), at->getPpqPosition().orFallback(0),
                           at->getBpm().orFallback(0) / 60 / rate_, frames,
                           [this](int frame, const uint8_t* data, int size) { in_.addEvent(data, size, frame); });
    in_.addEvents(midi, 0, -1, 0);

    engine_->setVolume(volume_->load(), float(1 << juce::roundToInt(boost_->load())));
    engine_->converters(converters_->load() > .5f);
    for (size_t i = 0; i < controls_.size(); ++i)
        engine_->set(k2::Control(i), juce::roundToInt(controls_[i]->load() * (i == size_t(k2::Control::PitchWheel) ? 16383 : 127)));

    for (size_t i = 0; i < macros_.size(); ++i)
        if (const int v = juce::roundToInt(macros_[i]->load() * 127); v != macroSent_[i]) {
            const uint8_t change[] = {uint8_t(0xB0 | basicChannel()), uint8_t(kFirstMacro + int(i)), uint8_t(v)};
            if (engine_->midi(change, 3)) macroSent_[i] = v;
        }

    int done = 0;
    const auto play = [&](int until) {
        float* out[10] = {};
        for (int bus = 0; bus < getBusCount(false); ++bus)
            for (int side = 0; side < 2 && getBus(false, bus)->isEnabled(); ++side) {
                const int channel = getChannelIndexInProcessBlockBuffer(false, bus, side);
                if (channel < audio.getNumChannels()) out[2 * bus + side] = audio.getWritePointer(channel, done);
            }
        engine_->render(out, until - done);
        if (isNonRealtime()) drives_.finish(engine_->machine());
        engine_->midiOut([&](int frame, const uint8_t* data, int size) { out_.addEvent(data, size, done + frame); });
        done = until;
    };
    const auto render = [&](int until) {
        // Offline, a disk's answer is waited for: in steps this short, so that a load takes the same time, to a millisecond.
        while (done < until) play(isNonRealtime() ? std::min(until, done + 48) : until);
    };
    for (const auto event : in_) {
        render(std::min(event.samplePosition, frames));
        engine_->midi(event.data, event.numBytes);
    }
    render(frames);
    for (int side = 0; side < 2 && side < audio.getNumChannels(); ++side) {
        const float now = audio.getMagnitude(side, 0, frames), old = level_[size_t(side)].load(std::memory_order_relaxed);
        level_[size_t(side)].store(std::max(now, old * std::exp(-float(frames) / float(rate_) * 6)), std::memory_order_relaxed);
    }
    midi.clear();
    midi.addEvents(out_, 0, -1, 0);
}

// Goes on running, so that keys released meanwhile don't hang.
void K2Processor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    processBlock(audio, midi);
    audio.clear();
}

juce::AudioProcessorEditor* K2Processor::createEditor() { return new Panel(*this); }
bool K2Processor::hasEditor() const { return true; }

K2Processor::Packed K2Processor::packed() {
    const bool fresh = engine_->machine().sampleWrites() != packedAt_;
    const Memory m = current(fresh);
    if (fresh) {  // a second or so for all 64 MB, so only when they have changed
        packed_ = m.samples.size() <= 2 ? juce::String() : pack(m.samples.data(), m.samples.size() * 2, 1);  // 2: the OS's test for RAM
        packedAt_ = m.writes;
    }
    return {pack(m.ram.data(), m.ram.size(), 6), packed_};
}

void K2Processor::getStateInformation(juce::MemoryBlock& to) {
    juce::XmlElement xml("KurzweilK2000");
    xml.setAttribute("version", 1);
    xml.addChildElement(params_.copyState().createXml().release());
    xml.addChildElement(drives_.toXml().release());
    if (!standalone_) {
        const std::lock_guard<std::recursive_mutex> lock(stateLock_);
        auto all = held_;
        if (engine_ && !working_ && !all.count(os_)) all[os_] = packed();
        const auto add = [&](const juce::String& os, const Packed& p) {
            for (const auto& [tag, text] : {std::pair<const char*, juce::String>("MEMORY", p.memory), {"SAMPLES", p.samples}}) {
                if (text.isEmpty()) continue;
                auto* e = xml.createNewChildElement(tag);
                e->setAttribute("os", os);
                e->addTextElement(text);
            }
        };
        if (all.count(wantedOs_)) add(wantedOs_, all[wantedOs_]);  // the first one runs when the project is opened
        for (const auto& [os, p] : all)
            if (os != wantedOs_) add(os, p);
    }
    copyXmlToBinary(xml, to);
}

void K2Processor::setStateInformation(const void* data, int size) {
    const auto xml = getXmlFromBinary(data, size);
    if (!xml || (!xml->hasTagName("KurzweilK2000") && !xml->hasTagName("K2000Unofficial") && !xml->hasTagName("K2000Reborn"))) return;
    if (const auto* p = xml->getChildByName(params_.state.getType())) {
        auto state = juce::ValueTree::fromXml(*p);
        if (!standalone_ && !state.getChildWithProperty("id", "boost").isValid())  // an older project sounds as it did
            state.appendChild(juce::ValueTree("PARAM", {{"id", "boost"}, {"value", 0.f}}), nullptr);
        params_.replaceState(state);
    }
    drives_.fromXml(xml->getChildByName("DISKS"));
    if (standalone_) return;
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    held_.clear();
    note_ = {};
    const auto* first = xml->getChildByName("MEMORY");
    for (const auto* m : xml->getChildWithTagNameIterator("MEMORY")) held_[m->getStringAttribute("os")].memory = m->getAllSubText();
    for (const auto* e : xml->getChildWithTagNameIterator("SAMPLES"))
        if (const auto held = held_.find(e->getStringAttribute("os")); held != held_.end()) held->second.samples = e->getAllSubText();
    if (!first) return;
    wantedOs_ = first->getStringAttribute("os");
    start({});
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new K2Processor(); }
