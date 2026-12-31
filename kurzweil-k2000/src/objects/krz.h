// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
// The objects of a Kurzweil K2000, and the .krz file format.
// Port of KurzFiler's krz-core.js, (c) 2001-08 Marc Halbrügge, Sven Thoennissen, (c) 2026 leonardolopezchavira (GPL v3 or later).
// Objects do not change after they are made: an edit makes a new object.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace kv {
using Bytes = std::vector<uint8_t>;
struct Error : std::runtime_error { using std::runtime_error::runtime_error; };

enum Type { Program_ = 36, Keymap_ = 37, Sample_ = 38, Setup_ = 39, SetupK25_ = 41, Studio_ = 44, QABank_ = 111, Song_ = 112, Effect_ = 113 };

int hashType(int hash);
int hashID(int hash);
/** only for the types 32 to 63: programs, keymaps, samples, setups */
constexpr int makeHash(int id, int type) { return ((type << 10) + id) & 0xffff; }
/** the hash of an object of any type of the K2000 with this number; nullopt if the type does not have the number */
std::optional<int> hashFor(int id, int type);
const char* typeName(int hash);

std::string noteName(int note);
/** "C4", "F#3", "Bb2" or a MIDI number; nullopt if it is not a note */
std::optional<int> parseNote(const std::string& text);
/** a name with only the characters that the K2000 can show */
std::string cleanName(const std::string& utf8);

using Links = std::map<int, int>; // old hash -> new hash

class Object;
using ObjectPtr = std::shared_ptr<const Object>;
class Object {
public:
    Object(int h, std::string n) : hash(h), name(std::move(n)) {}
    virtual ~Object() = default;
    int hash;
    std::string name;
    int type() const { return hashType(hash); }
    int id() const { return hashID(hash); }
    /** the bytes after the name */
    virtual Bytes body() const = 0;
    virtual std::shared_ptr<Object> clone() const = 0;
    /** hashes of the objects that this one uses, in order */
    virtual std::vector<int> dependants() const { return {}; }
    /** a copy that uses the new numbers, or nullptr if nothing changes */
    virtual ObjectPtr withLinks(const Links&) const { return nullptr; }
    virtual std::string description() const { return {}; }
    ObjectPtr withName(const std::string& n) const { auto c = clone(); c->name = n; return c; }
    ObjectPtr withHash(int h) const { auto c = clone(); c->hash = h; return c; }
};

/** an object whose data is only bytes: effects, songs, Quick Access banks and unknown types */
class Plain : public Object {
public:
    Plain(int h, std::string n, Bytes d) : Object(h, std::move(n)), data(std::move(d)) {}
    Bytes data;
    Bytes body() const override { return data; }
    std::shared_ptr<Object> clone() const override { return std::make_shared<Plain>(*this); }
};

class Setup : public Plain {
public:
    static constexpr int Head = 8, Zone = 16, Zones = 3, Size = Head + Zone * Zones;
    using Plain::Plain;
    std::shared_ptr<Object> clone() const override { return std::make_shared<Setup>(*this); }
    std::shared_ptr<const Setup> withData(Bytes d) const { auto s = std::make_shared<Setup>(*this); s->data = std::move(d); return s; }
    /** empty, or why this setup must be kept byte for byte */
    std::string problem() const;
    int programID(int zone) const;
    /** the K2000 program of a zone, or 0 if the zone is only for MIDI */
    int ownProgram(int zone) const;
    bool zoneOn(int zone) const;
    std::vector<int> dependants() const override;
    ObjectPtr withLinks(const Links&) const override;
    std::string description() const override;
};

/** a Quick Access bank: ten programs or setups, for the keys 0 to 9 */
class QuickBank : public Plain {
public:
    static constexpr int Entries = 10, Size = 26;
    using Plain::Plain;
    static std::shared_ptr<const QuickBank> make(int hash, const std::string& name);
    std::shared_ptr<Object> clone() const override { return std::make_shared<QuickBank>(*this); }
    /** false: the data has another form, and is kept as it is */
    bool known() const;
    /** the hash of a program or setup, or 0 */
    int entry(int i) const;
    std::shared_ptr<const QuickBank> withEntry(int i, int hash) const;
    std::vector<int> dependants() const override;
    ObjectPtr withLinks(const Links&) const override;
};

struct Segment { int tag; Bytes data; bool operator==(const Segment& o) const { return tag == o.tag && data == o.data; } };
int segmentLength(int tag);

class Program : public Object {
public:
    Program(int h, std::string n, Bytes raw);
    Program(int h, std::string n, std::vector<Segment> s) : Object(h, std::move(n)), segments(std::move(s)) {}
    std::vector<Segment> segments;
    /** empty, or why this program must be kept byte for byte */
    std::string problem;
    Bytes body() const override;
    std::shared_ptr<Object> clone() const override { return std::make_shared<Program>(*this); }
    std::shared_ptr<const Program> withSegments(std::vector<Segment>) const;
    int mode() const;
    int layers() const;
    std::vector<int> keymapIDs() const;
    std::vector<int> dependants() const override;
    ObjectPtr withLinks(const Links&) const override;
    std::string description() const override;
    /** for an older instrument: 2 is the K2000, 3 is the K2500 without KDFX. nullptr if nothing changes */
    std::shared_ptr<const Program> stripped(int target) const;
private:
    std::optional<Bytes> raw_;
    Bytes tail_ = Bytes(2); // the zero word at the end, or data after it that is not known
};
std::shared_ptr<const Program> makeProgram(int hash, const std::string& name, int keymapID, bool stereo);

struct KeymapEntry { int tuning = 0, vol = 0, sid = 0, ss = 0; bool operator==(const KeymapEntry& o) const { return tuning == o.tuning && vol == o.vol && sid == o.sid && ss == o.ss; } };
class Keymap : public Object {
public:
    using Object::Object;
    static std::shared_ptr<Keymap> parse(int hash, const std::string& name, const Bytes& body);
    int sampleID = 0, method = 0, basePitch = 0, centsPerEntry = 100, entriesPerVel = 127, entrySizeField = 0;
    std::vector<std::vector<KeymapEntry>> maps;
    std::array<int, 8> velocity{}; // the map of each velocity level
    std::optional<Bytes> raw;      // the original body, until something changes
    static int methodSize(int method);
    bool perEntrySamples() const { return method & 2; }
    /** { sample number, sound in it from 1 } */
    std::pair<int, int> entrySample(const KeymapEntry& e) const { return { method & 2 ? e.sid : sampleID, method & 1 ? e.ss : 1 }; }
    Bytes body() const override;
    std::shared_ptr<Object> clone() const override { return std::make_shared<Keymap>(*this); }
    std::vector<int> dependants() const override;
    ObjectPtr withLinks(const Links&) const override;
    std::string description() const override;
};

/** 16-bit sound, high byte first. It is part of a store, so that moved ends can go back. */
struct Sound {
    std::shared_ptr<const Bytes> store;
    size_t from = 0, size = 0; // bytes
    explicit operator bool() const { return store != nullptr; }
    const uint8_t* data() const { return store->data() + from; }
    int frames() const { return int(size / 2); }
    int at(int i) const { return int16_t(data()[2 * i] << 8 | data()[2 * i + 1]); }
    static Sound of(Bytes b) { Sound s; s.size = b.size(); s.store = std::make_shared<const Bytes>(std::move(b)); return s; }
};
struct SoundHeader {
    int rootKey = 60, flags = 0x70, volumeAdjust = 0, altVolumeAdjust = 0, maxPitch = 0, offsetToName = 0;
    int32_t start = 0, alt = 0, loop = 0, end = 0; // words
    int envelope = 0, altEnvelope = 0;
    int32_t period = 22675; // ns
    Sound sound; // start to end
    bool needsLoad() const { return flags & 0x40; }
    bool looped() const { return !(flags & 0x80); }
    int64_t frames() const { return int64_t(end) - start + 1; }
    double rate() const { return 1e9 / period; }
    int64_t ramSize() const { return needsLoad() ? frames() * 2 : 0; }
    void setRootKey(int);
};
class Sample : public Object {
public:
    using Object::Object;
    static std::shared_ptr<Sample> parse(int hash, const std::string& name, const Bytes& body, std::vector<std::string>& warnings);
    int baseID = 1, flags = 0, ks1 = 0, copyID = 0, ks2 = 0;
    std::vector<SoundHeader> headers;
    Bytes tail = defaultEnvelopes();
    bool recalcEnvelopes = true;
    static Bytes defaultEnvelopes();
    bool stereo() const { return flags == 1; }
    bool multiRoot() const { return headers.size() > (stereo() ? 2u : 1u); }
    /** the headers that start a mono or stereo sound */
    std::vector<int> soundIndexes() const;
    int64_t ramSize() const;
    /** the body when the sound of each header is at this word address */
    Bytes bodyWith(const std::vector<int64_t>* offsets) const;
    Bytes body() const override { return bodyWith(nullptr); }
    std::shared_ptr<Object> clone() const override { return std::make_shared<Sample>(*this); }
    std::string description() const override;
};

using Objects = std::map<int, ObjectPtr>;
struct KrzFile { Objects objects; std::vector<std::string> warnings; int32_t soundStart = 0; };
/** objectsOnly: leave out the sound. Then the data can be only the first part of the file. */
KrzFile readFile(const uint8_t* data, size_t size, bool objectsOnly = false);
inline KrzFile readFile(const Bytes& b, bool objectsOnly = false) { return readFile(b.data(), b.size(), objectsOnly); }
/** one object in the form that it has in a file; nameMax 0 is no limit */
Bytes serialize(const Object&, int nameMax = 0, const Bytes* body = nullptr);
/** forK2000: leave out what only a K2500 or K2600 knows, and limit names to 16 characters */
Bytes writeFile(const Objects&, bool forK2000 = true);
/** an object of a type from its body */
ObjectPtr makeObject(int hash, const std::string& name, const Bytes& body, std::vector<std::string>& warnings);

enum class Fill { Fill, Append, Merge };
/** puts objects into others, with free numbers, and updates the links. Returns the new hashes. */
std::vector<int> importObjects(Objects& target, Objects incoming, Fill mode = Fill::Fill, int start = 200);
std::vector<int> dependantsRecursive(const Objects&, int hash);
std::vector<int> users(const Objects&, int hash);

inline int jsRound(double v) { double f = std::floor(v + 0.5); return int(f); }
template <class T> std::shared_ptr<const T> as(const ObjectPtr& p) { return std::dynamic_pointer_cast<const T>(p); }
}
