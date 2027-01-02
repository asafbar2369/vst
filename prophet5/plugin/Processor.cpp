// SPDX-License-Identifier: AGPL-3.0-only
#include "Processor.h"
#include "Editor.h"
#include "InitPrograms.h"
#include "RomLibrary.h"
#include "Tuning.h"
#include <juce_audio_formats/juce_audio_formats.h>

// Where a knob's value stands in the order of a stored program.
static const auto place = [] { std::array<size_t, kNumKnobs> t {}; for (size_t i = 0; i < t.size(); ++i) for (size_t k = 0; k < t.size(); ++k) if (kPatchPots[k] == kKnobs[i].pot) t[i] = k; return t; }();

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
    for (auto& n : nudge) n = -1.0f;
    engine.prepare (rate);
    builtInTune (0);
    start();
    startTimerHz (4);
}

Processor::~Processor() { stopTimer(); rememberPrograms (0, 5000); }

void Processor::start()
{
    juce::String folders;
    const auto roms = RomLibrary::find (&folders);
    report = juce::String (roms.report()) + "\nFolders searched (loose files or a ZIP):\n" + folders;
    if (! roms.complete()) return;

    std::array<uint8_t, 0x400> programs = roms.have[3] ? roms.part[3] : initPrograms();
    factory = programs;
    haveFactory = roms.have[3];
    if (ProgramFile::Bank own; ProgramFile::read (own) == ProgramFile::good) { programs = own.data; heardSlots = own.heard; }
    storedPrograms = programs;
    noteChanges (storedPrograms);
    correctSlots();

    const juce::SpinLock::ScopedLockType sl (lock);
    engine.setUnit (uint32_t (unit.load()), 1);
    engine.loadRoms (roms.firmware());
    engine.board.nvram() = programs;
    engine.board.useRecallVersion (! rawTuning);
    fresh = true;
    updateControls();
    const bool ok = engine.powerOn (true);
    publishKnobs();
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
        taken[i].store (p, std::memory_order_relaxed);
        const double v = target[i];
        double& s = smooth[i];
        if (i < kTune)
        {
            if (const float from = nudge[i].load (std::memory_order_relaxed); from >= 0) { nudge[i] = -1.0f; nudgeFrom[i] = double (from); nudgeLeft[i] = int (rate * 0.03); nudgeMore[i] = int (rate * 0.3); }
            // The firmware reads the knobs in turn, and later when many move at once: the place is held until it has taken it.
            if (nudgeLeft[i] > 0 && nudgeLeft[i] <= kChunk && nudgeMore[i] > 0 && (engine.board.ram()[0xc8 + place[size_t (i)]] & 0x80) != 0) { nudgeMore[i] -= kChunk; nudgeLeft[i] += kChunk; }
            if (nudgeLeft[i] > 0) { engine.board.setPot (kKnobs[i].pot, (nudgeLeft[i] -= kChunk) > 0 ? nudgeFrom[i] : v); s = v; continue; }
        }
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
            libraryTune = handed.tune;
        }
    }
    const int version = engine.board.recalledVersion() == p5::Board::kLent || engine.library() >= 0 ? -1 : engine.board.recalledVersion();
    const bool lent = engine.library() >= 0 || engine.board.recalledVersion() == p5::Board::kLent;
    if (const double cv = lent ? libraryCv : version >= 0 ? slotCv[size_t (version)] : 0.0; cv != filterCvNow) engine.analog.setFilterCvIn (filterCvNow = cv);
    if (const double c = lent ? libraryTune : version >= 0 ? slotTune[size_t (version)] : 0.0; c != tuneNow) engine.analog.setTuneOffset (tuneNow = c);
    if (const auto n = engine.board.recalls(); n != recallsSeen) { recallsSeen = n; settleIn = rawTuning ? 0 : int (rate * 0.03); }
    if (settleIn > 0 && (settleIn -= kChunk) <= 0 && ! (engine.board.ram()[0x80] & 0x80)) engine.analog.settleGlide(); // in tune from the first note on, also after a UNISON program with GLIDE
}

// The VINTAGE presets whose POLY MOD raises their pitch. Worked out once, before any audio.
double Processor::builtInTune (int item)
{
    static const auto table = [] { std::array<double, library::kItems> t {}; for (int i = library::kSlots; i <= library::kInit; ++i) t[size_t (i)] = pitch::find (Patch::from (library::program (i))).cents; return t; }();
    return item >= 0 && item < library::kItems ? table[size_t (item)] : 0.0;
}

void Processor::choose (int item)
{
    if (library::isSlot (item)) engine.selectProgram (item);
    else if (library::isSheet (item))
    {
        if (! haveFactory) return;              // there is no program to put the pitches into
        const auto& s = library::kSheetPrograms[item - library::kFirstSheet];
        p5::Board::Program p;
        std::copy_n (factory.begin() + s.slot * 24, 24, p.begin());
        p = library::fromSheet (s, p);
        engine.selectLibrary (item, rawTuning ? p : pitch::transposed (p, s.shift));
        libraryCv = libraryTune = 0;
    }
    else if (item < library::kItems) { engine.selectLibrary (item, library::program (item)); libraryCv = 0; libraryTune = rawTuning ? 0.0 : builtInTune (item); }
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
        // 0-39 are the slots and anything above is ignored, as in every version before. The VINTAGE presets
        // have a bank of their own (CC 0 = 80), and program changes 0-99 in it.
        const int p = m.getProgramChangeNumber();
        if (midiBank == kVintageBank) { if (p < library::kVintage) choose (library::kSlots + p); }
        else if (p < library::kSlots) choose (p);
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
    for (const auto& v : engine.analog.voices) sounding += v.ampEg.gate || v.ampEg.v > 0.03; // 5 V is the peak; the envelopes rest at up to 25 mV, as their parts do
    voicesOn = sounding;
    if ((ledWait -= n) <= 0)
    {
        ledWait = int (rate / 30);
        float d[8][7];
        engine.board.readLeds (d);
        for (int r = 0; r < 8; ++r) for (int c = 0; c < 7; ++c) lights[size_t (r * 7 + c)] = d[r][c];
        publishKnobs();
    }
}

// V8.1 keeps the 24 working values at E0h, in the order of a stored program, and at C8h the knobs as it
// last read them, with the top bit set as long as the program's value counts and not the knob's.
void Processor::publishKnobs()
{
    const auto& ram = engine.board.ram();
    for (size_t i = 0; i < size_t (kNumKnobs); ++i) effective[i] = uint8_t ((ram[0xe0 + place[i]] & 0x7f) | (ram[0xc8 + place[i]] & 0x80));
    effectiveKnown = true;
}

double Processor::shownKnob (int i) const
{
    const float p = values[i]->load (std::memory_order_relaxed);
    if (i >= kTune || ! effectiveKnown || p != taken[i].load()) return double (p); // the last: no audio has run since it was turned
    const int e = effective[i].load(), step = juce::jmin (e & 0x7f, 120);
    return (e & 0x80) == 0 && std::fabs (double (p) * 120 - step) <= 1.01 ? double (p) : step / 120.0;
}

void Processor::turn (int i, float v)
{
    // The firmware takes a knob over when it has moved by two steps since the program was called. If the knob
    // under the picture stands at the new place already, it would see nothing: then it comes from the side of
    // the old value, as it would on the instrument.
    if (i < kTune && effectiveKnown && (effective[i].load() & 0x80) != 0 && std::fabs (values[i]->load() - v) < 2.5f / 120)
    {
        const float way = float (shownKnob (i)) - v;
        nudge[i] = juce::jlimit (0.0f, 1.0f, v + (way == 0 ? (v > 0.5f ? -1.0f : 1.0f) : way > 0 ? 1.0f : -1.0f) * 3.0f / 120);
    }
    controls[i]->setValueNotifyingHost (controls[i]->convertTo0to1 (v));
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
    if (const int p = program.load(); programRequest.load() < 0 && library::isSlot (p) && p != hostProgram.load())
    {
        if (++hostSettle >= 4) { hostProgram = p; hostSettle = 0; }
    }
    else hostSettle = 0;
    if (const int p = hostProgram.load(); p != hostTold) { hostTold = p; updateHostDisplay (ChangeDetails().withProgramChanged (true)); }
    rememberPrograms();
}

void Processor::setCurrentProgram (int p)
{
    if (! library::isSlot (p) || hostProgram.exchange (p) == p) return; // a host repeating the present one must not undo edits
    programRequest = p;
}

const juce::String Processor::getProgramName (int p)
{
    return library::isSlot (p) ? library::number (p) + "  " + nameOf (p) : juce::String();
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
        handed = { p, rawTuning ? x->data : pitch::transposed (x->data, x->transpose), x->filterCv + (rawTuning ? 0.0 : pitch::filterCv (x->data, x->transpose)), x->tuneCents + (rawTuning ? 0.0 : x->transposeCents) };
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
    if (library::isSlot (p) || library::isSheet (p) ? true : p >= PresetStore::kFirstId ? presets->find (p) != nullptr && (presets->find (p)->transpose != 0 || presets->find (p)->transposeCents != 0) : builtInTune (p) != 0) requestProgram (p); // hear it at once
}

void Processor::panic()
{
    keyboard.allNotesOff (0);
    panicNow = true;
}

bool Processor::snapshot (p5::Board::Program& out, double* filterCv, double* tuneCents)
{
    p5::Engine::Saved s;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (! ready) return false;
        s = engine.save();
        if (filterCv != nullptr) *filterCv = filterCvNow;
        if (tuneCents != nullptr) *tuneCents = tuneNow;
    }
    return bytesOf (s, out);
}

// What RECORD would store in this state, found out on an instrument of its own.
bool Processor::bytesOf (const p5::Engine::Saved& s, p5::Board::Program& out) const
{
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
    libraryCv = filterCvNow; libraryTune = tuneNow;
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

p5::Board::Program Processor::dataOf (int item)
{
    if (library::isSlot (item)) return slotData (item);
    if (! library::isSheet (item)) return library::program (item);
    const auto& s = library::kSheetPrograms[item - library::kFirstSheet];
    p5::Board::Program p;
    const juce::SpinLock::ScopedLockType sl (lock);
    std::copy_n (factory.begin() + s.slot * 24, 24, p.begin());
    return library::fromSheet (s, p);
}

bool Processor::writeSlot (int slot, const p5::Board::Program& data)
{
    if (! library::isSlot (slot) || ! ready) return false;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        std::copy_n (data.begin(), 24, engine.board.nvram().begin() + slot * 24);
    }
    const bool saved = rememberPrograms (uint64_t (1) << slot, 2000);
    requestProgram (slot);
    return saved;
}

// The program memory outlives the session like the battery backed one: what RECORD, Save or the cassette
// loader changed here is written to the user's folder, and new instruments start with it. Only the slots
// changed in this instance are written: another one may have recorded elsewhere since, and a project may
// have brought programs of its own. What can't be written now is kept and tried again.
bool Processor::rememberPrograms (uint64_t slots, int waitMs)
{
    if (! programsLoaded) return false;
    const juce::ScopedLock guard (programsLock);
    std::array<uint8_t, 0x400> now;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        now = engine.board.nvram();
    }
    uint64_t changed = std::equal (now.begin() + 960, now.end(), storedPrograms.begin() + 960) ? 0 : ProgramFile::kRest;
    for (size_t p = 0; p < 40; ++p)
        if (! std::equal (now.begin() + long (p) * 24, now.begin() + long (p + 1) * 24, storedPrograms.begin() + long (p) * 24)) changed |= uint64_t (1) << p;
    if (changed != 0)
    {
        noteChanges (now);
        // What RECORD or Save stored while corrected pitch is on is stored as it was heard. Anything else is
        // corrected when it is recalled, like the factory programs.
        const uint64_t own = rawTuning ? 0 : changed & changedSlots.load();
        heardSlots = ((heardSlots & ~changed) | own) & ProgramFile::kAllSlots;
        storedPrograms = now;
        correctSlots();
    }
    if ((changed | slots) != 0)
    {
        unsaved.take ({ storedPrograms, heardSlots }, changed | slots);
        pending |= changed | slots;
        retryAt = 0;
    }
    if (pending == 0 || (retryAt != 0 && waitMs < 1000 && juce::Time::getMillisecondCounter() < retryAt)) return pending == 0;
    saveError = ProgramFile::merge (unsaved, pending, { factory, 0 }, waitMs);
    if (saveError.isEmpty()) pending = 0;
    else retryAt = juce::Time::getMillisecondCounter() + 3000;
    return pending == 0;
}

// Prepares the version of every slot that corrected pitch recalls. The memory itself is never changed.
void Processor::correctSlots()
{
    auto tuned = storedPrograms;
    std::array<double, 40> cv {}, tune {};
    for (size_t p = 0; p < 40; ++p)
    {
        p5::Board::Program x;
        std::copy_n (storedPrograms.begin() + long (p) * 24, 24, x.begin());
        const auto root = pitch::find (Patch::from (x));
        if (heardSlots >> p & 1) { if (root.shift == 0) tune[p] = root.cents; continue; }
        cv[p] = pitch::filterCv (x, root.shift);
        tune[p] = root.cents;
        x = pitch::transposed (x, root.shift);
        std::copy_n (x.begin(), 24, tuned.begin() + long (p) * 24);
    }
    const juce::SpinLock::ScopedLockType sl (lock);
    engine.board.setRecallVersion (storedPrograms, tuned);
    slotCv = cv; slotTune = tune;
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
    if (library::isSheet (item)) return library::kFactory[library::kSheetPrograms[item - library::kFirstSheet].slot].name;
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
    rememberPrograms (slot < 0 ? ProgramFile::kAllSlots : uint64_t (1) << slot, 2000);
}

bool Processor::savePrograms (const juce::File& f)
{
    std::array<uint8_t, 0x400> now;
    { const juce::SpinLock::ScopedLockType sl (lock); now = engine.board.nvram(); }
    return PresetStore::writeWhole (f, now.data(), now.size());
}

bool Processor::loadPrograms (const juce::File& f)
{
    juce::MemoryBlock m;
    if (! f.loadFileAsData (m) || m.getSize() != 1024) return false;
    std::array<uint8_t, 0x400> now;
    std::memcpy (now.data(), m.getData(), 1024);
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        engine.board.nvram() = now;
    }
    {
        const juce::ScopedLock guard (programsLock);
        storedPrograms = now;
        heardSlots = 0;         // a file says nothing about how it was heard: every program in it is corrected
        noteChanges (now);
        correctSlots();
    }
    rememberPrograms (ProgramFile::kAllSlots | ProgramFile::kRest, 2000);
    const juce::SpinLock::ScopedLockType sl (lock);
    engine.selectProgram (engine.currentProgram());
    return true;
}

// --------------------------------------------------------------------------------------- state

// The IDs that projects, favorites and playlists know the built-in library by. They must never change.
static juce::String builtInUid (int item) { return item == library::kInit ? juce::String ("INIT") : library::isSheet (item) ? "sheet " + library::number (library::kSheetPrograms[item - library::kFirstSheet].slot) : "vintage " + library::number (item); }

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
        int item, corrected; double cv, tune; p5::Board::Program lent;
        { const juce::SpinLock::ScopedLockType sl (lock); s = engine.save(); item = engine.library(); lent = engine.board.lentProgram(); corrected = engine.board.recalledVersion(); cv = libraryCv; tune = libraryTune; }
        if (item >= 0)
        {
            t.setProperty ("preset", item == library::kInit ? juce::String ("INIT") : nameOf (item), nullptr);
            if (item < library::kItems) t.setProperty ("presetUid", builtInUid (item), nullptr);
            else { const juce::ScopedLock sl (namesLock); if (const auto i = names.find (item); i != names.end()) t.setProperty ("presetUid", i->second.second, nullptr); }
            t.setProperty ("presetData", juce::MemoryBlock (lent.data(), lent.size()), nullptr);
        }
        t.setProperty ("correctedSlot", corrected, nullptr);
        t.setProperty ("slotsAsHeard", juce::int64 (heardSlots), nullptr);
        t.setProperty ("presetFilterCv", cv, nullptr);
        t.setProperty ("presetTuneCents", tune, nullptr);
        t.setProperty ("machine", juce::MemoryBlock (&s, sizeof s), nullptr);
    }
    juce::MemoryOutputStream os (out, false);
    t.writeToStream (os);
}

void Processor::setStateInformation (const void* data, int size)
{
    const auto t = juce::ValueTree::readFromData (data, size_t (size));
    if (! t.hasType ("P5") || int (t["version"]) != kStateVersion) return;
    rememberPrograms();         // what was recorded a moment ago is still the user's
    if (auto p = t.getChildWithName (params.state.getType()); p.isValid()) params.replaceState (p.createCopy());
    for (auto& c : ccMap) c = -1;
    for (const auto& pair : juce::StringArray::fromTokens (t["cc"].toString(), " ", ""))
        if (pair.containsChar (':'))
        {
            const int c = pair.getIntValue(), k = pair.fromFirstOccurrenceOf (":", false, false).getIntValue();
            if (c >= 0 && c < 128 && k >= 0 && k < kControls) ccMap[c] = k;
        }
    channel = juce::jlimit (0, 16, int (t["midiChannel"]));
    // Corrected pitch is on unless it was switched off by hand. Projects from before 1.3.0 know nothing of it:
    // the sound they were saved with is corrected as well, with every knob that was moved.
    rawTuning = bool (t["originalTuning"]);
    const bool old = ! t.hasProperty ("originalTuning");
    const int u = juce::jlimit (1, 64, int (t["unit"]));
    const auto* m = t["machine"].getBinaryData();
    p5::Engine::Saved s;
    const bool whole = ready && m != nullptr && m->getSize() == sizeof s;
    if (whole) std::memcpy (&s, m->getData(), sizeof s);
    p5::Board::Program sound {};
    pitch::Root root;
    if (old && whole && (s.board.ram[0x84] & 0x80) && bytesOf (s, sound)) root = pitch::find (Patch::from (sound)); // not with PRESET off: then the knobs are the sound
    if (whole)
    {
        const juce::ScopedLock guard (programsLock);
        heardSlots = uint64_t (juce::int64 (t["slotsAsHeard"]));
        storedPrograms = s.board.nvram; // a project brings its own programs; they don't replace the user's stored ones
        noteChanges (storedPrograms);
        correctSlots();
    }
    const juce::SpinLock::ScopedLockType sl (lock);
    unit = u;
    engine.setUnit (uint32_t (u), 1);
    engine.board.useRecallVersion (! rawTuning);
    fresh = true;
    if (whole)
    {
        engine.restore (s);
        engine.board.setRecalledVersion (t.hasProperty ("correctedSlot") ? juce::jlimit (-2, 39, int (t["correctedSlot"])) : -1);
        libraryCv = juce::jlimit (-2.0, 2.0, double (t["presetFilterCv"]));
        libraryTune = juce::jlimit (-100.0, 100.0, double (t["presetTuneCents"]));
        if (root.shift != 0 || root.cents != 0)
        {
            engine.recallInstead (pitch::transposed (sound, root.shift));
            libraryCv = pitch::filterCv (sound, root.shift);
            libraryTune = root.cents;
        }
        if (const auto* d = t["presetData"].getBinaryData(); d != nullptr && d->getSize() == 24)
        {
            // The built-in ones have fixed IDs. Any other, known to this computer or not, comes back from
            // the project itself; shownProgram() looks it up in the library.
            p5::Board::Program lent;
            std::memcpy (lent.data(), d->getData(), 24);
            const auto name = t["preset"].toString(), uid = t["presetUid"].toString();
            int item = kForeign;
            for (int i = library::kSlots; i < library::kItems; ++i) if (uid.isEmpty() ? i <= library::kInit && name == nameOf (i) : uid == builtInUid (i)) item = i;
            if (item == kForeign) remember (kForeign, name, uid);
            engine.resumeLibrary (item, lent);
        }
        program = engine.library() >= 0 ? engine.library() : engine.currentProgram();
        hostProgram = engine.currentProgram(); // the slot, also below a library preset
        programRequest = -1;
    }
    for (int i = 0; i < kControls; ++i) taken[i] = values[i]->load();
    publishKnobs();
}

void Processor::forget (int knob) { for (auto& c : ccMap) if (c.load() == knob) c = -1; }
int Processor::ccFor (int knob) const { for (int i = 0; i < 128; ++i) if (ccMap[i].load() == knob) return i; return -1; }

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
