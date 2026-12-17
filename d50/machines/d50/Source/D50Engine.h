#pragma once
// The D-50 sound engine: the LA synthesis of PicoFaceD5 (third_party/picofaced5, GPL-3.0-or-later),
// a native D-50 engine written from a disassembly of the D-50's own firmware, run at the LA32's
// 32 kHz and driven directly by the 448-byte D-50 temporary area (MIDI Implementation *4-3..*4-6).
//
// This class is the adapter between that engine and the plug-in: patch bytes in, MIDI in, the
// output stage (OutputStage.h) out to the host rate. Key mode routing by MIDI channel, the hold
// pedal per Hold Mode and the user's own replacement waves live here; everything that shapes
// the sound lives in the engine. See machines/d50/ENGINE.md for what is firmware-exact, what is
// calibrated, and what is still open.
//
// Plain C++ (no JUCE). Not thread-safe: call everything from the audio thread.

#include <cstdint>
#include <memory>

#include "PcmSpace.h"
#include "UserWaves.h"

namespace dc
{
// D-50 Patch Factor "Key Mode" (patch block offset 18).
struct KeyMode
{
    enum Kind { Whole, Dual, Split, Separate } kind = Whole;
    bool soloUpper = false, soloLower = false;
    static KeyMode decode (int value) noexcept;
};

class D50Engine
{
public:
    static constexpr int kMaxVoices = 16;   // D-50 polyphony: 16 in WHOLE, 8 + 8 otherwise
    static constexpr double kChipRate = 32000.0;

    D50Engine();
    ~D50Engine();

    void prepare (double sampleRate, int maxBlock);
    // The decoded PCM ROM (may be null: PCM partials are then silent - nothing replaces Roland's
    // material). Must outlive the engine or be replaced before it is freed.
    void setPcm (const PcmSpace* pcm) noexcept;
    // Waves the user loaded from their own files, each replacing one PCM number (may be null).
    void setUserWaves (const UserWaveSet* s) noexcept;
    void reset() noexcept;   // silence everything, effects included

    void noteOn (int note, float velocity, int midiChannel = 1) noexcept;
    void noteOff (int note, int midiChannel = 1) noexcept;
    void setBasicReceiveChannel (int channel) noexcept { basicChannel = channel; }
    // SEPARATE: the Upper tone's channel when the patch's Separate Rx channel (factor 38) is OFF
    // (MIDI function "Receive Channel in Mono Mode", D-50 Advanced p.53).
    void setSeparateReceiveChannel (int channel) noexcept { separateChannel = channel; }
    void setSustain (bool down) noexcept;
    void allNotesOff() noexcept;  // release
    void allSoundOff() noexcept;  // immediate
    void setPitchBend (float minus1to1) noexcept;
    void setModWheel (float zeroTo1) noexcept;
    void setAftertouch (float zeroTo1) noexcept;
    void setPortamento (bool on) noexcept;   // CC65, overrides the patch's switch
    void resetPortamento() noexcept;         // back to the patch's own switch

    // The 448-byte temporary area. Cheap when nothing changed; a change re-maps the patch without
    // interrupting sounding notes (no LFO restart, no delay line cleared unless the reverb type changed).
    void setPatch (const uint8_t* raw448) noexcept;

    // Adds a stereo render of n host-rate samples to L/R.
    void render (float* L, float* R, int n) noexcept;

    int activeVoiceCount() const noexcept;
    int activeToneCount (bool upper) const noexcept;
    KeyMode keyMode() const noexcept { return mode; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    KeyMode mode;
    int basicChannel = 1;
    int separateChannel = 2;
};
} // namespace dc
