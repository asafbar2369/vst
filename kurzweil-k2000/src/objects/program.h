// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
// Names, ranges and display values of the settings in a K2000 program, and functions to read, change and create programs.
// Port of KurzFiler's k2-program.js (GPL v3 or later). Byte numbers count from the segment tag, so byte 1 is data[0].
// A value or byte that this code does not know is kept as it is.
#pragma once
#include "krz.h"

namespace kv::prog {
using Ptr = std::shared_ptr<const Program>;
enum Seg { PGM = 8, LYR = 9, FX = 15, ASR1 = 16, ASR2 = 17, LFO1 = 20, LFO2 = 21, FUN1 = 24, FUN2 = 25, FUN3 = 26, FUN4 = 27, ENVCTL = 32, AMPENV = 33, ENV2 = 34, ENV3 = 35, CAL = 64, F1 = 80, F2, F3, F4 };
constexpr int Global = -1; // the "layer" of the settings that belong to the whole program
constexpr int MaxLayers = 32;

/** the display values of a kind of number */
struct Scale {
    std::string unit; int dec = 0, min = 0, max = 0; std::vector<int> values, skip;
    std::optional<double> num(int raw) const;
    std::string text(int raw) const;
    std::optional<int> parse(const std::string& text, int lo, int hi) const;
};
const Scale& scale(const std::string& name);

enum class Kind { Num, List, Flag, Source, Note, Freq, Start, Keymap, Effect, Pan };
/** which control sources a field offers: Fun adds constants, Global leaves out those of a layer */
enum class Scope { Layer, Fun, Global };
struct Field {
    std::string id, label; int tag = 0, byte = 0; Kind kind = Kind::Num; int min = 0, max = 255;
    std::string scale, when, hint; std::vector<std::string> options; // an empty option is a value that is not known
    Scope scope = Scope::Layer; int shift = 0, bits = 8, on = 1, offset = 0, shiftWith = 0; bool isSigned = false, reverse = false, word = false;
    std::string text(int v) const;
    std::optional<int> parse(const std::string&) const;
};
using Fields = std::vector<Field>;

std::string sourceName(int v);
bool sourceAllowed(Scope, int v);
struct SourceGroup { std::string name; std::vector<int> sources; };
const std::vector<SourceGroup>& sourceGroups();

/** the built-in objects of the K2000, by number (effects: by the stored byte); empty if there is none */
std::string romKeymapName(int id);
std::string romEffectName(int stored);
const std::map<int, std::string>& romKeymaps();
const std::map<int, std::string>& romEffects();
constexpr int effectHash(int stored) { return (Effect_ << 8) + stored; }
inline int effectID(int stored) { return hashID(effectHash(stored)); }

struct Group { std::string id; Fields fields; };
const std::vector<Group>& programGroups(); // common, effect, fxmodA, fxmodB
const std::vector<Group>& layerGroups();   // range, playing, enable, pedals, vtrig, keymap, pitch, crossfade
const Fields& group(const char* id);
/** a field of the groups above, such as "keymap" and "transpose" */
const Field& field(const char* group, const char* id);
const Field& algorithmField();
const Field& ampModeField();
const std::vector<Group>& envctlGroups(); // attack, decay, release
struct Envelope { struct Point { std::string name; std::optional<Field> level; Field time; }; std::vector<Point> points; Field loop, count; };
const Envelope& envelope(int tag);
struct Modulator { std::string name; int tag; bool shared; Fields fields; };
const std::vector<Modulator>& modulators(bool global);

struct Function { int code; std::string name; std::vector<std::string> pages; };
const Function* function(int code);
std::string functionName(int code);
std::string pageName(const std::string& page);
Fields inputFields(int block, const std::string& page);
Fields outputFields(int block);
/** first block -> the functions that can start there */
const std::map<int, std::vector<int>>& algorithm(int number);
/** algorithms whose F3 and F4 have their own output */
bool doubleOutput(int algorithm);
inline bool usesKeymap(int algorithm) { return algorithm < 26 || algorithm > 31; }
/** a wire of an algorithm: from and to are 0 for the pitch block, 1 to 4 for F1 to F4. Ports: 't', 'm', 'b'. Route: '>' straight, '^' over, '_' under */
struct Wire { int from; char fromPort, route; int to; char toPort; };
std::vector<Wire> wiring(int algorithm);

/** empty, or why the program cannot be edited */
std::string whyNotEditable(const Program&);
Bytes segData(const Program&, int layer, int tag);
bool hasSeg(const Program&, int layer, int tag);
int get(const Program&, int layer, const Field&);
std::pair<int, int> limits(const Program&, int layer, const Field&);
/** the program with one field changed; the same program if nothing changes */
Ptr set(const Ptr&, int layer, const Field&, int value);

struct Block { int block, width, code; std::vector<int> choices; struct Page { int block; std::string page; }; std::vector<Page> pages; };
std::vector<Block> blocks(const Program&, int layer);
Ptr setFunction(const Ptr&, int layer, int block, int code);
Ptr setAlgorithm(const Ptr&, int layer, int algorithm);

Ptr newProgram(int id, const std::string& name);
Ptr addLayer(const Ptr&);
Ptr duplicateLayer(const Ptr&, int);
Ptr deleteLayer(const Ptr&, int);
Ptr moveLayer(const Ptr&, int from, int to);
/** a program with only this layer. Shared modulators become its own. */
Ptr takeLayer(const Ptr&, int);
/** adds the layer of a program from takeLayer */
Ptr putLayer(const Ptr&, const Ptr& one);
}
