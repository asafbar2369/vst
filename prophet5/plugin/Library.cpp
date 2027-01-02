// SPDX-License-Identifier: AGPL-3.0-only
#include "Library.h"

// The names come from the reference list presets/factory_name_reference.json. Sequential's patch sheets
// themselves were not available here, so no slot is marked as confirmed against them. What could be checked
// is the program memory's contents against the name, and against recordings of a real instrument playing
// the programs of the same names (docs/PRESETS.md).
using C = library::FactoryInfo;
const library::FactoryInfo library::kFactory[library::kSlots] = {
    { "Brass", "Brass", C::reference, "" },
    { "Low Strings", "Strings", C::agrees, "two detuned pulse waves with pulse width modulation, 21 semitones below 3-4" },
    { "Muted Clav.", "Keys", C::agrees, "narrow pulse waves, no sustain" },
    { "Percussive Electric Piano", "Keys", C::agrees, "matches a recording of the real instrument" },
    { "Flutes", "Organs", C::agrees, "matches a recording of the real instrument" },
    { "Harpsichord", "Keys", C::agrees, "narrow pulse waves, no sustain. Its duplicate 5-8 has oscillator A three semitones lower, an octave under B" },
    { "Sync I", "Leads", C::agrees, "oscillator sync, swept by the filter envelope" },
    { "Percussive Organ", "Organs", C::reference, "" },
    { "Unison Glide With Resonance", "Leads", C::agrees, "unison, glide 6, resonance 6.5" },
    { "Harmonium", "Organs", C::reference, "" },
    { "Organ With Resonance", "Organs", C::agrees, "sustained, resonance 7" },
    { "Toy Piano", "Keys", C::agrees, "matches a recording of the real instrument" },
    { "Trumpet/Flute", "Brass", C::agrees, "matches a recording of the real instrument" },
    { "Filter Mod", "Effects and Atmospheres", C::agrees, "Poly-Mod on the filter" },
    { "Reed Organ", "Organs", C::reference, "" },
    { "Brass In Fifths", "Brass", C::differs, "the oscillators stand 6 semitones apart in the program memory supplied with this instrument; a recording of the real instrument has a fifth, 7. FREQUENCY B two steps (one semitone) higher makes it one" },
    { "Pipe Organ Flutes", "Organs", C::agrees, "matches a recording of the real instrument" },
    { "Sync II", "Leads", C::agrees, "oscillator sync, and matches a recording of the real instrument" },
    { "Electric Piano", "Keys", C::agrees, "matches a recording of the real instrument" },
    { "High Strings", "Strings", C::agrees, "two detuned pulse waves with pulse width modulation, 21 semitones above 1-2" },
    { "Octave Sawteeth", "Poly Synths", C::agrees, "two sawtooth waves exactly an octave apart" },
    { "Release-Repeat", "Effects and Atmospheres", C::reference, "" },
    { "Delayed Harmonic", "Effects and Atmospheres", C::reference, "" },
    { "Echo-Repeat", "Effects and Atmospheres", C::reference, "" },
    { "Pulse-Width Mod", "Pads", C::agrees, "oscillator B as a slow modulator of A's pulse width" },
    { "Slow Sync Sweep", "Effects and Atmospheres", C::agrees, "oscillator sync, swept by a slow filter envelope" },
    { "Fourths With Resonance", "Poly Synths", C::differs, "resonance 7, but the oscillators stand 3 semitones apart in the program memory supplied with this instrument; a recording of the real instrument has a fourth, 5. FREQUENCY A two semitones higher makes it one" },
    { "Sweeping Harmonics", "Effects and Atmospheres", C::reference, "" },
    { "Slow Sync", "Effects and Atmospheres", C::agrees, "oscillator sync with a slow attack" },
    { "Random Arpeggiator", "Plucks and Sequences", C::agrees, "a low-frequency oscillator B steps the filter" },
    { "Sawtooth Arpeggiator", "Plucks and Sequences", C::agrees, "a low-frequency sawtooth on oscillator B moves the filter" },
    { "Clangorous Bells", "Percussion", C::agrees, "oscillator B modulates A's frequency at full depth, no sustain" },
    { "Alien", "Effects and Atmospheres", C::reference, "" },
    { "Noise Sweep", "Effects and Atmospheres", C::agrees, "the only program with noise, its filter swept slowly" },
    { "Descending Bells", "Percussion", C::agrees, "oscillator B modulates A's frequency, with the envelope" },
    { "Descending Pulse Wave Mod", "Effects and Atmospheres", C::agrees, "a low-frequency pulse wave and the envelope move a pulse wave's pitch" },
    { "Helicopter", "Effects and Atmospheres", C::reference, "" },
    { "Resonance Bells", "Percussion", C::agrees, "nothing but the filter's own resonance, modulated by oscillator B" },
    { "Dupe Prog 11", "Brass", C::agrees, "sounds like 1-1: only the pulse widths differ, and no pulse wave is on" },
    { "Dupe Prog 16", "Keys", C::agrees, "as 1-6, but oscillator A is set to 4.0 instead of 4.5" },
};
