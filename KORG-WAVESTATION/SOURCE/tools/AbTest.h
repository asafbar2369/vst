// Black-box comparison with another WAVESTATION: a real instrument, or KORG's plug-in run by its licensed owner. Both sides play the same
// diagnostic patches (our own, as SysEx) from the same MIDI file; only the recorded sound is measured. Nothing is read from the other product.
#pragma once
#include "Control.h"
namespace ws {
struct AbAudio { double rate = 48000; std::vector<float> l, r; size_t size() const { return l.size(); } };
bool readWav(const std::string& path, AbAudio&, std::string& error); bool writeWav(const std::string& path, const AbAudio&);

struct AbEvent { double t; uint8_t s, d1, d2; };              // seconds from the start of the test
// What is measured between a and b (seconds from the start of the test). x: frequencies or other settings of the measurement.
struct AbProbe {
    enum Kind { Level, Peak, Pitch, Tones, Residual, Spectrum, Rise, Fall, Envelope, VibratoRate, VibratoDepth, TremoloRate, TremoloDepth, Echo, EchoRatio, Decay, Balance, Correlation, StepTime, FadeTime, Sounding } kind;
    const char* name; double a, b, tolerance; std::vector<double> x = {};
};
const char* unitOf(AbProbe::Kind);
std::vector<double> measure(const AbAudio&, double testStart, const AbProbe&);     // empty: nothing to measure there (silence, no such event)
struct AbTest { std::string id, group; int bank = 0, number = 0; double start = 0, length = 0; std::vector<AbEvent> events; std::vector<AbProbe> probes; };
struct AbSuite { std::vector<AbTest> tests; double length = 0; std::vector<uint8_t> midiFile() const; std::string manifest() const; };
AbSuite diagnosticSuite(Library&);                             // writes the patches into bank RAM1
AbSuite factorySuite(Control&, int most = 24);                 // factory performances of ROM4 to ROM11 that have all their waves here
AbAudio renderSuite(Control&, const AbSuite&, double rate);     // our engine, outputs 1 and 2

struct AbResult { const AbTest* test; const AbProbe* probe; std::vector<double> reference, ours; double difference = 0; enum { Match, Near, Differs, NoReference, NotHere } verdict = Match; };
struct AbReport { double offset = 0, gainDb = 0; std::vector<AbResult> results; std::string markdown(const std::string& referenceName) const, csv() const; int count(int verdict) const; };
AbReport compare(const AbSuite&, const AbAudio& reference, const AbAudio& ours);   // equal rates
}
