// The plugin itself, without a host: MIDI, parameters, buttons, state, programs, threads.
// Works without the ROM files too (it must stay silent and say what is missing).
// SPDX-License-Identifier: AGPL-3.0-only
#include "../plugin/Editor.h"
#include "../plugin/Processor.h"
#include "../plugin/RomLibrary.h"
#include "testing.h"
#include <atomic>
#include <ctime>
#include <new>
#include <juce_audio_utils/juce_audio_utils.h>
#include <chrono>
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

// Every program: five keys, two seconds. The table is for reading and for comparing builds.
static void presets()
{
    section ("All 40 programs through the plugin");
    Host h; h.run (0.3);
    int shown = 0, sounding = 0, finite = 0, quiet = 0;
    std::printf ("  program  peak dBFS  rms dBFS  4 s after key-up\n");
    for (int p = 0; p < 40; ++p)
    {
        h.run (0.6, { M::programChange (1, p) });
        shown += h.p.shownProgram() == p;
        const auto a = h.run (2, { M::noteOn (1, 48, 1.0f), M::noteOn (1, 55, 1.0f), M::noteOn (1, 60, 1.0f), M::noteOn (1, 64, 1.0f), M::noteOn (1, 67, 1.0f) });
        h.run (4, { M::allNotesOff (1) });
        juce::MemoryBlock m; h.p.getStateInformation (m);
        const auto state = juce::ValueTree::readFromData (m.getData(), m.getSize());
        p5::Engine::Saved s; std::memcpy (&s, state["machine"].getBinaryData()->getData(), sizeof s);
        const double tail = level (h.run (0.2)), peak = double (a.getMagnitude (0, a.getNumSamples()));
        finite += std::isfinite (peak) && std::isfinite (level (a));
        sounding += level (a) > 1e-3; quiet += (s.board.control.gates & 0x1f) == 0;
        std::printf ("  %d-%d      %7.1f   %7.1f   %7.1f\n", p / 8 + 1, p % 8 + 1, db (peak), db (level (a)), db (tail + 1e-9));
    }
    check (shown == 40, "%d of 40 are recalled and shown", shown);
    check (sounding == 40 && finite == 40, "%d of 40 sound, %d finite", sounding, finite);
    check (quiet == 40, "%d of 40 close all five voice gates at key-up (RELEASE 10 then rings for more than 20 s, as on the hardware)", quiet);
}

// Dense random playing with everything moving, for the given time of music.
static void soak (double minutes)
{
    section ("Endurance");
    Host h (48000, 256); auto& rnd = juce::Random::getSystemRandom(); rnd.setSeed (1980);
    h.run (0.3);
    const int blocks = int (minutes * 60 * 48000 / 256);
    juce::AudioBuffer<float> b (2, 256);
    double peak = 0, worst = 0, sum = 0; bool finite = true; int events = 0, late = 0;
    using C = std::chrono::steady_clock;
    for (int i = 0; i < blocks; ++i)
    {
        juce::MidiBuffer m;
        const int at = rnd.nextInt (256);
        switch (rnd.nextInt (24))
        {
            case 0: case 1: case 2: m.addEvent (M::noteOn (1, 36 + rnd.nextInt (61), 1.0f), at); break;
            case 3: case 4: case 5: m.addEvent (M::noteOff (1, 36 + rnd.nextInt (61)), at); break;
            case 6: m.addEvent (M::pitchWheel (1, rnd.nextInt (16384)), at); break;
            case 7: m.addEvent (M::controllerEvent (1, rnd.nextBool() ? 1 : 64, rnd.nextInt (128)), at); break;
            case 8: h.p.control (rnd.nextInt (24))->setValueNotifyingHost (rnd.nextFloat()); break;
            case 9: if (rnd.nextInt (20) == 0) m.addEvent (M::programChange (1, rnd.nextInt (40)), at); break;
            case 10: if (rnd.nextInt (400) == 0) { juce::MemoryBlock s; h.p.getStateInformation (s); h.p.setStateInformation (s.getData(), int (s.getSize())); } break;
            default: break;
        }
        events += m.getNumEvents();
        const auto t0 = C::now();
        h.p.processBlock (b, m);
        const double took = std::chrono::duration<double> (C::now() - t0).count() * 48000 / 256;
        worst = std::max (worst, took); sum += took; late += took > 1;
        const double q = double (b.getMagnitude (0, 256));
        finite = finite && std::isfinite (q); peak = std::max (peak, q);
    }
    check (finite, "%.0f minutes of music, %d MIDI events: every sample finite, peak %.1f dBFS", minutes, events, db (peak));
    std::printf ("        average load %.1f %%, worst 5.3 ms block %.0f %%, %d of %d blocks late (on a machine shared with other work)\n", 100 * sum / blocks, 100 * worst, late, blocks);
    h.run (3, { M::allNotesOff (1), M::controllerEvent (1, 64, 0), M::pitchWheel (1, 8192), M::controllerEvent (1, 1, 0) });
    h.run (1, { M::programChange (1, 0) }); h.run (20);
    check (h.p.shownProgram() == 0 && level (h.run (0.5)) < 1e-3, "all keys up: silent again (%.0f dBFS)", db (level (h.run (0.5)) + 1e-9));
    check (level (h.run (0.5, { M::noteOn (1, 57, 1.0f) })) > 1e-3, "and still plays");
}

// The window with real key dispatch. Needs a display; Wine can't show the window.
static void presetKeys()
{
    section ("Presets from the computer keyboard");
    {
        using K = juce::KeyPress;
        Host x; x.run (0.3);
        const bool full = x.p.running();
        if (! full) std::printf ("  no ROM files: selecting and passing keys on is tested, loading is NOT RUN\n");
        std::unique_ptr<juce::AudioProcessorEditor> ed (x.p.createEditor());
        auto& b = dynamic_cast<Editor&> (*ed).presetBrowser();
        b.testing = true;
        juce::DocumentWindow win ("host", juce::Colours::black, 0);
        win.setUsingNativeTitleBar (true); win.setContentNonOwned (ed.get(), true); win.setVisible (true);
        const auto wait = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        wait (300);
        check (! b.hasKeyboardFocus (true), "opening the window in a host doesn't take the keyboard focus");
        b.grabKeyboardFocus(); wait (200);
        auto* peer = ed->getPeer();
        const auto key = [&] (int code, juce::ModifierKeys m = {}) { return peer->handleKeyPress (K (code, m, 0)); };
        const auto now = [&] { return (PresetBrowser::name (b.selected()) + " selected, " + PresetBrowser::name (b.active()) + " active"); };
        bool used = key (K::downKey) && key (K::downKey);
        check (used && b.selected() == 2 && b.active() == 0, "Down, Down: %s", now().toRawUTF8());
        used = key (K::upKey);
        check (used && b.selected() == 1, "Up: %s", now().toRawUTF8());
        used = key (K::rightKey) && key (K::rightKey) && key (K::leftKey);
        check (used && b.selected() == 9, "Right, Right, Left: %s", now().toRawUTF8());
        x.run (0.6); wait (200);
        check (x.p.shownProgram() == 0 && b.selected() == 9, "nothing is loaded before Enter");
        used = key (K::returnKey); x.run (0.6); wait (200);
        if (full) check (used && x.p.shownProgram() == 9 && b.selected() == 9, "Enter: %s", now().toRawUTF8());
        const int home = b.active();
        b.select (0); key (K::upKey); const int top = b.selected(); key (K::downKey); key (K::leftKey);
        check (top == 39 && b.selected() == 32, "both directions wrap around (1-1 up to 5-8, 1-1 left to 5-1)");
        used = key (K::escapeKey);
        check (used && b.selected() == home && ! key (K::escapeKey), "Escape drops a selection, and passes to the host when there is none");
        juce::String taken;
        using Mod = juce::ModifierKeys;
        for (int c : { int (K::spaceKey), int (K::F5Key), int ('z'), int ('q'), int (K::deleteKey), int (K::homeKey) }) if (key (c)) taken << c << " ";
        for (int c : { int (K::upKey), int (K::downKey), int (K::leftKey), int (K::rightKey), int (K::returnKey) })
            for (int m : { int (Mod::ctrlModifier), int (Mod::shiftModifier), int (Mod::altModifier) }) if (key (c, Mod (m))) taken << c << "+" << m << " ";
        check (taken.isEmpty() && b.selected() == home, "space, F5, letters, Delete, Home and every modified arrow or Enter go on to the host %s", taken.toRawUTF8());
        // With the focus on a knob, a button and a list the arrows still navigate and change nothing else.
        juce::MemoryBlock s0, s1; const auto values = [&] (juce::MemoryBlock& m) { m.reset(); juce::MemoryOutputStream os (m, false); x.p.params.copyState().writeToStream (os); };
        int good = 0, tried = 0;
        for (auto* c : dynamic_cast<Editor&> (*ed).controls().getChildren())
        {
            const bool kind = dynamic_cast<juce::Slider*> (c) || dynamic_cast<juce::Button*> (c) || dynamic_cast<juce::ComboBox*> (c) || dynamic_cast<juce::MidiKeyboardComponent*> (c);
            if (! kind || ! c->isVisible() || c->getWidth() == 0) continue;
            c->grabKeyboardFocus(); if (juce::Component::getCurrentlyFocusedComponent() != c) continue;
            ++tried; b.select (9); values (s0); key (K::downKey); values (s1);
            good += b.selected() == 10 && s0 == s1;
        }
        check (tried > 40 && good == tried, "the same with the focus on any of %d knobs, buttons, lists and the keyboard (%d right)", tried, good);
        if (! full) return;
        const auto hold = x.run (0.5, { M::noteOn (1, 60, 1.0f) }); b.grabKeyboardFocus(); key (K::downKey); key (K::rightKey);
        check (level (x.run (0.5)) > level (hold) * 0.2, "a held MIDI note keeps sounding while presets are browsed");
        x.run (0.6, { M::programChange (1, 20) }); key (K::escapeKey); wait (200);
        check (b.selected() == 20 && b.active() == 20, "a MIDI program change moves both marks: %s", now().toRawUTF8());
    }
}

// What the standalone application left in its settings file when it was closed.
static int appState (const char* file)
{
    const auto xml = juce::parseXML (juce::File (file));
    juce::MemoryBlock m;
    if (xml != nullptr) for (auto* v : xml->getChildIterator()) if (v->getStringAttribute ("name") == "filterState") m.fromBase64Encoding (v->getStringAttribute ("val"));
    const auto t = juce::ValueTree::readFromData (m.getData(), m.getSize());
    const auto* machine = t["machine"].getBinaryData();
    if (machine == nullptr || machine->getSize() != sizeof (p5::Engine::Saved)) { std::printf ("the application ran without its firmware\n"); return 77; }
    p5::Engine::Saved s; std::memcpy (&s, machine->getData(), sizeof s);
    std::printf ("the application ran the firmware; program %d-%d\n", s.board.ram[0x90] + 1, s.board.ram[0x91] + 1);
    return 0;
}

// The drawn panel against the manual's inventory, and that nothing printed touches anything else.
static void panelChecks()
{
    section ("The panel");
    Host x; x.run (0.3);
    std::unique_ptr<juce::AudioProcessorEditor> ed (x.p.createEditor());
    auto& e = dynamic_cast<Editor&> (*ed);
    int knobs = 0, wheels = 0, switches = 0, white = 0, black = 0; Keys* keys = nullptr;
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> solid;
    for (auto* c : e.controls().getChildren())
    {
        if (auto* k = dynamic_cast<Knob*> (c)) { ++knobs; solid.push_back ({ k->getTitle(), juce::Rectangle<float> (2 * 16.2f, 2 * 16.2f).withCentre ({ k->place.x, k->place.y }) }); }
        if (dynamic_cast<Wheel*> (c)) ++wheels;
        if (auto* s = dynamic_cast<PanelSwitch*> (c)) { ++switches; solid.push_back ({ s->getTitle(), juce::Rectangle<float> (panel::kCapW, panel::kCapH).withCentre ({ s->place.x, s->place.y }) }); }
        if (auto* k = dynamic_cast<Keys*> (c)) keys = k;
    }
    for (int n = keys->getRangeStart(); n <= keys->getRangeEnd(); ++n) ++(juce::MidiMessage::isMidiNoteBlack (n) ? black : white);
    check (knobs == 26 && switches == 37 && wheels == 2, "%d rotary knobs, %d switches, %d wheels (26, 37, 2)", knobs, switches, wheels);
    check (white == 36 && black == 25, "%d keys: %d white, %d black", white + black, white, black);
    solid.push_back ({ "display", panel::kDisplay });

    const auto& art = e.artwork(); juce::String clash; int pairs = 0;
    const auto hit = [&] (const juce::String& a, const juce::String& b) { clash << a << " / " << b << "; "; };
    const auto& w = art.prints();
    float least = 1e9f;
    for (size_t i = 0; i < w.size(); ++i)
    {
        for (size_t j = i + 1; j < w.size(); ++j, ++pairs) if (w[i].ink.expanded (0.5f).intersects (w[j].ink)) hit (w[i].text, w[j].text);
        for (const auto& s : solid) { ++pairs; if (w[i].ink.expanded (0.5f).intersects (s.second)) hit (w[i].text, s.first); }
        for (const auto& o : art.outlines())
        {
            const auto& b = o.box; ++pairs;
            const juce::Rectangle<float> edges[] = { { b.getX(), b.getY() - 0.85f, o.gapFrom - b.getX(), 1.7f }, { o.gapTo, b.getY() - 0.85f, b.getRight() - o.gapTo, 1.7f }, { b.getX(), b.getBottom() - 0.85f, b.getWidth(), 1.7f }, { b.getX() - 0.85f, b.getY(), 1.7f, b.getHeight() }, { b.getRight() - 0.85f, b.getY(), 1.7f, b.getHeight() } };
            for (const auto& edge : edges) if (w[i].ink.expanded (0.5f).intersects (edge)) hit (w[i].text, "outline");
        }
        for (const auto& l : art.lines()) { ++pairs; if (w[i].ink.expanded (0.5f).intersects (juce::Rectangle<float> ({ l.x1, l.y1 }, { l.x2, l.y2 }).expanded (0.5f))) hit (w[i].text, "line"); }
        least = std::min (least, w[i].ink.getHeight());
    }
    for (size_t i = 0; i < solid.size(); ++i) for (size_t j = i + 1; j < solid.size(); ++j) if (solid[i].second.intersects (solid[j].second)) hit (solid[i].first, solid[j].first);
    check (clash.isEmpty(), "%d words and numerals, %d pairs compared: no lettering touches other lettering, a control or a line. %s", int (w.size()), pairs, clash.toRawUTF8());
    check (least >= 5.9f, "smallest capitals or numerals %.1f units high (%.1f pixels in a 1636 pixel window)", double (least), double (least));

    // Every control by mouse, and back from the host.
    const auto mouse = [] (juce::Component& c, juce::Point<float> at, juce::ModifierKeys m, juce::Point<float> from)
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, m, 0, 0, 0, 0, 0, &c, &c, now, from, now, 1, at != from);
    };
    using Mod = juce::ModifierKeys;
    int turned = 0, wheeled = 0, fine = 0, followed = 0, all = 0;
    for (auto* c : e.controls().getChildren())
        if (auto* k = dynamic_cast<Turner*> (c))
        {
            ++all;
            juce::RangedAudioParameter* par = nullptr;
            for (int i = 0; i < Processor::kControls; ++i) if (x.p.control (i)->getName (40) == k->getTitle()) par = x.p.control (i);
            const auto set = [&] (float v) { par->setValueNotifyingHost (v); juce::MessageManager::getInstance()->runDispatchLoopUntil (5); };
            const auto drag = [&] (float dy, int mods) { const juce::Point<float> a (20, 20), b (20, 20 + dy); k->mouseDown (mouse (*k, a, Mod (Mod::leftButtonModifier | mods), a)); k->mouseDrag (mouse (*k, b, Mod (Mod::leftButtonModifier | mods), a)); const float v = par->getValue(); k->mouseUp (mouse (*k, b, Mod (mods), a)); return v; };
            set (0.5f); const float up = drag (-20, 0) - 0.5f; for (int i = 0; i < 30; ++i) if (auto* wh = dynamic_cast<Wheel*> (k)) wh->animate();
            turned += up > 0.05f && up < 0.3f;
            set (0.5f); const float little = drag (-20, Mod::shiftModifier) - 0.5f; for (int i = 0; i < 30; ++i) if (auto* wh = dynamic_cast<Wheel*> (k)) wh->animate();
            fine += std::fabs (little * 10 - up) < 0.01f;
            set (0.5f); k->mouseWheelMove (mouse (*k, { 20, 20 }, Mod(), { 20, 20 }), { 0, -0.2f, false, false, false });
            wheeled += std::fabs (par->getValue() - 0.48f) < 0.002f;
            set (0.25f); followed += std::fabs (k->valueToProportionOfLength (k->getValue()) - 0.25) < 1e-3;
            par->setValueNotifyingHost (par->getDefaultValue());
        }
    check (all == 28 && turned == 28 && wheeled == 28 && fine == 28 && followed == 28, "of %d knobs and wheels: %d turn by mouse, %d by the mouse wheel, %d ten times finer with Shift, %d follow the host", all, turned, wheeled, fine, followed);
    auto* bend = x.p.control (Processor::kPitch);
    for (auto* c : e.controls().getChildren())
        if (auto* wh = dynamic_cast<Wheel*> (c); wh != nullptr && wh->getTitle() == bend->getName (40))
        {
            wh->mouseDown (mouse (*wh, { 10, 60 }, Mod (Mod::leftButtonModifier), { 10, 60 })); wh->mouseDrag (mouse (*wh, { 10, 20 }, Mod (Mod::leftButtonModifier), { 10, 60 }));
            const float held = bend->getValue(); wh->mouseUp (mouse (*wh, { 10, 20 }, Mod(), { 10, 60 }));
            int frames = 0; while (wh->isReturning() && frames < 100) { wh->animate(); ++frames; }
            check (held > 0.8f && std::fabs (bend->getValue() - 0.5f) < 1e-6f && frames < 15, "the pitch wheel springs back to the exact middle in %d frames of 1/60 s", frames);
        }
    int lit = 0; for (const auto& b : kButtons) lit += b.led >= 0;
    check (lit == 36, "%d switches have a light (BANK SELECT has none on the hardware)", lit);
    if (! x.p.running()) { std::printf ("  the buttons' effect needs the firmware: NOT RUN\n"); return; }
    // Each button through the window: press it, and see the scanned matrix act on its own light.
    int acted = 0, tried = 0; juce::String bad;
    for (auto* c : e.controls().getChildren())
        if (auto* s = dynamic_cast<PanelSwitch*> (c))
        {
            const juce::String id (s->place.id);
            if (id.contains ("Cass") || id == "swTune" || id == "swRecord" || id.startsWith ("swPs") || id == "swBank" || id == "swPreset") continue;
            int led = -1; for (const auto& b : kButtons) if (id == b.id) led = b.led;
            ++tried; x.run (0.1); const bool was = x.p.light (led) > 0.03f;
            s->triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil (40); x.run (0.05); juce::MessageManager::getInstance()->runDispatchLoopUntil (160); x.run (0.25);
            if ((x.p.light (led) > 0.03f) != was) ++acted; else bad << id << " ";
        }
    check (acted == tried, "%d of %d panel switches toggle their light through the firmware %s", acted, tried, bad.toRawUTF8());
}

// Pictures of the window as it is drawn on screens of different density.
static void shots (const juce::File& dir)
{
    dir.createDirectory();
    Host x; x.run (0.5);
    std::unique_ptr<juce::AudioProcessorEditor> ed (x.p.createEditor());
    auto& e = dynamic_cast<Editor&> (*ed);
    const auto settle = [&] (double s) { for (double t = 0; t < s; t += 0.05) { x.run (0.05); juce::MessageManager::getInstance()->runDispatchLoopUntil (50); } };
    const auto save = [&] (const char* name, double zoom, float density, bool browser)
    {
        e.showBrowser (browser); e.setZoom (zoom); settle (0.3);
        const auto im = e.createComponentSnapshot (e.getLocalBounds(), false, density);
        juce::FileOutputStream os (dir.getChildFile (name)); os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (im, os);
        std::printf ("  %s %d x %d\n", name, im.getWidth(), im.getHeight());
    };
    if (x.p.running())
    {
        x.run (0.3, { M::programChange (1, 10) }); settle (0.6);
        x.run (0.2, { M::noteOn (1, 48, 1.0f), M::noteOn (1, 55, 1.0f), M::noteOn (1, 64, 1.0f), M::noteOn (1, 70, 1.0f) });
        e.presetBrowser().select (21);
    }
    save ("window-1636.png", 1, 1, true);
    save ("window-1080p.png", 1900.0 / Editor::kStageW, 1, false);
    save ("window-small-1309.png", 0.8, 1, true);
    save ("window-4k.png", 1920.0 / Editor::kStageW, 2, false);
    save ("window-4k-browser.png", 1920.0 / Editor::kStageW, 2, true);
    // The instrument alone, 3840 pixels wide.
    const float s = 3840.0f / panel::kWidth;
    juce::Image master (juce::Image::RGB, 3840, juce::roundToInt (panel::kHeight * s), true);
    { juce::Graphics g (master); g.addTransform (juce::AffineTransform::scale (s)); e.artwork().paint (g); }
    juce::FileOutputStream os (dir.getChildFile ("panel-master-4k.png")); os.setPosition (0); os.truncate();
    juce::PNGImageFormat().writeImageToStream (master, os);
}

// What the audio thread must not do, and what the window costs.
static thread_local bool countNews = false;
static std::atomic<int> news { 0 };
void* operator new (std::size_t n) { if (countNews) ++news; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[] (std::size_t n) { return operator new (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

static void cost()
{
    section ("The audio thread, and what the window costs");
    Processor p;
    if (! p.running()) { std::printf ("NOT RUN: no ROM files\n"); std::exit (77); }
    const int block = 128;
    p.setPlayConfigDetails (0, 2, 48000, block); p.prepareToPlay (48000, block);
    juce::AudioBuffer<float> b (2, block);
    juce::MidiBuffer midi; midi.ensureSize (4096);
    const auto go = [&] (int n) { for (int i = 0; i < n; ++i) { b.clear(); p.processBlock (b, midi); midi.clear(); } };
    go (400);
    news = 0;
    for (int i = 0; i < 1500; ++i)
    {
        if (i % 50 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 40 + i / 50, 1.0f), 5);
        if (i % 50 == 30) midi.addEvent (juce::MidiMessage::noteOff (1, 40 + i / 50), 9);
        if (i % 7 == 0) midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, i % 128), 11);
        if (i % 300 == 299) midi.addEvent (juce::MidiMessage::programChange (1, i / 300), 0);
        countNews = true; p.processBlock (b, midi); countNews = false;
        midi.clear();
    }
    check (news == 0, "4 s of notes, wheel and program changes: %d memory allocations in processBlock", news.load());

    const auto load = [&] (int ms) { const auto c = std::clock(); const auto t = juce::Time::getMillisecondCounterHiRes(); juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); return 100.0 * double (std::clock() - c) / CLOCKS_PER_SEC / ((juce::Time::getMillisecondCounterHiRes() - t) / 1000); };
    const double closed = load (1500);
    double open = 0;
    {
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        e->addToDesktop (juce::ComponentPeer::windowHasTitleBar); e->setVisible (true);
        load (1500);
        open = load (3000);
    }
    const double after = load (1500);
    check (open - closed < 4 && after - closed < 0.5, "window open and at rest: %.1f %% of a core more than closed; closed again: %.1f %% more (the empty message loop itself: %.1f %%)", open - closed, after - closed, closed);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1)
    {
        if (juce::String (argv[1]) == "appstate" && argc > 2) return appState (argv[2]);
        if (juce::String (argv[1]) == "keys") { presetKeys(); return finish(); }
        if (juce::String (argv[1]) == "cost") { cost(); return finish(); }
        if (juce::String (argv[1]) == "gui") { panelChecks(); return finish(); }
        if (juce::String (argv[1]) == "shots" && argc > 2) { shots (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2])); return 0; }
        { Host x; if (! x.p.running()) { std::printf ("NOT RUN: no ROM files\n"); return 77; } }
        if (juce::String (argv[1]) == "presets") presets(); else soak (argc > 2 ? std::atof (argv[2]) : 10);
        return finish();
    }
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
        int first = -1; for (int i = 0; i < 4096 && first < 0; ++i) if (std::fabs (b.getSample (0, i)) > 2.5e-4f) first = i;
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
