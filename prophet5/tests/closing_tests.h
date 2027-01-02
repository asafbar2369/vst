// Opening and closing the window, and ending the instrument, while it plays and is used. Part of plugin_tests.cpp; needs a display.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "vblank_fault.h"

// Plays all the time on a thread of its own, as a host does.
struct Playing
{
    Host& h; std::atomic<bool> stop { false }; std::atomic<int> blocks { 0 }; std::thread thread;
    explicit Playing (Host& x) : h (x), thread ([this]
    {
        juce::AudioBuffer<float> b (2, 512);
        for (int i = 0; ! stop; ++i) { juce::MidiBuffer m; if (i % 40 == 0) m.addEvent (M::noteOn (1, 48 + i / 40 % 24, 1.0f), 0); if (i % 40 == 30) m.addEvent (M::noteOff (1, 48 + i / 40 % 24), 0); h.p.processBlock (b, m); ++blocks; std::this_thread::sleep_for (std::chrono::milliseconds (4)); }
    }) {}
    ~Playing() { stop = true; thread.join(); }
};
struct Drawn : juce::Component { int times = 0; void paint (juce::Graphics&) override { ++times; } };

static void closingTests()
{
    section ("Opening and closing the window, and ending");
    auto& dog = Watchdog::of(); scratch(); PresetStore::root().deleteRecursively();
    const auto wait = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    const bool can = vblank::install();
    for (const bool fault : { false, true })
    {
        if (fault && ! can) { std::printf ("  NOT RUN  the same with a failing WaitForVBlank: that call exists on Windows only, and needs a monitor\n"); break; }
        vblank::broken = fault; const char* how = fault ? " with a failing WaitForVBlank" : "";
        int closed = 0, drawn = 0, right = 0, blocks = 0; double slowest = 0; const int times = 25;
        {
            Host h; h.run (0.3); const bool plays = h.p.running(); Playing playing (h);
            for (int i = 0; i < times; ++i)
            {
                dog.now_ ("opening the window");
                std::unique_ptr<juce::AudioProcessorEditor> ed (h.p.createEditor()); auto& e = dynamic_cast<Editor&> (*ed); Drawn probe; probe.setBounds (0, 0, 8, 8); e.addAndMakeVisible (probe);
                e.addToDesktop (juce::ComponentPeer::windowHasTitleBar); e.setVisible (true); wait (60);
                const int item = i * 37 % library::kItems; h.p.requestProgram (item); e.knob (i % kNumKnobs).setValue (0.3 + 0.01 * i, juce::sendNotificationSync);
                if (i % 3 == 0) e.presetBrowser().open (PresetStore::factory);
                if (i % 4 == 1) e.newPreset();
                e.setSize (900 + 20 * i, 460 + 10 * i); wait (60);
                const int before = probe.times; probe.repaint(); wait (120); drawn += probe.times > before;
                right += ! plays || h.p.shownProgram() == (i % 4 == 1 ? int (library::kInit) : item);
                dog.now_ (fault ? "closing the window, with WaitForVBlank failing" : "closing the window"); const auto t0 = Watchdog::now(); ed.reset(); slowest = std::max (slowest, double (Watchdog::now() - t0)); ++closed;
            }
            blocks = playing.blocks;
        }
        check (closed == times && slowest < 2000, "the window closed %d of %d times%s while it plays and is used, in at most %.0f ms", closed, times, how, slowest);
        check (drawn == times, "it was drawn in %d of %d%s", drawn, times, how);
        check (right == times && blocks > 100, "the preset chosen last was loaded in %d of %d, %d blocks played", right, times, blocks);
        int ended = 0; slowest = 0;
        for (int i = 0; i < 6; ++i)
        {
            dog.now_ ("starting an instance"); auto h = std::make_unique<Host>(); h->run (0.1); auto playing = std::make_unique<Playing> (*h); std::unique_ptr<juce::AudioProcessorEditor> ed (h->p.createEditor());
            ed->addToDesktop (juce::ComponentPeer::windowHasTitleBar); ed->setVisible (true); wait (80); dynamic_cast<Editor&> (*ed).knob (12).setValue (0.5, juce::sendNotificationSync);
            dog.now_ ("ending an instance with its window open"); const auto t0 = Watchdog::now(); ed.reset(); playing.reset(); h.reset(); slowest = std::max (slowest, double (Watchdog::now() - t0)); ++ended;
        }
        check (ended == 6 && slowest < 3000, "%d of 6 instances ended right after use%s, in at most %.0f ms", ended, how, slowest);
    }
    if (can) std::printf ("        WaitForVBlank by itself: %d calls succeeded, %d failed%s; %d were made to fail\n", vblank::good.load(), vblank::bad.load(), vblank::bad > 0 ? (" (last error " + juce::String::toHexString (vblank::lastError.load()) + ")").toRawUTF8() : "", vblank::injected.load());
    dog.now_ ("leaving the program");
}
