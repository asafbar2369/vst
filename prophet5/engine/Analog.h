// The analog side of a Prophet-5 Rev 3.0: PCB 3's modulation sources, master summers and glide,
// PCB 4's five voices and audio output. Everything runs at one internal rate (176.4-192 kHz).
// Streams carry the circuit's own volts and amperes. Designators in the comments are voice 1's.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Board.h"
#include "Cem3310.h"
#include "Cem3320.h"
#include "Cem3340.h"
#include <cstdint>

namespace p5 {

constexpr int kVoices = 5;

// Small fast generator for the unit's spread, drift and thermal noise.
struct Rng
{
    uint64_t s = 0x9e3779b97f4a7c15ull;
    explicit Rng (uint64_t seed = 1) { s ^= seed * 0xbf58476d1ce4e5b9ull; for (int i = 0; i < 4; ++i) next(); }
    uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
    double uni() { return double (next() >> 11) * 0x1.0p-53; }    // 0..1
    double bi()  { return 2 * uni() - 1; }                        // -1..1
    double gauss() { double a = 0; for (int i = 0; i < 6; ++i) a += bi(); return a * 0.70710678; }
};

// Parts spread of one particular instrument after calibration.
struct UnitSpread
{
    struct VoiceParts { double oscCf[2], oscRr[2], oscScale[2], filtCp, filtScale, filtOffset, envCx[2], ctlBleed, vcaBleed, mixGain[2], resGain; };
    VoiceParts voice[kVoices] {};
    // seed: which unit. amount: 0 all parts nominal, 1 the parts list's tolerances.
    static UnitSpread make (uint32_t seed, double amount);
};

// MM5837 digital noise source (17-bit shift register), averaged over each sample.
struct Mm5837
{
    uint32_t reg = 0x1ffff;
    double   frac = 0, step = 0;
    int      bit = 1;
    void prepare (double rate, double clockHz) { step = clockHz / rate; }
    // fraction of this sample the output spent high
    double tick()
    {
        double left = step, sum = 0;
        while (left > 0)
        {
            const double run = std::min (left, 1 - frac);
            sum += run * bit;
            frac += run;
            left -= run;
            if (frac >= 1 - 1e-12)
            {
                frac = 0;
                const uint32_t n = ((reg >> 13) ^ (reg >> 16)) & 1;
                reg = ((reg << 1) | n) & 0x1ffff;
                if (! reg) reg = 1;
                bit = int ((reg >> 16) & 1);
            }
        }
        return sum / step;
    }
};

struct Voice
{
    Cem3340 osc[2];
    Cem3310 filtEg, ampEg;
    Cem3320 vcf;
    LinOta  filtEnvVca, pmodEnvVca, finalVca;
    Lag     cutoffLag;
    double  cutoffGain = 0, cutoffScale = 0, cutoffOffset = 0;
    double  ctlBleed = 0;
    double  mixGain[2] { 1, 1 };
    double  freq[2] { 100, 100 };
    double  triB = 0, sawB = 0, pulB = 0;
    double  pmod = 0;       // U431A's output, volts
    double  vca = 0;        // final VCA output current, amperes
    double  filtEnv = 0, ampEnv = 0, resGain = 1;
    double  driftNow[2] {}, pin12 = 0;
    double  lastI[2] { 1e9, 1e9 };
    double  volumeTrim = 1;
};

class Analog
{
public:
    void prepare (double internalRate);
    void setUnit (const UnitSpread&);
    void reset();

    // External controls.
    void setPitchWheel (double x)   { pitchWheel = x; controlsDirty = true; }   // -1..1
    void setModWheel (double x)     { modWheel = x; controlsDirty = true; }     // 0..1
    static double a440TunePosition(); // MASTER TUNE where the keyboard is at A = 440 Hz
    void setMasterTune (double x)   { masterTune = x; controlsDirty = true; }   // 0..1
    void setVolume (double x)       { volume = x; controlsDirty = true; }       // 0..1
    void setAmpCvIn (bool connected, double v) { ampCvConnected = connected; ampCv = v; controlsDirty = true; }
    void setFilterCvIn (double v)   { filterCv = v; controlsDirty = true; }
    // A preset's own tuning: a current beside MASTER TUNE's at the same summing node, so that both
    // oscillators move together. 0 for everything but presets that need it; Auto-Tune doesn't see it.
    void setTuneOffset (double cents) { iOffset = cents / 1200 / (100 * K); controlsDirty = true; }
    // How far oscillator B on POLY MOD FREQ A raises the average pitch of A, in cents, worked out from
    // the same circuit. An exponential converter goes up further than it comes down.
    static double polyModRise (double amountCv, bool saw, bool triangle, bool pulse, double pulseWidthCv);
    // Ends a glide at once. The circuit's capacitor goes on for up to seconds after a UNISON program is left.
    void settleGlide()              { glide = glideTarget; }
    void setDriftAmount (double a)  { driftAmount = a; }
    void setNoiseSeed (uint64_t seed);

    // One internal sample. Returns AUDIO OUT (J1) in volts.
    double tick (const AnalogControl& c, bool a440);
    // Only what the firmware's auto-tune can observe: the summers settle and the oscillator routed
    // to the tuning comparator runs.
    void   tickTuning (const AnalogControl& c);

    // Tuning comparator transitions inside the last sample: fraction 0..1 and the new level.
    struct Edge { double at; bool level; };
    Edge edges[4];
    int  edgeCount = 0;

    double oscFrequency (int voice, int which) const { return voices[voice].freq[which]; }
    const Voice& voice (int i) const { return voices[i]; }
    double lfoFrequency() const { return lfoFreq; }
    double glideVolts() const { return glide; }
    double rate() const { return fs; }

    // Bench access used by the tests.
    Voice voices[kVoices];
    double probeMix = 0;

private:
    void updateCv (const AnalogControl& c);
    void updateControls (const AnalogControl& c);
    void commonControls (const AnalogControl& c, bool full);
    void oscFreqs (Voice& v, int index, const AnalogControl& c, double pmod);
    void comparator (const Cem3340& o, double before, double step, double resetAt);

    double fs = 192000, dtS = 1.0 / 192000;
    uint32_t lastRevision = 0;
    uint8_t  lastGates = 0;
    bool   lastTuning = false;
    bool   cvDirty = true, controlsDirty = true;

    double pitchWheel = 0, modWheel = 0, masterTune = a440TunePosition(), volume = 1;
    bool   ampCvConnected = false;
    double ampCv = 0, filterCv = 0;

    // Derived from the CVs.
    double iGlide = 0, lfoFreq = 1, iLfoVca = 0, iModNoiseVca = 0;
    double iPmodEnv = 0, iPmodOsc = 0, iFiltEnv = 0, iMixNoise = 0, iMix[2] {};
    double iRes = 0, iMaster = 0, i2vWheel = 0, iPitch = 0, iOffset = 0;
    double aSaw = 0, aPul = 0, bSaw = 0, bPul = 0, bTri = 0, pSaw = 0, pPul = 0, pTri = 0;
    double lSaw = 0, lSqr = 0, lTri = 0, triScale = 0, triOffset = 0, lfoTriScale = 0, lfoTriOffset = 0;

    // Common circuits.
    double glide = 0, glideTarget = 0, glideK = 0;
    double lfoPhase = 0;
    Mm5837 modNoise, audioNoise;
    Lag    modNoiseLag, pitchLag, sumALag, sumBLag, filtSumLag, noiseHp, a440Lag, shelfLag, outHp;
    double wmod = 0, sumA = 0, sumB = 0, filtSum = 0, pwA = 0, pwBsum = 0;
    void   limitVoices (double (&i)[kVoices]) const;
    double voiceGain = 0, nodeOwn = 0, nodeMix = 0, a440Gain = 0, shelfGain = 0;
    LinOta masterVca;

    // Drift and circuit noise.
    Rng    rng { 1 };
    Cem3320Bank filters;    // calculates voices[].vcf together
    double driftAmount = 1, boardT = 0, filterT = 1, oscDrift[kVoices][2] {};
    int    driftCount = 0;
    double filterNoise = 0, masterNoise = 0;
    UnitSpread unit;
    uint32_t prngState = 1;
};

} // namespace p5
