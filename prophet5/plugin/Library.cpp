// SPDX-License-Identifier: AGPL-3.0-only
#include "Library.h"

// The names are those of the program map in Sequential's Owner's Manual (CM1000D, 2/82, section 8), all 40 compared.
// What the program memory holds was compared with the patch diagrams there: 857 knobs agree within 0.35 of a mark and
// all 836 switches, which is as far as the eye reads. The pitches in words on the sheets, and recordings of a real
// instrument, tell where the reading went wrong (docs/PRESETS.md).
using C = library::FactoryInfo;
const library::FactoryInfo library::kFactory[library::kSlots] = {
    { "Brass", "Brass", C::agrees, "as on its patch sheet. Oscillator B is off; the sheet has it an octave above A, stored are 9 semitones" },
    { "Low Strings", "Strings", C::agrees, "two detuned pulse waves with pulse width modulation, 21 semitones below 3-4" },
    { "Muted Clav.", "Keys", C::agrees, "as on its patch sheet, except DECAY of the amplifier: 5 here, 0 there. That would be a click, and the real instrument holds its notes" },
    { "Percussive Electric Piano", "Keys", C::agrees, "matches a recording of the real instrument. Its patch sheet has the synced oscillator A 5 semitones lower, which fits the recording slightly less" },
    { "Flutes", "Organs", C::agrees, "matches a recording of the real instrument" },
    { "Harpsichord", "Keys", C::differs, "its patch sheet has oscillator B an octave above A, stored are 9 semitones" },
    { "Sync I", "Leads", C::agrees, "oscillator sync, swept by the filter envelope" },
    { "Percussive Organ", "Organs", C::differs, "its patch sheet has oscillator A two octaves and a fifth above B, stored are 27 semitones. The recording of a real instrument fits the sheet" },
    { "Unison Glide With Resonance", "Leads", C::differs, "its patch sheet has oscillator A an octave above B, stored are 9 semitones" },
    { "Harmonium", "Organs", C::differs, "its patch sheet has both oscillators at the same pitch, slightly detuned; stored is A three semitones higher" },
    { "Organ With Resonance", "Organs", C::agrees, "sustained, resonance 7" },
    { "Toy Piano", "Keys", C::agrees, "matches a recording of the real instrument" },
    { "Trumpet/Flute", "Brass", C::agrees, "matches a recording of the real instrument" },
    { "Filter Mod", "Effects and Atmospheres", C::agrees, "Poly-Mod on the filter" },
    { "Reed Organ", "Organs", C::differs, "its patch sheet has the synced oscillator A an octave and a third up, stored is one semitone less" },
    { "Brass In Fifths", "Brass", C::differs, "its patch sheet and a recording of a real instrument have a fifth, 7 semitones, between the oscillators; stored are 6" },
    { "Pipe Organ Flutes", "Organs", C::agrees, "matches a recording of the real instrument" },
    { "Sync II", "Leads", C::agrees, "matches a recording of the real instrument. Its patch sheet gives both oscillators the same pitch in words, but draws A higher, and the recording bears that out" },
    { "Electric Piano", "Keys", C::agrees, "matches a recording of the real instrument" },
    { "High Strings", "Strings", C::agrees, "two detuned pulse waves with pulse width modulation, 21 semitones above 1-2" },
    { "Octave Sawteeth", "Poly Synths", C::agrees, "two sawtooth waves exactly an octave apart" },
    { "Release-Repeat", "Effects and Atmospheres", C::agrees, "as on its patch sheet" },
    { "Delayed Harmonic", "Effects and Atmospheres", C::differs, "its patch sheet has oscillator A three octaves above B, stored are 33 semitones" },
    { "Echo-Repeat", "Effects and Atmospheres", C::agrees, "as on its patch sheet" },
    { "Pulse-Width Mod", "Pads", C::agrees, "oscillator B as a slow modulator of A's pulse width" },
    { "Slow Sync Sweep", "Effects and Atmospheres", C::agrees, "oscillator sync, swept by a slow filter envelope" },
    { "Fourths With Resonance", "Poly Synths", C::differs, "its patch sheet and a recording of a real instrument have a fourth, 5 semitones, between the oscillators; stored are 3" },
    { "Sweeping Harmonics", "Effects and Atmospheres", C::agrees, "as on its patch sheet" },
    { "Slow Sync", "Effects and Atmospheres", C::differs, "its patch sheet has the synced oscillator A three semitones lower" },
    { "Random Arpeggiator", "Plucks and Sequences", C::agrees, "a low-frequency oscillator B steps the filter" },
    { "Sawtooth Arpeggiator", "Plucks and Sequences", C::agrees, "a low-frequency sawtooth on oscillator B moves the filter" },
    { "Clangorous Bells", "Percussion", C::differs, "its patch sheet has the oscillators 7 semitones apart, stored are 3" },
    { "Alien", "Effects and Atmospheres", C::agrees, "as on its patch sheet" },
    { "Noise Sweep", "Effects and Atmospheres", C::agrees, "the only program with noise, its filter swept slowly" },
    { "Descending Bells", "Percussion", C::differs, "its patch sheet has both oscillators at the same pitch, stored is B three semitones higher" },
    { "Descending Pulse Wave Mod", "Effects and Atmospheres", C::agrees, "a low-frequency pulse wave and the envelope move a pulse wave's pitch" },
    { "Helicopter", "Effects and Atmospheres", C::differs, "its patch sheet has oscillator B on a low E, stored is the A above it" },
    { "Resonance Bells", "Percussion", C::agrees, "nothing but the filter's own resonance, modulated by oscillator B" },
    { "Dupe Prog 11", "Brass", C::agrees, "the duplicate of 1-1" },
    { "Dupe Prog 16", "Keys", C::agrees, "the duplicate of 1-6, with the right octave between the oscillators" },
};
