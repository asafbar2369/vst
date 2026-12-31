// ws_ab_record: plays the test MIDI file through a VST3 instrument on the owner's own computer and writes a WAV. See AB_TESTING.md.
#include "../tools/AbRecord.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>
struct Window : juce::DocumentWindow {
    bool open = true; explicit Window(juce::AudioProcessorEditor* e) : DocumentWindow("Load the test bank, then close this window", juce::Colours::black, closeButton) { setUsingNativeTitleBar(true); setContentOwned(e, true); setResizable(e->isResizable(), false); centreWithSize(getWidth(), getHeight()); setVisible(true); }
    void closeButtonPressed() override { open = false; }
};
int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init; juce::StringArray a; juce::File sysex; bool setup = false; double rate = 48000;
    for (int i = 1; i < argc; ++i) { const auto x = juce::String::fromUTF8(argv[i]); const auto here = juce::File::getCurrentWorkingDirectory(); if (x == "--setup") setup = true; else if (x == "--sysex" && i + 1 < argc) sysex = here.getChildFile(juce::String::fromUTF8(argv[++i])); else if (x == "--rate" && i + 1 < argc) rate = juce::String(argv[++i]).getDoubleValue(); else a.add(here.getChildFile(x).getFullPathName()); }
    if (a.size() != 3 || rate < 22050 || rate > 192000) { std::printf("ws_ab_record <plug-in.vst3> <test.mid> <out.wav> [--setup] [--sysex bank.syx] [--rate 48000]\n--setup  opens the plug-in's own window first; what you set there is kept in <out>.state and used again next time\n--sysex  sends the bank as MIDI before the recording, for instruments that accept it\n"); return 2; }
    juce::MidiMessageSequence seq; double length = 0; if (!readMidi(juce::File(a[1]), seq, length)) { std::printf("%s: not a MIDI file\n", a[1].toRawUTF8()); return 1; }
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> types; format.findAllTypesForFile(types, a[0]); juce::PluginDescription* t = nullptr; for (auto* x : types) if (x->isInstrument) { t = x; break; }
    if (!t) { std::printf("%s: no VST3 instrument found\n", a[0].toRawUTF8()); return 1; } juce::String error; auto p = format.createInstanceFromDescription(*t, rate, 256, error); if (!p) { std::printf("%s\n", error.toRawUTF8()); return 1; }
    std::printf("%s %s, %s\n", t->name.toRawUTF8(), t->version.toRawUTF8(), t->manufacturerName.toRawUTF8()); const auto state = juce::File(a[2]).withFileExtension("state"); juce::MemoryBlock m; if (state.loadFileAsData(m) && m.getSize()) p->setStateInformation(m.getData(), int(m.getSize()));
    if (setup) { p->prepareToPlay(rate, 256); if (auto* e = p->createEditorIfNeeded()) { Window w(e); while (w.open) juce::MessageManager::getInstance()->runDispatchLoopUntil(50); } else std::printf("the plug-in has no window\n"); m.reset(); p->getStateInformation(m); state.replaceWithData(m.getData(), m.getSize()); }
    juce::MemoryBlock bank; if (sysex != juce::File() && !sysex.loadFileAsData(bank)) { std::printf("%s: cannot read\n", sysex.getFullPathName().toRawUTF8()); return 1; }
    const auto audio = record(*p, seq, length, rate, bank); float peak = 0; for (size_t i = 0; i < audio.size(); ++i) peak = juce::jmax(peak, std::abs(audio.l[i]), std::abs(audio.r[i])); if (!ws::writeWav(a[2].toStdString(), audio)) { std::printf("%s: cannot write\n", a[2].toRawUTF8()); return 1; }
    std::printf("%s: %.0f seconds, peak %.1f dB%s\n", a[2].toRawUTF8(), double(audio.size()) / rate, juce::Decibels::gainToDecibels(peak), peak < 1e-4f ? " - SILENT: check that the test bank is loaded in RAM1" : ""); return peak < 1e-4f ? 3 : 0;
}
