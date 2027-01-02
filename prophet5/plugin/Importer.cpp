// SPDX-License-Identifier: AGPL-3.0-only
#include "Importer.h"
#include "../engine/Engine.h"
#include "Tuning.h"
#include <juce_data_structures/juce_data_structures.h>
#include <optional>
#include <set>

using juce::String;
using juce::StringArray;

namespace importer {

const char* const kPatterns = "*.p5preset;*.p5bank;*.prox;*.prox5;*.pro5x;*.prophet*;*.labx;*.minix;*.jupx;*.vstpreset;*.fxp;*.fxb;*.bin;*.zip;*";

namespace {

constexpr size_t kMaxFile = size_t (512) << 20, kMaxEntry = size_t (64) << 20;
constexpr int kMaxEntries = 20000;
const char kMagic[] = "22 serialization::archive ";

String text (const char* p, size_t n) { return juce::CharPointer_UTF8::isValidString (p, int (n)) ? String::fromUTF8 (p, int (n)) : String (juce::CharPointer_ASCII (std::string (p, n).c_str())); }

// --------------------------------------------------------------------------------- Arturia archives

// "22 serialization::archive": a text archive of the Boost libraries. Numbers and strings are separated by
// single blanks, and every string has its length in front: "13 CUTOFF_FILTER 0.5 ".
struct Cursor
{
    const char* p; const char* end; bool ok = true;
    long number()
    {
        const char* s = p;
        while (p < end && p - s < 12 && ((*p >= '0' && *p <= '9') || (p == s && *p == '-'))) ++p;
        if (p == s || p >= end || *p != ' ') { ok = false; return 0; }
        const long v = std::strtol (std::string (s, p).c_str(), nullptr, 10);
        ++p;
        return v;
    }
    String string()
    {
        const long n = number();
        if (! ok || n < 0 || n > 20000 || end - p <= n || p[n] != ' ') { ok = false; return {}; }
        const auto s = text (p, size_t (n));
        p += n + 1;
        return s;
    }
};

// One "<length> <name> <number>" entry; returns the position after it, or null.
const char* entry (const char* p, const char* end, std::string& name, double& value)
{
    int n = 0, digits = 0;
    while (p < end && *p >= '0' && *p <= '9' && digits < 3) { n = n * 10 + (*p++ - '0'); ++digits; }
    if (digits == 0 || n < 1 || n > 120 || p >= end || *p != ' ' || end - p < n + 3) return nullptr;
    ++p;
    if (*p >= '0' && *p <= '9') return nullptr;             // names don't start with a digit
    for (int i = 0; i < n; ++i) if (p[i] < 32 || p[i] > 126) return nullptr;
    if (p[n] != ' ') return nullptr;
    name.assign (p, size_t (n));
    p += n + 1;
    char number[40]; int k = 0;
    while (p < end && k < 39 && ((*p >= '0' && *p <= '9') || *p == '.' || *p == '-' || *p == '+' || *p == 'e')) number[k++] = *p++;
    number[k] = 0;
    if (k == 0 || (p < end && *p != ' ' && *p != '\n' && *p != '\r')) return nullptr;
    value = String (number).getDoubleValue();
    if (std::count (number, number + k, '.') > 1 || ! std::isfinite (value)) return nullptr;
    return p < end ? p + 1 : p;
}

} // namespace

bool readArchive (const uint8_t* bytes, size_t size, Archive& a)
{
    const char* p = reinterpret_cast<const char*> (bytes); const char* const end = p + size;
    constexpr size_t magic = sizeof kMagic - 1;
    if (size < magic + 20 || std::memcmp (p, kMagic, magic) != 0) return false;
    {
        // Name, bank, product, author, type, two flags, the characteristics, two more, comment, time, version.
        Cursor c { p + magic, end };
        for (int i = 0; i < 5; ++i) c.number();
        const auto name = c.string(), bank = c.string();
        if (c.ok) { a.name = name; a.bank = bank; }
        const long product = c.number();
        const auto designer = c.string(), type = c.string();
        if (c.ok) { a.product = int (product); a.designer = designer; a.category = type; }
        c.number(); c.number();
        const long n = c.number(); c.number();
        StringArray tags;
        for (long i = 0; c.ok && i < n && i < 100; ++i) tags.add (c.string());
        if (c.ok) a.tags = tags;
        c.number(); c.number();
        const auto comment = c.string();
        if (c.ok) a.comment = comment;
        c.number();
        const auto version = c.string();
        if (c.ok && version.containsOnly ("0123456789.")) a.version = version;
    }
    // The parameters: runs of entries, wherever the product's own records put them.
    std::string name; double value = 0;
    std::vector<std::pair<std::string, double>> run;
    for (p += magic; p < end;)
    {
        if (*p < '0' || *p > '9' || p[-1] != ' ') { ++p; continue; }
        run.clear();
        const char* q = p;
        while (const char* next = entry (q, end, name, value)) { run.emplace_back (name, value); q = next; if (q >= end) break; }
        if (run.size() >= 4) { for (auto& x : run) a.values.insert (std::move (x)); p = q; }
        else ++p;
    }
    return true;
}

String productName (int id)
{
    // Numbers seen in files of known origin; docs/PRESET_IMPORT.md.
    switch (id)
    {
        case 1: return "Analog Lab"; case 2: return "Modular V"; case 3: return "Mini V"; case 4: return "CS-80 V"; case 5: return "ARP 2600 V"; case 6: return "Prophet V";
        case 7: return "Jup-8 V"; case 8: return "SEM V"; case 9: return "Wurli V"; case 11: return "VOX Continental V"; case 12: return "Solina V"; case 13: return "Matrix-12 V";
        case 14: return "Farfisa V"; case 15: return "Synclavier V"; case 16: case 28: return "Piano V"; case 17: return "Stage-73 V"; case 18: case 38: return "B-3 V"; case 22: return "Pigments";
        case 23: return "Clavinet V"; case 24: return "Mini Filter"; case 25: return "DX7 V"; case 26: return "CMI V"; case 27: return "Buchla Easel V"; case 35: return "Mellotron V";
        case 36: return "Synthi V"; case 37: return "CZ V"; case 57: return "Jun-6 V"; case 60: return "Analog Lab V"; case 87: return "Acid V";
        default: return {};
    }
}

namespace {

// -------------------------------------------------------------------------- one common description

// What the adaptors below fill in: knob positions 0..1, switches 0/1, and where a unit is known, that.
// Names: aSaw aPulse aSync aPw aSemi, bSaw bTri bPulse bPw bSemi bFine bKbd bLow, mixA mixB noise,
// cutoffHz (or cutoff) resonance envAmount filtKbd, fA fD fS fR aA aD aS aR, release, lfo lfoSaw lfoTri
// lfoPulse, wheelMix wheelFreqA ..., pmodEnv pmodB pmodFreqA pmodPwA pmodFilt, glide unison.
struct Sound
{
    std::map<std::string, double> v;
    StringArray notes;
    String instrument;
    bool exact = false;                  // the same instrument, every parameter identified
    bool has (const char* k) const { return v.count (k) > 0; }
    double get (const char* k, double otherwise = 0) const { const auto i = v.find (k); return i == v.end() ? otherwise : i->second; }
    bool on (const char* k) const { return get (k) >= 0.5; }
};
using Values = std::map<std::string, double>;
double at (const Values& v, const char* k, double otherwise = 0) { const auto i = v.find (k); return i == v.end() ? otherwise : i->second; }
String percent (double x) { return String (x * 100, 0) + " %"; }

void copy (Sound& s, const Values& v, std::initializer_list<std::pair<const char*, const char*>> names)
{
    for (const auto& [to, from] : names) if (const auto i = v.find (from); i != v.end()) s.v[to] = i->second;
}

// Prophet V 2 and 3 (one parameter set). The names are French and English as the product writes them.
bool isProphetV (const Values& v) { return v.count ("CUTOFF_FILTER") && v.count ("SAW_OSC1") && v.count ("AMOUNT_ENVELOPPE_FILTER") && v.count ("ATTACK_ENV_VCA"); }
void prophetV (const Values& v, Sound& s)
{
    s.instrument = "Prophet V"; s.exact = true;
    copy (s, v, {
        { "aSaw", "SAW_OSC1" }, { "aPulse", "SQUARE_OSC1" }, { "aSync", "SYNCHRO_OSC1" }, { "aPw", "WIDTH_OSC1" },
        { "bSaw", "SAW_OSC2" }, { "bTri", "TRIANGLE_OSC2" }, { "bPulse", "SQUARE_OSC2" }, { "bPw", "WIDTH_OSC2" }, { "bFine", "FINE_TUNE_OSC2" }, { "bKbd", "KEYB_OSC2" }, { "bLow", "LOFREQ_OSC2" },
        { "mixA", "MIXER_OSCA" }, { "mixB", "MIXER_OSCB" }, { "noise", "MIXER_NOISE" },
        { "resonance", "RESONANCE_FILTER" }, { "envAmount", "AMOUNT_ENVELOPPE_FILTER" }, { "filtKbd", "KEYB_FILTER" },
        { "fA", "ATTACK_ENV_FILTER" }, { "fD", "DECAY_ENV_FILTER" }, { "fS", "SUSTAIN_ENV_FILTER" }, { "fR", "RELEASE_ENV_FILTER" },
        { "aA", "ATTACK_ENV_VCA" }, { "aD", "DECAY_ENV_VCA" }, { "aS", "SUSTAIN_ENV_VCA" }, { "aR", "RELEASE_ENV_VCA" }, { "release", "RELEASE_ON" },
        { "lfo", "SPEED_LFO" }, { "lfoSaw", "SAW_LFO" }, { "lfoTri", "TRIANGLE_LFO" }, { "lfoPulse", "SQUARE_LFO" },
        { "wheelMix", "WHEEL_LFO_NOISE" }, { "wheelFreqA", "WHEEL_FREQ_A" }, { "wheelFreqB", "WHEEL_FREQ_B" }, { "wheelPwA", "WHEEL_PW_A" }, { "wheelPwB", "WHEEL_PW_B" }, { "wheelFilt", "WHEEL_FILTRE" },
        { "pmodEnv", "POLY_ENV_FILTER" }, { "pmodB", "POLY_OSC_B" }, { "pmodFreqA", "POLY_FREQ_A" }, { "pmodPwA", "POLY_PW_A" }, { "pmodFilt", "POLY_FILTRE" },
        { "glide", "PORTAMENTO" }, { "unison", "UNISSON" } });
    // FREQ: semitones over five octaves, the middle at the keyboard's own pitch. Cutoff: 10 Hz to 25 kHz.
    s.v["aSemi"] = std::round ((at (v, "COARSE_TUNE_OSC1", 0.5) - 0.5) * 60);
    s.v["bSemi"] = std::round ((at (v, "COARSE_TUNE_OSC2", 0.5) - 0.5) * 60);
    s.v["cutoffHz"] = 10 * std::pow (2500.0, at (v, "CUTOFF_FILTER", 1));
    if (v.count ("PORTAMENTO_ON") && at (v, "PORTAMENTO_ON") < 0.5) s.v["glide"] = 0;

    const double mode = at (v, "SYNTH_MODE");
    if (mode > 0.25)
    {
        s.exact = false;
        s.notes.add (mode < 0.75 ? "Hybrid mode: the Prophet VS half, with its wavetable oscillators, filter and envelopes, is left out" : "Saved in Prophet VS mode: only the settings of the Prophet-5 half are taken, and the sound will differ");
    }
    if (at (v, "ON_CHORUS") >= 0.5 && at (v, "DRY_WET_CHORUS") > 0) s.notes.add ("Chorus (" + percent (at (v, "DRY_WET_CHORUS")) + " wet) left out: the instrument has no effects");
    if (at (v, "ON_DELAY") >= 0.5 && at (v, "DRY_WET_DELAY") > 0) s.notes.add ("Delay (" + percent (at (v, "DRY_WET_DELAY")) + " wet) left out: the instrument has no effects");
    int lines = 0;
    for (int i = 1; i <= 11; ++i) if (at (v, ("MATRIX_LINE_" + String (i)).toRawUTF8()) != 0) ++lines;
    if (lines > 0) s.notes.add ("Modulation matrix: " + String (lines) + " connection" + (lines > 1 ? "s" : "") + " left out");
    if (at (v, "SYNCHRO_LFO") >= 0.5) s.notes.add ("LFO locked to the host's tempo: it runs freely here");
    if (std::fabs (at (v, "TUNE_GENERAL", 0.5) - 0.5) > 0.002) s.notes.add ("The preset's own master tuning left out: the instrument stays at A = 440 Hz");
    if (std::fabs (at (v, "CUTOFF_FINE_FILTER", 0.5) - 0.5) > 0.02) s.notes.add ("Fine cutoff left out: its range is not documented");
    if (at (v, "VOICE_DETUNE") > 0 && s.on ("unison")) s.notes.add ("Unison detune left out: here the voices differ by their own tolerances");
    if (at (v, "LEGATO_ON") >= 0.5) s.notes.add ("Legato mode left out");
    if (at (v, "AFTERTOUCH_CONTROL") > 0) s.notes.add ("Aftertouch left out: the keyboard has none");
}

// Jup-8 V 2 and 3, upper or only program.
bool isJup8 (const Values& v) { return v.count ("PROG1_LpfCut") && v.count ("PROG1_Osc1Wav") && v.count ("PROG1_Env2Att"); }
void jup8 (const Values& v, Sound& s)
{
    s.instrument = "Jup-8 V";
    copy (s, v, { { "aPw", "PROG1_OscPwmS" }, { "bPw", "PROG1_OscPwmS" }, { "cutoff", "PROG1_LpfCut" }, { "resonance", "PROG1_LpfRes" }, { "envAmount", "PROG1_LpfEnvM" },
        { "fA", "PROG1_Env1Att" }, { "fD", "PROG1_Env1Dec" }, { "fS", "PROG1_Env1Sus" }, { "fR", "PROG1_Env1Rel" },
        { "aA", "PROG1_Env2Att" }, { "aD", "PROG1_Env2Dec" }, { "aS", "PROG1_Env2Sus" }, { "aR", "PROG1_Env2Rel" }, { "lfo", "PROG1_LfoRate" } });
    const auto wave = [&v] (const char* k) { return int (std::lround (at (v, k) * 3)); }; // VCO-1: triangle, saw, pulse, square; VCO-2: sine, saw, pulse, noise
    const int w1 = wave ("PROG1_Osc1Wav"), w2 = wave ("PROG1_Osc2Wav");
    s.v["aSaw"] = w1 == 1; s.v["aPulse"] = w1 != 1;
    if (w1 == 3) s.v["aPw"] = 0.5;
    if (w1 == 0) s.notes.add ("VCO-1's triangle became a pulse wave: oscillator A has no triangle");
    s.v["bTri"] = w2 == 0; s.v["bSaw"] = w2 == 1; s.v["bPulse"] = w2 == 2;
    s.v["aSemi"] = -12 + 12 * std::lround (at (v, "PROG1_Osc1Rng") * 3);
    s.v["bSemi"] = -12 + std::round (at (v, "PROG1_Osc2Rng") * 36);
    s.v["bKbd"] = 1;
    const double mix = at (v, "PROG1_OscMix", 0.5);
    s.v["mixA"] = 0.8 * std::min (1.0, 2 * (1 - mix));
    (w2 == 3 ? s.v["noise"] : s.v["mixB"]) = 0.8 * std::min (1.0, 2 * mix);
    s.v["filtKbd"] = at (v, "PROG1_FiltKF") >= 0.25; s.v["release"] = 1; s.v["lfoTri"] = 1;
    if (const double d = at (v, "VCOLFOAm"); d > 0 && at (v, "VCOLFOSw") >= 0.5) { s.v["wheelFreqA"] = s.v["wheelFreqB"] = 1; s.notes.add ("Vibrato is on the modulation wheel"); }
    s.notes.add ("Oscillator ranges, waveforms and mix read by the order of the Jupiter-8's switches; cutoff, envelopes and LFO by knob position");
    if (at (v, "PROG1_Osc2Syn") >= 0.5) s.notes.add ("Oscillator sync left out: there it acts on VCO-2");
    if (at (v, "PROG1_OscCMod") > 0) s.notes.add ("Cross modulation left out");
    if (at (v, "PROG1_HpfCut") > 0) s.notes.add ("High-pass filter left out");
    if (at (v, "PROG1_LpfSlop") < 0.5) s.notes.add ("The filter's slope may differ: this instrument always has 24 dB per octave");
    if (at (v, "PROG1_LfoFilt") > 0 || at (v, "PROG1_OscLfoM") > 0 || at (v, "PROG1_OscEnvM") > 0) s.notes.add ("LFO and envelope modulation of filter or oscillators left out");
    s.notes.add ("Effects, arpeggiator, sequencer, Galaxy module and the lower program are left out, if used");
}

// Mini V 2 and 3: three oscillators onto two.
bool isMini (const Values& v) { return v.count ("CUT_OFF") && v.count ("EMPHASIS") && v.count ("LEVEL_OSC3") && v.count ("TEMPS_ATTAQUE_VCA"); }
void mini (const Values& v, Sound& s)
{
    s.instrument = "Mini V";
    const auto level = [&v] (int i) { const String n (i); return at (v, ("ON_OSC" + n).toRawUTF8(), 1) >= 0.5 ? at (v, ("LEVEL_OSC" + n).toRawUTF8()) : 0.0; };
    const auto semis = [&v] (int i) { return -36 + 12 * int (std::lround (at (v, ("RANGE_OSC" + String (i)).toRawUTF8(), 0.6) * 5)); }; // LO 32' 16' 8' 4' 2'
    int order[3] = { 1, 2, 3 };
    std::stable_sort (order, order + 3, [&] (int a, int b) { return level (a) > level (b); });
    const int a = std::min (order[0], order[1]), b = std::max (order[0], order[1]);
    const auto wave = [&v] (int i) { return int (std::lround (at (v, ("WAVE_OSC" + String (i)).toRawUTF8()) * 5)); }; // triangle, triangle-saw, saw, square, wide and narrow pulse
    const auto width = [] (int w) { return w == 3 ? 0.5 : w == 4 ? 0.3 : 0.15; };
    const int wa = wave (a), wb = wave (b);
    s.v["aSaw"] = wa == 1 || wa == 2; s.v["aPulse"] = wa >= 3 || wa == 0; s.v["aPw"] = width (wa == 0 ? 3 : wa);
    s.v["bTri"] = wb <= 1; s.v["bSaw"] = wb == 1 || wb == 2; s.v["bPulse"] = wb >= 3; s.v["bPw"] = width (wb);
    if (wa == 0) s.notes.add ("Oscillator " + String (a) + "'s triangle became a square wave: oscillator A has no triangle");
    s.v["aSemi"] = std::max (-24, semis (a)); s.v["bSemi"] = std::max (-24, semis (b)); s.v["bKbd"] = b == 3 ? at (v, "KEYB_OSC3", 1) : 1; s.v["bFine"] = 0.05;
    s.v["mixA"] = 0.8 * level (a); s.v["mixB"] = 0.8 * level (b); s.v["noise"] = at (v, "ON_NOISE") >= 0.5 ? at (v, "LEVEL_NOISE") : 0;
    copy (s, v, { { "cutoff", "CUT_OFF" }, { "resonance", "EMPHASIS" }, { "envAmount", "AMOUNT" }, { "fA", "TEMPS_ATTAQUE_VCF" }, { "fD", "TEMPS_DECAY_VCF" }, { "fR", "TEMPS_DECAY_VCF" }, { "fS", "LEVEL_SUSTAIN_VCF" },
        { "aA", "TEMPS_ATTAQUE_VCA" }, { "aD", "TEMPS_DECAY_VCA" }, { "aR", "TEMPS_DECAY_VCA" }, { "aS", "LEVEL_SUSTAIN_VCA" }, { "lfo", "LFO_RATE" }, { "release", "ON_RELEASE" } });
    s.v["filtKbd"] = at (v, "KEYB_FOLLOW1_ON") >= 0.5 || at (v, "KEYB_FOLLOW2_ON") >= 0.5; s.v["lfoTri"] = 1;
    s.v["unison"] = at (v, "POLY_ON") < 0.5; s.v["glide"] = at (v, "ON_GLIDE") >= 0.5 ? at (v, "PORTAMENTO") : 0;
    s.notes.add ("Oscillator ranges and waveforms read by the order of the Minimoog's switches; filter, envelopes and glide by knob position");
    if (level (order[2]) > 0) s.notes.add ("Oscillator " + String (order[2]) + " left out: this instrument has two");
    s.notes.add ("The detuning of oscillators 2 and 3 is replaced by a slight one: its scale is not documented");
    if (at (v, "ON_CHORUS") >= 0.5 && at (v, "DRY_WET_CHORUS") > 0) s.notes.add ("Chorus left out: the instrument has no effects");
    if (at (v, "ON_DELAI") >= 0.5 && at (v, "DRY_WET_DELAI") > 0) s.notes.add ("Delay left out: the instrument has no effects");
    int lines = 0;
    for (int i = 1; i <= 8; ++i) if (std::fabs (at (v, ("MODULATION0" + String (i) + "_AMOUNT").toRawUTF8(), 0.5) - 0.5) > 0.005) ++lines;
    if (lines > 0) s.notes.add ("Modulation matrix: " + String (lines) + " connections left out");
}

// ------------------------------------------------- products whose parameter names nobody documented

// Newer products (Prophet-5 V among them) use other names. They are recognised by their words alone: each
// name is cut into words, synonyms are made one, and the rest must match a rule exactly.
std::string canonicalWords (const std::string& name)
{
    std::string spaced;
    for (size_t i = 0; i < name.size(); ++i)
    {
        const char c = name[i], before = i > 0 ? name[i - 1] : ' ';
        const auto lower = [] (char x) { return x >= 'a' && x <= 'z'; }; const auto upper = [] (char x) { return x >= 'A' && x <= 'Z'; }; const auto digit = [] (char x) { return x >= '0' && x <= '9'; };
        if (! lower (c) && ! upper (c) && ! digit (c)) { spaced += ' '; continue; }
        if ((upper (c) && lower (before)) || (digit (c) != digit (before) && before != ' ')) spaced += ' ';
        spaced += char (upper (c) ? c + 32 : c);
    }
    String t = " " + String (spaced).replace ("  ", " ").trim() + " ";
    while (t.contains ("  ")) t = t.replace ("  ", " ");
    static const std::pair<const char*, const char*> same[] = {
        { " oscillator ", " osc " }, { " vco ", " osc " }, { " osca ", " osc a " }, { " oscb ", " osc b " }, { " osc 1 ", " osc a " }, { " osc 2 ", " osc b " },
        { " sawtooth ", " saw " }, { " square ", " pulse " }, { " sqr ", " pulse " }, { " triangle ", " tri " }, { " pulse width ", " pw " }, { " width ", " pw " },
        { " vcf ", " filter " }, { " filt ", " filter " }, { " vca ", " amp " }, { " amplifier ", " amp " }, { " envelope ", " env " }, { " eg ", " env " }, { " filter env ", " fenv " }, { " env filter ", " fenv " },
        { " amp env ", " aenv " }, { " env amp ", " aenv " }, { " poly mod ", " pmod " }, { " polymod ", " pmod " }, { " wheel mod ", " wmod " }, { " wheelmod ", " wmod " },
        { " keyboard ", " kbd " }, { " keyb ", " kbd " }, { " key ", " kbd " }, { " tracking ", " " }, { " track ", " " }, { " follow ", " " }, { " kbd kbd ", " kbd " },
        { " frequency ", " freq " }, { " coarse ", " freq " }, { " freq freq ", " freq " }, { " freq tune ", " freq " }, { " tune freq ", " freq " }, { " fine tune ", " fine " }, { " tune fine ", " fine " }, { " freq fine ", " fine " }, { " fine freq ", " fine " },
        { " low freq ", " low " }, { " lo freq ", " low " }, { " lofreq ", " low " }, { " portamento ", " glide " }, { " reso ", " resonance " }, { " res ", " resonance " }, { " amt ", " amount " },
        { " synchro ", " sync " }, { " hard sync ", " sync " }, { " mixer ", " mix " }, { " volume ", " mix " }, { " level ", " mix " }, { " mix mix ", " mix " }, { " switch ", " " }, { " button ", " " }, { " on off ", " " }, { " enable ", " " }, { " on ", " " },
        { " rate ", " freq " }, { " speed ", " freq " }, { " time ", " " }, { " destination ", " " }, { " dest ", " " }, { " to ", " " }, { " wave ", " " }, { " waveform ", " " } };
    for (const auto& [from, to] : same) while (t.contains (from)) t = t.replace (from, to);
    StringArray w = StringArray::fromTokens (t.trim(), " ", "");
    w.removeEmptyStrings();
    w.sort (false);
    return w.joinIntoString (" ").toStdString();
}
const std::map<std::string, const char*>& wordRules()
{
    static const std::map<std::string, const char*> rules = []
    {
        // what it means, and the ways to say it after the synonyms above
        static const std::pair<const char*, const char*> list[] = {
            { "aSaw", "osc a saw" }, { "aPulse", "osc a pulse" }, { "aSync", "osc a sync|osc sync|sync" }, { "aPw", "osc a pw|osc a pulse pw" }, { "aFreq", "osc a freq" },
            { "bSaw", "osc b saw" }, { "bTri", "osc b tri" }, { "bPulse", "osc b pulse" }, { "bPw", "osc b pw|osc b pulse pw" }, { "bFreq", "osc b freq" }, { "bFine", "osc b fine" }, { "bKbd", "osc b kbd" }, { "bLow", "osc b low" },
            { "mixA", "osc a mix|mix a" }, { "mixB", "osc b mix|mix b" }, { "noise", "noise mix|noise" }, { "cutoff", "filter cutoff|cutoff|filter freq" }, { "resonance", "filter resonance|resonance" },
            { "envAmount", "fenv amount|filter fenv amount|filter env amount" }, { "filtKbd", "filter kbd" },
            { "fA", "fenv attack" }, { "fD", "fenv decay" }, { "fS", "fenv sustain" }, { "fR", "fenv release" }, { "aA", "aenv attack" }, { "aD", "aenv decay" }, { "aS", "aenv sustain" }, { "aR", "aenv release" }, { "release", "release" },
            { "lfo", "lfo freq" }, { "lfoSaw", "lfo saw" }, { "lfoTri", "lfo tri" }, { "lfoPulse", "lfo pulse" },
            { "wheelMix", "wmod mix|wmod source mix|wmod noise lfo" }, { "wheelFreqA", "wmod freq a|wmod osc a freq|wmod osc a" }, { "wheelFreqB", "wmod freq b|wmod osc b freq|wmod osc b" }, { "wheelPwA", "wmod pw a|wmod osc a pw" }, { "wheelPwB", "wmod pw b|wmod osc b pw" }, { "wheelFilt", "wmod filter" },
            { "pmodEnv", "pmod fenv|pmod fenv amount" }, { "pmodB", "pmod osc b|pmod osc b amount" }, { "pmodFreqA", "pmod freq a|pmod osc a freq" }, { "pmodPwA", "pmod pw a|pmod osc a pw" }, { "pmodFilt", "pmod filter|pmod filter cutoff" },
            { "glide", "glide" }, { "unison", "unison" } };
        std::map<std::string, const char*> m;
        for (const auto& [to, ways] : list)
            for (auto& way : StringArray::fromTokens (ways, "|", "")) { auto w = StringArray::fromTokens (way, " ", ""); w.sort (false); m[w.joinIntoString (" ").toStdString()] = to; }
        return m;
    }();
    return rules;
}
bool byWords (const Values& v, Sound& s, int& found)
{
    found = 0;
    for (const auto& [name, value] : v)
    {
        const auto r = wordRules().find (canonicalWords (name));
        if (r != wordRules().end() && s.v.insert ({ r->second, value }).second) ++found;
    }
    for (const char* need : { "cutoff", "resonance", "aA", "aD", "aS", "aR", "fA", "fD" }) if (! s.has (need)) return false;
    if (! (s.has ("aSaw") || s.has ("aPulse")) || ! (s.has ("bSaw") || s.has ("bPulse") || s.has ("bTri"))) return false;
    if (s.has ("aFreq")) s.v["aSemi"] = std::round ((s.get ("aFreq") - 0.5) * 48);
    if (s.has ("bFreq")) s.v["bSemi"] = std::round ((s.get ("bFreq") - 0.5) * 48);
    return true;
}

// -------------------------------------------------------------------------- into the instrument

void toPatch (Sound& s, Patch& p)
{
    const auto knob = [&] (int k, const char* name, double otherwise) { p.set (k, juce::jlimit (0.0, 1.0, s.get (name, otherwise))); };
    knob (Patch::filtA, "fA", 0); knob (Patch::filtD, "fD", 0.5); knob (Patch::filtS, "fS", 1); knob (Patch::filtR, "fR", 0.3);
    knob (Patch::ampA, "aA", 0); knob (Patch::ampD, "aD", 0.5); knob (Patch::ampS, "aS", 1); knob (Patch::ampR, "aR", 0.3);
    knob (Patch::envAmt, "envAmount", 0); knob (Patch::resonance, "resonance", 0);
    knob (Patch::mixA, "mixA", 0.6); knob (Patch::mixB, "mixB", 0); knob (Patch::noise, "noise", 0);
    knob (Patch::pwA, "aPw", 0.5); knob (Patch::pwB, "bPw", 0.5); knob (Patch::glide, "glide", 0);
    knob (Patch::lfoFreq, "lfo", 0.5); knob (Patch::wheelMix, "wheelMix", 0); knob (Patch::pmodB, "pmodB", 0); knob (Patch::pmodEnv, "pmodEnv", 0); knob (Patch::fineB, "bFine", 0);
    const std::pair<int, const char*> switches[] = { { Patch::aPulse, "aPulse" }, { Patch::aSaw, "aSaw" }, { Patch::aSync, "aSync" }, { Patch::bSaw, "bSaw" }, { Patch::bTri, "bTri" }, { Patch::bPulse, "bPulse" }, { Patch::bKbd, "bKbd" },
        { Patch::unison, "unison" }, { Patch::pmodFreqA, "pmodFreqA" }, { Patch::pmodPwA, "pmodPwA" }, { Patch::pmodFilt, "pmodFilt" }, { Patch::lfoSaw, "lfoSaw" }, { Patch::lfoTri, "lfoTri" }, { Patch::lfoPulse, "lfoPulse" },
        { Patch::filtKbd, "filtKbd" }, { Patch::release, "release" }, { Patch::wheelFreqA, "wheelFreqA" }, { Patch::wheelFreqB, "wheelFreqB" }, { Patch::wheelPwA, "wheelPwA" }, { Patch::wheelPwB, "wheelPwB" }, { Patch::wheelFilt, "wheelFilt" }, { Patch::bLow, "bLow" } };
    for (const auto& [sw, name] : switches) p.on[sw] = s.on (name);
    if (! s.has ("bKbd")) p.on[Patch::bKbd] = true;
    if (! s.has ("release")) p.on[Patch::release] = true;
    if (! s.has ("filtKbd")) p.on[Patch::filtKbd] = true;
    if (! (p.on[Patch::lfoSaw] || p.on[Patch::lfoTri] || p.on[Patch::lfoPulse])) p.on[Patch::lfoTri] = true;

    // FREQUENCY: two steps a semitone, +-24 around the key's own pitch.
    int a = int (s.get ("aSemi")), b = int (s.get ("bSemi")), moved = 0;
    while (std::max (a, b) > 24 && std::min (a, b) - 12 >= -24) { a -= 12; b -= 12; --moved; }
    while (std::min (a, b) < -24 && std::max (a, b) + 12 <= 24) { a += 12; b += 12; ++moved; }
    if (moved != 0) s.notes.add ("Both oscillators moved " + String (std::abs (moved)) + (moved < 0 ? " octave(s) down" : " octave(s) up") + ", into the range of FREQUENCY");
    const auto fold = [&s] (int x, const char* which) { const int y = x; while (x > 24) x -= 12; while (x < -24) x += 12; if (x != y) s.notes.add (String ("Oscillator ") + which + " moved by " + String (x - y) + " semitones, into the range of FREQUENCY"); return x; };
    p.step[Patch::freqA] = 48 + 2 * fold (a, "A"); p.step[Patch::freqB] = 48 + 2 * fold (b, "B");

    // CUTOFF: an octave per volt, twelve steps a volt. 440 Hz is at 5.75 V, or 3.75 V at middle C with KEYBOARD on.
    if (s.has ("cutoffHz"))
    {
        const double volts = std::log2 (s.get ("cutoffHz") / 440) + 5.75 - (p.on[Patch::filtKbd] ? 2 : 0);
        if (volts > 10.05) s.notes.add ("Cutoff " + String (s.get ("cutoffHz") / 1000, 1) + " kHz is above the knob's range: fully open");
        if (volts < -0.05) s.notes.add ("Cutoff " + String (s.get ("cutoffHz"), 0) + " Hz is below the knob's range: fully closed");
        p.step[Patch::cutoff] = juce::jlimit (0, 120, int (std::lround (volts * 12)));
    }
    else knob (Patch::cutoff, "cutoff", 1);
    if (p.step[Patch::glide] > 0 && ! p.on[Patch::unison]) s.notes.add ("Glide is set, but as on the original it only works in Unison");
}

// Kept apart from the data, so that Original Tuning plays them as they came.
void concertPitch (Preset& p)
{
    const auto r = pitch::find (Patch::from (p.data));
    p.transpose = r.shift;
    if (r.shift != 0) p.notes.add ("Corrected pitch: " + String (r.shift > 0 ? "+" : "") + String (r.shift) + " semitones, so that C plays a C");
}

String categoryOf (const String& type)
{
    static const std::pair<const char*, const char*> same[] = { { "Pad", "Pads" }, { "Lead", "Leads" }, { "Organ", "Organs" }, { "Sequence", "Plucks and Sequences" }, { "Sequencer", "Plucks and Sequences" }, { "Arpeggio", "Plucks and Sequences" },
        { "SFX", "Effects and Atmospheres" }, { "Effects", "Effects and Atmospheres" }, { "Keyboard", "Keys" }, { "Piano", "Keys" }, { "Electric Piano", "Keys" }, { "Drums", "Percussion" }, { "Vocal", "Voices" }, { "Brass & Winds", "Brass" } };
    for (const auto& [from, to] : same) if (type.equalsIgnoreCase (from)) return to;
    return type; // as it is
}

struct Context { Result& out; String file; String product, bank; int depth = 0; std::set<std::string>* seen = nullptr; };

void convert (const Archive& a, const Context& c, const String& fallbackName)
{
    // Analog Lab keeps the parameters of the instruments it plays under _Slot1_ and _Slot2_.
    Values slot[3];
    for (const auto& [name, value] : a.values)
    {
        if (name.rfind ("_Slot1_", 0) == 0) slot[1][name.substr (7)] = value;
        else if (name.rfind ("_Slot2_", 0) == 0) slot[2][name.substr (7)] = value;
        else slot[0][name] = value;
    }
    const bool lab = ! slot[1].empty() || ! slot[2].empty() || a.product == 1 || a.product == 60;
    String from = productName (a.product);
    if (from.isEmpty()) from = c.product.isNotEmpty() ? c.product : "an unknown instrument";
    const String title = a.name.isNotEmpty() ? a.name : fallbackName;
    int made = 0, parts = 0;
    String refused;
    for (int i = lab ? 1 : 0; i <= (lab ? 2 : 0); ++i)
    {
        if (slot[i].empty()) continue;
        ++parts;
        Sound s;
        int found = 0;
        if (isProphetV (slot[i]))    prophetV (slot[i], s);
        else if (isJup8 (slot[i]))   jup8 (slot[i], s);
        else if (isMini (slot[i]))   mini (slot[i], s);
        else if (byWords (slot[i], s, found))
        {
            s.instrument = lab ? String ("an instrument recognised by its parameter names") : from;
            s.notes.add (String (found) + " of " + String (slot[i].size()) + " parameters recognised by their names alone. Oscillator range and knob scales are assumed, everything else is left out");
        }
        else { refused = lab ? "the instrument in part " + String (i) : from; continue; }

        Patch p;
        toPatch (s, p);
        Preset r;
        r.folder = lab ? PresetStore::analogLab : PresetStore::arturia;
        r.name = title; r.bank = a.bank.isNotEmpty() ? a.bank : c.bank.isNotEmpty() ? c.bank : juce::File::createFileWithoutCheckingPath (c.file).getFileNameWithoutExtension();
        r.designer = a.designer; r.category = categoryOf (a.category); r.tags = a.tags; r.comment = a.comment;
        r.quality = s.exact ? Preset::converted : Preset::approximation;
        r.source = (lab ? from + ", playing " + s.instrument : s.instrument) + (a.version.isNotEmpty() ? " " + a.version : String()) + " (" + c.file + ")";
        if (lab) s.notes.add ("Analog Lab's own effects, macros, arpeggiator and keyboard splits are left out");
        s.notes.add ("Knobs without a documented scale (envelopes, resonance, LFO, mixer, modulation amounts) keep their position");
        r.notes = s.notes;
        r.data = p.bytes();
        concertPitch (r);
        ++made;
        if (made > 1) r.name << " (part 2)";
        c.out.presets.push_back (std::move (r));
    }
    if (made == 0)
        c.out.problems.add (c.file + (title.isNotEmpty() ? ": \"" + title + "\"" : String()) + " - " + (parts == 0 ? "holds no settings (an empty template?)" : "made for " + refused + ", whose sound this instrument can't reproduce"));
    else if (made < parts)
        for (auto& p : c.out.presets) if (&p >= &c.out.presets[c.out.presets.size() - size_t (made)]) p.notes.insert (0, "The other part plays an instrument that can't be reproduced, and is left out");
}

bool nativeState (const uint8_t* d, size_t size, const Context& c, const String& name)
{
    // The plugin's own state, as a host keeps it in a .vstpreset.
    const auto t = juce::ValueTree::readFromData (d, size);
    if (! t.hasType ("P5")) return false;
    Preset p;
    p.folder = PresetStore::user; p.bank = "Imported"; p.name = name; p.source = c.file;
    if (const auto* lent = t["presetData"].getBinaryData(); lent != nullptr && lent->getSize() == 24)
    {
        std::memcpy (p.data.data(), lent->getData(), 24);
        if (t["preset"].toString().isNotEmpty()) p.name = t["preset"].toString();
    }
    else
    {
        const auto* m = t["machine"].getBinaryData();
        if (m == nullptr || m->getSize() != sizeof (p5::Engine::Saved)) { c.out.problems.add (c.file + ": saved without a running instrument, it holds no program"); return true; }
        p5::Engine::Saved s;
        std::memcpy (&s, m->getData(), sizeof s);
        const size_t slot = std::min<size_t> (s.board.ram[0x90], 4) * 8 + (s.board.ram[0x91] & 7);
        std::copy_n (s.board.nvram.begin() + long (slot) * 24, 24, p.data.begin());
    }
    c.out.presets.push_back (std::move (p));
    return true;
}

void readBytes (const uint8_t* d, size_t size, Context c, const String& name);

bool readZip (const uint8_t* d, size_t size, const Context& c)
{
    juce::MemoryInputStream in (d, size, false);
    juce::ZipFile zip (in);
    const int n = zip.getNumEntries();
    if (n == 0) return false;
    if (n > kMaxEntries) { c.out.problems.add (c.file + ": more than " + String (kMaxEntries) + " entries"); return true; }
    size_t total = 0;
    for (int i = 0; i < n; ++i)
    {
        const auto* e = zip.getEntry (i);
        if (e == nullptr || e->filename.endsWithChar ('/') || e->uncompressedSize <= 0) continue;
        const auto path = StringArray::fromTokens (e->filename.replaceCharacter ('\\', '/'), "/", "");
        const auto leaf = path[path.size() - 1];
        if (leaf.startsWithChar ('.') || path[0] == "__MACOSX") continue;
        const auto ext = leaf.fromLastOccurrenceOf (".", false, false).toLowerCase();
        if (leaf.containsChar ('.') && StringArray { "png", "jpg", "jpeg", "gif", "xml", "txt", "md", "pdf", "json", "csv", "wav", "aif", "aiff", "ogg", "flac", "html" }.contains (ext)) continue;
        total += size_t (e->uncompressedSize);
        if (size_t (e->uncompressedSize) > kMaxEntry || total > kMaxFile * 2) { c.out.problems.add (c.file + ": " + leaf + " is too large"); continue; }
        std::unique_ptr<juce::InputStream> s (zip.createStreamForEntry (i));
        juce::MemoryBlock m;
        if (s != nullptr) s->readIntoMemoryBlock (m, juce::pointer_sized_int (e->uncompressedSize));
        if (m.getSize() != size_t (e->uncompressedSize)) { c.out.problems.add (c.file + ": " + leaf + " can't be unpacked (damaged or protected)"); continue; }
        // The products write <product>/<Factory or User>/<bank>/<preset>.
        Context inner = c;
        ++inner.depth;
        inner.file = c.file + "/" + leaf;
        if (path.size() >= 4) inner.product = path[path.size() - 4];
        if (path.size() >= 2) inner.bank = path[path.size() - 2];
        readBytes (static_cast<const uint8_t*> (m.getData()), m.getSize(), inner, leaf);
    }
    return true;
}

// .vstpreset (Steinberg's documented layout): "VST3", version, 32 characters of class ID, offset of the list
// of chunks; the list: "List", count, and for each chunk its ID, offset and size. All little endian.
bool readVstPreset (const uint8_t* d, size_t size, const Context& c, const String& name)
{
    const auto i32 = [d] (size_t at) { return size_t (juce::ByteOrder::littleEndianInt (d + at)); };
    const auto i64 = [d] (size_t at) { return size_t (juce::ByteOrder::littleEndianInt64 (d + at)); };
    if (size < 48 || std::memcmp (d, "VST3", 4) != 0) return false;
    const size_t list = i64 (40);
    if (list > size || size - list < 8 || std::memcmp (d + list, "List", 4) != 0) { c.out.problems.add (c.file + ": damaged .vstpreset file"); return true; }
    const size_t n = std::min<size_t> (i32 (list + 4), 64), before = c.out.presets.size() + size_t (c.out.problems.size());
    for (size_t i = 0; i < n && list + 8 + (i + 1) * 20 <= size; ++i)
    {
        const size_t e = list + 8 + i * 20, from = i64 (e + 4), len = i64 (e + 12);
        if (std::memcmp (d + e, "Comp", 4) != 0 || from > size || len > size - from) continue;
        if (nativeState (d + from, len, c, name)) return true;
        auto inner = c; ++inner.depth;
        readBytes (d + from, len, inner, name);
    }
    if (c.out.presets.size() + size_t (c.out.problems.size()) == before) c.out.problems.add (c.file + ": a VST3 preset of another plugin (" + text (reinterpret_cast<const char*> (d + 8), 32) + "), in a format of its own");
    return true;
}

void readBytes (const uint8_t* d, size_t size, Context c, const String& name)
{
    std::set<std::string> here;
    if (c.seen == nullptr) c.seen = &here;
    const auto clean = name.upToLastOccurrenceOf (".", false, false).isNotEmpty() && c.depth == 0 ? name.upToLastOccurrenceOf (".", false, false) : name;
    if (c.depth > 3) return;
    if (size > 4 && std::memcmp (d, "PK\3\4", 4) == 0)
    {
        const bool locked = size > 8 && (d[6] & 1) != 0;
        if (locked) { c.out.problems.add (c.file + ": encrypted. It is left alone"); return; }
        if (readZip (d, size, c)) return;
    }
    if (readVstPreset (d, size, c, clean)) return;
    if (size == 1024 && c.depth == 0)
    {
        for (int i = 0; i < 40; ++i)
        {
            Preset p; p.folder = PresetStore::user; p.bank = clean; p.name = library::number (i); p.source = c.file;
            std::copy_n (d + i * 24, 24, p.data.begin());
            concertPitch (p);
            c.out.presets.push_back (std::move (p));
        }
        return;
    }
    if (size > 2 && (d[0] == '{' || (d[0] == 0xef && size > 4 && d[3] == '{')))
    {
        String bank; std::vector<Preset> in;
        if (PresetStore::fromJson (String::fromUTF8 (reinterpret_cast<const char*> (d), int (size)), bank, in))
        {
            for (auto& p : in) { p.folder = PresetStore::user; if (p.bank.isEmpty()) p.bank = clean; c.out.presets.push_back (std::move (p)); }
            if (in.empty()) c.out.problems.add (c.file + ": no presets in it");
            return;
        }
    }
    // Archives, alone or inside a host's chunk. A chunk may hold the same one twice.
    constexpr size_t magic = sizeof kMagic - 1;
    std::vector<size_t> starts;
    for (size_t i = 0; i + magic < size; ++i)
    {
        const auto* hit = static_cast<const uint8_t*> (std::memchr (d + i, '2', size - magic - i));
        if (hit == nullptr) break;
        i = size_t (hit - d);
        if (std::memcmp (hit, kMagic, magic) == 0) { starts.push_back (i); i += magic; }
    }
    bool any = false;
    for (size_t k = 0; k < starts.size(); ++k)
    {
        Archive a;
        if (! readArchive (d + starts[k], (k + 1 < starts.size() ? starts[k + 1] : size) - starts[k], a)) continue;
        any = true;
        std::string id = (a.name + "|" + a.bank + "|" + String (a.product)).toStdString();
        for (const auto& [n, v] : a.values) id += String (v, 5).toStdString();
        if (c.seen->insert (id).second) convert (a, c, clean);
    }
    if (any) return;
    const auto ext = name.fromLastOccurrenceOf (".", false, false).toLowerCase();
    c.out.problems.add (c.file + ": " + (ext == "probank" || ext == "prbk" ? "a bank of an early Prophet V, in an undocumented format. Load it in Prophet V 3 or Prophet-5 V and export it from there" : "not a format this instrument can read"));
}

} // namespace

Result readData (const void* data, size_t size, const String& fileName)
{
    Result r;
    r.files = 1;
    readBytes (static_cast<const uint8_t*> (data), size, { r, fileName, {}, {} }, fileName);
    return r;
}

Result read (const juce::Array<juce::File>& chosen, std::function<void (float)> progress, const std::atomic<bool>* cancel)
{
    Result r;
    juce::Array<std::pair<juce::File, String>> files; // with the folder's name as the bank
    for (const auto& f : chosen)
    {
        if (! f.isDirectory()) { files.add ({ f, {} }); continue; }
        for (const auto& x : f.findChildFiles (juce::File::findFiles | juce::File::ignoreHiddenFiles, true))
            if (! x.hasFileExtension ("png;jpg;jpeg;xml;txt;md;pdf;wav;db;db3;ini")) files.add ({ x, x.getParentDirectory().getFileName() });
    }
    for (int i = 0; i < files.size(); ++i)
    {
        if (cancel != nullptr && cancel->load()) { r.problems.add ("Stopped after " + String (i) + " of " + String (files.size()) + " files"); break; }
        if (progress) progress (float (i) / float (files.size()));
        const auto& [f, bank] = files.getReference (i);
        ++r.files;
        juce::MemoryBlock m;
        if (f.getSize() > juce::int64 (kMaxFile)) { r.problems.add (f.getFileName() + ": too large"); continue; }
        if (! f.loadFileAsData (m) || m.getSize() == 0) { r.problems.add (f.getFileName() + ": can't be read"); continue; }
        readBytes (static_cast<const uint8_t*> (m.getData()), m.getSize(), { r, f.getFileName(), {}, bank }, f.getFileName());
    }
    return r;
}

} // namespace importer
