// GUI-independent control layer. One message-side object owns the program library, the edit buffers, ROMs and imports, and feeds the
// audio-side Synth through a lock-free link. Any user interface, or none, can sit on top of it.
#pragma once
#include "Engine.h"
#include "Roms.h"
#include "WaveScan.h"
#include "SysEx.h"
#include <atomic>
#include <deque>
#include <mutex>
#include <optional>
#include <set>
namespace ws {
struct Payload { virtual ~Payload() = default; };
template <class T> struct PayloadOf : Payload { T v; explicit PayloadOf(T x) : v(std::move(x)) {} };

template <class T, int N> class Ring {                       // single producer, single consumer
public:
    bool push(const T& x) { const auto w = wr.load(std::memory_order_relaxed), n = (w + 1) % N; if (n == rd.load(std::memory_order_acquire)) return false; buf[size_t(w)] = x; wr.store(n, std::memory_order_release); return true; }
    bool pop(T& x) { const auto r = rd.load(std::memory_order_relaxed); if (r == wr.load(std::memory_order_acquire)) return false; x = buf[size_t(r)]; rd.store((r + 1) % N, std::memory_order_release); return true; }
    bool full() const { return (wr.load(std::memory_order_relaxed) + 1) % N == rd.load(std::memory_order_acquire); }
private:
    std::array<T, size_t(N)> buf{}; std::atomic<int> wr{ 0 }, rd{ 0 };
};
struct Command { enum Op : uint8_t { SetLibrary, SetWaves, SetEffects, Perf, Patch, WsBlock, SetGlobals, Select, Mute, SoloPart, SoloStep, Calibrate, Midi, AllOff } op = AllOff; int a = 0, b = 0, c = 0; Payload* p = nullptr; };

class Link {
public:
    ~Link();
    // control side
    void send(Command); void collect();
    // audio side: call at the start of each block
    void apply(Synth&);
    // The settings last sent. The caller may override some of them (host automation) before Engine::setGlobals.
    const Globals& globals() const { return base; }
    void publish(const Synth&);                              // end of block: state for displays
    std::atomic<int> voices{ 0 }, bank{ 0 }, number{ 0 }, seqStep{ -1 }, selects{ 0 }; std::atomic<float> mixX{ 0 }, mixY{ 0 }, bend{ 0 }, wheel{ 0 }; std::array<std::atomic<uint32_t>, 4> keys{};
private:
    Ring<Command, 1024> in; Ring<Payload*, 2048> out; std::deque<Command> waiting;
    void retire(Payload*);
    Globals base; int lastPc = 0; Payload* lib = nullptr; Payload* waves = nullptr; Payload* effects = nullptr;         // owned while the engine uses them
};

enum class ItemKind : uint8_t { Performance, Patch, WaveSequence, Wave };
struct ItemId { ItemKind kind; int bank, num; auto operator<=>(const ItemId&) const = default; };
struct Item { ItemId id; std::string name, category; bool favourite = false; };
struct Dependency { ItemId id; std::string name; bool available = true; std::string problem; };

class Control {
public:
    Control();
    Link link;
    // ---- programs
    Library& library() { return *lib; }
    void selectPerformance(int bank, int num); int bank() const { return curBank; } int number() const { return curNum; }
    const uint8_t* performance() const { return perf.data(); } const uint8_t* patch() const { return patchBuf.data(); } int patchBank() const { return pBank; } int patchNumber() const { return pNum; }
    void openPatch(int bank, int num);                       // loads the patch edit buffer
    void setPerformanceName(const std::string&); void setPatchName(const std::string&);
    void setPartField(int part, int field, int value); void setPart(int part, int bank, int patch); void setPartModes(int part, int play, int voice, int prio);
    FxConfig effects() const; void setEffects(const FxConfig&);
    void setPatchField(int field, int value); void setWaveField(int wave, int field, int value); void setWaveNumber(int wave, int number); void setWaveBank(int wave, int bank);
    Sequence sequence(int bank, int num) const; bool setSequence(int bank, int num, const Sequence&);   // immediate, as on the instrument
    void setMultisetByte(int offset, uint8_t v); void setScaleByte(int offset, uint8_t v);
    bool performanceEdited() const { return perfDirty; } bool patchEdited() const { return patchDirty; }
    void compare(bool on); bool comparing() const { return cmp; }
    bool writePerformance(int bank, int num); bool writePatch(int bank, int num); void revert();
    // ---- global
    Globals globals; void globalsChanged(); Calibration calibration; void calibrationChanged();
    bool protectInternal = false, protectCard = false; bool writable(int bank) const;
    // ---- data exchange
    SysexReport importSysex(std::span<const uint8_t>, int targetBank = -1); std::vector<FileReport> importLibrary(std::vector<NamedData>); int importRomBanks(bool onlyMissing); std::vector<uint8_t> exportBank(int bank) const;   // ROM banks: from the verified SR firmware
    bool parameterChange(int number, const std::string& value);   // functions 41h to 43h
    bool handleIncomingSysex(std::span<const uint8_t> msg, std::vector<uint8_t>& reply);   // live MIDI
    RomManager roms; std::string startChipEffects();                          // the original effects from the SR firmware, if it is loaded; empty, or why not
    bool chipEffects = false; WaveScan loadExpansion();                                             // the expansion waves of the EX, if their four ROMs are loaded and pass every check
    void loadWaveMap(const std::string& csv, std::vector<std::string>& errors); void setWaveSet(std::shared_ptr<const WaveSet>); std::shared_ptr<const WaveSet> waveSet() const { return waves; }   // what was loaded; never the stand-ins
    void setSubstitutes(bool on); bool substitutes() const { return standIns; }   // on: waves that are not loaded are replaced by stand-ins (Substitutes.h). Off, the strict mode: they stay silent
    int missingWaves() const;                                // waves that the performance in use needs and that are not loaded
    void installDemos();                                     // demonstration performances in RAM1, if that bank is empty
    std::map<int, std::string> waveNames; std::string nameOfWave(int number) const;
    // ---- library services
    std::vector<Item> list(ItemKind, int bank = -1) const; std::vector<Item> search(const std::string& text, std::optional<ItemKind> = {}, bool favouritesOnly = false, const std::string& category = {}) const;
    void setFavourite(ItemId, bool); void setCategory(ItemId, const std::string&); std::set<std::string> categories() const;
    std::vector<Dependency> dependencies(ItemId) const;      // recursive, each item once
    std::vector<std::vector<ItemId>> duplicates(ItemKind) const;   // same data, names ignored
    std::string manifestJson() const;                        // what the library holds now; produced from imported data only
    std::vector<uint8_t> save() const; bool load(std::span<const uint8_t>);
    void poll();                                             // housekeeping; call from a timer
    mutable std::recursive_mutex lock;                       // control side only; the audio thread never takes it
private:
    void sendPerf(); void sendPatch(); void sendLibrary(); void touchPatch();
    std::unique_ptr<Library> lib; std::array<uint8_t, kPerfSize> perf{}; std::array<uint8_t, kPatchSize> patchBuf{}; int pcPart = 0, pcWave = 0, pcPoint = 0; int curBank = 0, curNum = 0, pBank = 0, pNum = 0; bool perfDirty = false, patchDirty = false, cmp = false; int seenSelects = 0;
    bool standIns = false; void sendWaves(); void followPatch(); std::shared_ptr<const WaveSet> waves; std::set<ItemId> favourites; std::map<ItemId, std::string> category;
};
}
