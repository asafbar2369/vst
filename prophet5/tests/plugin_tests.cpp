// The plugin itself, without a host: MIDI, parameters, buttons, state, programs, threads.
// Works without the ROM files too (it must stay silent and say what is missing).
// SPDX-License-Identifier: AGPL-3.0-only
#include "../plugin/Processor.h"
#include "../plugin/RomLibrary.h"
#include "testing.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <thread>
using namespace t;

static double level (const juce::AudioBuffer<float>& b) { return double (b.getRMSLevel (0, 0, b.getNumSamples())); }

struct Host
{
    Processor p;
    double rate; int block;
    explicit Host (double r = 48000, int b = 512) : rate (r), block (b) { p.setPlayConfigDetails (0, 2, r, b); p.prepareToPlay (r, b); }
    juce::AudioBuffer<float> run (double seconds, std::vector<juce::MidiMessage> first = {}, int at = 0)
    {
        const int n = int (seconds * rate);
        juce::AudioBuffer<float> all (2, n); all.clear();
        for (int i = 0; i < n; i += block)
        {
            const int k = std::min (block, n - i);
            juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, i, k);
            juce::MidiBuffer m;
            if (i == 0) for (auto& e : first) m.addEvent (e, std::min (at, k - 1));
            p.processBlock (b, m);
        }
        return all;
    }
};
using M = juce::MidiMessage;

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    Host h;
    section ("Plugin");
    check (h.p.params.processor.getParameters().size() == 28 + 37, "%d parameters: 26 knobs, 2 wheels, 37 buttons", h.p.params.processor.getParameters().size());
    if (! h.p.running())
    {
        const auto r = h.p.romReport().toStdString();
        std::printf ("%s\n", r.c_str());
        check (r.find ("MISSING") != std::string::npos && r.find ("6337d2ae") != std::string::npos, "the report names the missing files");
        check (level (h.run (0.5, { M::noteOn (1, 60, 1.0f) })) == 0, "silent without the firmware");
        juce::MemoryBlock s; h.p.getStateInformation (s); h.p.setStateInformation (s.getData(), int (s.getSize()));
        check (true, "state calls are safe without the firmware");
        std::printf ("The rest needs the ROM files.\n");
        finish();
        return failed ? 1 : 77;
    }
    check (true, "firmware found, verified and running without any setup");
    h.run (0.3);
    auto a = h.run (0.5, { M::noteOn (1, 57, 1.0f) });
    check (level (a) > 1e-3, "plays at once: %.1f dBFS", db (level (a)));
    h.run (3, { M::noteOff (1, 57) });

    // Timing: a note inside a block starts there, whatever the block size.
    section ("MIDI");
    for (int c : { 0, 100, 400 })
    {
        Host x; x.run (0.3);
        juce::AudioBuffer<float> b (2, 4096); juce::MidiBuffer m; m.addEvent (M::noteOn (1, 60, 1.0f), c); x.block = 4096;
        x.p.processBlock (b, m);
        int first = -1; for (int i = 0; i < 4096 && first < 0; ++i) if (std::fabs (b.getSample (0, i)) > 1e-3f) first = i;
        check (first > c && first < c + 1500, "note at sample %d sounds at %d (the scanner takes up to 20 ms)", c, first);
    }
    h.run (1.2, { M::programChange (1, 17) });
    check (h.p.shownProgram() == 17, "program change 17 selects program 3-2");
    h.run (0.2, { M::pitchWheel (1, 16383), M::controllerEvent (1, 1, 127) });
    juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
    check (*h.p.params.getRawParameterValue ("pitchWheel") > 0.99f && *h.p.params.getRawParameterValue ("modWheel") > 0.99f, "pitch bend and CC 1 move the wheels");
    h.p.learn (12); h.run (0.1, { M::controllerEvent (1, 74, 32) });
    juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
    check (h.p.ccFor (12) == 74 && std::fabs (*h.p.params.getRawParameterValue ("filtCutoff") - 32 / 127.0f) < 1e-4f, "MIDI learn: CC 74 turns the cutoff knob");

    section ("Every control reaches the instrument");
    {
        int ok = 0; juce::String bad;
        for (int i = 0; i < 24; ++i)
        {
            Host x; x.run (0.1);
            auto* q = x.p.control (i);
            juce::MemoryBlock s0, s1;
            x.p.getStateInformation (s0); q->setValueNotifyingHost (q->getValue() > 0.5f ? 0.1f : 0.9f); x.run (0.5); x.p.getStateInformation (s1);
            const auto ram = [] (const juce::MemoryBlock& b, int k) { const auto t = juce::ValueTree::readFromData (b.getData(), b.getSize()); p5::Engine::Saved v; std::memcpy (&v, t["machine"].getBinaryData()->getData(), sizeof v); return v.board.ram[size_t (0xc8 + k)]; };
            const int pot = (2 - kKnobs[i].pot / 8) * 8 + kKnobs[i].pot % 8; // the firmware's scanning order
            if (ram (s0, pot) != ram (s1, pot)) ++ok; else bad << kKnobs[i].name << " ";
        }
        check (ok == 24, "%d of 24 scanned knobs are read by the firmware %s", ok, bad.toRawUTF8());
        ok = 0; bad = {};
        const int toggles = 24; // the first 24 buttons are switches with a light, TUNE is the last of them
        Host x; x.run (0.3);
        for (int i = 0; i < toggles - 1; ++i)
        {
            x.run (0.2); const float l0 = x.p.light (kButtons[i].led);
            x.p.click (i); x.run (0.3); const float l1 = x.p.light (kButtons[i].led);
            x.p.click (i); x.run (0.3); const float l2 = x.p.light (kButtons[i].led);
            if ((l0 > 0.01f) != (l1 > 0.01f) && (l0 > 0.01f) == (l2 > 0.01f)) ++ok; else bad << kButtons[i].group << " " << kButtons[i].name << ", ";
        }
        check (ok == toggles - 1, "%d of 23 switches toggle and light their LED %s", ok, bad.toRawUTF8());
        x.p.click (23); x.run (0.5); const bool tuning = x.p.isTuning(); x.run (8);
        check (tuning && ! x.p.isTuning(), "TUNE runs Auto-Tune and returns to playing");
    }

    {
        // RECORD held with TO CASSETTE parks the firmware in its tape routine; no tape is connected here.
        Host x; x.run (0.3);
        const auto hold = [&] (const char* id, float v) { x.p.params.getParameter (id)->setValueNotifyingHost (v); x.run (0.15); };
        hold ("swRecord", 1); hold ("swToCass", 1); hold ("swToCass", 0); hold ("swRecord", 0);
        const double stuck = level (x.run (0.5, { M::noteOn (1, 57, 1.0f) })); x.run (0.1, { M::noteOff (1, 57) });
        x.p.restart(); x.run (0.3);
        const double back = level (x.run (0.5, { M::noteOn (1, 57, 1.0f) }));
        check (back > 1e-3 && back > stuck * 3, "power off/on brings the instrument back from the tape routine (%.0f, then %.1f dBFS)", db (stuck + 1e-9), db (back));
    }

    section ("State and hosts");
    {
        Host x; x.run (1.0, { M::programChange (1, 21) }); x.p.control (12)->setValueNotifyingHost (0.33f); x.run (0.4);
        juce::MemoryBlock s; x.p.getStateInformation (s);
        Host y (96000, 128); y.p.setStateInformation (s.getData(), int (s.getSize()));
        y.run (0.3);
        check (y.p.shownProgram() == 21 && std::fabs (*y.p.params.getRawParameterValue ("filtCutoff") - 0.33f) < 1e-6f, "a saved project comes back with its program and knobs (%d bytes)", int (s.getSize()));
        auto ya = y.run (1, { M::noteOn (1, 60, 1.0f) }); auto xa = x.run (1, { M::noteOn (1, 60, 1.0f) });
        check (std::fabs (db (level (ya) / level (xa))) < 3, "and sounds alike at another sample rate (%.2f dB apart; the oscillators run free)", db (level (ya) / level (xa)));
        juce::MemoryBlock junk ("not a state at all", 18); y.p.setStateInformation (junk.getData(), 18);
        check (level (y.run (0.2)) > 0, "a damaged state is ignored");
    }
    {
        std::vector<std::unique_ptr<Host>> many; for (int i = 0; i < 4; ++i) many.push_back (std::make_unique<Host>());
        std::vector<std::thread> th; std::atomic<int> sounding { 0 };
        for (auto& m : many) th.emplace_back ([&sounding, q = m.get()] { q->run (0.2); if (level (q->run (1, { M::noteOn (1, 60, 1.0f) })) > 1e-3) ++sounding; });
        for (auto& q : th) q.join();
        check (sounding == 4, "four instances on four threads all play");
    }
    {
        Host x; std::atomic<bool> stop { false };
        std::thread audio ([&] { while (! stop) x.run (0.02, { M::noteOn (1, 48 + int (juce::Random::getSystemRandom().nextInt (36)), 1.0f) }); });
        for (int i = 0; i < 60; ++i) { juce::MemoryBlock s; x.p.getStateInformation (s); x.p.setStateInformation (s.getData(), int (s.getSize())); x.p.requestProgram (i % 40); juce::MessageManager::getInstance()->runDispatchLoopUntil (5); }
        stop = true; audio.join();
        check (true, "state saving, loading and program changes while audio runs");
    }
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (h.p.createEditor());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        check (ed != nullptr && ed->getWidth() > 0, "the window opens (%d x %d)", ed->getWidth(), ed->getHeight());
        const auto shot = ed->createComponentSnapshot (ed->getLocalBounds());
        if (const auto f = juce::SystemStats::getEnvironmentVariable ("P5_SCREENSHOT", {}); f.isNotEmpty()) { juce::File out (f); out.deleteFile(); juce::FileOutputStream os (out); juce::PNGImageFormat().writeImageToStream (shot, os); }
    }
    return finish();
}
