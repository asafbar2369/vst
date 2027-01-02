// Loads the finished VST3 as a host does and plays it: vst3_host <Prophet-5.vst3>
// Needs no window. Exit code 77: the plugin has no ROM files.
// SPDX-License-Identifier: AGPL-3.0-only
#include "../engine/Engine.h"
#include "testing.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "vblank_fault.h"
using namespace t;
using Msg = juce::MidiMessage;

static juce::AudioBuffer<float> run (juce::AudioPluginInstance& p, double rate, double seconds, std::vector<Msg> first = {})
{
    constexpr int block = 512;
    const int n = int (seconds * rate) / block * block;
    juce::AudioBuffer<float> all (2, n);
    for (int i = 0; i < n; i += block)
    {
        juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, i, block); b.clear();
        juce::MidiBuffer m; if (i == 0) for (auto& e : first) m.addEvent (e, 0);
        p.processBlock (b, m);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    return all;
}
static double level (const juce::AudioBuffer<float>& b) { return double (b.getRMSLevel (0, b.getNumSamples() / 2, b.getNumSamples() / 2)); }

// The strongest partial near a frequency, in cents from it.
static double cents (const juce::AudioBuffer<float>& b, double rate, double expect)
{
    const int n = b.getNumSamples(); double best = 0, at = 0;
    for (double c = -100; c <= 100; c += 1)
    {
        const double f = expect * std::pow (2, c / 1200); double re = 0, im = 0;
        for (int i = n / 3; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2 * juce::MathConstants<double>::pi * (i - n / 3) / (n - n / 3)), a = 2 * juce::MathConstants<double>::pi * f * i / rate, x = double (b.getSample (0, i)) * w;
            re += x * std::cos (a); im += x * std::sin (a);
        }
        if (re * re + im * im > best) { best = re * re + im * im; at = c; }
    }
    return at;
}

// The program in the instrument's own RAM, read out of the state a host would save.
static int programInside (juce::AudioPluginInstance& p)
{
    juce::MemoryBlock m, c; p.getStateInformation (m);
    const auto xml = juce::AudioProcessor::getXmlFromBinary (m.getData(), int (m.getSize()));
    const auto* part = xml != nullptr ? xml->getChildByName ("IComponent") : nullptr;
    if (part == nullptr || ! c.fromBase64Encoding (part->getAllSubText())) return -1;
    const auto state = juce::ValueTree::readFromData (c.getData(), c.getSize());
    const auto* machine = state["machine"].getBinaryData();
    if (machine == nullptr || machine->getSize() != sizeof (p5::Engine::Saved)) return -2;
    p5::Engine::Saved s; std::memcpy (&s, machine->getData(), sizeof s);
    return s.board.ram[0x90] * 8 + s.board.ram[0x91];
}

// ------------------------------------------------------------------------------ compatibility
// vst3_host <old.vst3> write <folder>     the old version saves projects and plays them
// vst3_host <new.vst3> compare <folder>   the new one opens the same projects and plays the same
// vst3_host <new.vst3> compare <folder> <out>   the same, for a version whose circuits changed on purpose: what it plays goes to
//                                         <out>, for tests/passages.py to compare as sound. P5_FILTER_1_3_0 builds the old filter

struct Bench
{
    juce::AudioPluginFormat& format; const juce::PluginDescription& type; juce::File dir; bool write; juce::File out {};
    int same = 0, close = 0, all = 0; double worst = -200; juce::String bad;
    std::unique_ptr<juce::AudioPluginInstance> make() const { juce::String e; auto p = format.createInstanceFromDescription (type, 48000, 512, e); p->enableAllBuses(); p->prepareToPlay (48000, 512); return p; }
    void keep (const juce::String& name, const juce::String& text, int& good, int& count) const
    {
        const auto f = dir.getChildFile (name + ".txt");
        if (write) { f.replaceWithText (text, false, false, "\n"); return; }
        ++count; if (f.loadFileAsString() == text) ++good; else
        {
            const auto a = juce::StringArray::fromLines (f.loadFileAsString()), b = juce::StringArray::fromLines (text); int told = 0;
            for (const auto& x : a) if (! b.contains (x) && told++ < 4) std::printf ("        %s was: %s\n", name.toRawUTF8(), x.substring (0, 200).toRawUTF8());
            for (const auto& x : b) if (! a.contains (x) && told++ < 8) std::printf ("        %s now: %s\n", name.toRawUTF8(), x.substring (0, 200).toRawUTF8());
        }
    }
    void audio (const juce::String& name, const juce::AudioBuffer<float>& a)
    {
        const auto f = dir.getChildFile (name + ".f32"); const size_t bytes = size_t (a.getNumSamples()) * 4;
        if (write) { f.replaceWithData (a.getReadPointer (0), bytes); return; }
        juce::MemoryBlock m; f.loadFileAsData (m); ++all;
        if (m.getSize() != bytes) { bad << name << " (length) "; return; }
        const auto* b = static_cast<const float*> (m.getData()); double d = 0, s = 0;
        for (int i = 0; i < a.getNumSamples(); ++i) { const double x = double (a.getSample (0, i)) - double (b[i]); d += x * x; s += double (b[i]) * double (b[i]); }
        if (out != juce::File()) out.getChildFile (name + ".f32").replaceWithData (a.getReadPointer (0), bytes);
        if (std::equal (b, b + a.getNumSamples(), a.getReadPointer (0))) { ++same; return; }
        const double r = db (std::sqrt (d / std::max (s, 1e-20))); worst = std::max (worst, r);
        if (r < -60) ++close; else bad << name << " (" << juce::String (r, 1) << " dB) ";
    }
};
static const std::vector<Msg> kChord { Msg::noteOn (1, 48, 1.0f), Msg::noteOn (1, 55, 1.0f), Msg::noteOn (1, 64, 1.0f) }, kOff { Msg::noteOff (1, 48), Msg::noteOff (1, 55), Msg::noteOff (1, 64) };
// The program list shows names since 1.3.0, "2-3  Organ With Resonance". Compared is the part that was there before.
static juce::String number (const juce::String& t) { return t.length() > 5 && t[1] == '-' && t.substring (3, 5) == "  " ? t.substring (0, 3) : t; }
static juce::String values (juce::AudioPluginInstance& p) { juce::String t; for (auto* x : p.getParameters()) t << x->getName (60) << " = " << juce::String (x->getValue(), 6) << " (" << number (x->getCurrentValueAsText()) << ")\n"; return t; }

// A project from before corrected pitch (1.3.0), with Original Tuning switched on, as the host would have saved it.
static juce::MemoryBlock inOriginalTuning (const juce::MemoryBlock& state)
{
    const auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), int (state.getSize()));
    auto* part = xml != nullptr ? xml->getChildByName ("IComponent") : nullptr;
    juce::MemoryBlock c, out; if (part == nullptr || ! c.fromBase64Encoding (part->getAllSubText())) return state;
    auto t = juce::ValueTree::readFromData (c.getData(), c.getSize());
    if (t.hasProperty ("originalTuning")) return state; // saved by 1.3.0 or later: as it was played
    t.setProperty ("originalTuning", true, nullptr);
    juce::MemoryBlock n; { juce::MemoryOutputStream o (n, false); t.writeToStream (o); }
    part->deleteAllTextElements(); part->addTextElement (n.toBase64Encoding());
    juce::AudioProcessor::copyXmlToBinary (*xml, out); return out;
}

static int compatibility (juce::AudioPluginFormat& format, const juce::PluginDescription& type, const juce::File& dir, bool write, const juce::File& out)
{
    Bench b { format, type, dir, write, out }; dir.createDirectory(); if (out != juce::File()) out.createDirectory();
    const auto wait = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    int good = 0, count = 0, programs = 0, goodValues = 0, valueSets = 0, defaults = 0;
    {
        auto p = b.make(); juce::String t; t << "programs " << p->getNumPrograms() << "\n";
        for (auto* x : p->getParameters())
        {
            const auto* h = dynamic_cast<juce::HostedAudioProcessorParameter*> (x);
            t << (h != nullptr ? h->getParameterID() : juce::String()) << " | " << x->getName (60) << " | " << x->getLabel() << " | steps " << x->getNumSteps() << " | default " << juce::String (x->getDefaultValue(), 6) << " |";
            for (float v : { 0.0f, 0.25f, 0.5f, 1.0f }) t << " " << number (x->getText (v, 40));
            t << "\n";
        }
        b.keep ("parameters", t, good, count);
    }
    if (! write) check (good == count, "every parameter has the ID, name, range, steps, default and text it had (the 40 programs now with their names behind the number), and the program list its 40 entries");
    juce::Random rnd (1980);
    for (int i = 0; i < 40; ++i)
    {
        // A project: a program, half of them with knobs moved afterwards, learned controllers and wheels.
        const auto f = dir.getChildFile ("project" + juce::String (i) + ".state"); const int edits = i % 2 ? 1 + rnd.nextInt (6) : 0;
        std::vector<std::pair<int, float>> e; for (int k = 0; k < edits; ++k) { const int which = rnd.nextInt (22); e.push_back ({ which, rnd.nextFloat() }); }
        if (write)
        {
            auto p = b.make(); run (*p, 48000, 0.3); p->setCurrentProgram (i); run (*p, 48000, 0.8); wait (20);
            for (const auto& [k, v] : e) p->getParameters()[k]->setValue (v);
            run (*p, 48000, 0.5); wait (300); run (*p, 48000, 0.2);
            juce::MemoryBlock m; p->getStateInformation (m); f.replaceWithData (m.getData(), m.getSize());
        }
        juce::MemoryBlock m; f.loadFileAsData (m);
        if (! write)
        {
            auto n = b.make(); n->setStateInformation (m.getData(), int (m.getSize())); run (*n, 48000, 0.3); wait (40); // as it opens, in corrected pitch
            defaults += programInside (*n) == i && n->getCurrentProgram() == i && values (*n) == dir.getChildFile ("values" + juce::String (i) + ".txt").loadFileAsString();
            m = inOriginalTuning (m);
        }
        auto q = b.make(); q->setStateInformation (m.getData(), int (m.getSize())); run (*q, 48000, 0.1); wait (40);
        b.keep ("values" + juce::String (i), values (*q), goodValues, valueSets);
        programs += programInside (*q) == i && q->getCurrentProgram() == i;
        b.audio ("project" + juce::String (i), run (*q, 48000, 1.2, kChord));
        if (i % 4 == 0)
        {
            // What the song then does: host automation of the program, MIDI program changes, knob and wheel moves.
            run (*q, 48000, 0.3, kOff); q->setCurrentProgram ((i + 17) % 40); run (*q, 48000, 0.7); b.audio ("program" + juce::String (i), run (*q, 48000, 1.0, kChord));
            run (*q, 48000, 0.3, kOff); run (*q, 48000, 0.7, { Msg::controllerEvent (1, 0, i % 3), Msg::programChange (1, (i + 9) % 40) }); b.audio ("change" + juce::String (i), run (*q, 48000, 1.0, kChord));
            run (*q, 48000, 0.2, { Msg::programChange (1, 40 + i) }); // ignored since the first version
            juce::AudioBuffer<float> y (2, 24 * 5120); for (int s = 0; s < 24; ++s) { for (int k = 0; k < 24; ++k) if (k != 1) q->getParameters()[k]->setValue (0.5f + 0.45f * float (std::sin (s * 0.4 + k))); const auto part = run (*q, 48000, 0.107); y.copyFrom (0, s * 5120, part, 0, 0, 5120); }
            b.audio ("automation" + juce::String (i), y);
        }
    }
    if (write) { std::printf ("written by %s %s: 40 projects\n", type.name.toRawUTF8(), type.version.toRawUTF8()); return 0; }
    check (defaults == 40, "%d of 40 projects open on their program with every parameter value, in corrected pitch", defaults);
    check (programs == 40, "%d of 40 do so with Original Tuning switched on", programs);
    check (goodValues == valueSets && valueSets == 40, "%d of %d projects restore every parameter value", goodValues, valueSets);
    if (out != juce::File()) check (b.all == 70 && ! b.bad.contains ("length"), "%d passages written to be compared: %d are bit-identical, %d within -60 dB, %d differ more", b.all, b.same, b.close, b.all - b.same - b.close);
    else check (b.same + b.close == b.all && b.all == 70, "%d of %d passages (projects, host program automation, MIDI program changes, knob automation) are bit-identical, %d within -60 dB (worst %.0f) %s", b.same, b.all, b.close, b.worst, b.bad.toRawUTF8());
    return finish();
}

// Opens, resizes and closes the window again and again, with audio running, and opens the menus.
static int windows (juce::AudioPluginFormat& format, const juce::PluginDescription& type, int times, bool fault)
{
    section (fault ? "The window in a host, again and again, with a failing WaitForVBlank" : "The window in a host, again and again");
    auto& dog = Watchdog::of();
    if (fault && ! vblank::install()) { std::printf ("NOT RUN: that call exists on Windows only, and needs a monitor\n"); return 77; }
    vblank::broken = fault;
    juce::String error; auto p = format.createInstanceFromDescription (type, 48000, 512, error); p->enableAllBuses(); p->prepareToPlay (48000, 512); run (*p, 48000, 0.3);
    const auto wait = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    const bool plays = level (run (*p, 48000, 0.5, { Msg::noteOn (1, 60, 1.0f) })) > 1e-4; run (*p, 48000, 0.1, { Msg::noteOff (1, 60) });
    int opened = 0, sized = 0, asked = 0, shown = 0; juce::String got;
    const auto memory = [] { juce::String s = juce::File ("/proc/self/statm").loadFileAsString(); return s.fromFirstOccurrenceOf (" ", false, false).getIntValue() * 4 / 1024; };
    int before = 0;
    for (int i = 0; i < times; ++i)
    {
        if (i == times / 3) before = memory();
        dog.now_ ("opening and sizing the window");
        std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditorIfNeeded());
        if (e == nullptr) continue;
        juce::DocumentWindow w ("host", juce::Colours::black, 0); w.setUsingNativeTitleBar (true); w.setContentNonOwned (e.get(), true); w.setVisible (true); w.toFront (true);
        ++opened; wait (i < 3 ? 500 : 120); run (*p, 48000, 0.05, { Msg::noteOn (1, 48 + i % 24, 1.0f) });
        for (double k : { 0.5, 0.8, 1.3, 1.0, 0.62 })
        {
            const int width = juce::roundToInt (1636 * k); ++asked; e->setSize (width, juce::roundToInt (width * double (e->getHeight()) / e->getWidth())); wait (30);
            if (std::abs (e->getWidth() - width) <= 2) ++sized; else got << e->getWidth() << " for " << width << ", ";
            run (*p, 48000, 0.02);
        }
        shown += e->isShowing(); run (*p, 48000, 0.05, { Msg::noteOff (1, 48 + i % 24) });
        dog.now_ ("closing the window"); w.clearContentComponent(); w.setVisible (false); e.reset(); wait (20);
    }
    const auto sound = run (*p, 48000, 0.5, { Msg::noteOn (1, 60, 1.0f) });
    check (opened == times && shown == times, "opened and closed %d times while it plays", opened);
    check (sized == asked, "%d of %d sizes are taken on %s", sized, asked, got.substring (0, 200).toRawUTF8());
    if (plays) check (level (sound) > 1e-4, "and it still plays (%.1f dBFS)", db (level (sound)));
    else std::printf ("  NOT RUN  whether it still plays: no ROM files\n");
    dog.now_ ("ending the plugin"); p.reset(); check (true, "the plugin ended"); dog.now_ ("leaving the program");
    if (before > 0) check (memory() - before < 40, "memory grew by %d MB over the last %d windows", memory() - before, times - times / 3);
    return finish();
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) return 2;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, juce::String::fromUTF8 (argv[1]));
    section ("The VST3 in a host");
    check (types.size() == 1, "one plugin found");
    if (types.isEmpty()) return 1;
    check (types[0]->isInstrument, "%s %s by %s, an instrument", types[0]->name.toRawUTF8(), types[0]->version.toRawUTF8(), types[0]->manufacturerName.toRawUTF8());
    if (argc > 2 && juce::String (argv[2]) == "windows") return windows (format, *types[0], 40, argc > 3);
    if (argc > 3) return compatibility (format, *types[0], juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]), juce::String (argv[2]) == "write", argc > 4 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]) : juce::File());
    juce::String error;
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        auto p = format.createInstanceFromDescription (*types[0], rate, 512, error);
        if (p == nullptr) { check (false, "%s", error.toRawUTF8()); return 1; }
        p->enableAllBuses(); p->prepareToPlay (rate, 512);
        run (*p, rate, 0.3);
        const auto a = run (*p, rate, 1, { Msg::noteOn (1, 57, 1.0f) });
        if (rate < 45000 && level (a) < 1e-4) { std::printf ("NOT RUN: silent, this build has no ROM files\n"); return 77; }
        check (level (a) > 1e-3 && ! p->isSuspended(), "%6.0f Hz: plays at once, %.1f dBFS, reports %d samples latency", rate, db (level (a)), p->getLatencySamples());
        p->releaseResources();
    }
    const double rate = 48000;
    auto p = format.createInstanceFromDescription (*types[0], rate, 512, error); p->enableAllBuses(); p->prepareToPlay (rate, 512); run (*p, rate, 0.3);
    const auto find = [&] (juce::AudioPluginInstance& q, const char* name) -> juce::AudioProcessorParameter* { for (auto* x : q.getParameters()) if (x->getName (60) == name) return x; return nullptr; };
    const auto press = [&] (const char* n) { auto* b = find (*p, n); if (! b) { check (false, "no parameter %s", n); return; } b->setValue (1); run (*p, rate, 0.1); b->setValue (0); run (*p, rate, 0.1); };
    press ("Performance A-440 (press)");
    const auto tone = run (*p, rate, 1); const double c0 = cents (tone, rate, 440);
    check (std::fabs (c0) < 2 && level (tone) > 1e-4, "A-440 switched on by its parameter: %+.0f cents from 440 Hz", c0);
    press ("Performance A-440 (press)");
    section ("Programs and projects");
    check (p->getNumPrograms() == 40 && p->getProgramName (9) == "2-2  Harmonium", "the host's list is the 40 slots it has always been, now with names: %s", p->getProgramName (9).toRawUTF8());
    const auto one = run (*p, rate, 1, { Msg::noteOn (1, 69, 1.0f) }); run (*p, rate, 2, { Msg::noteOff (1, 69) });
    run (*p, rate, 1, { Msg::programChange (1, 9) }); juce::MessageManager::getInstance()->runDispatchLoopUntil (600); run (*p, rate, 0.1);
    check (programInside (*p) == 9, "MIDI program change 9 puts the instrument on %s", p->getProgramName (programInside (*p)).toRawUTF8());
    p->setCurrentProgram (39); run (*p, rate, 1); const int last = programInside (*p); p->setCurrentProgram (9); run (*p, rate, 1);
    check (last == 39 && programInside (*p) == 9, "the host's preset list selects 5-8 and 2-2");
    const auto two = run (*p, rate, 1, { Msg::noteOn (1, 69, 1.0f) }); run (*p, rate, 2, { Msg::noteOff (1, 69) });
    check (std::fabs (db (level (one) / level (two))) > 0.5, "and sounds different (%.1f and %.1f dBFS)", db (level (one)), db (level (two)));
    press ("Programmer 4 (press)"); run (*p, rate, 0.5); juce::MessageManager::getInstance()->runDispatchLoopUntil (1800); run (*p, rate, 0.1);
    check (p->getCurrentProgram() == 11 && programInside (*p) == 11, "program button 4 on the panel: the host shows %s", p->getProgramName (p->getCurrentProgram()).toRawUTF8());
    find (*p, "Filter Cutoff")->setValue (0.6f); run (*p, rate, 0.5);
    const auto edited = run (*p, rate, 1, { Msg::noteOn (1, 69, 1.0f) }); run (*p, rate, 2, { Msg::noteOff (1, 69) });
    juce::MemoryBlock s; p->getStateInformation (s);
    auto q = format.createInstanceFromDescription (*types[0], rate, 512, error); q->enableAllBuses(); q->prepareToPlay (rate, 512);
    q->setStateInformation (s.getData(), int (s.getSize())); run (*q, rate, 0.5); juce::MessageManager::getInstance()->runDispatchLoopUntil (1500); run (*q, rate, 0.5);
    const auto again = run (*q, rate, 1, { Msg::noteOn (1, 69, 1.0f) });
    q->setCurrentProgram (11); run (*q, rate, 1);
    check (q->getCurrentProgram() == 11 && programInside (*q) == 11 && std::fabs (db (level (again) / level (edited))) < 3, "a saved project returns program %s with its unsaved knob edit (%.1f and %.1f dBFS)", q->getProgramName (q->getCurrentProgram()).toRawUTF8(), db (level (edited)), db (level (again)));
    auto* wheel = find (*p, "Pitch Wheel");
    run (*p, rate, 0.1, { Msg::pitchWheel (1, 16383), Msg::controllerEvent (1, 1, 127) }); juce::MessageManager::getInstance()->runDispatchLoopUntil (600); run (*p, rate, 0.1); juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    check (wheel && wheel->getValue() > 0.99f, "pitch bend arrives (wheel at %.2f)", wheel ? double (wheel->getValue()) : -1);
    return finish();
}
