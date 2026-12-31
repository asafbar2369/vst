# Web sources - KORG WAVESTATION hardware and synthesis

Retrieved: 2026-12-31

## Access and confidence

- The cited websites were blocked for direct reading here. Web claims come from **search results that quoted or summarised the page**. Quoted text is as returned by search.
- Several points were checked against manual text already in this repository. Those rows cite the local file.
- **High** = primary KORG document, or independent sources that agree. **Medium** = one credible source. **Low** = forum, memory or conflicting evidence.

**Local file naming problem:** the text of `MANUALS/WAVESTATION/reference_guide_1990.txt` refers throughout to the "Wavestation A/D". It appears to be an A/D-era guide, not the 1990 original. `MANUALS/WAVESTATION/players_guide_1990.txt` also describes the A/D and its analog inputs. `owners_manual.txt` is the original keyboard's Player's Guide (365 waves). Treat original-model claims from the first two files with care.

## 1. Wave sequence timing

| Claim | Source | Confidence |
|---|---|---|
| Internal clock: "each unit of duration is equal to about 24 milliseconds" | [Music Technology, Jan 1993 (SR)][mt-sr] | High |
| "the Wavestation's internal clock runs at a fixed rate (effectively at 105bpm)" | [Music Technology, Sep 1990][mt90] | High |
| Sequences on internal sync play at about 105 BPM | [Dan Phillips FAQ][faq] | High |
| At 104.17 BPM, 24 units equal a quarter note exactly; a poster suspects slightly under 24 ms | [Korg Forums][kf-kronos] | Low |
| 100 BPM | [HandWiki][hw] | Low, contradicted |
| MIDI sync: one unit = one MIDI clock, 24 per quarter note | Local reference guides; [FAQ][faq] | High |
| MIDI sync with no clock arriving: only the first steps sound | [FAQ][faq] | High |
| MIDI Time Code cannot drive the sync | [FAQ][faq] | High |

**Derived value.** 24.0 ms gives 104.17 BPM, close to the quoted 105. Exactly 105 BPM gives 60000 / (105 x 24) = 23.81 ms. The true unit is therefore about **23.8 to 24.0 ms**.

Recommendation: use 24.0 ms as a named, adjustable constant until a hardware recording is measured. No difference between models was found.

## 2. Wave sequence structure

| Claim | Source | Confidence |
|---|---|---|
| Duration 1-499 or GATE; crossfade 0-998; level 0-99 | Local reference guides (level range not printed there; from the general 0-99 convention) | High for duration and crossfade, Low for level |
| Tuning +/-24 semitones plus cents | Local reference guides | High |
| 255 steps per sequence, 500 steps per bank, 32 sequences per bank | Local reference guides | High |
| Loop forward or back-forward; repeats OFF, 1-126 or INF | Local reference guides | High |
| In a forward loop, the first step crossfades with the end of the loop | Local reference guides | High |
| Turnarounds repeat the first and last steps | [Korg Forums][kf-kronos] | Low |
| GATE holds the step until key-off | Local reference guides | High |
| Dynamic modulation sources stop normal step progression, even at amount 0 | Local A/D reference guide | High |
| Start modulation: `WS_Dyno_Mod = (Total_Time * Mod_Amt) / 255` | Local reference guide, SysEx section | High |
| Compand scales all sequence times by 1-200% | Local A/D reference guide | High |
| Crossfade 0 usually clicks at each step; 1 or 2 removes it | [Chris Carter, SOS Jan 1995][cc]; [Music Technology, Sep 1990][mt90] | High |

One 1990 review gives 256 steps per sequence. The manual's 255 is preferred. The SysEx block holds 501 step records.

### Crossfade shape

**Unknown.** No source found states linear or equal power for the original. The manual defines crossfade only as "the amount of overlap between the end of this step and the start of the next step", and shows that two crossfades may not touch or overlap. Linear and Log shapes in the wavestate manual describe a **later** engine and must not be applied back to this one.

Recommendation: start with a linear gain crossfade, keep the law swappable, and record it as an assumption.

## 3. Vector synthesis

| Claim | Source | Confidence |
|---|---|---|
| The four mix levels always total 100% | Local reference guide | High |
| Mix envelope: 5 points, 4 segments, holds at point 3 | Local manuals | High |
| Loops 0-3, 1-3, 2-3, forward or bidirectional; repeats OFF, 1-126, INF | Local reference guide | High |
| Joystick, mix envelope and two modulation sources per axis combine into the mix | Local reference guide | High |
| wavestate setting "Vector Volume Curve": Loud is the wavestate behaviour; "for more gentle crossfades, use Smooth (the original Wavestation behavior)" | [KORG wavestate manual][wsman] | High that the laws differ; formula unknown |

**Inference:** percentages that total 100%, with a KORG description of the original as gentler than "Loud", point to a **constant-sum (linear) mix, not constant power**. SysEx stores the mix as X and Y values, so a bilinear mapping from X/Y to A, B, C, D is the natural candidate. Exact mapping and rounding are unmeasured. Confidence: Medium.

**Manual conflict:** for 2-oscillator Patches the mix envelope page names waves A and C, while another page says "only oscillators A and D are available". Verify against factory Patch data.

## 4. Filter and exciter

| Claim | Source | Confidence |
|---|---|---|
| Low-pass only, no resonance control | [SOS Jan 1992][sos92]; [SOS Aug 1990][sos90] | High |
| "The classic 24 db/octave low-pass filter" (EDIT FILTER page) | Local reference guides | See conflict |
| "This 12 dB per octave lowpass filter is the same as that used in the Wavestation A/D's synthesis engines" (Analog Inputs page) | **Same local guides** | See conflict |
| "4-poles lowpass filter with no resonance" | [Polynominal][poly] | Medium |
| "standard -24 dB/octave low pass filter", with exciter | [iWAVESTATION manual][iman] | High for the software |
| Cutoff 0-99, keyboard tracking +/-127 centred on C4, exciter 0-99, two modulation sources | Local reference guides | High |
| DF88 (MB87727) performs filter, EQ, exciter and EG, then mixes voices | Local service notes | High |

**Conflict:** KORG's own guide gives both 24 and 12 dB/octave. Three sources favour 24 dB, but none is a measurement. Recommendation: implement 24 dB/octave with a selectable pole count, and settle it from a hardware noise sweep.

**Exciter algorithm: unknown.** KORG says only that it "extends and clarifies the higher frequencies". It runs inside DF88, so it is per-voice and separate from the effects section.

## 5. Envelopes and LFOs

| Claim | Source | Confidence |
|---|---|---|
| Amp, Envelope 1 and Mix each have 4 segments; levels L0-L3, times 1-4 for attack, decay, slope and release | Local reference guides | High |
| Patch data stores mix segments as "number of update cycles" and "increment size" | Local reference guide, SysEx section | High |
| Two LFOs per voice: triangle, square, sawtooth, ramp, random | Local reference guides | High |
| LFO rate 0-99, depth 0-127, delay, fade-in, optional key sync | Local reference guides | High |
| Synced LFOs start on a positive phase | Local reference guides | High |
| LFO rate in Hz; envelope time in seconds | not found | Unknown |

**Inference:** a count and a fixed increment describe straight-line ramps, so mix envelope segments are linear in mix units. This does **not** show that the amp or filter envelopes are linear in gain or frequency.

The 0.03-30 Hz range in the manual belongs to the **effects** LFOs. Do not reuse it for the voice LFOs.

## 6. Voices

| Claim | Source | Confidence |
|---|---|---|
| 32 voices, each with oscillator, filter, amp, 2 envelopes, 2 LFOs | Local Player's Guide | High |
| A Patch uses 1, 2 or 4 oscillators, "actually complete voices" | Local Player's Guide | High |
| One Performance can use all 32 voices | [SOS June 2002][sos02] | High |
| A/D: routing an input straight to effects reserves 2 voices per input; using inputs as waves reserves none | Local A/D Player's Guide | High |
| Voices are allocated dynamically, so new notes can cut a held sequence | [KVR user][kvr] | Low |
| Stealing order: oldest, quietest or released first | not found | Unknown |

Unison modes offer LOW, HIGH and LAST key priority. The wavestate manual says a Wave Sequence costs two voices, but that is a different instrument. Whether the original spends a second voice during a crossfade is **unknown**.

## 7. Hardware

| Claim | Source | Confidence |
|---|---|---|
| CPU HD641016 (H16); TG88 = MB87726; DF88 = MB87727; MDE = MB87405; gate array MB622472 | Local service notes | High |
| Four 4-Mbit wave ROMs (IC6-IC9) on the original, which is 2 MB | Local service notes; size matches [FAQ][faq] | High |
| EX, A/D and SR: 4 MB | [FAQ][faq]; [Sound Programming (SR)][sp-sr] | High |
| TG88, DF88 and MDE check 32 MHz master clock | Local service notes | High |
| Playback "at 32kHz (or perhaps 31.25; I'd need to check)", signed Dan | [Korg Forums][kf-rate] | Medium |
| "only 32kHz", upper limit 15 to 16 kHz | [SOS Legacy part 1][sos1] | Medium |
| "24-bit digital processing, 19-bit DAC", 20-bit tone generator | Local manuals | High as a KORG claim |
| D/A part listed: PCM54HP | Local service notes | High |
| Wave data 16-bit, "20 bits companded" | [Polynominal][poly] | Low |

**Inference on sample rate:** 32 MHz / 1024 = 31.25 kHz, so 31.25 kHz is at least plausible. A pin labelled "H:48KHz L:30KHz" also appears in the service notes, and 30 may be a rounded 31.25. Not proven. The rate affects pitch, aliasing and delay times, so it needs a hardware check.

**Wave ROM encoding is unknown.** Neither the 16-bit layout nor any companding was verified.

## 8. Model differences

| | Original | EX | A/D | SR | Source |
|---|---|---|---|---|---|
| Waves | 365 | 484 | 484 | 484 | Local manuals, [FAQ][faq], [Sound Programming][sp-sr] |
| Wave ROM | 2 MB | 4 MB | 4 MB | 4 MB | [FAQ][faq], [HandWiki][hw] |
| Effects | 46, 47 or 49 (see below) | 55 | 55 | 55 | see below |
| RAM banks | 2 | 2 | 3 | 3 | [FAQ][faq] |
| ROM banks | 1 | 1 | 1 | 8 | [FAQ][faq] |
| Performances | 150 | 150 | 200 | 550 | Local manuals, [Music Technology][mt-sr] |
| Patches | 105 | 105 | 140 | 385 | same |
| Wave sequences | 96 | 96 | 128 | 352 | same |
| Sequence steps | 1500 | 1500 | 2000 | 5500 | same |
| Multisets | 16 | 16 | 16 | 32 | [FAQ][faq] |
| Display | 64x240 | 64x240 | 64x240 | 2x16 text | Local manuals, [FAQ][faq] |
| Audio inputs | no | no | yes | no | [FAQ][faq] |

EX counts for Performances, Patches, sequences, steps, multisets and display are inferred from the matching bank layout. Totals exclude cards.

All totals fit one rule: each bank holds 50 Performances, 35 Patches, 32 Wave Sequences and 500 steps.

**Effects count on the original.** The service notes say 46, the Player's Guide says 47, and the FAQ's table is reported as 49. The FAQ also says the original lacks "the last eight effects", and 55 - 8 = **47**. Use 47.

**Wave numbering.** Numbers 0-31 are the bank's Wave Sequences and ROM waves start at 32. SysEx reaches expanded PCM by adding 365 to the wave number, and the manual describes expansion waves as "numbered 397 and over" (365 + 32). So original waves are 32-396 and expansion waves are 397-515. This also explains why magazines quoted 515 or 516 waves for the later models. (Inferred, consistent.)

In a sequence step, coarse tune values 48 to 96 mean "subtract 72, and use expanded PCM". The importer must handle this.

## 9. SysEx files

Listed on [Dan Phillips' SysEx page][syx]. **Not downloaded, not opened, not checksummed.** Contents are as the page describes them.

| File | Described content |
|---|---|
| `factory.zip` | Factory RAM1 and RAM2 banks, "identical for all Wavestation models" |
| `wsadram3.zip` | A/D RAM3 bank |
| `factory3.zip` | EX ROM card bank |

- [Korg Forums][kf-dl] lists a copy of Ben Hall's archive with Factory, EX_RAM3, AD_RAM3 and SRALLRAM. So RAM3 content differs by model.
- The single ROM bank on other models equals **SR ROM bank 11** ([FAQ][faq]).
- Banks transfer cleanly between EX, A/D and SR while all references stay inside one RAM bank ([FAQ][faq]).
- One user measured SR dumps at 64 KB per RAM bank, 128 KB for RAM1+2 and 208 KB for All Data ([Korg Forums][kf-dl2]). Low confidence.
- Loading a RAM3 file into the wrong model can overwrite RAM1 or RAM2 ([Korg Forums][kf-ram]). Low confidence.
- KORG issued extra developer documents, including a developer FAQ, effects SysEx description and model differences ([developer page][dev]). Their contents were not found and would be valuable.

## 10. Open questions for hardware measurement

1. Exact duration unit (23.8 or 24.0 ms) and engine sample rate (31.25 or 32 kHz).
2. Wave-sequence crossfade law.
3. Filter slope, and the cutoff value to frequency table.
4. Exciter response.
5. LFO rate and envelope time tables.
6. Vector mix mapping from X/Y.
7. Voice-stealing order, and the voice cost of a crossfade.
8. Wave ROM data format.

[faq]: https://www.danphillips.com/wavestation/wavestation-faq/
[syx]: https://www.danphillips.com/wavestation/system-exclusive-patch-files/
[dev]: http://www.danphillips.com/wavestation/ws_developer.htm
[mt90]: https://www.muzines.co.uk/articles/korg-wavestation/424
[mt-sr]: https://www.muzines.co.uk/articles/korg-wavestation-sr/2405
[sos90]: https://www.muzines.co.uk/articles/king-korg-and-the-wave-monster/7266
[sos92]: https://www.muzines.co.uk/articles/a-modern-classic/9305
[sos02]: https://www.soundonsound.com/techniques/korg-wavestation-tips-techniques
[sos1]: https://www.soundonsound.com/reviews/korg-legacy-collection-part1
[cc]: http://www.chriscarter.co.uk/content/sos/korg_ws_ad.html
[wsman]: https://cdn.korg.com/us/support/download/files/629595d96c362967378a6d6b8ce253ec.pdf
[iman]: https://www.korguser.net/iwavestation/manual/KORG_iWAVESTATION_OM_E.pdf
[poly]: https://www.polynominal.com/m/korg-wavestation.htm
[hw]: https://handwiki.org/wiki/Engineering:Korg_Wavestation
[sp-sr]: https://soundprogramming.net/synthesizers/korg/korg-wavestation-sr/
[kvr]: https://www.kvraudio.com/product/wavestation-by-korg
[kf-kronos]: https://www.korgforums.com/forum/phpBB3/viewtopic.php?t=89195
[kf-rate]: http://www.korgforums.com/forum/phpBB3/viewtopic.php?p=417996
[kf-dl]: https://www.korgforums.com/support/wavestation.htm
[kf-dl2]: http://www.korgforums.com/forum/phpBB3/viewtopic.php?p=70126
[kf-ram]: https://korgforums.com/forum/phpBB3/viewtopic.php?t=69245
