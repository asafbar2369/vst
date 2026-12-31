// The JUCE processor without a host. Synthetic fixtures only.
#include "Processor.h"
#include "Fixtures.h"
#include <cstdio>
static int fails = 0; static void check(bool ok, const char* x, int line) { if (!ok) { ++fails; std::printf("FAIL line %d: %s\n", line, x); } }
#define CHECK(x) check((x), #x, __LINE__)
static void message(int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }
int main() {
    juce::ScopedJuceInitialiser_GUI gui; const auto dir = juce::File::createTempFile("ws"); dir.createDirectory(); std::mt19937 r(1); auto lib = std::make_unique<ws::Library>(); fixture::randomBank(r, *lib, 0);
    const auto syx = dir.getChildFile("bank.syx"); { const auto d = ws::dumpBank(*lib, 0); syx.replaceWithData(d.data(), d.size()); }
    juce::MemoryBlock state; float peakA = 0;
    {
        WsProcessor p; juce::AudioBuffer<float> b(6, 512); juce::MidiBuffer m; auto run = [&](int blocks, int n = 512) { float pk = 0; for (int i = 0; i < blocks; ++i) { b.setSize(6, n, false, false, true); b.clear(); p.processBlock(b, m); m.clear(); pk = std::max(pk, b.getMagnitude(0, n)); } return pk; };
        p.setPlayConfigDetails(0, 4, 48000, 512); p.prepareToPlay(48000, 512); m.addEvent(juce::MidiMessage::noteOn(1, 60, uint8_t(100)), 0); CHECK(run(20) == 0); CHECK(p.status().contains("NOT LOADED"));
        CHECK(p.importSysexFile(syx).contains("50 performances")); CHECK(p.importSysexFile(dir.getChildFile("none.syx")).contains("no SysEx")); { juce::ZipFile::Builder z; z.addFile(syx, 9); juce::FileOutputStream o(dir.getChildFile("b.zip")); z.writeToStream(o, nullptr); } CHECK(p.importSysexFile(dir.getChildFile("b.zip"), 1).contains("RAM2"));
        // a wave set as numbered WAV files, and a "ROM" with a wave map; both are generated tones
        const auto wd = dir.getChildFile("waves"); wd.createDirectory(); juce::AudioBuffer<float> tone(1, 4800); for (int i = 0; i < 4800; ++i) tone.setSample(0, i, 0.5f * std::sin(float(i) * 0.0576f)); for (int w : { 32, 33, 40 }) { juce::WavAudioFormat f; std::unique_ptr<juce::OutputStream> s = wd.getChildFile(juce::String(w).paddedLeft('0', 3) + " t.wav").createOutputStream(); if (auto x = f.createWriterFor(s, juce::AudioFormatWriterOptions{}.withSampleRate(48000).withNumChannels(1).withBitsPerSample(16))) x->writeFromAudioSampleBuffer(tone, 0, 4800); } CHECK(p.loadWaveFolder(wd).contains("3 waves"));
        const auto rd = dir.getChildFile("roms"); rd.createDirectory(); std::vector<uint8_t> raw(4096); for (size_t i = 0; i < raw.size(); ++i) raw[i] = uint8_t(int(100 * std::sin(double(i) * 0.0981748))); rd.getChildFile("fixture.bin").replaceWithData(raw.data(), raw.size()); juce::String csv = "wave,rom,offset,length,loopStart,loopEnd,format\n"; for (int w = 32; w < 516; ++w) csv << w << ",fixture.bin,0,4096,0,4096,s8\n"; rd.getChildFile("wavemap.csv").replaceWithText(csv); const auto rep = p.loadRomFolder(rd); CHECK(rep.contains("484 waves")); CHECK(rep.contains("not a known"));
        float pk = 0; for (int n = 0; n < 8 && pk < 1e-3f; ++n) { p.choosePerformance(0, n); for (int k = 40; k < 90; k += 7) m.addEvent(juce::MidiMessage::noteOn(1, k, uint8_t(100)), 3); pk = std::max(pk, run(60)); } CHECK(pk > 1e-3f); run(3, 2000);
        m.addEvent(juce::MidiMessage::programChange(1, 12), 0); run(1); message(120); CHECK(p.control.number() == 12);
        const uint8_t rq[] = { 0xF0, 0x42, 0x30, 0x28, 0x10, 0, 3, 0xF7 }; m.addEvent(rq, 8, 0); b.clear(); p.processBlock(b, m); message(120); m.clear(); b.clear(); p.processBlock(b, m); bool replied = false; for (auto x : m) replied |= std::vector<uint8_t>(x.data, x.data + x.numBytes) == ws::dumpPatch(p.control.library(), 0, 3); CHECK(replied); m.clear();
        p.params.getParameter("performance")->setValueNotifyingHost(p.params.getParameter("performance")->convertTo0to1(57)); run(1); message(120); CHECK(p.control.bank() == 1 && p.control.number() == 7);
        p.params.getParameter("model")->setValueNotifyingHost(1.0f / 3); p.control.setPartField(0, ws::ppf::Level, 42); p.getStateInformation(state); peakA = 1; std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor()); CHECK(ed != nullptr); message(50);
        CHECK(state.toBase64Encoding().isNotEmpty() && !state.isEmpty());
    }
    { WsProcessor q; q.setPlayConfigDetails(0, 4, 44100, 64); q.prepareToPlay(44100, 64); q.setStateInformation(state.getData(), int(state.getSize())); juce::AudioBuffer<float> b(4, 64); juce::MidiBuffer m; for (int i = 0; i < 5; ++i) q.processBlock(b, m); message(80); CHECK(q.control.bank() == 1 && q.control.number() == 7 && q.control.performanceEdited()); CHECK(ws::partBlock(q.control.performance(), 0)[2] == 42); CHECK(q.control.globals.model == ws::Model::EX); CHECK(q.control.waveSet()->loaded == 484);
        for (int i = 0; i < 300; ++i) { juce::MemoryBlock x(state); for (int k = 0; k < 3; ++k) x[int(r() % x.getSize())] = char(r()); if (i & 1) x.setSize(r() % x.getSize() + 1); if (i % 10 == 0) q.setStateInformation(x.getData(), int(x.getSize())); } q.processBlock(b, m); }
    dir.deleteRecursively(); std::printf("plugin tests: %d failed\n", fails); return fails != 0 || peakA == 0;
}
