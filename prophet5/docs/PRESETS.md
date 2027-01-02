# Presets

153 presets are built in: FACTORY (the 40 programs of the program memory), VINTAGE 70s-80s (100), PATCH SHEETS (12 factory programs with the
oscillator pitches that Sequential printed), and INIT, which has its own button. Your own are in USER.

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

**Measured**: all 61 keys of every preset that has a pitch, 143 presets, 8723 notes. The largest deviation is 3.8 cents, beside the preset's own FINE detuning
(`firmware_tests`, groups presets1 to presets5). Ten presets have no pitch, a swept or a fixed one.

### How far the tone changes

Corrected and original program, both at the pitch where they match: 19 of 22 moved programs are within 0.77 dB rms. The three others:

- **1-1 and 5-7** were 4.18 dB apart, because CUTOFF at 0 could not follow. With the FILTER CV: sustain 0.02 dB, attack 0.29 dB (0.99 dB at one key with resonance), release 0.46 dB.
- **2-1**, 4.08 dB: five voices in UNISON beat against each other. One voice alone is 0.06 to 0.48 dB apart, and two takes of the original differ by 1.95 to 2.54 dB.

### Programs with an ambiguous root

Marked * below. Their oscillators form neither octaves nor fifths, so more than one reading is possible. The rule is the same for all: the lower oscillator is the root. The PATCH SHEETS versions of the same
programs have octaves, a fifth, a fourth or a third, and no such doubt.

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

The names are those of the program map in Sequential's Owner's Manual (CM1000D, February 1982, section 8); all 40 match. Its patch sheets show every knob and switch of every program.
"agrees" means that the stored program is the one on its sheet, or fits a recording of a real instrument. "differs" means that the pitches of its oscillators are not those on the sheet.

| No. | Name | Category | Root as stored, for a C | Correction in semitones | Check |
|---|---|---|---|---|---|
| 1-1 | Brass | Brass | D# | -3, filter -0.25 V | agrees: as on its patch sheet. Oscillator B is off; the sheet has it an octave above A, stored are 9 semitones |
| 1-2 | Low Strings | Strings | D# | -3 | agrees: two detuned pulse waves with pulse width modulation, 21 semitones below 3-4 |
| 1-3 | Muted Clav. | Keys | D# | -3 | agrees: as on its patch sheet, except DECAY of the amplifier: 5 here, 0 there. That would be a click, and the real instrument holds its notes |
| 1-4 | Percussive Electric Piano | Keys | C | 0 | agrees: matches a recording of the real instrument. Its patch sheet has the synced oscillator A 5 semitones lower, which fits the recording slightly less |
| 1-5 | Flutes | Organs | C | 0 | agrees: matches a recording of the real instrument |
| 1-6 | Harpsichord | Keys | D# (B +9 from A) * | -3 | differs: its patch sheet has oscillator B an octave above A, stored are 9 semitones |
| 1-7 | Sync I | Leads | D# | -3 | agrees: oscillator sync, swept by the filter envelope |
| 1-8 | Percussive Organ | Organs | D# (B -27 from A) * | -3 | differs: its patch sheet has oscillator A two octaves and a fifth above B, stored are 27 semitones. The recording of a real instrument fits the sheet |
| 2-1 | Unison Glide With Resonance | Leads | F# (B -9 from A) * | -6 | differs: its patch sheet has oscillator A an octave above B, stored are 9 semitones |
| 2-2 | Harmonium | Organs | C (B -3 from A) * | 0 | differs: its patch sheet has both oscillators at the same pitch, slightly detuned; stored is A three semitones higher |
| 2-3 | Organ With Resonance | Organs | D# | -3 | agrees: sustained, resonance 7 |
| 2-4 | Toy Piano | Keys | C | 0 | agrees: matches a recording of the real instrument |
| 2-5 | Trumpet/Flute | Brass | D# | -3 | agrees: matches a recording of the real instrument |
| 2-6 | Filter Mod | Effects and Atmospheres | D# | -3 | agrees: Poly-Mod on the filter |
| 2-7 | Reed Organ | Organs | C | 0 | differs: its patch sheet has the synced oscillator A an octave and a third up, stored is one semitone less |
| 2-8 | Brass In Fifths | Brass | D# (B +6 from A) * | -3 | differs: its patch sheet and a recording of a real instrument have a fifth, 7 semitones, between the oscillators; stored are 6 |
| 3-1 | Pipe Organ Flutes | Organs | C | 0 | agrees: matches a recording of the real instrument |
| 3-2 | Sync II | Leads | D# | -3 | agrees: matches a recording of the real instrument. Its patch sheet gives both oscillators the same pitch in words, but draws A higher, and the recording bears that out |
| 3-3 | Electric Piano | Keys | D# | -3 | agrees: matches a recording of the real instrument |
| 3-4 | High Strings | Strings | C | 0 | agrees: two detuned pulse waves with pulse width modulation, 21 semitones above 1-2 |
| 3-5 | Octave Sawteeth | Poly Synths | D# | -3 | agrees: two sawtooth waves exactly an octave apart |
| 3-6 | Release-Repeat | Effects and Atmospheres | D# | -3 | agrees: as on its patch sheet |
| 3-7 | Delayed Harmonic | Effects and Atmospheres | D# (B -33 from A) * | -3 | differs: its patch sheet has oscillator A three octaves above B, stored are 33 semitones |
| 3-8 | Echo-Repeat | Effects and Atmospheres | C | 0 | agrees: as on its patch sheet |
| 4-1 | Pulse-Width Mod | Pads | D# | -3 | agrees: oscillator B as a slow modulator of A's pulse width |
| 4-2 | Slow Sync Sweep | Effects and Atmospheres | D# | -3 | agrees: oscillator sync, swept by a slow filter envelope |
| 4-3 | Fourths With Resonance | Poly Synths | C (B -3 from A) * | 0 | differs: its patch sheet and a recording of a real instrument have a fourth, 5 semitones, between the oscillators; stored are 3 |
| 4-4 | Sweeping Harmonics | Effects and Atmospheres | C | 0 | agrees: as on its patch sheet |
| 4-5 | Slow Sync | Effects and Atmospheres | C | 0 | differs: its patch sheet has the synced oscillator A three semitones lower |
| 4-6 | Random Arpeggiator | Plucks and Sequences | D# | -3 | agrees: a low-frequency oscillator B steps the filter |
| 4-7 | Sawtooth Arpeggiator | Plucks and Sequences | D# | -3 | agrees: a low-frequency sawtooth on oscillator B moves the filter |
| 4-8 | Clangorous Bells | Percussion | D# | -3 | differs: its patch sheet has the oscillators 7 semitones apart, stored are 3 |
| 5-1 | Alien | Effects and Atmospheres | no oscillator is heard | left alone | agrees: as on its patch sheet |
| 5-2 | Noise Sweep | Effects and Atmospheres | no oscillator is heard | left alone | agrees: the only program with noise, its filter swept slowly |
| 5-3 | Descending Bells | Percussion | swept by the envelope | left alone | differs: its patch sheet has both oscillators at the same pitch, stored is B three semitones higher |
| 5-4 | Descending Pulse Wave Mod | Effects and Atmospheres | swept by the envelope | left alone | agrees: a low-frequency pulse wave and the envelope move a pulse wave's pitch |
| 5-5 | Helicopter | Effects and Atmospheres | does not follow the keys | left alone | differs: its patch sheet has oscillator B on a low E, stored is the A above it |
| 5-6 | Resonance Bells | Percussion | no oscillator is heard | left alone | agrees: nothing but the filter's own resonance, modulated by oscillator B |
| 5-7 | Dupe Prog 11 | Brass | D# | -3, filter -0.25 V | agrees: the duplicate of 1-1 |
| 5-8 | Dupe Prog 16 | Keys | C | 0 | agrees: the duplicate of 1-6, with the right octave between the oscillators |

### Where the program memory comes from

`nvram.bin` is **not a dump of an instrument**. MAME, its source, says so: "Handcrafted from diagrams in the owner's manual. Won't match factory settings exactly."
Somebody read the knobs off the drawings. Most knobs need no more than that, but a FREQUENCY knob has a mark for every five semitones, and a small error of reading is another interval. Its FREQUENCY
values are all multiples of three semitones, so a fifth or a fourth can't occur.

Compared with the sheets again, by eye: 857 knobs agree within 0.35 of a mark, and all 858 switches. Four knobs don't, and were left alone: AMPLIFIER DECAY of 1-3, FILTER ENVELOPE AMOUNT of 1-4 and LFO
FREQUENCY of 3-5 differ by more, one in 2-3 can't be read. But the sheets also give the oscillators' pitches **in words**, and there more than a dozen programs differ, 2-8 and 4-3 among them.

The emulation plays what is stored: files, firmware, converter and oscillators were traced from end to end, and 2-8 sounds 6.01 semitones apart, 4-3 3.00. The file was not changed, and FACTORY still plays it exactly.

## PATCH SHEETS

Twelve factory programs with both oscillators set to the pitches in words. Nothing else differs from the program in FACTORY. They have IDs of their own, and neither the 40 programs, their numbers nor the host's list are touched.

| Preset | Oscillator A | Oscillator B | Interval in FACTORY | Interval here | Recording of a real instrument |
|---|---|---|---|---|---|
| 1-6 S | 0 | +12 | 9 | 12, an octave | no single notes to compare |
| 1-8 S | +19 | -12 | 27 | 31, two octaves and a fifth | harmonics 10.5 dB off as stored, **2.3 dB** here |
| 2-1 S | 0 | -12 | 9 | 12, an octave | 9.0 and 8.6 dB |
| 2-2 S | 0 | 0 | 3 | the same pitch, slightly detuned | 10.2 and 9.6 dB |
| 2-7 S | +16 | 0 | 15 | 16, an octave and a third | 14.7 and **11.5 dB** |
| 2-8 S | -12 | -5 | 6 | **7, a fifth** | a fifth in 65 of 65 places |
| 3-7 S | +24 | -12 | 33 | 36, three octaves | not recognisable as stored, 10.1 dB here |
| 4-3 S | 0 | -5 | 3 | **5, a fourth** | a fourth in 12 of 12 places |
| 4-5 S | 0 | -24 | 27 | 24, two octaves | no single notes to compare |
| 4-8 S | +6 | -1 | 3 | 7, a fifth | no single notes to compare |
| 5-3 S | -12 | -12 | 3 | the same pitch | no single notes to compare |
| 5-5 S | -24 | -8 | 21 | 16 | doesn't follow the keys |

Pitches in semitones from the C of the keyboard. Two sheets were **not** followed, because the recording speaks against them: 1-4 (5.8 dB as stored, 6.3 by the sheet) and 3-2 (5.9 and 12.3 dB).
In 1-1 and 5-7 oscillator B stands 9 semitones up instead of 12, but is switched off.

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
| 007 | Tape String Cloud | Strings | refined: 7 dB below the other strings: mixer up, same balance, filter a little wider |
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
| 019 | Polar Bloom | Pads | refined: barely audible in the first two seconds: faster attacks, still the slowest pad, and mixer up |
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
| 038 | Resonant Pluck Bass | Bass | refined: 10 dB below the other basses, the filter hardly opened: cutoff, decay and mixer up |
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
| 085 | Swoop Pluck | Plucks and Sequences | refined: quiet for a pluck: mixer up, and the envelope opens the filter for the swoop |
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
| 099 | Voltage Fog | Effects and Atmospheres | refined: quiet: mixer up, same balance, faster attack |
| 100 | Ceramic Percussion | Effects and Atmospheres | offset -37.3 cents |

## Files

- `.p5preset`, `.p5bank`: one preset or a bank, as readable JSON. USER banks are in `%APPDATA%\Prophet-5 Rev 3.0\Presets`.
- IMPORT also reads 1024-byte program memories, .vstpreset files saved from this plugin, and folders and ZIP files with any of these. Formats of other makers are not read.
- Projects know a preset by a fixed ID, and carry its data as well: a project opens with the right sound on a computer that doesn't have the preset.
