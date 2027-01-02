# Presets

141 presets are built in: FACTORY (the 40 programs of the program memory), VINTAGE 70s-80s (100), and INIT, which has its
own button. Your own are in USER.

## Pitch

**Corrected pitch** is on by default, for every preset and for every project, also those saved with 1.2.0. Each key plays its note on a
piano in equal temperament: MIDI 69 is A = 440 Hz, MIDI 60 (C5 in FL Studio) is C = 261.63 Hz.
**Original tuning** plays the memory exactly as stored; it is only ever switched on by hand (*PITCH* at the bottom, or the menu).

The stored data is never changed. When a program is recalled, a copy is moved:

1. **The root** is read from the program, not from the loudest partial: the lowest oscillator that is heard and follows the keyboard. An oscillator A synced to B has the pitch of B.
2. Both oscillators move by the same whole semitones, the shortest way that makes the root a C. Octaves, intervals, FINE and vibrato stay.
3. With the filter's KEYBOARD switch on, CUTOFF moves along, one step per semitone. The result is the original program as it sounds a few keys away.
4. In 1-1 and 5-7 CUTOFF already stands at 0 and can't follow. The rest, -0.25 V, goes to the instrument's FILTER CV input. The service manual describes that input as a
   voltage added at the filter's summing point, 1 V per octave. It is used in corrected pitch only.
5. Programs that have no pitch of their own, or sweep it, are left alone.
6. After a UNISON program with GLIDE the glide's capacitor goes on for up to seconds on the instrument, and the next program starts out of tune. Corrected pitch ends that glide at once; original tuning keeps it.

**Oscillator B modulating A** (POLY MOD) at audio rate raises the average pitch of A, in the circuit as here. Three vintage presets have A as their root, and get a tuning offset of their own beside MASTER TUNE.
Depth, ratio and modulation are untouched, and no other preset or instance is affected:

| Preset | Raised by | Offset | Left over on 61 keys |
|---|---|---|---|
| 093 Ringed Metal | 44.6 cents | -44.6 | at most 2.2 cents |
| 097 Hollow Space Bell | 20.4 | -20.4 | at most 2.3 |
| 100 Ceramic Percussion | 37.3 | -37.3 | at most 3.7 |

**Measured**: all 61 keys of every preset that has a pitch, 133 presets, 8113 notes. The largest deviation is 3.8 cents, beside the preset's own FINE detuning
(`firmware_tests`, groups presets1 to presets4). Eight presets have no pitch, a swept or a fixed one.

### How far the tone changes

Corrected and original program, both at the pitch where they match: 19 of 22 moved programs are within 0.77 dB rms. The three others:

- **1-1 and 5-7** were 4.18 dB apart, because CUTOFF at 0 could not follow. With the FILTER CV: sustain 0.02 dB, attack 0.29 dB (0.99 dB at one key with resonance), release 0.46 dB.
- **2-1**, 4.08 dB: five voices in UNISON beat against each other. One voice alone is 0.06 to 0.48 dB apart, and two takes of the original differ by 1.95 to 2.54 dB.

### Programs with an ambiguous root

Marked * below. Their oscillators form neither octaves nor fifths, so more than one reading is possible. The rule is the same for all: the lower oscillator is the root.

| Program | B from A | Played as C |
|---|---|---|
| 1-6 Harpsichord | +9 | oscillator A, the lower one |
| 1-8 Percussive Organ | -27 | oscillator B, the lower one |
| 2-1 Unison Glide With Resonance | -9 | oscillator B, the lower one |
| 2-2 Harmonium | -3 | oscillator B, the lower one |
| 2-8 Brass In Fifths | +6 | oscillator A, the lower one |
| 3-7 Delayed Harmonic | -33 | oscillator B, the lower one |
| 4-3 Fourths With Resonance | -3 | oscillator B, the lower one |

4-8 is stored with B three semitones below A, and B modulates A at full depth, which raises A to an octave above B. Oscillator B is the steady one and the root.

## FACTORY

The names come from `presets/factory_name_reference.json`. Sequential's own patch sheets were not available, so none is called confirmed. "agrees" means that the stored program, or a recording of a real instrument,
bears the name out. "reference" means that the name is only taken from the list. "differs" means that the program contradicts its name.

| No. | Name | Category | Root as stored, for a C | Correction in semitones | Check |
|---|---|---|---|---|---|
| 1-1 | Brass | Brass | D# | -3, filter -0.25 V | reference |
| 1-2 | Low Strings | Strings | D# | -3 | agrees: two detuned pulse waves with pulse width modulation, 21 semitones below 3-4 |
| 1-3 | Muted Clav. | Keys | D# | -3 | agrees: narrow pulse waves, no sustain |
| 1-4 | Percussive Electric Piano | Keys | C | 0 | agrees: matches a recording of the real instrument |
| 1-5 | Flutes | Organs | C | 0 | agrees: matches a recording of the real instrument |
| 1-6 | Harpsichord | Keys | D# (B +9 from A) * | -3 | agrees: narrow pulse waves, no sustain. Its duplicate 5-8 has oscillator A three semitones lower, an octave under B |
| 1-7 | Sync I | Leads | D# | -3 | agrees: oscillator sync, swept by the filter envelope |
| 1-8 | Percussive Organ | Organs | D# (B -27 from A) * | -3 | reference |
| 2-1 | Unison Glide With Resonance | Leads | F# (B -9 from A) * | -6 | agrees: unison, glide 6, resonance 6.5 |
| 2-2 | Harmonium | Organs | C (B -3 from A) * | 0 | reference |
| 2-3 | Organ With Resonance | Organs | D# | -3 | agrees: sustained, resonance 7 |
| 2-4 | Toy Piano | Keys | C | 0 | agrees: matches a recording of the real instrument |
| 2-5 | Trumpet/Flute | Brass | D# | -3 | agrees: matches a recording of the real instrument |
| 2-6 | Filter Mod | Effects and Atmospheres | D# | -3 | agrees: Poly-Mod on the filter |
| 2-7 | Reed Organ | Organs | C | 0 | reference |
| 2-8 | Brass In Fifths | Brass | D# (B +6 from A) * | -3 | differs: the oscillators stand 6 semitones apart in the program memory supplied with this instrument; a recording of the real instrument has a fifth, 7. FREQUENCY B two steps (one semitone) higher makes it one |
| 3-1 | Pipe Organ Flutes | Organs | C | 0 | agrees: matches a recording of the real instrument |
| 3-2 | Sync II | Leads | D# | -3 | agrees: oscillator sync, and matches a recording of the real instrument |
| 3-3 | Electric Piano | Keys | D# | -3 | agrees: matches a recording of the real instrument |
| 3-4 | High Strings | Strings | C | 0 | agrees: two detuned pulse waves with pulse width modulation, 21 semitones above 1-2 |
| 3-5 | Octave Sawteeth | Poly Synths | D# | -3 | agrees: two sawtooth waves exactly an octave apart |
| 3-6 | Release-Repeat | Effects and Atmospheres | D# | -3 | reference |
| 3-7 | Delayed Harmonic | Effects and Atmospheres | D# (B -33 from A) * | -3 | reference |
| 3-8 | Echo-Repeat | Effects and Atmospheres | C | 0 | reference |
| 4-1 | Pulse-Width Mod | Pads | D# | -3 | agrees: oscillator B as a slow modulator of A's pulse width |
| 4-2 | Slow Sync Sweep | Effects and Atmospheres | D# | -3 | agrees: oscillator sync, swept by a slow filter envelope |
| 4-3 | Fourths With Resonance | Poly Synths | C (B -3 from A) * | 0 | differs: resonance 7, but the oscillators stand 3 semitones apart in the program memory supplied with this instrument; a recording of the real instrument has a fourth, 5. FREQUENCY A two semitones higher makes it one |
| 4-4 | Sweeping Harmonics | Effects and Atmospheres | C | 0 | reference |
| 4-5 | Slow Sync | Effects and Atmospheres | C | 0 | agrees: oscillator sync with a slow attack |
| 4-6 | Random Arpeggiator | Plucks and Sequences | D# | -3 | agrees: a low-frequency oscillator B steps the filter |
| 4-7 | Sawtooth Arpeggiator | Plucks and Sequences | D# | -3 | agrees: a low-frequency sawtooth on oscillator B moves the filter |
| 4-8 | Clangorous Bells | Percussion | D# | -3 | agrees: oscillator B modulates A's frequency at full depth, no sustain |
| 5-1 | Alien | Effects and Atmospheres | no oscillator is heard | left alone | reference |
| 5-2 | Noise Sweep | Effects and Atmospheres | no oscillator is heard | left alone | agrees: the only program with noise, its filter swept slowly |
| 5-3 | Descending Bells | Percussion | swept by the envelope | left alone | agrees: oscillator B modulates A's frequency, with the envelope |
| 5-4 | Descending Pulse Wave Mod | Effects and Atmospheres | swept by the envelope | left alone | agrees: a low-frequency pulse wave and the envelope move a pulse wave's pitch |
| 5-5 | Helicopter | Effects and Atmospheres | does not follow the keys | left alone | reference |
| 5-6 | Resonance Bells | Percussion | no oscillator is heard | left alone | agrees: nothing but the filter's own resonance, modulated by oscillator B |
| 5-7 | Dupe Prog 11 | Brass | D# | -3, filter -0.25 V | agrees: sounds like 1-1: only the pulse widths differ, and no pulse wave is on |
| 5-8 | Dupe Prog 16 | Keys | C | 0 | agrees: as 1-6, but oscillator A is set to 4.0 instead of 4.5 |

### 2-8 and 4-3

Brass In Fifths is stored with 6 semitones, Fourths With Resonance with 3; recordings of a real instrument have 7 and 5. Traced from end to end:

- The files have the checksums of the known dump, and every one of the 960 values is a whole multiple of the firmware's recall step: nothing suggests a flipped bit.
- The firmware turns 2 steps into one semitone, the converter's voltages agree, and the oscillators sound 6.01 and 3.00 semitones apart.
- Programs that store true fourths, fifths and octaves are rendered as such (5.00 to 7.01, 12.00 semitones).

So the emulation plays what is stored, and the difference is in the stored data. It was not changed. To make the intervals by hand: in 2-8 FREQUENCY B one semitone up, in 4-3 FREQUENCY A two semitones up.

## VINTAGE 70s-80s

Made from the 100 recipes in `presets/vintage_70s_80s.json` by `tools/`, rounded to the instrument's 24 stored values. All were rendered: none is silent, none reaches full scale.
Seven were refined afterwards (`presets/vintage_refinements.json`).

| No. | Name | Bank | Remarks |
|---|---|---|---|
| 001 | Silk Ensemble | Strings | |
| 002 | Walnut Chamber | Strings | |
| 003 | Velvet Divisi | Strings | |
| 004 | Satin Octaves | Strings | |
| 005 | Dusk Cello | Strings | |
| 006 | Airborne Violins | Strings | |
| 007 | Tape String Cloud | Strings |; refined: 7 dB below the other strings: mixer up, same balance, filter a little wider |
| 008 | Copper Quartet | Strings | |
| 009 | Night String Machine | Strings | |
| 010 | Golden Arco | Strings | |
| 011 | Afterglow Keys | Pads | |
| 012 | Amber Horizon | Pads | |
| 013 | Moonlit Glass | Pads | |
| 014 | Submarine Dawn | Pads | |
| 015 | Analog Mist | Pads | |
| 016 | Soft Orbit | Pads | |
| 017 | Ashen Air | Pads | |
| 018 | Velour Fifths | Pads | |
| 019 | Polar Bloom | Pads |; refined: barely audible in the first two seconds: faster attacks, still the slowest pad, and mixer up |
| 020 | Evening Film | Pads | |
| 021 | Neon Horns | Brass | |
| 022 | Studio Brass Stack | Brass | |
| 023 | Burnished Trumpets | Brass | |
| 024 | Slow Horn Choir | Brass | |
| 025 | Metro Stabs | Brass | |
| 026 | Copper Fanfare | Brass | |
| 027 | Mellow Flare | Brass | |
| 028 | Late Night Horns | Brass | |
| 029 | Bright Section | Brass | |
| 030 | Tower Brass | Brass | |
| 031 | Rubber Circuit | Bass | |
| 032 | Sub Foundry | Bass | |
| 033 | Funk Snap | Bass | |
| 034 | Low Relay | Bass | |
| 035 | Chrome Bassline | Bass | |
| 036 | Dark Current | Bass | |
| 037 | Pocket Mono | Bass | |
| 038 | Resonant Pluck Bass | Bass |; refined: 10 dB below the other basses, the filter hardly opened: cutoff, decay and mixer up |
| 039 | Warm Octave Bass | Bass | |
| 040 | Voltage Thump | Bass | |
| 041 | Velvet EP | Keys | |
| 042 | Tine Lantern | Keys | |
| 043 | Clav Room | Keys | |
| 044 | Amber Harpsi | Keys | |
| 045 | Lounge Keys | Keys | |
| 046 | Toy Circuit | Keys | |
| 047 | Copper Pluck | Keys | |
| 048 | Hollow Marimba | Keys | |
| 049 | Glass Clav | Keys | |
| 050 | Soft Felt Synth | Keys | |
| 051 | Small Hall Reed | Organs | |
| 052 | Electric Drawbar | Organs | |
| 053 | Pipe Chamber | Organs | |
| 054 | Foyer Combo | Organs | |
| 055 | Sunday Bellows | Organs | |
| 056 | Percussion Rack | Organs | |
| 057 | Street Organ | Organs | |
| 058 | Distant Chapel | Organs | |
| 059 | Narrow Reedbox | Organs | |
| 060 | Studio Flutes Organ | Organs | |
| 061 | Laser Sync | Leads | |
| 062 | Velvet Mono | Leads | |
| 063 | Chrome Glide | Leads | |
| 064 | Narrow Beam | Leads | |
| 065 | Resonant Rocket | Leads | |
| 066 | Westbound Sync | Leads | |
| 067 | Soft Square Solo | Leads | |
| 068 | Roadhouse Lead | Leads | |
| 069 | Orbit Solo | Leads | |
| 070 | Silver Edge | Leads | |
| 071 | Metro Poly | Poly Synths | |
| 072 | Midnight Chords | Poly Synths | |
| 073 | Velvet Staccato | Poly Synths | |
| 074 | Disco Voltage | Poly Synths | |
| 075 | Shiny Chord Machine | Poly Synths | |
| 076 | Warm Film Poly | Poly Synths | |
| 077 | Resonant Chords | Poly Synths | |
| 078 | Digital Sunset | Poly Synths | |
| 079 | Cassette Chime Poly | Poly Synths | |
| 080 | Trackside Analog | Poly Synths | |
| 081 | Clockwork Pulse | Plucks and Sequences | |
| 082 | Neon Pluck | Plucks and Sequences | |
| 083 | Knob Tick | Plucks and Sequences | |
| 084 | Octave Step | Plucks and Sequences | |
| 085 | Swoop Pluck | Plucks and Sequences |; refined: quiet for a pluck: mixer up, and the envelope opens the filter for the swoop |
| 086 | Soft Sequence | Plucks and Sequences | |
| 087 | Glass Steps | Plucks and Sequences | |
| 088 | Bright Pulse Gate | Plucks and Sequences | |
| 089 | Analog Pizz | Plucks and Sequences | |
| 090 | Clickwood | Plucks and Sequences | |
| 091 | Ion Sweep | Effects and Atmospheres | |
| 092 | Wind Tunnel | Effects and Atmospheres | no pitch of its own; refined: quiet: more noise, faster attack |
| 093 | Ringed Metal | Effects and Atmospheres | offset -44.6 cents |
| 094 | Falling Signal | Effects and Atmospheres | |
| 095 | Spectrum Beacon | Effects and Atmospheres | |
| 096 | Airfield | Effects and Atmospheres | no pitch of its own; refined: quiet: more noise, filter a little wider |
| 097 | Hollow Space Bell | Effects and Atmospheres | offset -20.4 cents |
| 098 | Distant Siren | Effects and Atmospheres | |
| 099 | Voltage Fog | Effects and Atmospheres |; refined: quiet: mixer up, same balance, faster attack |
| 100 | Ceramic Percussion | Effects and Atmospheres | offset -37.3 cents |

## Files

- `.p5preset`, `.p5bank`: one preset or a bank, as readable JSON. USER banks are in `%APPDATA%\Prophet-5 Rev 3.0\Presets`.
- IMPORT also reads 1024-byte program memories, .vstpreset files saved from this plugin, and folders and ZIP files with any of these. Formats of other makers are not read.
- Projects know a preset by a fixed ID, and carry its data as well: a project opens with the right sound on a computer that doesn't have the preset.
