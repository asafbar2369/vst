// What the window shows against what the instrument does: every knob and light, for every way to get at a sound.
// Part of plugin_tests.cpp; needs the ROM files and a display. SPDX-License-Identifier: AGPL-3.0-only
#pragma once

struct Watch : juce::AudioProcessorParameter::Listener // counts writes to the knobs' parameters
{
    std::atomic<int> changes { 0 }, gestures { 0 };
    void parameterValueChanged (int, float) override { ++changes; }
    void parameterGestureChanged (int, bool) override { ++gestures; }
};
// How many of the 24 knobs and 22 lights differ from a program. Names the first.
static int differs (Editor& e, const p5::Board::Program& want, juce::String& what)
{
    const auto p = Patch::from (want); int n = 0;
    for (int i = 0; i < kNumKnobs; ++i) for (int k = 0; k < Patch::kKnobs; ++k) if (kPatchPots[k] == kKnobs[i].pot)
        if (std::fabs (e.knob (i).getValue() * 120 - p.step[k]) > 0.01) { ++n; what << kKnobs[i].name << " shows " << juce::String (e.knob (i).getValue() * 10, 2) << ", is " << juce::String (p.step[k] / 12.0, 2) << "; "; }
    for (int i = 0; i < kNumButtons; ++i) for (int k = 0; k < Patch::kSwitches; ++k) if (kPatchSwitches[k] == kButtons[i].sw)
        if ((e.lightShown (i) > 0.5f) != p.on[k]) { ++n; what << kButtons[i].group << " " << kButtons[i].name << " light is " << (p.on[k] ? "off; " : "on; "); }
    return n;
}
static void syncTests()
{
    section ("The window shows what the instrument plays");
    scratch(); PresetStore::root().deleteRecursively();
    Host h; h.run (0.3); auto& s = h.p.store(); s.reload();
    std::unique_ptr<juce::AudioProcessorEditor> ed (h.p.createEditor()); auto& e = dynamic_cast<Editor&> (*ed); e.setVisible (true); e.addToDesktop (juce::ComponentPeer::windowHasTitleBar);
    const auto look = [&] (double seconds = 0.6) { h.run (seconds); for (int i = 0; i < 24; ++i) e.refresh(); };
    const auto expected = [&] (int item) { const auto d = h.p.dataOf (item); const bool raw = h.p.originalTuning(); return raw ? d : library::isSlot (item) ? pitch::atConcertPitch (d) : library::isSheet (item) ? pitch::transposed (d, library::kSheetPrograms[item - library::kFirstSheet].shift) : d; };
    Watch watch; for (int i = 0; i < kNumKnobs; ++i) h.p.control (i)->addListener (&watch);

    for (const bool raw : { false, true })
    {
        h.p.setOriginalTuning (raw); int right = 0; juce::String what;
        for (int i = 0; i < library::kItems; ++i) { h.p.requestProgram (i); look(); juce::String w; if (differs (e, expected (i), w) == 0) ++right; else if (what.length() < 300) what << library::number (i) << ": " << w; }
        check (right == library::kItems, "%s: %d of %d sounds with all 24 knobs and 22 lights as they play %s", raw ? "original tuning" : "corrected pitch", right, library::kItems, what.toRawUTF8());
    }
    h.p.setOriginalTuning (false); look();
    check (watch.changes == 0 && watch.gestures == 0, "no parameter was written by that (%d), so no automation is touched", watch.changes.load());

    const auto shows = [&] (const p5::Board::Program& p) { juce::String d; return differs (e, p, d) == 0; };
    // One check: the window against a program. What is wrong is found before the line is printed, and nothing is added when nothing is.
    const auto checkShows = [&] (const p5::Board::Program& p, const char* name, bool also = true) { juce::String d; const int n = differs (e, p, d); check (n == 0 && also, "%s%s%s", name, n > 0 || ! also ? ": WRONG " : "", d.toRawUTF8()); };
    h.run (0.05, { M::programChange (1, 20) }); look(); checkShows (expected (20), "MIDI program change");
    h.run (0.05, { M::controllerEvent (1, 0, Processor::kVintageBank), M::programChange (1, 61), M::controllerEvent (1, 0, 0) }); look(); checkShows (expected (101), "MIDI bank and program change to VINTAGE 062");
    h.p.setCurrentProgram (11); look(); checkShows (expected (11), "the host's program change (setCurrentProgram)");
    auto& b = e.presetBrowser(); b.open (PresetStore::factory); b.step (1); look(); const int after = h.p.shownProgram(); bool ok = after != 11 && shows (expected (after)); b.step (-1); look(); checkShows (expected (11), "NEXT and PREVIOUS", ok && h.p.shownProgram() == 11);

    // Turning. Every knob on a program that has it elsewhere than the panel's own knob stands.
    int took = 0, others = 0; juce::String bad;
    for (int i = 0; i < kNumKnobs; ++i)
    {
        h.p.requestProgram (44); look(); int k = 0; while (kPatchPots[k] != kKnobs[i].pot) ++k;
        auto want = Patch::from (expected (44)); const double to = want.step[k] > 60 ? 0.25 : 0.75; want.step[k] = int (to * 120);
        e.knob (i).setValue (to, juce::sendNotificationSync); h.run (0.3); p5::Board::Program now; h.p.snapshot (now); for (int t = 0; t < 24; ++t) e.refresh();
        took += Patch::from (now).step[k] == want.step[k]; juce::String x; others += differs (e, want.bytes(), x) == 0 && now == want.bytes(); if (x.isNotEmpty()) bad << x;
    }
    check (took == 24 && others == 24, "each of 24 knobs turned in the window: %d take effect, %d with everything else unchanged %s", took, others, bad.toRawUTF8());
    // The case that used to go wrong: the panel's knob stands where the player turns to, the program elsewhere.
    int again = 0;
    for (int i = 0; i < kNumKnobs; ++i)
    {
        int k = 0; while (kPatchPots[k] != kKnobs[i].pot) ++k; const int there = Patch::from (expected (44)).step[k]; const double to = there > 60 ? 0.25 : 0.75;
        h.p.control (i)->setValueNotifyingHost (float (to)); h.run (0.2); h.p.requestProgram (44); look();
        const bool before = std::fabs (e.knob (i).getValue() * 120 - there) < 0.01; e.knob (i).setValue (to, juce::sendNotificationSync); look (0.3);
        p5::Board::Program now; h.p.snapshot (now); again += before && Patch::from (now).step[k] == int (to * 120) && std::fabs (e.knob (i).getValue() - to) < 1e-4;
    }
    check (again == 24, "%d of 24 also when the panel's own knob stood there already", again);
    h.p.requestProgram (44); look(); h.p.control (12)->setValueNotifyingHost (0.61f); look (0.3); check (std::fabs (e.knob (12).getValue() - 0.61) < 1e-4, "automation of CUTOFF moves the knob, to %.3f", e.knob (12).getValue());
    h.run (0.05); { h.p.learn (13); h.run (0.05, { M::controllerEvent (1, 21, 1) }); h.run (0.05, { M::controllerEvent (1, 21, 100) }); juce::MessageManager::getInstance()->runDispatchLoopUntil (400); look (0.3); } check (std::fabs (e.knob (13).getValue() - 100 / 127.0) < 1e-3, "a MIDI controller on RESONANCE moves the knob, to %.3f", e.knob (13).getValue());
    const double tune = e.knob (Processor::kTune).getValue(), volume = 0.37; h.p.control (Processor::kVolume)->setValueNotifyingHost (float (volume)); juce::MessageManager::getInstance()->runDispatchLoopUntil (100);

    // INIT, after all 24 knobs and all 22 lights were put elsewhere. Its positions are written down here a second time, as
    // the panel shows them, and not taken from the library: a wrong INIT in the library fails, too.
    static constexpr double kPanel[] = { 0, 0, 4.58, 0, 4, 5, 4, 0, 5, 6, 0, 0, 10, 0, 0, 0, 0, 10, 0, 0, 0, 10, 0.5, 0 };
    static_assert (std::size (kPanel) == kNumKnobs);
    const auto init = library::program (library::kInit); const auto initPatch = Patch::from (init);
    const auto lights = [&] (auto&& each) { for (int i = 0; i < kNumButtons; ++i) for (int k = 0; k < Patch::kSwitches; ++k) if (kPatchSwitches[k] == kButtons[i].sw) each (i, bool (initPatch.on[k])); };
    const auto displace = [&]
    {
        for (int i = 0; i < 24; ++i) e.knob (i).setValue (std::fmod (kPanel[i] / 10 + 0.31 + 0.01 * i, 0.99), juce::sendNotificationSync);
        look();
        for (int round = 0; round < 2; ++round) lights ([&] (int i, bool on) { if ((e.lightShown (i) > 0.5f) != on) return; auto* q = h.p.params.getParameter (kButtons[i].id); q->setValueNotifyingHost (1); h.run (0.1); q->setValueNotifyingHost (0); h.run (0.1); for (int n = 0; n < 24; ++n) e.refresh(); });
        look();
    };
    const auto isInit = [&] (const char* name)
    {
        juce::String d; int displayed = 0, lit = 0, wrongLights = 0; for (int i = 0; i < 24; ++i) if (std::fabs (e.knob (i).getValue() * 10 - kPanel[i]) < 0.05) ++displayed; else d << kKnobs[i].name << " shows " << juce::String (e.knob (i).getValue() * 10, 2) << ", should be " << juce::String (kPanel[i], 2) << "; ";
        lights ([&] (int i, bool on) { const bool now = e.lightShown (i) > 0.5f; lit += now; if (now != on) { ++wrongLights; d << kButtons[i].group << " " << kButtons[i].name << " light; "; } });
        p5::Board::Program inside; h.p.snapshot (inside);
        check (displayed == 24 && wrongLights == 0 && inside == init && h.p.shownProgram() == library::kInit, "%s: %d of 24 knobs and %d of 22 lights shown as INIT has them (%d lit), %s in the instrument%s%s", name, displayed, 22 - wrongLights, lit, inside == init ? "the same 24 bytes" : "ANOTHER PROGRAM", d.isEmpty() ? "" : ": WRONG ", d.toRawUTF8());
    };
    for (const int press : { 1, 2 })
    {
        displace(); juce::String d; int away = 0; for (int i = 0; i < 24; ++i) if (std::fabs (e.knob (i).getValue() * 10 - kPanel[i]) > 0.5) ++away; else d << ", " << kKnobs[i].name << " at " << juce::String (e.knob (i).getValue() * 10, 2) << " instead of " << juce::String (std::fmod (kPanel[i] / 10 + 0.31 + 0.01 * i, 0.99) * 10, 2); int other = 0; lights ([&] (int i, bool on) { other += (e.lightShown (i) > 0.5f) != on; });
        check (away == 24 && other == 22, "before INIT, %d of 24 knobs and %d of 22 lights stand elsewhere%s", away, other, d.toRawUTF8());
        e.newPreset(); look(); isInit (press == 1 ? "INIT" : "INIT a second time");
    }
    look (2.0); isInit ("two seconds later"); h.run (0.5, { M::noteOn (1, 60, 1.0f) }); look(); isInit ("after playing a note"); h.run (0.3, { M::noteOff (1, 60) });
    h.p.setOriginalTuning (true); displace(); e.newPreset(); look(); isInit ("INIT in original tuning"); h.p.setOriginalTuning (false); look(); isInit ("and back in corrected pitch");
    check (std::fabs (e.knob (Processor::kVolume).getValue() - volume) < 1e-4 && e.knob (Processor::kTune).getValue() == tune, "VOLUME and MASTER TUNE belong to the instrument, not to a sound, and stay");

    // An own preset, and a project in a new instance.
    e.knob (12).setValue (0.42, juce::sendNotificationSync); h.run (0.3); Preset mine; h.p.snapshot (mine.data); mine.name = "Mine"; mine.folder = PresetStore::user; mine.bank = "Desk"; std::vector<Preset> one { mine }; s.add (one);
    h.p.requestProgram (3); look(); h.p.requestProgram (one[0].id); look(); checkShows (mine.data, "a USER preset");
    e.knob (13).setValue (0.55, juce::sendNotificationSync); h.run (0.3); h.p.snapshot (mine.data); juce::MemoryBlock project; h.p.getStateInformation (project);
    {
        Host n; n.run (0.2); std::unique_ptr<juce::AudioProcessorEditor> ne (n.p.createEditor()); auto& f = dynamic_cast<Editor&> (*ne);
        n.p.setStateInformation (project.getData(), int (project.getSize())); for (int i = 0; i < 24; ++i) f.refresh();
        // The lights come with the first audio.
        juce::String x; int knobs = 0; const auto p = Patch::from (mine.data); for (int i = 0; i < kNumKnobs; ++i) for (int k = 0; k < Patch::kKnobs; ++k) if (kPatchPots[k] == kKnobs[i].pot) knobs += std::fabs (f.knob (i).getValue() * 120 - p.step[k]) <= 1.01;
        n.run (0.3); for (int i = 0; i < 24; ++i) f.refresh(); int lights = 0; for (int i = 0; i < kNumButtons; ++i) for (int k = 0; k < Patch::kSwitches; ++k) if (kPatchSwitches[k] == kButtons[i].sw) lights += (f.lightShown (i) > 0.5f) == p.on[k];
        check (knobs == 24 && lights == 22, "a project in a new instance, with edits: %d of 24 knobs before any audio, %d of 22 lights", knobs, lights);
        // Turned while no audio runs: the knob stays where the hand put it.
        f.knob (12).setValue (0.9, juce::sendNotificationSync); for (int i = 0; i < 40; ++i) f.refresh(); check (std::fabs (f.knob (12).getValue() - 0.9) < 1e-5, "turned while the host is stopped, a knob stays where it was put");
    }

    // The sound is the same with and without a window that looks on.
    juce::AudioBuffer<float> out[2];
    for (const int with : { 0, 1 })
    {
        Host x; std::unique_ptr<juce::AudioProcessorEditor> xe; if (with) xe.reset (x.p.createEditor());
        std::vector<float> all; for (const int p : { 0, 8, 47, 99, library::kInit, library::kFirstSheet }) { x.p.requestProgram (p); auto a = x.run (0.3); if (with) for (int i = 0; i < 20; ++i) dynamic_cast<Editor&> (*xe).refresh(); auto c = x.run (0.5, { M::noteOn (1, 60, 1.0f) }); if (with) for (int i = 0; i < 20; ++i) dynamic_cast<Editor&> (*xe).refresh(); auto d = x.run (0.3, { M::noteOff (1, 60) }); for (auto* q : { &a, &c, &d }) all.insert (all.end(), q->getReadPointer (0), q->getReadPointer (0) + q->getNumSamples()); }
        out[with].setSize (1, int (all.size())); out[with].copyFrom (0, 0, all.data(), int (all.size()));
    }
    int unequal = 0; for (int i = 0; i < out[0].getNumSamples(); ++i) unequal += out[0].getSample (0, i) != out[1].getSample (0, i);
    check (unequal == 0 && out[0].getMagnitude (0, out[0].getNumSamples()) > 1e-3, "six sounds with the window open and without: every one of %d samples equal", out[0].getNumSamples());
    for (int i = 0; i < kNumKnobs; ++i) h.p.control (i)->removeListener (&watch);
}
