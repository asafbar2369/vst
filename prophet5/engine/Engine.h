// A whole Prophet-5: the computer and the analog boards locked to one clock, and the band-limited
// step down to the host's sample rate. Nothing here allocates after prepare().
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Analog.h"
#include "Board.h"
#include "Roms.h"
#include <vector>

namespace p5 {

class Engine
{
public:
    Engine();

    void prepare (double hostRate);
    int  latencySamples() const { return latency; }
    double internalRate() const { return rate; }

    void loadRoms (const RomSet&);
    bool ready() const { return board.hasRom(); }

    void setUnit (uint32_t seed, double spread);

    // Power on and let the original firmware initialize and run its Auto-Tune. With `fast` this
    // happens at once (the same code and cycle counts, without producing audio); otherwise the
    // instrument boots in real time as it is played. Returns false if the firmware didn't finish.
    bool powerOn (bool fast);
    bool tuning() const { return board.control().tuning; }

    void process (float* out, int n);

    // MIDI and panel, applied at the current sample.
    void keyOn (int midiNote, int velocity);
    void keyOff (int midiNote);
    void allKeysUp();
    // Presses BANK SELECT and the PROGRAM SELECT switches as a player would.
    void selectProgram (int program0to39);
    // Recalls a preset that isn't in the program memory, through the same firmware routine and without
    // writing to the memory. It stays until another program is chosen, here or on the panel.
    void selectLibrary (int id, const Board::Program&);
    int  library() const { return libraryId; }          // the id, or -1: one of the 40 slots
    void resumeLibrary (int id, const Board::Program&); // after restore(): the edit buffer is already there
    // Recalls `data` in place of the present slot's program, once: the slot stays selected, and choosing it
    // again brings back what the memory holds.
    void recallInstead (const Board::Program& data);
    void pressSwitch (int sw, bool down);               // a hand on the panel
    int  currentProgram() const { return std::min<int> (board.ram()[0x90], 4) * 8 + (board.ram()[0x91] & 7); }

    struct Saved { Board::State board; double glide = 0; };
    Saved save();
    void  restore (const Saved&);

    Board  board;
    Analog analog;

    // Cassette interface.
    void startCassetteRecord (float* buffer, size_t capacity) { cassRec = buffer; cassRecCap = capacity; cassRecLen = 0; }
    size_t cassetteRecorded() const { return cassRecLen; }
    void playCassette (const float* data, size_t n, double sampleRate) { cassPlay = data; cassPlayLen = n; cassPlayPos = 0; cassPlayStep = sampleRate / rate; cassLevel = false; }
    bool cassettePlaying() const { return cassPlay != nullptr; }

private:
    void tuneTick();
    double tick();
    void stepScript();
    void beginScript();
    void addPress (int sw);
    bool lendOnce = false;
    void leaveLibrary() { libraryId = -1; lendOnce = false; board.endLoan(); board.protectMemory (false); }

    double rate = 192000, host = 48000, perSample = 0;
    double cycle = 0;      // CPU clock position of the current internal sample
    int    factor = 4, latency = 0;
    std::vector<float> fir, hist;
    size_t histPos = 0;
    int    heldCount[kKeys] {};

    // Pending switch presses.
    struct Press { int sw; bool down; double seconds; };
    Press script[24];
    int   scriptLen = 0, scriptPos = 0;
    double scriptLeft = 0;
    int   libraryId = -1;

    float* cassRec = nullptr; size_t cassRecCap = 0, cassRecLen = 0;
    const float* cassPlay = nullptr; size_t cassPlayLen = 0; double cassPlayPos = 0, cassPlayStep = 0;
    bool  cassLevel = false;
};

// AUDIO OUT volts at 0 dBFS. With every control at 10 the instrument reaches 9.5 V, so nothing is ever
// clipped or limited here, at any setting, and no processing is needed for that.
constexpr double kVoltsFullScale = 10;
constexpr int kLowestNote = 36;          // the lowest key, C0 on the schematic, as MIDI C2

} // namespace p5
