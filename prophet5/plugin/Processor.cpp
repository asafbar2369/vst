// SPDX-License-Identifier: AGPL-3.0-only
#include "Processor.h"
#include "Editor.h"
#include "InitPrograms.h"
#include "RomLibrary.h"
#include "Tuning.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace {
constexpr int kChunk = 32;
constexpr int kStateVersion = 1;
const juce::String tenths (float v, int) { return juce::String (v * 10.0f, 1); }
}

juce::AudioProcessorValueTreeState::ParameterLayout Processor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto knob = [&] (const char* id, const char* name, float def)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0, 1), def,
            AudioParameterFloatAttributes().withStringFromValueFunction (tenths).withValueFromStringFunction ([] (const String& t) { return jlimit (0.0f, 1.0f, t.getFloatValue() / 10.0f); })));
    };
    for (const auto& k : kKnobs) knob (k.id, k.name, k.def);
    knob ("masterTune", "Master Tune", float (p5::Analog::a440TunePosition()));
    knob ("volume", "Volume", 0.8f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitchWheel", 1 }, "Pitch Wheel", NormalisableRange<float> (-1, 1), 0.0f));
    knob ("modWheel", "Mod Wheel", 0.0f);
    for (const auto& b : kButtons)
        l.add (std::make_unique<AudioParameterBool> (ParameterID { b.id, 1 }, String (b.group) + " " + b.name + " (press)", false));
    return l;
}

Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "PANEL", layout())
{
    for (int i = 0; i < kControls; ++i)
    {
        const char* id = i < kNumKnobs ? kKnobs[i].id : i == kTune ? "masterTune" : i == kVolume ? "volume" : i == kPitch ? "pitchWheel" : "modWheel";
        controls[i] = params.getParameter (id);
        values[i] = params.getRawParameterValue (id);
    }
    for (int i = 0; i < kNumButtons; ++i) buttons[i] = params.getRawParameterValue (kButtons[i].id);
    for (auto& c : ccMap) c = -1;
    for (int i = 0; i < kControls; ++i) { moved[i] = -2.0f; written[i] = -2.0f; }
    engine.prepare (rate);
    start();
    startTimerHz (4);
}

Processor::~Processor() { stopTimer(); rememberPrograms(); }

void Processor::start()
{
    juce::String folders;
    const auto roms = RomLibrary::find (&folders);
    report = juce::String (roms.report()) + "\nFolders searched (loose files or a ZIP):\n" + folders;
    if (! roms.complete()) return;

    std::array<uint8_t, 0x400> programs = roms.have[3] ? roms.part[3] : initPrograms();
    factory = programs;
    haveFactory = roms.have[3];
    auto tuned = factory;
    for (size_t p = 0; p < 40; ++p)
    {
        p5::Board::Program x;
        std::copy_n (factory.begin() + long (p) * 24, 24, x.begin());
        slotCv[p] = pitch::filterCv (x, pitch::find (Patch::from (x)).shift);
        x = pitch::atConcertPitch (x);
        std::copy_n (x.begin(), 24, tuned.begin() + long (p) * 24);
    }
    juce::MemoryBlock own;
    if (RomLibrary::userFolder().getChildFile ("Programs.bin").loadFileAsData (own) && own.getSize() == programs.size())
        std::memcpy (programs.data(), own.getData(), programs.size());

    const juce::SpinLock::ScopedLockType sl (lock);
    engine.setUnit (uint32_t (unit.load()), 1);
    engine.loadRoms (roms.firmware());
    engine.board.nvram() = programs;
    engine.board.setRecallVersion (factory, tuned);
    engine.board.useRecallVersion (! rawTuning);
    fresh = true;
    updateControls();
    const bool ok = engine.powerOn (true);
    storedPrograms = engine.board.nvram();
    noteChanges (storedPrograms);
    programsLoaded = true;
    ready = ok;
}

bool Processor::searchForRoms()
{
    if (! ready) start();
    return ready;
}

void Processor::setUnitNumber (int u)
{
    unit = u;
    const juce::SpinLock::ScopedLockType sl (lock);
    engine.setUnit (uint32_t (u), 1);
    if (ready) engine.powerOn (true); // another unit needs its own Auto-Tune
}

void Processor::restart()
{
    const juce::SpinLock::ScopedLockType sl (lock);
    if (ready) engine.powerOn (true);
}

void Processor::prepareToPlay (double sampleRate, int block)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    rate = sampleRate;
    engine.prepare (sampleRate);
    engine.allKeysUp();
    fresh = true;
    setLatencySamples (engine.latencySamples());
    load.reset (sampleRate, juce::jmax (1, block));
    heard.ensureSize (16384);
}

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::mono() || l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void Processor::updateControls()
{
    for (int i = 0; i < kControls; ++i)
    {
        const float p = values[i]->load (std::memory_order_relaxed);
        if (fresh || p != lastParam[i])
        {
            lastParam[i] = p;
            if (fresh || p != written[i].load()) target[i] = double (p);
        }
        const double v = target[i];
        double& s = smooth[i];
        if (! fresh && v == s) continue;
        // Performance controls glide over a few milliseconds; the scanned knobs go through the ADC.
        s = fresh || i < kTune || std::fabs (v - s) < 1e-4 ? v : s + (v - s) * 0.15;
        if (i < kTune)         engine.board.setPot (kKnobs[i].pot, s);
        else if (i == kTune)   engine.analog.setMasterTune (s);
        else if (i == kVolume) engine.analog.setVolume (s);
        else if (i == kPitch)  engine.analog.setPitchWheel (s);
        else                   engine.analog.setModWheel (s);
    }
    fresh = false;
    for (int i = 0; i < kNumButtons; ++i)
    {
        const bool held = buttons[i]->load (std::memory_order_relaxed) > 0.5f;
        if (pressLeft[i] > 0) { pressLeft[i] -= kChunk; if (pressLeft[i] > 0) continue; pressLeft[i] = pressed[i] && ! held ? -int (rate * 0.03) : 0; }
        else if (pressLeft[i] < 0) { pressLeft[i] = juce::jmin (0, pressLeft[i] + kChunk); if (pressed[i] && ! held) { pressed[i] = false; engine.board.setSwitch (kButtons[i].sw, false); } continue; }
        const uint32_t want = clicks[i].load (std::memory_order_relaxed);
        if (! pressed[i] && (held || want != clicksDone[i]))
        {
            if (want != clicksDone[i]) ++clicksDone[i];
            pressed[i] = true;
            engine.pressSwitch (kButtons[i].sw, true);
            pressLeft[i] = int (rate * 0.04); // long enough for the firmware's scan
        }
        else if (pressed[i] && ! held) { pressed[i] = false; engine.board.setSwitch (kButtons[i].sw, false); pressLeft[i] = -int (rate * 0.03); }
    }
    if (const int p = programRequest.load(); p >= 0)
    {
        if (p < PresetStore::kFirstId) { int was = p; programRequest.compare_exchange_strong (was, -1); choose (p); }
        else if (const juce::SpinLock::ScopedTryLockType sl (handedLock); sl.isLocked() && programRequest.exchange (-1) >= 0) // else in the next block
        {
            engine.selectLibrary (handed.id, handed.data);
            libraryCv = handed.cv;
        }
    }
    const int version = engine.board.recalledVersion();
    if (const double cv = engine.library() >= 0 ? libraryCv : version >= 0 ? slotCv[size_t (version)] : 0.0; cv != filterCvNow) engine.analog.setFilterCvIn (filterCvNow = cv);
}

void Processor::choose (int item)
{
    if (library::isSlot (item)) engine.selectProgram (item);
    else if (item < library::kItems) { engine.selectLibrary (item, library::program (item)); libraryCv = 0; }
}

void Processor::move (int i, float v)
{
    target[i] = double (v);
    moved[i] = v;
}

void Processor::handle (const juce::MidiMessage& m)
{
    if (m.isNoteOn())       engine.keyOn (m.getNoteNumber(), m.getVelocity());
    else if (m.isNoteOff()) engine.keyOff (m.getNoteNumber());
    else if (m.isPitchWheel())
        move (kPitch, m.getPitchWheelValue() >= 8192 ? float (m.getPitchWheelValue() - 8192) / 8191.0f : float (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isProgramChange())
    {
        // Bank 0: the whole list from 1-1 on. Bank 1: the VINTAGE presets.
        const int p = m.getProgramChangeNumber() + (midiBank == 1 ? library::kSlots : 0);
        if (midiBank <= 1 && p < library::kInit) choose (p);
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allKeysUp();
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        const float v = float (m.getControllerValue()) / 127.0f;
        if (const int k = learning.load(); k >= 0 && cc != 64)
        {
            for (auto& c : ccMap) if (c.load() == k) c = -1;
            ccMap[cc] = k;
            learning = -1;
        }
        if (const int k = ccMap[cc].load(); k >= 0) move (k, k == kPitch ? 2 * v - 1 : v);
        else if (cc == 0)  midiBank = m.getControllerValue();
        else if (cc == 1)  move (kMod, v);
        else if (cc == 64) engine.board.setReleaseFootswitch (v >= 0.5f);
    }
}

void Processor::render (float* out, int n)
{
    while (n > 0)
    {
        const int k = juce::jmin (n, kChunk);
        updateControls();
        engine.process (out, k);
        out += k;
        n -= k;
    }
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const juce::AudioProcessLoadMeasurer::ScopedTimer timer (load, n);
    if (const int only = channel.load(); only > 0 && ! midi.isEmpty())
    {
        heard.clear();
        for (const auto m : midi) if (const int c = m.getMessage().getChannel(); c == 0 || c == only) heard.addEvent (m.data, m.numBytes, m.samplePosition);
        midi.clear();
        midi.addEvents (heard, 0, -1, 0);
    }
    keyboard.processNextMidiBuffer (midi, 0, n, true);
    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked() || ! ready) { buffer.clear(); return; }

    auto* out = buffer.getNumChannels() > 0 ? buffer.getWritePointer (0) : nullptr;
    if (out == nullptr) return;
    if (panicNow.exchange (false))
    {
        engine.allKeysUp();
        engine.board.setReleaseFootswitch (false);
        engine.analog.reset();
    }
    int at = 0;
    for (const auto meta : midi)
    {
        const int p = juce::jlimit (at, n, meta.samplePosition);
        render (out + at, p - at);
        at = p;
        handle (meta.getMessage());
    }
    render (out + at, n - at);
    for (int c = 1; c < buffer.getNumChannels(); ++c) buffer.copyFrom (c, 0, buffer, 0, 0, n);

    program = engine.library() >= 0 ? engine.library() : engine.currentProgram();
    tuningNow = engine.tuning();
    int sounding = 0;
    for (const auto& v : engine.analog.voices) sounding += v.ampEg.gate || v.ampEg.v > 0.005; // 5 V is the peak: 60 dB
    voicesOn = sounding;
    if ((ledWait -= n) <= 0)
    {
        ledWait = int (rate / 30);
        float d[8][7];
        engine.board.readLeds (d);
        for (int r = 0; r < 8; ++r) for (int c = 0; c < 7; ++c) lights[size_t (r * 7 + c)] = d[r][c];
    }
}

// ------------------------------------------------------------------------------ program memory

void Processor::timerCallback()
{
    for (int i = 0; i < kControls; ++i)
        if (const float v = moved[i].exchange (-2.0f); v >= -1.0f)
        {
            written[i] = v;
            controls[i]->setValueNotifyingHost (controls[i]->convertTo0to1 (v));
        }
    // Tell the host when the program changed here. The firmware steps through the banks on its way,
    // so only a program that stays for a moment counts.
    if (const int p = juce::jmin (program.load(), library::kItems); programRequest.load() < 0 && p != hostProgram.load())
    {
        if (++hostSettle >= 4) { hostProgram = p; hostSettle = 0; }
    }
    else hostSettle = 0;
    if (const int p = hostProgram.load(); p != hostTold) { hostTold = p; updateHostDisplay (ChangeDetails().withProgramChanged (true)); }
    rememberPrograms();
}

void Processor::setCurrentProgram (int p)
{
    if (p < 0 || p >= library::kItems || hostProgram.exchange (p) == p) return; // a host repeating the present one must not undo edits
    programRequest = p;
}

const juce::String Processor::getProgramName (int p)
{
    if (p >= library::kItems) { const int now = program.load(); return now >= library::kItems ? nameOf (now) : juce::String ("(imported or own preset)"); }
    return library::number (p) + (p == library::kInit ? juce::String() : "  " + nameOf (p));
}

void Processor::remember (int id, const juce::String& name, const juce::String& uid)
{
    const juce::ScopedLock sl (namesLock);
    names[id] = { name, uid };
}

void Processor::requestProgram (int p)
{
    if (p >= PresetStore::kFirstId)
    {
        const auto* x = presets->find (p);
        if (x == nullptr) return;
        remember (p, x->name, x->uid);
        const juce::SpinLock::ScopedLockType sl (handedLock);
        handed = { p, rawTuning ? x->data : pitch::transposed (x->data, x->transpose), x->filterCv + (rawTuning ? 0.0 : pitch::filterCv (x->data, x->transpose)) };
        programRequest = p;
    }
    else if (p >= 0 && p < library::kItems) programRequest = p;
}

int Processor::shownProgram() const
{
    const int p = program.load();
    if (p != kForeign) return p;
    juce::String uid;
    { const juce::ScopedLock sl (namesLock); if (const auto i = names.find (p); i != names.end()) uid = i->second.second; }
    const auto* x = presets->findUid (uid);
    return x != nullptr ? x->id : p;
}

void Processor::setOriginalTuning (bool raw)
{
    if (rawTuning.exchange (raw) == raw) return;
    { const juce::SpinLock::ScopedLockType sl (lock); engine.board.useRecallVersion (! raw); }
    const int p = shownProgram();
    if (library::isSlot (p) ? ! slotChanged (p) : p >= PresetStore::kFirstId && presets->find (p) != nullptr && presets->find (p)->transpose != 0) requestProgram (p); // hear it at once
}

void Processor::panic()
{
    keyboard.allNotesOff (0);
    panicNow = true;
}

bool Processor::snapshot (p5::Board::Program& out, double* filterCv)
{
    p5::Engine::Saved s;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (! ready) return false;
        s = engine.save();
        if (filterCv != nullptr) *filterCv = filterCvNow;
    }
    juce::String none;
    const auto roms = RomLibrary::find (&none);
    if (! roms.complete()) return false;
    auto copy = std::make_unique<p5::Engine>();
    copy->setUnit (uint32_t (unit.load()), 1);
    copy->prepare (48000);
    copy->loadRoms (roms.firmware());
    copy->restore (s);
    copy->allKeysUp();
    std::vector<float> nowhere (480);
    const auto run = [&] (int hundredths) { while (--hundredths >= 0) copy->process (nowhere.data(), int (nowhere.size())); };
    const auto press = [&] (int sw) { copy->board.setSwitch (sw, true); run (5); copy->board.setSwitch (sw, false); run (5); };
    for (const auto& b : kButtons) copy->board.setSwitch (b.sw, false);
    run (6);
    const int slot = copy->currentProgram();
    const auto before = copy->board.nvram();
    if (! (copy->board.ram()[0x84] & 1)) press (p5::swRecord);
    press (p5::swPs1 + slot % 8);
    run (10);
    const auto& m = copy->board.nvram();
    if (copy->currentProgram() != slot || copy->board.ram()[0x84] & 1) return false;
    for (size_t i = 0; i < 960; ++i) if (int (i / 24) != slot && m[i] != before[i]) return false; // it went elsewhere
    std::copy_n (m.begin() + slot * 24, 24, out.begin());
    return true;
}

void Processor::showSaved (int id, const p5::Board::Program& data)
{
    programRequest = -1;
    if (const auto* x = presets->find (id)) remember (id, x->name, x->uid);
    const juce::SpinLock::ScopedLockType sl (lock);
    if (engine.library() < 0) { const int v = engine.board.recalledVersion(); libraryCv = v >= 0 ? slotCv[size_t (v)] : 0.0; }
    engine.resumeLibrary (id, data);
    program = id;
}

p5::Board::Program Processor::slotData (int slot)
{
    p5::Board::Program p {};
    const juce::SpinLock::ScopedLockType sl (lock);
    std::copy_n (engine.board.nvram().begin() + slot * 24, 24, p.begin());
    return p;
}

bool Processor::writeSlot (int slot, const p5::Board::Program& data)
{
    if (! library::isSlot (slot) || ! ready) return false;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        std::copy_n (data.begin(), 24, engine.board.nvram().begin() + slot * 24);
    }
    rememberPrograms();
    requestProgram (slot);
    return true;
}

// The program memory outlives the session like the battery backed one: what RECORD or the cassette
// loader changed is written to the user's folder, and new instruments start with it.
void Processor::rememberPrograms()
{
    if (! programsLoaded) return;
    std::array<uint8_t, 0x400> now;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        now = engine.board.nvram();
    }
    noteChanges (now);
    if (now == storedPrograms) return;
    storedPrograms = now;
    const auto folder = RomLibrary::userFolder();
    folder.createDirectory();
    folder.getChildFile ("Programs.bin").replaceWithData (now.data(), now.size());
}

void Processor::noteChanges (const std::array<uint8_t, 0x400>& now)
{
    uint64_t c = 0;
    for (size_t p = 0; p < 40; ++p)
        if (! std::equal (now.begin() + long (p) * 24, now.begin() + long (p + 1) * 24, factory.begin() + long (p) * 24)) c |= uint64_t (1) << p;
    changedSlots = c;
}

juce::String Processor::nameOf (int item) const
{
    if (item >= library::kItems) { const juce::ScopedLock sl (namesLock); const auto i = names.find (item); return i != names.end() ? i->second.first : juce::String(); }
    if (library::isVintage (item)) return kVintagePresets[item - library::kSlots].name;
    if (! library::isSlot (item)) return "INIT";
    return slotChanged (item) ? "(own program)" : haveFactory ? juce::String (library::kFactory[item].name) : "INIT";
}

void Processor::restoreFactory (int slot)
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (! ready) return;
        auto& m = engine.board.nvram();
        if (slot < 0) std::copy_n (factory.begin(), 960, m.begin());
        else std::copy_n (factory.begin() + slot * 24, 24, m.begin() + slot * 24);
        if (const int now = engine.currentProgram(); engine.library() < 0 && (slot < 0 || slot == now)) engine.selectProgram (now);
    }
    rememberPrograms();
}

bool Processor::savePrograms (const juce::File& f)
{
    std::array<uint8_t, 0x400> now;
    { const juce::SpinLock::ScopedLockType sl (lock); now = engine.board.nvram(); }
    return f.replaceWithData (now.data(), now.size());
}

bool Processor::loadPrograms (const juce::File& f)
{
    juce::MemoryBlock m;
    if (! f.loadFileAsData (m) || m.getSize() != 1024) return false;
    const juce::SpinLock::ScopedLockType sl (lock);
    std::memcpy (engine.board.nvram().data(), m.getData(), 1024);
    engine.selectProgram (engine.currentProgram());
    return true;
}

// --------------------------------------------------------------------------------------- state

void Processor::getStateInformation (juce::MemoryBlock& out)
{
    static_assert (std::is_trivially_copyable_v<p5::Engine::Saved>);
    juce::ValueTree t ("P5");
    t.setProperty ("version", kStateVersion, nullptr);
    t.setProperty ("unit", unit.load(), nullptr);
    t.setProperty ("midiChannel", channel.load(), nullptr);
    t.setProperty ("originalTuning", rawTuning.load(), nullptr);
    juce::String cc;
    for (int i = 0; i < 128; ++i) if (ccMap[i].load() >= 0) cc << i << ":" << ccMap[i].load() << " ";
    t.setProperty ("cc", cc, nullptr);
    t.appendChild (params.copyState(), nullptr);
    if (ready)
    {
        p5::Engine::Saved s;
        int item, corrected; double cv; p5::Board::Program lent;
        { const juce::SpinLock::ScopedLockType sl (lock); s = engine.save(); item = engine.library(); lent = engine.board.lentProgram(); corrected = engine.board.recalledVersion(); cv = libraryCv; }
        if (item >= 0)
        {
            t.setProperty ("preset", item == library::kInit ? juce::String ("INIT") : nameOf (item), nullptr);
            if (item >= library::kItems) { const juce::ScopedLock sl (namesLock); if (const auto i = names.find (item); i != names.end()) t.setProperty ("presetUid", i->second.second, nullptr); }
            t.setProperty ("presetData", juce::MemoryBlock (lent.data(), lent.size()), nullptr);
        }
        t.setProperty ("correctedSlot", corrected, nullptr);
        t.setProperty ("presetFilterCv", cv, nullptr);
        t.setProperty ("machine", juce::MemoryBlock (&s, sizeof s), nullptr);
    }
    juce::MemoryOutputStream os (out, false);
    t.writeToStream (os);
}

void Processor::setStateInformation (const void* data, int size)
{
    const auto t = juce::ValueTree::readFromData (data, size_t (size));
    if (! t.hasType ("P5") || int (t["version"]) != kStateVersion) return;
    if (auto p = t.getChildWithName (params.state.getType()); p.isValid()) params.replaceState (p.createCopy());
    for (auto& c : ccMap) c = -1;
    for (const auto& pair : juce::StringArray::fromTokens (t["cc"].toString(), " ", ""))
        if (pair.containsChar (':'))
        {
            const int c = pair.getIntValue(), k = pair.fromFirstOccurrenceOf (":", false, false).getIntValue();
            if (c >= 0 && c < 128 && k >= 0 && k < kControls) ccMap[c] = k;
        }
    channel = juce::jlimit (0, 16, int (t["midiChannel"]));
    rawTuning = bool (t["originalTuning"]);
    const int u = juce::jlimit (1, 64, int (t["unit"]));
    const auto* m = t["machine"].getBinaryData();
    const juce::SpinLock::ScopedLockType sl (lock);
    unit = u;
    engine.setUnit (uint32_t (u), 1);
    engine.board.useRecallVersion (! rawTuning);
    fresh = true;
    if (ready && m != nullptr && m->getSize() == sizeof (p5::Engine::Saved))
    {
        p5::Engine::Saved s;
        std::memcpy (&s, m->getData(), sizeof s);
        engine.restore (s);
        engine.board.setRecalledVersion (t.hasProperty ("correctedSlot") ? juce::jlimit (-1, 39, int (t["correctedSlot"])) : -1);
        libraryCv = juce::jlimit (-2.0, 2.0, double (t["presetFilterCv"]));
        // A project brings its own programs; they don't replace the user's stored ones.
        storedPrograms = engine.board.nvram();
        noteChanges (storedPrograms);
        if (const auto* d = t["presetData"].getBinaryData(); d != nullptr && d->getSize() == 24)
        {
            // The built-in ones are found by name. Any other, known to this computer or not, comes back from
            // the project itself; shownProgram() looks it up in the library.
            p5::Board::Program lent;
            std::memcpy (lent.data(), d->getData(), 24);
            const auto name = t["preset"].toString(), uid = t["presetUid"].toString();
            int item = kForeign;
            if (uid.isEmpty()) for (int i = library::kSlots; i < library::kItems; ++i) if (name == nameOf (i)) item = i;
            if (item == kForeign) remember (kForeign, name, uid);
            engine.resumeLibrary (item, lent);
        }
        program = engine.library() >= 0 ? engine.library() : engine.currentProgram();
        hostProgram = juce::jmin (program.load(), library::kItems);
        programRequest = -1;
    }
}

void Processor::forget (int knob) { for (auto& c : ccMap) if (c.load() == knob) c = -1; }
int Processor::ccFor (int knob) const { for (int i = 0; i < 128; ++i) if (ccMap[i].load() == knob) return i; return -1; }

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
