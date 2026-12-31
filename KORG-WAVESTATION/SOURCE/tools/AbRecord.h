// Plays a MIDI file through a plug-in and returns outputs 1 and 2. The plug-in is used like in any host: MIDI in, sound out.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "AbTest.h"
inline bool readMidi(const juce::File& f, juce::MidiMessageSequence& s, double& length) {
    juce::FileInputStream in(f); juce::MidiFile m; if (!in.openedOk() || !m.readFrom(in)) return false; m.convertTimestampTicksToSeconds(); for (int i = 0; i < m.getNumTracks(); ++i) s.addSequence(*m.getTrack(i), 0); s.sort(); length = m.getLastTimestamp(); return true;
}
inline ws::AbAudio record(juce::AudioPluginInstance& p, const juce::MidiMessageSequence& s, double length, double rate, const juce::MemoryBlock& sysex = {}) {
    static constexpr int kBlock = 256; auto pump = [](int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }; const auto end = int64_t(length * rate);
    ws::AbAudio a; a.rate = rate; a.l.reserve(size_t(end)); a.r.reserve(size_t(end)); p.releaseResources(); p.setNonRealtime(true); p.setRateAndBufferSizeDetails(rate, kBlock); p.prepareToPlay(rate, kBlock); juce::AudioBuffer<float> b(juce::jmax(2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), kBlock);
    auto run = [&](juce::MidiBuffer& m, bool keep) { b.clear(); p.processBlock(b, m); if (keep) for (int i = 0; i < kBlock; ++i) { a.l.push_back(b.getSample(0, i)); a.r.push_back(b.getSample(p.getTotalNumOutputChannels() > 1 ? 1 : 0, i)); } };
    const auto* d = static_cast<const uint8_t*>(sysex.getData()); for (size_t i = 0, n = sysex.getSize(); i < n;) { size_t e = i; while (e < n && d[e] != 0xF7) ++e; if (e == n) break; juce::MidiBuffer m; m.addEvent(juce::MidiMessage(d + i, int(e + 1 - i)), 0); run(m, false); pump(100); i = e + 1; }
    int next = 0; for (int64_t at = 0; at < end; at += kBlock) {
        juce::MidiBuffer m; bool program = false; for (; next < s.getNumEvents(); ++next) { const auto& e = s.getEventPointer(next)->message; const auto t = int64_t(e.getTimeStamp() * rate); if (t >= at + kBlock) break; if (e.isMetaEvent()) continue; program |= e.isProgramChange(); m.addEvent(e, int(juce::jmax<int64_t>(0, t - at))); }
        run(m, true); if (program) pump(120); else if ((at / kBlock) % 64 == 0) pump(1);      // a plug-in may change programs on its message thread
    }
    p.setNonRealtime(false); return a;
}
