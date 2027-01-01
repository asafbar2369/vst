// Loads the finished VST3 through JUCE's plug-in host, as a DAW would. The sound comes from a generated sine wave and a test bank only.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../SOURCE/tools/AbRecord.h"
#include <cstdio>
#include <cstdlib>
#if JUCE_WINDOWS
 extern "C" __declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char*, const char*);
#endif
static int fails = 0, checks = 0; static void check(bool ok, const char* x, int line) { ++checks; if (!ok) { ++fails; std::printf("FAIL line %d: %s\n", line, x); } }
#define CHECK(x) check((x), #x, __LINE__)
using Plugin = std::unique_ptr<juce::AudioPluginInstance>;
static void setAssets(const juce::String& s) {
   #if JUCE_WINDOWS
    SetEnvironmentVariableA("WAVESTATION_ASSETS", s.toRawUTF8());
   #else
    setenv("WAVESTATION_ASSETS", s.toRawUTF8(), 1);
   #endif
}
static void wait(int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }
static std::vector<float> play(juce::AudioPluginInstance& p, double seconds, std::vector<std::pair<double, juce::MidiMessage>> ev, double rate, int size) {
    std::vector<float> out; juce::AudioBuffer<float> b(juce::jmax(p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), size); int64_t at = 0; const auto end = int64_t(seconds * rate);
    for (; at < end; at += size) { juce::MidiBuffer m; for (auto& [t, e] : ev) if (const auto s = int64_t(t * rate); s >= at && s < at + size) m.addEvent(e, int(s - at)); b.clear(); p.processBlock(b, m); out.insert(out.end(), b.getReadPointer(0), b.getReadPointer(0) + size); }
    return out;
}
static float peak(const std::vector<float>& v) { float m = 0; for (float x : v) m = std::max(m, std::abs(x)); return m; }
struct Tone { double hz, rms; };
static Tone measure(const std::vector<float>& v, double rate, double from, double to) {   // upward zero crossings with interpolation
    double first = -1, last = 0, sum = 0; int n = 0; const auto a = size_t(from * rate), z = std::min(v.size(), size_t(to * rate)); for (size_t i = a + 1; i < z; ++i) { sum += double(v[i]) * double(v[i]); if (v[i - 1] < 0 && v[i] >= 0) { const double t = double(i) - double(v[i]) / double(v[i] - v[i - 1]); if (first < 0) first = t; else ++n; last = t; } }
    return { n ? n * rate / (last - first) : 0, std::sqrt(sum / double(z - a)) };
}
int main() {
    juce::ScopedJuceInitialiser_GUI init; const auto dir = juce::File::createTempFile("wshost"); dir.createDirectory(); const auto empty = dir.getChildFile("empty"), full = dir.getChildFile("full"); empty.createDirectory(); setAssets(empty.getFullPathName());
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> types; const auto path = juce::SystemStats::getEnvironmentVariable("WS_VST3", WS_VST3_PATH); std::printf("loading %s\n", path.toRawUTF8()); format.findAllTypesForFile(types, path); CHECK(types.size() == 1); if (types.isEmpty()) return 1;
    CHECK(types[0]->name == "KORG WAVESTATION"); CHECK(types[0]->isInstrument); juce::String err; auto make = [&] { return Plugin(format.createInstanceFromDescription(*types[0], 48000, 512, err)); };
    const auto on = juce::MidiMessage::noteOn(1, 60, juce::uint8(100)), off = juce::MidiMessage::noteOff(1, 60);
    {   // nothing loaded: demonstration sounds, or silence in the strict mode; every usual rate and block size runs
        auto a = make(); CHECK(a != nullptr); if (!a) { std::printf("%s\n", err.toRawUTF8()); return 1; } juce::AudioProcessorParameter* strict = nullptr; for (auto* q : a->getParameters()) if (q->getName(64) == "Missing Waves") strict = q; CHECK(strict != nullptr); if (!strict) return 1;
        for (float mode : { 0.f, 1.f }) { strict->setValueNotifyingHost(mode); play(*a, 0.05, { { 0, juce::MidiMessage::allSoundOff(1) } }, 48000, 512); wait(150); for (double rate : { 44100., 48000., 88200., 96000., 192000. }) for (int size : { 32, 64, 441, 1024 }) { a->releaseResources(); a->prepareToPlay(rate, size); const float m = peak(play(*a, 0.5, { { 0, on }, { 0.45, off } }, rate, size)); CHECK(mode > 0 ? m < 1e-6f : m > 1e-3f); } }
        for (int i = 0; i < 3; ++i) { std::unique_ptr<juce::AudioProcessorEditor> e(a->createEditorIfNeeded()); CHECK(e != nullptr); if (e) { CHECK(e->getWidth() >= 1200); if (!juce::SystemStats::getOperatingSystemName().startsWith("Linux")) e->addToDesktop(0); e->setVisible(true); wait(60); } }
    }
    {   // test assets: one sine wave at every wave number, bank RAM1 with 50 performances of one organ-like patch at different octaves
        const auto rom = full.getChildFile("ROMS"), syx = full.getChildFile("SYSEX"); rom.createDirectory(); syx.createDirectory(); std::vector<uint8_t> raw(4096); for (size_t i = 0; i < raw.size(); ++i) raw[i] = uint8_t(int(std::lround(100 * std::sin(double(i) * 2 * juce::MathConstants<double>::pi / 64)))); rom.getChildFile("fixture.bin").replaceWithData(raw.data(), raw.size());
        juce::String csv = "wave,rom,offset,length,loopStart,loopEnd,format\n"; for (int w = 32; w < 516; ++w) csv << w << ",fixture.bin,0,4096,0,4096,s8\n"; rom.getChildFile("wavemap.csv").replaceWithText(csv);
        auto l = std::make_unique<ws::Library>(); auto& b = l->bank[0]; b.present = true; for (int i = 0; i < ws::kPatches; ++i) ws::initPatch(b.patch[i]);
        for (int i = 0; i < ws::kPerfs; ++i) { ws::initPerformance(b.perf[i]); ws::setName(b.perf[i], "FIXTURE " + std::to_string(i)); auto* q = ws::partBlock(b.perf[i], 0); q[0] = 0; q[1] = 0; ws::setRaw(q, ws::kPartFields[ws::ppf::Level], 99); ws::setRaw(q, ws::kPartFields[ws::ppf::Trans], i % 2 ? 12 : 0); }
        const auto d = ws::dumpBank(*l, 0); syx.getChildFile("fixture.syx").replaceWithData(d.data(), d.size());
    }
    setAssets(full.getFullPathName()); auto a = make(), c = make(); CHECK(a && c); if (!a || !c) return 1;
    double hz0 = 0, rms0 = 0, worstHz = 0, worstRms = 0; for (double rate : { 44100., 48000., 88200., 96000., 192000. }) for (int size : { 64, 128, 256, 512, 1024, 2048 }) { a->releaseResources(); a->prepareToPlay(rate, size); const auto v = play(*a, 0.6, { { 0.02, on }, { 0.55, off } }, rate, size); const auto t = measure(v, rate, 0.2, 0.5); if (hz0 == 0) { hz0 = t.hz; rms0 = t.rms; } worstHz = std::max(worstHz, std::abs(t.hz / hz0 - 1)); worstRms = std::max(worstRms, std::abs(t.rms / rms0 - 1)); }
    std::printf("tone %.2f Hz, rms %.4f; over 30 rate/block combinations: pitch within %.4f %%, level within %.3f %%\n", hz0, rms0, worstHz * 100, worstRms * 100); CHECK(rms0 > 1e-3); CHECK(worstHz < 1e-3); CHECK(worstRms < 0.02);
    // two instances do not disturb each other; performance automation switches the sound; state returns in another instance
    a->releaseResources(); a->prepareToPlay(48000, 512); c->prepareToPlay(48000, 512); play(*a, 0.05, { { 0, on } }, 48000, 512); CHECK(peak(play(*c, 0.05, {}, 48000, 512)) < 1e-9f); play(*a, 0.5, { { 0, off } }, 48000, 512);
    auto par = [](juce::AudioPluginInstance& p, const char* n) -> juce::AudioProcessorParameter* { for (auto* q : p.getParameters()) if (q->getName(64).containsIgnoreCase(n)) return q; return nullptr; };
    auto* perf = par(*a, "performance"); CHECK(perf != nullptr); if (perf) { perf->setValueNotifyingHost(1.0f / float(ws::kNumBanks * ws::kPerfs - 1)); play(*a, 0.1, {}, 48000, 512); wait(150); const auto t = measure(play(*a, 0.5, { { 0, on }, { 0.45, off } }, 48000, 512), 48000, 0.1, 0.4); std::printf("next performance: %.2f Hz\n", t.hz); CHECK(std::abs(t.hz / hz0 - 2) < 0.01); }
    { juce::MemoryBlock s; a->getStateInformation(s); CHECK(s.getSize() > 100); c->setStateInformation(s.getData(), int(s.getSize())); play(*c, 0.1, {}, 48000, 512); wait(150); const auto t = measure(play(*c, 0.5, { { 0, on }, { 0.45, off } }, 48000, 512), 48000, 0.1, 0.4); CHECK(std::abs(t.hz / hz0 - 2) < 0.01); }
    { play(*a, 0.5, { { 0.0, juce::MidiMessage::programChange(1, 4) } }, 48000, 512); wait(150); const auto t = measure(play(*a, 0.5, { { 0, on }, { 0.45, off } }, 48000, 512), 48000, 0.1, 0.4); std::printf("MIDI program change through the VST3: %s\n", std::abs(t.hz / hz0 - 1) < 0.01 ? "works" : "NOT passed on"); CHECK(std::abs(t.hz / hz0 - 1) < 0.01); }
    { std::vector<Plugin> many; for (int i = 0; i < 8; ++i) { many.push_back(make()); CHECK(many.back() != nullptr); if (many.back()) many.back()->prepareToPlay(48000, 512); } for (auto& p : many) if (p) CHECK(peak(play(*p, 0.2, { { 0, on } }, 48000, 512)) > 1e-3f); }
    {   // the comparison tool, end to end: our own VST3 recorded like any other plug-in, against the engine without a plug-in around it
        const auto ab = dir.getChildFile("ab"); full.copyDirectoryTo(ab); ws::Control k; const auto suite = ws::diagnosticSuite(k.library()); const auto d = ws::dumpBank(k.library(), 0); ab.getChildFile("SYSEX/fixture.syx").replaceWithData(d.data(), d.size()); const auto mid = suite.midiFile(); const auto file = ab.getChildFile("suite.mid"); file.replaceWithData(mid.data(), mid.size());
        juce::MemoryBlock raw; ab.getChildFile("ROMS/fixture.bin").loadFileAsData(raw); const auto* q = static_cast<const uint8_t*>(raw.getData()); k.roms.add("fixture.bin", { q, q + raw.getSize() }); std::vector<std::string> errors; juce::String map = "wave,rom,offset,length,loopStart,loopEnd,format,root\n"; for (int w = 32; w < 516; ++w) map << w << ",fixture.bin,0,4096,0,4096,s8,70.8017\n"; ab.getChildFile("ROMS/wavemap.csv").replaceWithText(map); k.loadWaveMap(map.toStdString(), errors); CHECK(errors.empty() && k.waveSet()->loaded > 0);
        setAssets(ab.getFullPathName()); auto p = make(); juce::MidiMessageSequence seq; double length = 0; CHECK(p != nullptr && readMidi(file, seq, length) && std::abs(length - suite.length) < 0.01); wait(300); const auto r = ws::compare(suite, record(*p, seq, length, 48000), ws::renderSuite(k, suite, 48000));
        std::printf("own VST3 against the engine: %d match, %d near, %d differ, %d not measured, offset %.2f ms\n", r.count(0), r.count(1), r.count(2), r.count(3) + r.count(4), r.offset * 1000); CHECK(r.count(0) > 100); CHECK(r.count(1) + r.count(2) + r.count(4) == 0); if (r.count(1) + r.count(2) + r.count(4)) std::printf("%s\n", r.markdown("own VST3").c_str());
    }
    a.reset(); c.reset(); dir.deleteRecursively(); std::printf("vst3 host: %d checks, %d failed\n", checks, fails); return fails != 0;
}
