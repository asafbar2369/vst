// Plays a finished VST3 the way a DAW does and measures what comes out: ws_render_check <plug-in.vst3> [report.md] [--no-roms] [--all]
// It sees nothing but the plug-in's own interface. --no-roms: no wave ROM is installed, so the strict mode must be silent. --all plays every performance of every bank (for a computer with the owner's own files).
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <chrono>
#include <complex>
#include <cstdio>
using namespace juce;
namespace {
using Events = std::vector<std::pair<double, MidiMessage>>;
struct Sound { std::vector<float> l, r; double rate = 48000, seconds = 0; };
int fails = 0, checks = 0; String report;
void line(const String& s) { std::printf("%s\n", s.toRawUTF8()); std::fflush(stdout); report << s << "\n"; }
String mark(bool ok) { ++checks; fails += !ok; return ok ? "ok" : "**FAILED**"; }
Sound play(AudioPluginInstance& p, double seconds, const Events& ev, double rate, int size) {
    Sound s; s.rate = rate; AudioBuffer<float> b(jmax(2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), size); const auto start = std::chrono::steady_clock::now();
    for (int64 at = 0, end = int64(seconds * rate); at < end; at += size) { MidiBuffer m; for (auto& [t, e] : ev) if (const auto k = int64(t * rate); k >= at && k < at + size) m.addEvent(e, int(k - at)); b.clear(); p.processBlock(b, m); s.l.insert(s.l.end(), b.getReadPointer(0), b.getReadPointer(0) + size); s.r.insert(s.r.end(), b.getReadPointer(1), b.getReadPointer(1) + size); }
    s.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); return s;
}
double dB(double x) { return 20 * std::log10(std::max(x, 1e-9)); }
// Without DC: the original distortion programs have a small constant offset, which is no sound
double rms(const Sound& s, double a, double b) { double e = 0, ml = 0, mr = 0; const auto i0 = size_t(a * s.rate), i1 = std::min(s.l.size(), size_t(b * s.rate)); const double n = double(std::max<size_t>(1, i1 - i0)); for (size_t i = i0; i < i1; ++i) { ml += s.l[i]; mr += s.r[i]; e += double(s.l[i]) * s.l[i] + double(s.r[i]) * s.r[i]; } return std::sqrt(std::max(0.0, e / n - (ml * ml + mr * mr) / (n * n)) / 2); }
double peak(const Sound& s) { float m = 0; for (float x : s.l) m = std::max(m, std::abs(x)); for (float x : s.r) m = std::max(m, std::abs(x)); return m; }
bool finite(const Sound& s) { for (auto* v : { &s.l, &s.r }) for (float x : *v) if (!std::isfinite(x)) return false; return true; }
// Energy in 24 bands, as shares of the whole: tells one timbre from another
std::array<double, 24> colour(const Sound& s, double a, double b) {
    std::array<double, 24> e{}; const int n = 2048; dsp::FFT fft(11); std::vector<float> x(2 * n); double all = 1e-20; const auto end = std::min(s.l.size(), size_t(b * s.rate));
    for (size_t i = size_t(a * s.rate); i + n <= end; i += n / 2) { std::fill(x.begin(), x.end(), 0.0f); for (int k = 0; k < n; ++k) x[size_t(k)] = (s.l[i + size_t(k)] + s.r[i + size_t(k)]) * (0.5f - 0.5f * std::cos(MathConstants<float>::twoPi * float(k) / n)); fft.performFrequencyOnlyForwardTransform(x.data()); for (int k = 2; k < n / 2; ++k) { const double hz = k * s.rate / n, p = double(x[size_t(k)]) * x[size_t(k)]; const int z = int(3 * std::log2(hz / 60)); if (z >= 0 && z < 24) { e[size_t(z)] += p; all += p; } } }
    for (auto& v : e) v /= all; return e;
}
double apart(const std::array<double, 24>& a, const std::array<double, 24>& b) { double d = 0; for (size_t i = 0; i < 24; ++i) d += std::abs(a[i] - b[i]); return d / 2; }   // 0: same colour, 1: nothing in common
MidiMessage on(int n, int v = 100) { return MidiMessage::noteOn(1, n, uint8(v)); } MidiMessage off(int n) { return MidiMessage::noteOff(1, n); }
void wait(int ms) { MessageManager::getInstance()->runDispatchLoopUntil(ms); }
AudioProcessorParameter* param(AudioPluginInstance& p, const char* name) { for (auto* q : p.getParameters()) if (q->getName(64) == name) return q; return nullptr; }
constexpr int kBanks = 12, kPer = 50;
void choose(AudioPluginInstance& p, int number, double rate = 48000, int size = 512) { if (auto* q = param(p, "Performance")) q->setValueNotifyingHost(float(number) / float(kBanks * kPer - 1)); play(p, 0.03, { { 0, MidiMessage::allSoundOff(1) } }, rate, size); wait(40); play(p, 0.03, {}, rate, size); }
}
int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init; StringArray a; for (int i = 1; i < argc; ++i) a.add(argv[i]); const bool all = a.contains("--all"), noRoms = a.contains("--no-roms"); a.removeString("--all"); a.removeString("--no-roms"); if (a.isEmpty()) { std::printf("ws_render_check <plug-in.vst3> [report.md] [--no-roms] [--all]\n"); return 2; }
    VST3PluginFormat format; OwnedArray<PluginDescription> types; format.findAllTypesForFile(types, a[0]); if (types.isEmpty()) { std::printf("cannot load %s\n", a[0].toRawUTF8()); return 2; } String err;
    auto make = [&](double rate = 48000, int size = 512) { auto p = std::unique_ptr<AudioPluginInstance>(format.createInstanceFromDescription(*types[0], rate, size, err)); if (!p) { std::printf("%s\n", err.toRawUTF8()); std::exit(2); } p->setPlayConfigDetails(p->getTotalNumInputChannels(), p->getTotalNumOutputChannels(), rate, size); p->prepareToPlay(rate, size); return p; };
    auto p = make(); line("# Render check\n"); line("Plug-in: `" + types[0]->name + "` " + types[0]->version + ", " + types[0]->pluginFormatName + ", on " + SystemStats::getOperatingSystemName() + ". Levels are RMS of the main outputs in dBFS.\n");
    line("## Default sound: a new instance, one chord, nothing else touched\n"); const Events chord = { { 0.01, on(48) }, { 0.01, on(60) }, { 0.01, on(67) }, { 1.5, off(48) }, { 1.5, off(60) }, { 1.5, off(67) } };
    { const auto s = play(*p, 2, chord, 48000, 512); line("Level " + String(dB(rms(s, 0.3, 1.5)), 1) + " dB, peak " + String(dB(peak(s)), 1) + " dB: " + mark(rms(s, 0.3, 1.5) > 1e-3 && finite(s)) + "\n"); }

    line("## The first 16 performances\n"); line("| No. | Level, dB | Peak, dB | Differs in colour from the one before | |\n|---:|---:|---:|---:|---|"); std::array<double, 24> before{}; std::array<double, 16> level{};
    for (int n = 0; n < 16; ++n) { choose(*p, n); const auto s = play(*p, 1.5, chord, 48000, 512); const auto c = colour(s, 0, 1.5); level[size_t(n)] = rms(s, 0, 1.5); const double d = n ? apart(before, c) : 1; before = c; line("| " + String(n) + " | " + String(dB(level[size_t(n)]), 1) + " | " + String(dB(peak(s)), 1) + " | " + (n ? String(roundToInt(100 * d)) + " %" : "-") + " | " + mark(level[size_t(n)] > 3e-4 && peak(s) < 4 && finite(s) && d > 0.02) + " |"); }

    line("\n## Vector synthesis: performance 0, the joystick moved by the host while a chord is held\n"); choose(*p, 0); auto* jx = param(*p, "Joystick X"); auto* jy = param(*p, "Joystick Y"); play(*p, 1.5, { { 0, on(48) }, { 0, on(60) } }, 48000, 512); line("| Position | Level, dB | Differs in colour from the centre |\n|---|---:|---:|"); std::array<double, 24> centre{}; double far = 0;
    for (auto [name, x, y] : { std::tuple{ "centre", 0.5f, 0.5f }, { "left (A)", 0.f, 0.5f }, { "top (B)", 0.5f, 1.f }, { "right (C)", 1.f, 0.5f }, { "bottom (D)", 0.5f, 0.f } }) { jx->setValueNotifyingHost(x); jy->setValueNotifyingHost(y); play(*p, 0.5, {}, 48000, 512); const auto s = play(*p, 1, {}, 48000, 512); const auto c = colour(s, 0, 1); if (x == 0.5f && y == 0.5f) centre = c; const double d = apart(centre, c); far = std::max(far, d); line("| " + String(name) + " | " + String(dB(rms(s, 0, 1)), 1) + " | " + String(roundToInt(100 * d)) + " % |"); }
    line("\nThe joystick changes the sound: " + mark(far > 0.05) + "\n"); jx->setValueNotifyingHost(0.5f); jy->setValueNotifyingHost(0.5f);

    line("## Wave sequencing: performances 1 and 2, one held note\n"); for (int n : { 1, 2 }) { choose(*p, n); const auto s = play(*p, 4, { { 0.01, on(48) } }, 48000, 512); double most = 0; auto last = colour(s, 0.3, 0.45); int changes = 0; for (double t = 0.45; t < 3.8; t += 0.15) { const auto c = colour(s, t, t + 0.15); const double d = apart(last, c); most = std::max(most, d); changes += d > 0.08; last = c; } line("Performance " + String(n) + ": the colour changes in " + String(changes) + " of 23 steps of 0.15 s, by up to " + String(roundToInt(100 * most)) +  " %" + (noRoms ? ": " + mark(changes >= 3 && rms(s, 0, 4) > 3e-4) : String(" (not judged: a bank of your own is loaded, and this need not be a wave sequence)")) + "\n"); play(*p, 0.05, { { 0, MidiMessage::allSoundOff(1) } }, 48000, 512); }

    line("## Sample rates and block sizes: performance 4, the same chord\n"); choose(*p, 4); line("| Rate | Block | Level, dB | |\n|---:|---:|---:|---|"); double ref = 0; for (double rate : { 44100., 48000., 96000. }) for (int size : { 32, 64, 128, 441, 512, 1024, 2048 }) { p->releaseResources(); p->prepareToPlay(rate, size); const auto s = play(*p, 1, chord, rate, size); const double l = rms(s, 0.3, 0.9); if (ref == 0) ref = l; line("| " + String(roundToInt(rate)) + " | " + String(size) + " | " + String(dB(l), 2) + " | " + mark(std::abs(dB(l) - dB(ref)) < 0.5 && finite(s)) + " |"); }
    p->releaseResources(); p->prepareToPlay(48000, 512);

    line("\n## Polyphony: performance 4, more and more notes held\n"); line("| Notes | Level, dB | Part of real time used |\n|---:|---:|---:|"); double one = 0, lots = 0; for (int n : { 1, 4, 8, 16, 32, 48 }) { choose(*p, 4); Events e; for (int i = 0; i < n; ++i) e.push_back({ 0.01, on(36 + i, 70) }); const auto s = play(*p, 2, e, 48000, 512); const double l = rms(s, 0.5, 2); if (n == 1) one = l; lots = l; line("| " + String(n) + " | " + String(dB(l), 1) + " | " + String(100 * s.seconds / 2, 1) + " % |"); if (!finite(s) || peak(s) > 8) mark(false); } line("\nMore notes are louder, nothing overflows: " + mark(lots > one * 1.5) + "\n"); play(*p, 0.05, { { 0, MidiMessage::allSoundOff(1) } }, 48000, 512);

    line("## Switching while notes are held, and after\n"); { double least = 1; bool good = true; for (int i = 0; i < 24; ++i) { if (auto* q = param(*p, "Performance")) q->setValueNotifyingHost(float(i % 16) / float(kBanks * kPer - 1)); const auto s = play(*p, 0.35, { { 0.02, on(60) } }, 48000, 441); good &= finite(s) && peak(s) < 4; least = std::min(least, rms(s, 0, 0.35)); } line("24 switches in 8.4 s without a pause, quietest stretch " + String(dB(least), 1) + " dB: " + mark(good && least > 1e-5) + "\n"); play(*p, 0.05, { { 0, MidiMessage::allSoundOff(1) } }, 48000, 512); }

    line("## Save and open again\n"); { choose(*p, 7); param(*p, "Master Volume")->setValueNotifyingHost(0.6f); play(*p, 0.05, {}, 48000, 512); wait(100); MemoryBlock m; p->getStateInformation(m); auto q = make(); q->setStateInformation(m.getData(), int(m.getSize())); play(*q, 0.05, {}, 48000, 512); wait(200); auto fresh = [](AudioPluginInstance& z) { z.releaseResources(); z.prepareToPlay(48000, 512); z.reset(); }; auto gap = [](const Sound& u, const Sound& w) { double e = 0; for (size_t i = 0; i < std::min(u.l.size(), w.l.size()); ++i) e += std::pow(double(u.l[i]) - w.l[i], 2) + std::pow(double(u.r[i]) - w.r[i], 2); return std::sqrt(e / double(2 * u.l.size())); };
      // the effects' own LFOs run on through a reset, so even one instance never plays twice the same: that is the yardstick
      double own = 0; { std::vector<Sound> t; for (int i = 0; i < 4; ++i) { fresh(*p); t.push_back(play(*p, 1.5, chord, 48000, 512)); } for (size_t i = 0; i < 4; ++i) for (size_t k = 0; k < i; ++k) own = std::max(own, gap(t[i], t[k])); } fresh(*p); fresh(*q); const auto x = play(*p, 1.5, chord, 48000, 512), y = play(*q, 1.5, chord, 48000, 512); const double level2 = rms(x, 0, 1.5), rest = gap(x, y); MemoryBlock again; q->getStateInformation(again); line("Another instance with the saved state (" + String(int64(m.getSize())) + " bytes): its chord at " + String(dB(level2), 1) + " dB, the difference between the two instances at " + String(dB(rest), 1) + " dB: " + mark(level2 > 3e-4 && rest < own * 1.5 + level2 * 1e-3) + " (one instance playing the chord four times: up to " + String(dB(own), 1) + " dB). Its state saved again is " + (again == m ? "identical: " : "not identical: ") + mark(again == m) + "\n"); param(*p, "Master Volume")->setValueNotifyingHost(0.8f); }

    line("## Strict mode: missing waves stay silent\n"); { auto q = make(); param(*q, "Missing Waves")->setValueNotifyingHost(1); play(*q, 0.05, {}, 48000, 512); wait(150); play(*q, 0.05, {}, 48000, 512); const auto s = play(*q, 1, chord, 48000, 512); const double l = rms(s, 0, 1); line("The default sound in strict mode: " + String(l < 1e-7 ? "silent" : String(dB(l), 1) + " dB") + (noRoms ? ", no wave ROM installed: " + mark(l < 1e-7) : String(". Not judged: it depends on the wave ROMs installed here")) + "\n"); }

    if (all) {
        line("## Every performance of every bank\n"); line("| Bank | Sounding | Sounding in strict mode |\n|---|---:|---:|"); static const char* names[kBanks] = { "RAM1", "RAM2", "RAM3", "ROM4", "ROM5", "ROM6", "ROM7", "ROM8", "ROM9", "ROM10", "ROM11", "CARD" }; int sum = 0, strictSum = 0; bool good = true; auto q = make(); param(*q, "Missing Waves")->setValueNotifyingHost(1); play(*q, 0.05, {}, 48000, 512); wait(150);
        for (int b = 0; b < kBanks; ++b) { int n[2] = {}; double most = 0; std::array<double, 24> c0{}; double l0 = 0; for (int i = 0; i < kPer; ++i) { int k = 0; for (auto* x : { p.get(), q.get() }) { if (auto* y = param(*x, "Performance")) y->setValueNotifyingHost(float(b * kPer + i) / float(kBanks * kPer - 1)); play(*x, 0.02, { { 0, MidiMessage::allSoundOff(1) } }, 48000, 512); x->reset(); Events e; for (int z = 36; z < 90; z += 9) e.push_back({ 0.01, on(z, 110) }); const auto s = play(*x, 1, e, 48000, 1024); good &= finite(s) && peak(s) < 8; n[k++] += rms(s, 0, 1) > 1e-5; if (k == 1) { const auto c = colour(s, 0, 1); if (!i) { c0 = c; l0 = dB(rms(s, 0, 1)); } most = std::max({ most, apart(c, c0), std::abs(dB(rms(s, 0, 1)) - l0) }); } } } if (most < 0.1) { line("| " + String(names[b]) + " | all 50 alike: no data in this bank | |"); continue; } line("| " + String(names[b]) + " | " + String(n[0]) + " of 50 | " + String(n[1]) + " |"); sum += n[0]; strictSum += n[1]; } line("\nSounding: " + String(sum) + ", in strict mode " + String(strictSum) + "; no overflow or invalid value: " + mark(good) + "\n");
    }
    line(String(checks) + " checks, " + String(fails) + " failed"); if (a.size() > 1) File::getCurrentWorkingDirectory().getChildFile(a[1]).replaceWithText(report); p.reset(); return fails != 0;
}
