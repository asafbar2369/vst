# Official KORG WAVESTATION software - documented facts

Retrieved: 2026-12-31

## Limitation (read first)

- **No plug-in or app binary was downloaded, run or measured.** Nothing here is a listening or DSP result.
- korg.com, soundonsound.com, kvraudio.com and the other cited sites could not be opened directly from this environment. Facts come from search results that quoted or summarised those pages. Check the page before treating a figure as final.
- Status labels: **Confirmed** = an official KORG page, or two independent sources. **Reported** = one non-KORG source. **Inferred** = our reading. **Unknown** = not found.

## Products

| Product | Date | Notes | Source |
|---|---|---|---|
| Legacy Collection WAVESTATION | 2004 | First software version | [Wikipedia][wiki], [SOS part 1][sos1] |
| Legacy Collection Digital Edition (v1.5) | 2006 | Paired with M1; ROM card content added | [SOS Digital Edition][sosde] |
| KORG Collection WAVESTATION V2 | v2.0.0 onward | Refined GUI, tag browser, random engine | [KORG product page][kc] |
| iWAVESTATION | iOS; KORG's launch video is about 10 years old (YouTube) | v1.2 added AUv3 | [KORG specs][ispec], [Synth Anatomy][sa] |

## Feature figures

| Item | 2004 Legacy | Digital Edition / V2 | iWAVESTATION | Status |
|---|---|---|---|---|
| Waveforms | 484 ([KORG page][klc]) | more than 700 ([KORG][kc]) | manual gives 780, 672 and 484 in different places ([manual][iman]) | Confirmed, but the totals count different things |
| Performances / presets | 550 Performances, 385 Patches ([KORG][klc]) | about 1,400 at v1.5 ([SOS][sosde]); more than 1,500 at V2 ([KORG][kc]) | 1,500 with all expansion cards bought ([KORG][ispec]) | Confirmed |
| Bank layout | SR content: 3 RAM + 8 ROM banks ([SOS][sosde]) | plus six ROM cards, 50 Performances each ([SOS][sosde]) | not found | Reported |
| Effects | 55 ([KORG][klc]) | 55 ([KORG][kc]) | 55 types ([KORG][ispec]) | Confirmed |
| Polyphony | 32 oscillators per instance ([SOS][sos1]) | adjustable, up to 256 notes ([KVR user review][kvr]) | 32 voices maximum ([KORG][ispec]) | 256 is Reported only |
| Engine resources | 32 oscillators, 32 filters, 64 envelopes, 64 LFOs ([KORG][klc]) | not found | 32 generators, each with oscillator, filter, amp, 2 EGs, 2 LFOs ([manual][iman]) | Confirmed |
| Sample rate | 44.1 to 96 kHz ([Wikipedia][wiki]) | not found | not found | Reported |
| Audio inputs | none; vocoders cannot process external audio ([SOS][sos1]) | not found | not found | Reported |

KORG states that V2 includes sounds and waveforms from the WAVESTATION, EX, A/D and SR ([KORG][kc]).

The bank arithmetic is consistent: 3 RAM + 8 ROM = 11 banks, and 11 x 50 = 550 Performances, 11 x 35 = 385 Patches. (Inferred; per-bank counts are from the hardware manual.)

## Filter

- The hardware filter has no resonance (see WEB_SOURCES.md).
- A resonant filter **was added in software**. Users on [KVR][kvr] and [Gearspace][gs] report it. The version that introduced it was **not confirmed**: a [MusicRadar review][mr] of the first Digital Edition says the WAVESTATION still lacked one, which puts the addition after that review.
- The [iWAVESTATION manual][iman] describes "a standard -24 dB/octave low pass filter" with a built-in exciter.
- Resonance range, self-oscillation, and whether resonance is bypassed exactly at zero: **unknown**.

**For us:** resonance must be off by default and marked as a non-hardware extension if we ever add it.

## Oscillator sync and other additions

- Oscillator sync (OSC sync): **no evidence found.** Do not list it as a feature.
- Random button and tag browser in V2: Confirmed ([KORG][kc]).
- Wave-sequence host sync, quantise and unsynced modes: Inferred from chapter titles of a third-party video (YOUTUBE_RESEARCH.md, item 1).

## File and SysEx import

- KORG's own specification says original data can be imported from a `.syx` file ([KORG page][klc]; quoted on [Korg Forums][kfsyx]). **Confirmed.**
- Users report that the import dialog may not list `.syx` files until the name is typed in ([Korg Forums][kfsyx]). Reported.
- Users mention a `.wsram` extension for a bank import workaround ([Korg Forums][kfsyx2]). Reported; format unknown.
- Live SysEx parameter control was not supported in the 2004 version ([SOS][sos1]). Reported.
- Import does not manage dependencies: wave sequences used by a Patch had to be copied by hand ([Korg Forums][kfsyx2]). Reported. Our importer should resolve these references.

## Documented differences from the hardware

| Hardware | Software | Source |
|---|---|---|
| Omni, Poly, Multi and Mono receive modes | All four removed in the 2004 version; one instance per part instead | [SOS part 1][sos1] |
| 4 outputs | Outputs 3 and 4 missing in standalone mode | [SOS part 1][sos1] |
| Real-time SysEx editing | Not supported (2004) | [SOS part 1][sos1] |
| About 32 kHz engine, 15 to 16 kHz upper limit | Host rate, described as clearer | [SOS][sos1] |
| No resonance | Resonance in later versions | [KVR][kvr], [Gearspace][gs] |
| 32 voices shared by all Parts | 32 per instance, later adjustable | [SOS][sos1], [KVR][kvr] |

Listening opinions conflict. A KVR user calls the plug-in nearly identical, while Gearspace users disagree on which one has more high-frequency content ([Gearspace][gs]). These are not evidence for a DSP decision.

## Version history found

From [KORG's support page][rel] unless noted. The search output may not be complete.

| Version | Change |
|---|---|
| 1.5 | ROM card content ([SOS][sosde]) |
| 1.5.3 | Shipped with Digital Edition 1.1; bug fixes ([KVR news][kvrn]) |
| 2.0.0 | New GUI, sound list and GUI scaling |
| 2.1.0 | Splice rent-to-own support |
| 2.1.1 | Standalone launch fix |
| 2.2.2 | Seen only in a YouTube title (`MqQAY6B9L6s`) |
| 2.3.0 | VST3 for PC and Mac; native Apple silicon |
| 2.3.1, 2.3.2 | Project recall, crash and VST2-to-VST3 fixes |
| 2.4.0, 2.4.1 | KORG Collection 4 support; arrow-key Performance selection |
| 2.4.2 | Garbled text in standalone audio settings |
| 2.5.0 | PC: some KORG standalone apps could not run together (page dated 2026-04-23) |

## Use in this project

1. The plug-in is a useful **secondary** reference for voicing and preset content. It is not a hardware substitute, because its sample rate and filter options differ.
2. The first version KORG issued used the SR content set (550 / 385 / 484 / 55). Use those totals as our import check.
3. A null test against the plug-in would need a licensed copy run by its owner. That has **not** been done.

[wiki]: https://en.wikipedia.org/wiki/Korg_Wavestation
[sos1]: https://www.soundonsound.com/reviews/korg-legacy-collection-part1
[sosde]: https://www.soundonsound.com/reviews/korg-legacy-digital-edition
[kc]: https://www.korg.com/us/products/software/kc_wavestation/
[klc]: https://www.korg.com/ar/products/software/korg_legacy_collection/page_5.php
[ispec]: https://www.korg.com/us/products/software/korg_iwavestation/specifications.php
[iman]: https://www.korguser.net/iwavestation/manual/KORG_iWAVESTATION_OM_E.pdf
[sa]: https://synthanatomy.com/2025/12/korg-iwavestation-released-wavestation.html
[kvr]: https://www.kvraudio.com/product/wavestation-by-korg
[kvrn]: https://www.kvraudio.com/news/korg_releases_klc_digital_edition_v1_1_m1_1_5_ws_1_5_3_mde_x_1_2_2_4646
[mr]: https://www.musicradar.com/reviews/tech/korg-legacy-collection-digital-edition-22053
[gs]: https://gearspace.com/threads/korg-wavestation-hardware-vs-software.590201/
[kfsyx]: http://www.korgforums.com/forum/phpBB3/viewtopic.php?t=7550
[kfsyx2]: http://www.korgforums.com/forum/phpBB3/viewtopic.php?t=54790
[rel]: https://support.korguser.net/hc/en-us/articles/4403877700121-WAVESTATION
