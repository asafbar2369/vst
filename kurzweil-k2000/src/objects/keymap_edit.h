// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
// The key ranges, velocity ranges, tuning, volume and samples of a keymap. Port of KurzFiler's k2-keymap.js and a part of k2-objects.js (GPL v3 or later).
// Keys are numbered from 0 to 127 as in a keymap: key 0 is C0 (MIDI note 12). The tuning is in cents from the pitch that
// the key would give the sample. One step of the volume is 0.5 dB.
#pragma once
#include "krz.h"

namespace kv::keymap {
using Ptr = std::shared_ptr<const Keymap>;
constexpr int Keys = 128, Levels = 8, FirstNote = 12, Silence = 168;
constexpr int TuningMin = -12049, TuningMax = 6050, VolumeMin = -127, VolumeMax = 127;
using KeyList = std::vector<KeymapEntry>;               // one entry for each key
struct Range { int lo, hi; KeyList keys; };             // velocity levels, soft to loud
struct KeyZone { int lo, hi; KeymapEntry entry; };      // neighbour keys that are the same

struct Root { int ss, root; std::string name; };        // a sound of a sample, and its root key as a MIDI note
struct SampleInfo { std::string name; std::vector<Root> roots; std::shared_ptr<const Sample> object; };
/** what is known about a sample, also of the built-in ones */
std::optional<SampleInfo> sampleInfo(const Objects&, int id);
const std::map<int, std::string>& romSamples();

inline int noteOf(int key) { return key + FirstNote; }
inline std::string keyName(int key) { return noteName(noteOf(key)); }
std::optional<int> parseKey(const std::string&);
/** the two parts of a tuning, as the K2000 shows them */
int coarse(int tuning);
inline int fine(int tuning) { return tuning - 100 * coarse(tuning); }

std::string whyNotEditable(const Keymap&);
/** what the keymap has for each velocity level and key, whatever its form is */
std::array<KeyList, 8> entries(const Keymap&);
/** the short form, which leaves out the parts that no entry uses. The K2000 does the same when it stores one. */
void pack(Keymap&);
std::vector<Range> ranges(const Keymap&);
std::vector<KeyZone> zones(const KeyList&);
KeyZone zoneAt(const KeyList&, int key);

Ptr build(const Keymap&, const std::vector<Range>&);
Ptr withKeys(const Ptr&, int range, const KeyList&);
template <class Fn> Ptr change(const Ptr& k, int range, int lo, int hi, Fn fn) {
    auto keys = ranges(*k).at(size_t(range)).keys;
    for (int i = lo; i <= hi; ++i) {
        auto& e = keys[size_t(i)]; fn(e, i);
        e.tuning = std::max(int(TuningMin), std::min(int(TuningMax), e.tuning)); e.vol = std::max(int(VolumeMin), std::min(int(VolumeMax), e.vol));
    }
    return withKeys(k, range, keys);
}
/** sets the value of the first key; the other keys change by the same amount */
Ptr shiftTuning(const Ptr&, int range, int lo, int hi, int value);
Ptr shiftVolume(const Ptr&, int range, int lo, int hi, int value);
Ptr assign(const Ptr&, int range, int lo, int hi, int sid, int ss);
Ptr removeSample(const Ptr&, int sid);
/** gives each key the sound whose root key is nearest */
Ptr spread(const Ptr&, int range, int lo, int hi, int sid, const std::vector<Root>&);
/** key lo then plays the sample at its recorded pitch */
Ptr originalPitch(const Ptr&, int range, int lo, int hi, int root);
/** moves the ends of a key range; the neighbours fill the keys that it leaves */
Ptr resize(const Ptr&, int range, int lo, int hi, int newLo, int newHi);
Ptr addVelocity(const Ptr&, int range);
Ptr deleteVelocity(const Ptr&, int range);
Ptr setCrossover(const Ptr&, int range, int level);
Ptr newKeymap(int id, const std::string& name);
}
