// Loads the finished VST3 as a host does and plays it: vst3_host <Prophet-5.vst3>
// Needs no window. Exit code 77: the plugin has no ROM files.
// SPDX-License-Identifier: AGPL-3.0-only
#include "../engine/Engine.h"
#include "testing.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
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
    check (p->getNumPrograms() == 40 && p->getProgramName (9) == "2-2", "the host sees %d presets, 1-1 to 5-8", p->getNumPrograms());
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
