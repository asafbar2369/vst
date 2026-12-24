# Roland JD-800 analog output path: reverse engineering and model

Copied from the JD800 0.5.9 implementation in this repository. In JD8 the model is `src/JackBoard.h`, the netlists are in `docs/analog/spice` and the script is `docs/analog/jackboard.py`. Paths below are those of the original tree. JD8 uses the MIX OUT and DIRECT OUT paths; its regression test checks them in `src/Tests.cpp`.

Plug-in version 0.5.9. This document covers the JD-800 jack board from the D/A converter to the output jacks, and the power supply that feeds it. It records the evidence, the circuit equations, the simulations, and the real-time model in `Source/JD800/JackBoard.h`.

## Evidence key

Every statement carries one of these labels.

| Label | Meaning |
|---|---|
| **[S]** | Read from the circuit diagrams or PCB drawings in the JD-800 Service Notes. **[S-DJ70]** marks a reading from the Roland DJ-70 Service Notes. |
| **[P]** | Read from the parts list in the same notes |
| **[T]** | Read from the circuit-description, adjustment or troubleshooting text in the notes |
| **[D]** | Read from a manufacturer datasheet that was obtained in full |
| **[D2]** | From a datasheet seen only through search-result excerpts (the full PDF was not obtained) |
| **[F]** | From the decoded JD-800 firmware |
| **[C]** | Calculated from labelled inputs |
| **[Sim]** | ngspice simulation of the labelled circuit |
| **[M]** | Measured on hardware. **No measurement of any kind was available.** |
| **[A]** | Engineering assumption, stated as such |
| **[U]** | Unknown. Not published, and not determinable from the available material. |

## 1. Findings in brief

| Finding | Size | Evidence |
|---|---|---|
| One 18-bit PCM61 DAC (IC11) serves all four line outputs (MIX L/R, DIRECT L/R). A 74HC4051 (IC13) samples its output onto four 3900 pF hold capacitors. There is no oversampling and no digital filter. | Architecture | [S] [P] [T] |
| The converter rate is 44.1 kHz: X2 is 28.224 MHz, and 28.224 MHz / 640 = 44.1 kHz. | 44100.0 Hz | [S] [C] [F] |
| Sample-and-hold (zero-order hold) roll-off | −0.75 dB at 10 kHz, −3.17 dB at 20 kHz | [C] |
| Every channel has a +6 dB low shelf (IC4b, IC4a, IC6b, IC6a). | pole 40.8 Hz, zero 81.6 Hz | [S] [C] [Sim] |
| An HF shelf at the equaliser input (R87 + C41) almost cancels two 33.9 kHz op-amp feedback poles. | MIX +0.67 dB, DIRECT +3.26 dB at 20 kHz (before the S/H) | [S] [C] [Sim] |
| DAC word to MIX OUT, quarter-frame acquisition | +5.3 dB at 20 Hz, −0.13 dB at 10 kHz, −2.54 dB at 20 kHz | [C] |
| DIRECT OUT is brighter than MIX OUT. | +2.6 dB at 20 kHz | [C] [Sim] |
| The LC filter modules LC1–LC4 (Sumida 4502-069) sit between each hold buffer and its equaliser. Their values are not published, so they are excluded from the model. The Roland DJ-70 uses the same part (Roland 12449369) with the same 3.3 kΩ source and the same 4.7 kΩ / 15 kΩ / 10 kΩ + 470 pF termination. That corroborates the termination, but its drawing shows no internals either. | Uncertain above about 10 kHz | [S] [P] [S-DJ70] [U] |
| The MIX OUT source impedance makes the level and the bass response depend on the load. | 1675 Ω at 1 kHz; level −8.98 dB into 600 Ω vs +1.25 dB into 10 kΩ | [S] [C] |
| PHONES has a 10.3 kHz feedback pole and a load-dependent coupling high-pass. 0.5.9 adds this path to `JackBoard.h`. | −3 dB at 120.6 Hz into 32 Ω, 22.7 Hz into 600 Ω | [S] [C] [Sim] |
| The analog rails come from AN78M15F / AN79M15F regulators fed by 1000 µF reservoirs from a centre-tapped winding. Analog and digital grounds run separately and join with chassis at one point on the power-supply board. | Reservoir ripple ≥ 0.42 V p-p at 50 Hz mains, from the jack board's 5532s alone | [S] [P] [D] [C] |
| Supply ripple stays below the analog noise floor if the regulators reject it by more than 33 dB (5532 kSVR minimum) or 13 dB (typical). The regulator datasheet was not obtained. | ≈ 1.0 µV hum per mV of rail ripple, at the 5532 minimum kSVR | [D] [C] [U] |
| Analog-stage noise, 20 Hz–20 kHz | 10.3 µV rms, 107.6 dB below DAC full scale | [Sim] |
| Component tolerance (tolerances assumed) | ±0.7 dB response shape at 20 kHz; ±2.1 dB L/R level (99 %) | [A] [C] |
| Validation against the hardware itself | **Not possible: no measurements or recordings were found.** | [M] none |

## 2. Sources

1. **JD-800 Service Notes**, First Edition, Roland, April 1991 (page header "Apr.1991"). https://www.synfo.nl/servicemanuals/Roland/JD-800_SERVICE_NOTES.pdf. Page numbers below are the notes' own.
   * p.10, power-supply text: "By IC3 and IC4 (on the PB) a stable power supply of +15V is provided for the analog power supply … the +15V source is 500mA." The unregulated +15 V feeds the mute circuit, "the actual voltage of … unregulated +15V is about +22V". [T]
   * p.13, [SOUND SOURCE] text and Fig.16, the mute circuit. [T] [S]
   * p.14–15, parts list. [P]
   * p.16, block diagram. [S]
   * p.18, main-board diagram: clocks and the DAC control lines. [S]
   * p.24, jack-board PCB layout, component side. [S]
   * p.25, jack-board circuit diagram. **This is the primary source for every component value below.** [S]
   * p.28, bender board: the VOLUME slider. [S]
   * p.29, power-supply board: layout and circuit diagram, including the primary and jumper boards. [S]
   * p.32, adjustment [15], the DAC MSB trim. [T]
   * p.39, troubleshooting "No sound". [T]
   * p.43, internal diagrams of the PCM61 and the 4051. [S]
2. **JD-990 Service Notes**. https://www.synfo.nl/servicemanuals/Roland/JD-990_SERVICE_NOTES.pdf. Comparison only. Parts list p.4 and p.13.
3. **JD-800 Owner's Manual**. https://cdn.roland.com/assets/media/pdf/JD-800_OM.pdf. The specifications page gives no output level or impedance (a negative result).
4. **Roland support, JD-800 Technical Specifications**. https://support.roland.com/hc/en-us/articles/201938439-JD-800-Technical-Specifications. Not read: the page answers automated requests with a bot challenge, so whether it gives an output level is [U].
5. **TI NE5532 datasheet SLOS075K**. https://www.ti.com/lit/ds/symlink/ne5532.pdf. [D] The board uses the JRC NJM5532D [P]. The JRC sheet was not obtained, so the TI sheet stands in for it.
6. **TI CD74HC4051 datasheet SCHS122O**. https://www.ti.com/lit/ds/symlink/cd74hc4051.pdf. [D] The board uses the Toshiba TC74HC4051 [P]. Its sheet was not obtained, so the TI sheet stands in for it.
7. **Burr-Brown PCM61P datasheet PDS-972E**. Only search-result excerpts were seen [D2]:
   * https://pdf.dzsc.com/PCM/PCM61.pdf
   * https://www.alldatasheet.com/html-pdf/56846/BURR-BROWN/PCM61P/500/1/PCM61P.html
   * https://manualmachine.com/datasheet/pcm61pj/4268763-datasheet-burr-brown

   The TI product links (https://www.ti.com/lit/ds/symlink/pcm61p.pdf) returned 404.
8. **Sumida PFB-2 listing**. https://www.alldatasheet.com/datasheet-pdf/pdf/221062/SUMIDA/PFB-2.html. Search excerpt only [D2]: "Filter Coils", 2 pages. The page and its PDF viewer (pdf1.alldatasheet.com) answer automated requests with a bot challenge, so the datasheet was not read. Whether it covers the -069 variant is [U].
9. **Roland DJ-70 Service Notes**, analog board drawn July 1992. https://www.synfo.nl/servicemanuals/Roland/DJ-70_SERVICE_NOTES.pdf. Parts list also at https://www.manualslib.com/manual/1262989/Roland-Dj-70.html?page=6. [S-DJ70]
   * p.6, parts list: "12449369 4502-069 FILTER", the same Roland part number as the JD-800's LC1–LC4. It also lists 12449367 4502-066A and 12449368 4502-066B FILTER.
   * p.16, analog board PCB layout: FL6 and FL7 are marked "069", next to a 4051 and a PCM54HP converter.
   * p.17, analog board circuit diagram (section 6.1).
   * Two other Roland service notes on the same site were checked for the module, with a negative result. The D-70 notes (May 1990, analog board on p.14) show a PCM61 and a 4052 demultiplexer followed by an active NJM4565 low-pass, with no LC module. The JV-80 notes (jack board on p.21) show no such module on the jack board; their main board was not examined.
10. **Sweetwater, "Roland JD-800 Technical Specifications"**. https://www.sweetwater.com/sweetcare/articles/roland-jd-800-technical-specifications/. Not read: the page answers automated requests with a bot challenge.
11. **Gearmulator** (dsp56300/gearmulator), the JD-990 analog model that 0.5.4–0.5.7 used. Comparison only (section 15).

The scans and datasheets are copyrighted, so they are cited here, not copied into the repository.

**Hardware revisions [U].** Only the First Edition notes were found. The parts list gives the jack board as assembly 7626611000 (pcb 22925991) [P]. No later revision, service bulletin or production change to the jack board was found. Whether other units differ is unknown.

## 3. Signal path

```
MAIN BOARD (p.18)                                     JACK BOARD (p.25)
X2 28.224 MHz -> IC20 74HCU04 -> R39 100 --+-> IC21 TS23SC260AF-002 (effects DSP)  [S][T]
                                           +-> IC22 TC24SC220AF-001 (TVF)           [S][T]
X3 26.195 MHz -> IC27 -> IC24 MB87731 (PCM / EP)                                     [S]
IC22 pins 24-30: S.DATA, SCK, LE, MPX A/B/C, INH -> R33-R36 220 -> FL5-FL11 -> CN10 -> W-5 -> CN5
                                                                                     [S]
  CN5 --SCK/LE/DATA--> IC11 PCM61 (18-bit, serial) --I OUT(13)--> IC12a 5532 (-)    [S]
                             RF(10) ------------------------------> IC12a output     [S]
                             MSB(14) <- R101 1M <- VR1 50kB wiper; ends R100 470k to TRIM(15)
                                                              and R102 200k to -5 V   [S]
  IC12a out -> R99 100 -> IC13 74HC4051 X (pin 3), A/B/C/INH from CN5               [S]
      X4 (pin 1)  -> R90 100 -> C43 3900p -> IC5b follower -> R89 3.3k -> LC1 -> IC4b EQ  (MIX L)
      X3 (pin 12) -> R82 100 -> C38 3900p -> IC5a          -> R81 3.3k -> LC2 -> IC4a      (MIX R)
      X2 (pin 15) -> R74 100 -> C35 3900p -> IC7b          -> R73 3.3k -> LC3 -> IC6b      (DIR L)
      X1 (pin 14) -> R65 100 -> C30 3900p -> IC7a          -> R64 3.3k -> LC4 -> IC6a      (DIR R)

  MIX L:  IC4b -> R31 10k -> IC3a (R29 10k || C13 470p) -> CN1 SEND L -> VOLUME (BB VR1 10kB)
          -> CN1 RETURN L -+-> R22 10k -> IC2a (R21 10k || C9 470p) -> R13 680 -> C54 10u BP
                           |      -> node [R1 100k, C2 1000p, Q3 mute] -> R2 1k -> FL3 -> JK2 MIX OUT L
                           +-> R27 3.3k -> node [Q1 mute] -> R16 6.8k -> IC1a 5218 (R15 33k || C7 470p)
                                  -> C52 10u BP -> node [R9 100k] -> R10 100 -> FL1 -> JK1 PHONES
  DIR L:  IC6b -> R66 680 -> C56 10u BP -> node [R5 100k, C4 1000p, Q5] -> R6 1k -> FL5 -> JK4
          JK4 switch, no plug: -> R30 8.2k -> IC3a summing node (DIRECT L joins MIX L)
```

The MIX R, DIRECT R and PHONES R paths repeat these with their own designators: IC3b, IC2b and IC1b; R36, R33, C14, R34 and R35; R26, R24, C12 and R25; R14, C55, R3, C3, Q4, R4, FL4 and JK3; R57, C57, R7, C6, Q6, R8, FL6 and JK5; R28, R20, R18, C8, R19, C53, R12, R11 and FL2 [S]. All four equaliser stages share one topology and one set of values. Their resistors and capacitors are listed below.

| Channel | Hold | Follower | Into LC | LC | EQ input: Rgnd, Rv−, Rhf + Chf | EQ feedback: Rout, R ∥ C | (+) to ground | EQ op-amp |
|---|---|---|---|---|---|---|---|---|
| MIX L | R90, C43 | IC5b | R89 | LC1 | R88 4.7k, R85 15k, R87 10k + C41 470p | R86 39k, R84 39k ∥ C42 0.1µ | R83 10k | IC4b |
| MIX R | R82, C38 | IC5a | R81 | LC2 | R80, R77, R79 + C36 | R78, R76 ∥ C37 | R75 | IC4a |
| DIR L | R74, C35 | IC7b | R73 | LC3 | R72, R69, R71 + C33 | R70, R68 ∥ C34 | R67 | IC6b |
| DIR R | R65, C30 | IC7a | R64 | LC4 | R63, R60, R62 + C28 | R61, R59 ∥ C29 | R58 | IC6a |

The block diagram (p.16) labels these stages "IC4b, IC5b LPF → IC3a Amp → MIX L" [S]. The notes block on p.25 reads: IC1 = 5218; IC2, 3, 4, 5, 6, 7, 12 = 5532; IC8 = 4565; FL1–FL11 = ELKTT391CA [S]. The parts list confirms NJM5532D for IC2–IC7, BA15218 for IC1, PCM61 for IC11, TC74HC4051 for IC13 and PFB-2 4502-069 for LC1–LC4 [P].

The circuit text on p.13 confirms the architecture in words [T]: "Serial data is converted from digital to analog by IC11 (on the JB), then is demultiplexed by IC13 (on the JB) before becoming voice waveforms." It also says "IC22 functions for the TVF. IC21 executes the effect processing."

## 4. Clocking

| Item | Value | Evidence |
|---|---|---|
| X2 | 28.224 MHz. Buffered by IC20 (74HCU04) and R39 100 Ω to IC22 pin 69 and IC21 pin 2. | [S] p.18 |
| Frame rate | 28.224 MHz / 640 = 44 100.0 Hz | [C] |
| Effects coefficients | Consistent with 44.1 kHz | [F] |
| X3 | 26.195 MHz, to IC24 MB87731 through IC27. 26.195 MHz / 44.1 kHz = 594.0. Whether IC24 divides by 594 is not known. | [S] [C] [U] |
| X1 | 20 MHz, the CPU clock | [S] |
| DAC serial clock SCK | Generated by IC22. Frequency not known. The PCM61's limit is 16.9 MHz. | [U] [D2] |
| Data rate | Four words per 22.676 µs frame, so at least 4 × 18 bits / 22.676 µs = 3.18 Mbit/s if the words are 18 bits | [C] [A] |
| DAC word length from IC22 | Unknown | [U] |

The JD-990 uses a different clock (67.7376 MHz) and a different CSP chip (TC6088AF) [P, JD-990 notes]. Its demultiplexer timing therefore does not transfer to the JD-800.

## 5. DAC and demultiplexer

### 5.1 IC11 PCM61 and IC12a

* **Wiring [S].** IC11 is used in current mode. I OUT (pin 13) drives the inverting input of IC12a (5532). The internal feedback resistor RF (pin 10) connects to IC12a's output. A COM (pin 12) goes to ground and to IC12a (+). SJ (pin 11) is tied to V OUT (pin 9), so the PCM61's own op-amp is unused.
* **Supplies [S].** ±5 V comes from IC14 78L05 and IC15 79L05 through L9 and L8. R103 100 Ω feeds +VL. Decoupling is C44–C47, C50, C51, C59–C62 and C69.
* **Full scale [D2].** The PCM61P datasheet gives "±3 V or ±1 mA" output. That implies RF ≈ 3 kΩ [C], so IC12a swings ±3 V at full scale [C].
* **MSB trim [S] [T].** VR1 (50 kB trimmer RVF6P51-5-503N [P]) feeds MSB (pin 14) through R101 1 MΩ. One end of VR1 goes through R100 470 kΩ to TRIM (pin 15). The other end goes through R102 200 kΩ to −5 V. The adjustment text (p.32 [15]) reads: "Make it a smooth sine wave by adjusting VR1 on the Jack Board." The residual MSB error after factory trim is [U]. It shows up as distortion at low levels and differs from unit to unit.
* **PCM61P data [D2].** Settling is 1.5 µs to ±0.006 % for a 6 V step (voltage mode), or 350 ns for a 1 mA step into 1 kΩ (current mode). THD+N is −92 dB for the K grade. The parts list gives "PCM61" with no grade [P], so the grade fitted is [U].

### 5.2 IC13 sample-and-hold

* **Topology [S].** IC12a drives R99 (100 Ω) into the 4051 common X. Each of X1–X4 drives a 100 Ω resistor into a 3900 pF capacitor. A 5532 follower buffers each capacitor.
* **Control [S].** IC22 drives the MPX A/B/C address and INH (inhibit) lines.
* **Switch [D].** CD74HC4051 at ±4.5 V: rON is 45 Ω typical (130 Ω max), ΔrON between channels 5 Ω, and off feedthrough −75 dB typical. The Toshiba part fitted may differ [U].

The charging time constant is

    τ = (R99 + rON + R90) · C43 = (100 + 45 + 100) Ω · 3.9 nF = 0.9555 µs    [C]

Each 44.1 kHz frame, the switch for a channel closes for an acquisition window Tw. The capacitor then holds until the next frame. For a step held over many frames, the capacitor voltage follows

    v[n] = v[n−1] + (1 − a) (x[n] − v[n−1]),   a = exp(−Tw / τ)                    [C]

so the discrete response is

    H_acq(z) = (1 − a) / (1 − a z⁻¹)                                                [C]

The held output is a zero-order hold:

    H_zoh(f) = sinc(f / 44100) · exp(−jπ f / 44100)                                  [C]

The acquisition window Tw is **unknown [U]**. Two bounds are used:

| Window | a (residual of the previous sample) | H_acq at 20 kHz | Evidence |
|---|---|---|---|
| Quarter frame, 5.669 µs (upper bound: IC13 serves four outputs in turn) | 0.265 % | −0.045 dB | [C] |
| 2.49 µs (Gearmulator's JD-990 value, which may not apply here) | 7.383 % | −1.261 dB | [C] [A] |

Zero-order hold alone: −0.748 dB at 10 kHz, −3.168 dB at 20 kHz [C].

An ngspice transient (`Tools/spice/sh.cir`: 45 Ω switch, 100 Ω + 100 Ω, 3.9 nF, 2.49 µs window per 22.6757 µs frame) gives 0.92625 after the first window. The closed form gives 1 − a = 0.92617. The difference comes from the 1 ns switch edges [Sim]. Figure 3 shows the waveform.

![S/H transient](fig3-sample-hold.png)

**Effects on the hold capacitor [C]:**

* **Droop.** The follower's input bias current is 200 nA typical [D]. That droops 3.9 nF at 51 V/s, about 0.9 mV over a ¾-frame hold. The droop is the same every frame, so it is a DC offset, and C54/C56 block it.
* **kT/C noise.** √(kT/C) = 1.03 µV rms per acquisition.
* **Charge injection and dielectric absorption [U].** Neither is specified for the TC74HC4051 or for the capacitor type.

**No oversampling.** The PCM61 is a non-oversampling converter. The hold capacitors produce a stepped 44.1 kHz waveform with images around multiples of 44.1 kHz, attenuated by the sinc. The only filtering after the hold is the LC module and the op-amp poles (section 6) [S] [C].

## 6. Per-channel analog stages

All op-amps run from the ±15 V rails supplied through CN3 [S]. Below, `s = j2πf` and every op-amp is ideal. The SPICE comparison in section 8 bounds the error of that assumption.

### 6.1 LC module (LC1–LC4, Sumida PFB-2 4502-069)

**Pins [S].** 2 is the input (from R89). 6 is the output. 1, 8, 9 and 10 go to ground. 4–12 are linked internally.

**Purpose.** The block diagram calls this stage "LPF" [S]. A Sumida PFB-2 listing describes it as a filter coil [D2]. **The inductance, capacitance and order of the -069 variant are not published [U].**

**Termination [S] [C].** The module sees a 3.3 kΩ source (R89). Its load is R88 4.7 kΩ to ground in parallel with the equaliser input. That is consistent with a passive filter designed for kilohm terminations [A].

**Same part in the DJ-70 [S-DJ70] [P].** The Roland DJ-70 sampler (1992) lists the same Roland part, 12449369 4502-069, as FL6 and FL7. Its analog board (p.17) uses it the same way:

* A PCM54HP DAC feeds a 4051 demultiplexer onto 5600 pF hold capacitors (C87 on this channel), buffered by M5238P followers (IC18A).
* R52 3.3 kΩ feeds FL6 pin 2. Pin 6 is the output. Pins 1, 8, 9 and 10 go to ground; pins 3, 4, 5 and 12 are linked.
* The output node carries R55 4.7 kΩ to ground, R54 15 kΩ to the inverting input of IC17A (NE5532), and R53 10 kΩ + C88 470 pF 5 % to the same input. R62 56 kΩ also leaves this node; its function was not traced.
* IC17A's feedback is R56 39 kΩ ∥ C89 22 pF 5 %. The JD-800's C42 bass shelf is absent.

The drawing shows the module as a box, so it gives **no internal values** either. The DJ-70 also uses two other modules, FL2 4502-066B and FL3 4502-066A, in cascade before R32 3.3 kΩ and IC14A. Their internals are not drawn.

What the DJ-70 adds [C] [A]:

* The 3.3 kΩ source and the 4.7 kΩ ∥ 15 kΩ (∥ 10 kΩ + 470 pF) load are the same in two instruments. They are therefore the module's design terminations, not a board-specific choice.
* The load is 3.58 kΩ at low frequency and 2.64 kΩ above about 30 kHz. That is close to the 3.3 kΩ source, consistent with a doubly terminated passive LC ladder designed for about 3.3 kΩ [A].
* The termination divider, 3.58 / (3.3 + 3.58) = −5.67 dB at DC, is already in the model, because the model keeps R89 and R88 [C].

**In the model** the module is a short (R89 connects straight to node A). The model is exact wherever the LC filter is transparent. Above about 10 kHz it is [U]. Section 16 gives the measurement that would close this gap.

### 6.2 Equaliser (IC4b; same on IC4a, IC6b, IC6a)

**Topology [S].** Node A is the LC output. From node A:

* R88 4.7 kΩ goes to ground;
* R85 15 kΩ goes to the inverting input V−;
* R87 10 kΩ in series with C41 470 pF goes to V−.

The feedback runs from the output through R86 39 kΩ to node D, then through R84 39 kΩ ∥ C42 0.1 µF from D to V−. R83 10 kΩ ties (+) to ground.

**Equations [C].** With the LC module shorted:

    Yin(s) = 1/R85 + s C41 / (1 + s R87 C41)
    Zf(s)  = R86 + R84 / (1 + s R84 C42)
    H_eq(s) = − Yin · Zf / (1 + R89 (1/R88 + Yin))

**Low shelf [C].** Zf/R86 = ((R84 + R86) + s R84 R86 C42) / (R86 (1 + s R84 C42)). That is 2 at DC and 1 at high frequencies:

* pole f_p = 1/(2π R84 C42) = **40.81 Hz**
* zero f_z = (R84 + R86)/(2π R84 R86 C42) = **81.62 Hz**
* shelf depth +6.02 dB

**HF shelf [C].** Yin = (1 + s C41 (R85 + R87)) / (R85 (1 + s R87 C41)):

* zero 1/(2π C41 (R85 + R87)) = **13 545 Hz**
* pole 1/(2π R87 C41) = **33 863 Hz**

Yin also appears in the divider denominator, which reduces the net lift.

**Gain [C].**

* DC: (78 k/15 k) / (1 + 3.3 k (1/4.7 k + 1/15 k)) = **2.7053**
* 1 kHz: **1.3589**

**Interpretation [A].** The HF lift compensates part of the sinc droop and the LC module's passband loss. This is an inference from the values. The notes do not state it.

### 6.3 IC3a summing amplifier and the DIRECT normalling

**IC3a [S] [C].** Input R31 10 kΩ, feedback R29 10 kΩ ∥ C13 470 pF, (+) through R32 4.7 kΩ:

    H(s) = −(R29 / (1 + s R29 C13)) / R31,   pole 33 863 Hz

**DIRECT normalling [S].** With no plug in JK4, the jack's switch contact routes DIRECT L back into IC3a's summing node. The path is R66 680 Ω, C56 10 µF, node (R5 100 kΩ, C4 1 nF), R6 1 kΩ, then R30 8.2 kΩ. The series resistance is 9.88 kΩ, against R31's 10 kΩ.

Relative to the MIX route [C]:

| 5 Hz | 10 Hz | 20 Hz | 50 Hz | 1 kHz | 10 kHz | 20 kHz |
|---|---|---|---|---|---|---|
| −0.45 dB | −0.08 dB | +0.02 dB | +0.04 dB | +0.05 dB | +0.04 dB | +0.02 dB |

So hardware MIX OUT with the DIRECT jacks unplugged equals the MIX path applied to the sum, within 0.05 dB from 20 Hz to 20 kHz. The plug-in sums the DIRECT parts into the main bus when the host leaves the Direct bus disabled. That matches the hardware.

### 6.4 VOLUME

**Slider [S] [P].** IC3a's output leaves on CN1 SEND L and goes to the bender board. There it meets VOLUME, VR1 EWANPOX05B14, a 10 kB stereo slider. It returns on RETURN L.

**Confirmation [T].** Troubleshooting (p.39) shorts CN1 pins 2–6 and 3–5 to bypass the slider. That confirms the send/return loop.

**Loading [C].** The wiper drives R22 (into IC2a's virtual ground) in parallel with R27 + R16 (into IC1a's virtual ground). Together that is 5.02 kΩ. A linear ("B") 10 kΩ track loaded this way gives:

| Position | 1.00 | 0.90 | 0.75 | 0.50 | 0.25 | 0.10 |
|---|---|---|---|---|---|---|
| Loaded [C] | 0.00 | −2.35 | −5.25 | −9.53 | −14.80 | −21.43 dB |
| Unloaded | 0.00 | −0.92 | −2.50 | −6.02 | −12.04 | −20.00 dB |

All of these loads are resistive, so VOLUME changes the level but not the frequency response. The cable capacitance between the two boards is [U].

### 6.5 IC2a and the MIX OUT network

**IC2a [S].** Input R22 10 kΩ; feedback R21 10 kΩ ∥ C9 470 pF (pole 33 863 Hz); (+) R23 4.7 kΩ.

**Output network [S].** R13 680 Ω, then C54 10 µF bipolar. The node after C54 carries R1 100 kΩ and C2 1 nF to ground and the mute transistor Q3 (DTC314TS [P]). Then R2 1 kΩ, then FL3 (ELKTT391CA EMI filter, values [U]), then JK2.

With load R_L [C]:

    Zn = 1 / (1/R1 + s C2 + 1/(R2 + R_L))
    H_out = Zn / (R13 + 1/(s C54) + Zn) · R_L / (R2 + R_L)

**Coupling high-pass [C].** τ = C54 (R13 + R1 ∥ (R2 + R_L)). That is 1.50 Hz into 10 kΩ.

**Source impedance [C].** R2 + R1 ∥ (R13 + Z_C54) = **1675 Ω** at 1 kHz.

| Load | 600 Ω | 10 kΩ | 47 kΩ | 1 MΩ |
|---|---|---|---|---|
| Hold buffer → jack at 1 kHz [C] | −8.98 dB | +1.25 dB | +2.29 dB | +2.58 dB |
| 20 Hz relative to 1 kHz [C] | +4.80 dB | +5.28 dB | +5.30 dB | +5.31 dB |

**Mono use [S] [C].** Each MIX jack's normally-closed contact (pin 4) is wired to the other channel's output: JK2 pin 4 to the R output after FL4, and JK3 pin 4 to the L output after FL3. With only one MIX plug inserted, the empty jack's contact joins the two 1 kΩ outputs (R2, R4). The plugged jack then carries a passive (L + R)/2. The sleeves (pin 1) go to ground through L2 and L3, which are EXC-ELDR25V ferrite parts per the notes block. The plug-in leaves mono summing to the host.

### 6.6 DIRECT OUT

IC6b feeds R66 680 Ω, C56 10 µF bipolar, the node (R5 100 kΩ, C4 1 nF, Q5), R6 1 kΩ, FL5 and JK4 [S]. This is the MIX output network applied directly to the equaliser output, without IC3a and IC2a. So the DIRECT path lacks the two 33.9 kHz poles: +3.26 dB at 20 kHz relative to 1 kHz, against +0.67 dB for MIX (before the S/H) [C] [Sim].

### 6.7 PHONES

**Path [S].** RETURN L goes through R27 3.3 kΩ to a node carrying the mute transistor Q1, then through R16 6.8 kΩ into IC1a (BA15218; feedback R15 33 kΩ ∥ C7 470 pF; (+) R17 4.7 kΩ). Then C52 10 µF bipolar, node R9 100 kΩ, R10 100 Ω ¼ W, FL1 and JK1.

**Figures [C].**

* Gain R15/(R27 + R16) = 3.27 (+10.3 dB)
* Feedback pole 1/(2π R15 C7) = **10 261 Hz**
* Coupling high-pass 1/(2π C52 (R10 + R_L)): **120.6 Hz into 32 Ω**, 22.7 Hz into 600 Ω
* Source impedance ≈ R10 = 100 Ω, plus C52

**Datasheet [U].** The BA15218 sheet was not obtained, so its output swing and current limit are unknown.

**In the model (0.5.9).** `JackBoard::analog(JackBoard::phones, f, parts, load)` gives the buffer → JK1 response: H_eq × IC3a × IC1a × the C52/R9/R10 network into the headphone load. `JackBoardFilter::prepare(rate, JackBoard::phones, window, load)` builds the real-time filter. Its coupling high-pass uses `τ = C52 · (R9 ∥ (R10 + R_L))`. The IC3a → JK1 stage agrees with `Tools/spice/phones.cir`:

| Load | 1 kHz level | 20 Hz re 1 kHz | 20 kHz re 1 kHz | C++ vs SPICE |
|---|---|---|---|---|
| 32 Ω | −2.13 dB | −15.63 dB | −6.71 dB | ≤ 0.023 dB |
| 600 Ω | +8.90 dB | −3.59 dB | −6.77 dB | ≤ 0.023 dB |

The plug-in does not route this model to any output, because the plug-in has no PHONES output and no control for it. The model is there for hosts or tools that want it.

### 6.8 Mute circuit

**Function [T] [S] p.13.** "The signals for muting of the output are made from the reset signals. … The interval, from which the reset signal reaches High until the mute is released, is determined depending on the capacity of C68. The mute signals continue to output by D6 and C67 for a while after the power is turned off."

**Parts [S] [P].** Q14, Q12 (2SC2603), Q10 (DTC114ES), Q13 (2SA1115). R95 470 kΩ, R94 100 kΩ, R93 10 kΩ, R92 330 kΩ, R91 220 kΩ, R96 100 kΩ. C68 3.3 µF, C67 100 µF, D6. The circuit runs from the unregulated +15 V, about +22 V in practice [T p.10].

**Timing [C].** The scale is R92 · C68 = 1.09 s, so mute release takes about a second or more after reset. The exact release point depends on Q13's switching threshold [U].

**During play [T] [S].** The mute signal sits at −15 V through R96, and troubleshooting checks that "pin 3 of Q1–Q6" is negative. Both junctions of each mute transistor are then reverse-biased for any audio swing above the negative rail. They contribute only junction capacitance and leakage to the output node: values [U], effect negligible [A].

## 7. Complete responses

Each figure runs from the hold-buffer output to the jack, LC module shorted, VOLUME at maximum, ideal op-amps [C].

![Jack board paths](fig1-paths.png)

**DAC word to jack, including the sample-and-hold, relative to 1 kHz [C].** MIX and DIRECT into 10 kΩ. Phase is shown with the board's inversion removed.

| f (Hz) | 10 | 20 | 40 | 100 | 1k | 5k | 10k | 15k | 20k |
|---|---|---|---|---|---|---|---|---|---|
| MIX, quarter-frame window, dB | +5.71 | +5.29 | +4.00 | +1.52 | 0.00 | +0.02 | −0.13 | −0.91 | −2.54 |
| MIX, quarter-frame window, phase ° | +1.7 | −8.2 | −16.4 | −16.7 | −7.7 | −28.5 | −59.0 | −92.2 | −126.3 |
| MIX, 2.49 µs window, dB | +5.72 | +5.30 | +4.01 | +1.53 | 0.00 | −0.14 | −0.70 | −1.89 | −3.75 |
| DIRECT, quarter-frame window, dB | +5.70 | +5.28 | +3.99 | +1.51 | 0.00 | +0.20 | +0.59 | +0.64 | +0.05 |
| DIRECT, quarter-frame window, phase ° | +1.7 | −8.1 | −16.2 | −16.4 | −4.3 | −11.7 | −26.1 | −44.4 | −65.2 |
| PHONES into 600 Ω, buffer → jack, dB | −2.11 | +1.71 | +2.81 | +1.33 | 0.00 | −0.58 | −1.86 | −3.30 | −4.78 |

**MIX group delay [C]**, quarter-frame window: 9.1 µs at 1 kHz, 17.9 µs at 10 kHz, 18.9 µs at 20 kHz. The zero-order hold contributes 11.3 µs of this.

`QA/Analog-JackBoard.csv` holds the full table, 1 Hz–100 kHz. `QA/Analog-JackBoard-figures.txt` holds every figure quoted here.

![DAC to MIX OUT](fig2-dac-to-mix.png)

## 8. SPICE reconstruction

The netlists are in `Tools/spice` and run on ngspice 42.

| File | Circuit |
|---|---|
| `mix.cir` | MIX L from the IC5b output to JK2. Includes IC4b, IC3a with the DIRECT L normalling branch, the slider at maximum, the phones branch on the wiper (it loads the slider), IC2a, the output network and a 10 kΩ load. AC sweep 1 Hz–200 kHz; noise 10 Hz–100 kHz. |
| `direct.cir` | DIRECT L, IC6b to JK4, 10 kΩ load |
| `phones.cir` | PHONES L, 32 Ω and 600 Ω loads |
| `sh.cir` | One channel of the S/H: transient with a switched 45 Ω, R99, R90 and C43 |
| `opamp.lib` | NE5532 behavioural model, built from datasheet typicals [D] |

**Op-amp model.** Gain 100 dB, 10 MHz unity-gain bandwidth (SLOS075K §6.3.1), Ro 0.3 Ω. Input voltage noise 5 nV/√Hz comes from a 1.51 kΩ resistor; current noise 0.7 pA/√Hz is mirrored from 33.8 kΩ. It has no slew limit, no output limit and no 1/f noise. It is not a vendor macro-model.

**Closed form vs SPICE**, 10 Hz–20 kHz [Sim]:

| Path | Max magnitude error | Max phase error |
|---|---|---|
| MIX | 0.0029 dB | 0.96° |
| DIRECT | 0.0204 dB | 0.48° |
| PHONES | 0.0232 dB | 0.19° |

The phase differences come from the finite bandwidth in SPICE. They show that the real 5532s change the response by less than 1°.

**SPICE spot values [Sim].** MIX, relative to 1 kHz: +5.284 dB at 20 Hz, +0.665 dB at 20 kHz. DIRECT: +3.277 dB at 20 kHz. `Check.cpp` asserts these against `JackBoard.h` to within 0.03 dB.

**Noise [Sim].** Output noise from 20 Hz to 20 kHz, flat (unweighted), VOLUME at maximum, 10 kΩ load:

* MIX: **10.26 µV rms**
* DIRECT: **9.67 µV rms**

DAC full scale at the MIX jack is ±3 V × 1.155 = 3.47 V peak, or 2.45 V rms [C] [D2]. The analog stages therefore sit **107.6 dB** below full scale. An ideal 18-bit converter would sit at 110.1 dB. The PCM61's own noise and the word length IC22 sends are [U], so the overall noise floor is [U]. Its analog share is known. The 1/f region of the real 5532 (8 nV/√Hz at 30 Hz [D]) raises the low-frequency part slightly above the simulation.

## 9. Headroom, clipping, slew and distortion

**Rails [S].** All op-amps run on ±15 V. TI's SLOS075K revision history says the output-swing specification was removed, so the 5532 clip level is [U]. ±15 V is a hard upper bound.

| Node | Peak at DAC full scale (±3 V) | Evidence |
|---|---|---|
| Hold buffer | ±3.0 V | [D2] [C] |
| EQ output (IC4b), DC and deep bass | ±8.1 V (gain 2.705) | [C] |
| EQ output, 1 kHz | ±4.1 V | [C] |
| IC3a, MIX alone | Same as the EQ output | [C] |
| IC3a, MIX + normalled DIRECT in phase, bass | up to ±16.2 V: **exceeds the rails, so it clips** | [C] |
| IC1a (PHONES), VOLUME at maximum, 1 kHz | ±13.3 V (gain 3.27): at or past the clip level | [C] [U] |
| IC1a, VOLUME at maximum, 100 Hz | ±15.9 V: **clips** | [C] |
| PHONES current into 32 Ω, 1 kHz full scale | 13.3 V / 132 Ω = 0.10 A peak; the BA15218 limit is unknown | [C] [U] |

**Clipping [C].** On these figures, the hardware can clip in two places:

* the phones amplifier, at high VOLUME settings, with full-scale bass-heavy material;
* IC3a, when MIX and normalled DIRECT signals both approach full scale in the bass.

How the plug-in's float level maps to DAC codes is [U], so the model does not clip. Whether the firmware ever drives the DAC to full scale on summed channels is also [U].

**Slew [C] [D].** Audio slopes are far below the 5532's 5 V/µs. The steepest is a 4.4 V-peak, 20 kHz sine at the EQ output, needing 0.55 V/µs. The I/V converter IC12a is different. It steps between channels, up to 6 V, and needs 1.2 µs at 5 V/µs. The PCM61 itself settles in 1.5 µs [D2]. Within a 5.67 µs slot both settle, provided the acquisition window falls at the end of the slot [A]. If it does not, the hold capacitor acquires a slew-limited and therefore non-linear mixture of two channels [U].

**Distortion.** The analog stages carry linear, resistive feedback, and no non-linear element sits in the path during play. The DAC's differential non-linearity and MSB trim [U], and the switch's signal-dependent rON over the acquisition [U], are the plausible distortion sources. With a 2.49 µs window, a 5 Ω change in rON moves the residual `a` from 7.38 % to 7.78 % [C]. That would make the acquisition error depend on the signal at high frequencies. With a quarter-frame window the change is negligible. The CD74HC4051 sine-wave distortion figure [D] is measured into a resistive load, which does not describe this switched-capacitor use.

## 10. Crosstalk and inter-channel timing

| Mechanism | Size | Evidence |
|---|---|---|
| IC13 off-channel feedthrough | −75 dB typical at the datasheet test (0 dBm, ±4.5 V). Lower at audio frequencies if the feedthrough is capacitive. | [D] [A] |
| Previous channel's value left in the shared I/V output when a window opens | Depends on the window placement | [U] |
| Shared ±15 V rails | 5532 kSVR 100 dB typical, 80 dB minimum. Rail ripple and impedance unknown. | [D] [U] |
| MIX L/R bridging with one plug | Deliberate; (L + R)/2 at the plugged jack | [S] [C] |
| DIRECT → MIX normalling | Deliberate; unity gain | [S] [C] |

**Skew [C] [U].** The four outputs are sampled in turn from one DAC. If IC22 sends the same frame's L and R words to consecutive slots, the outputs are offset by k × 5.67 µs (k = 1, 2 or 3). At 10 kHz, one slot is 20.4° of phase. The address sequence on MPX A/B/C is [U], so the plug-in keeps L and R aligned.

## 11. Tolerances, supply and output impedance

**Tolerances [P] [A].** The parts list gives no tolerances for ordinary resistors and capacitors. `Tools/jackboard.py` runs 4000 Monte Carlo units on the MIX path. It assumes resistors ±5 %, film and ceramic capacitors ±10 % and electrolytics ±20 %, uniform. 99 % of units fall within:

| Quantity | 99 % range [C] |
|---|---|
| Absolute level, 20 Hz–20 kHz | about −1.5 to +1.6 dB |
| Shape relative to 1 kHz at 20 Hz | ±0.38 dB |
| Shape relative to 1 kHz at 40 Hz | −0.38 / +0.42 dB |
| Shape relative to 1 kHz at 10 kHz | ±0.34 dB |
| Shape relative to 1 kHz at 20 kHz | −0.74 / +0.70 dB |
| L/R level mismatch at 1 kHz | ±2.14 dB |

So under these assumed tolerances, units can differ audibly in level and L/R balance, but hardly in tone. The shape spread stays under 0.75 dB. Only measurements of real units can confirm the tolerance assumption.

**Output impedance [C].** This is the largest controllable influence on the sound:

* MIX and DIRECT (1675 Ω source): 10.2 dB level change between 600 Ω and 10 kΩ loads, and a 0.5 dB change in the 20 Hz shelf.
* PHONES: 32 Ω phones lose bass below 120 Hz; 600 Ω phones only below 23 Hz.

The model assumes a 10 kΩ line load for MIX and DIRECT. `JackBoardFilter::prepare` takes the load as a parameter, for the PHONES path too.

### 11.1 Power supply and grounding (p.29, p.10, p.24)

**Circuit [S] [P].**

* **Primary.** The AC inlet feeds power switch WK2 and the transformer T1 (22455636U0, "BE1-KJW Power transformer Universal" [P]). A jumper selects the 100, 117, 230 or 240 V tap. C17 4700 pF (DE7150F472MVA1) sits across the primary. Only the 240 V inlet has its earth pin connected ("240V ONLY").
* **Analog rails.** A centre-tapped winding (jumper-board pins 3–4–5) feeds bridge D2 (1B4B41). The centre tap is analog ground. Reservoirs C5 and C6 are 1000 µF / 35 V, with C2 and C3 0.1 µF / 50 V across the winding halves. IC3 AN78M15F and IC4 AN79M15F regulate to +15 V and −15 V, with C12, C13, C15 and C16 0.1 µF at their pins, C11 and C14 47 µF / 25 V at the outputs, and D4, D5 (1SR35-100A) as reverse-polarity clamps.
* **Unregulated tap.** The C5 node also leaves as "UNREG +21.5V" (CN1 pin 14) to the jack board. It powers the mute circuit (section 6.8); the text gives "about +22V" [T].
* **Digital rail.** A separate winding (pins 1–2) feeds bridge D1 (4B4B41) through R1 (ERQ 12HK R22, 0.22 Ω, marked as a safety part), into C4 6800 µF / 25 V ("UNREG+10V"). IC2 AN7805F regulates +5 V. IC1 M51953AL makes the reset, delayed by C7 1 µF [T].
* **Distribution.** The 14-pin CN1 carries to the jack board, on separate pins: UNREG +21.5 V; +15 V (2 pins); −15 V (2); A.GND (2); D.GND (2); +5 V (2); RST; UNREG +10 V (2). The 12-pin CN3 carries ±15 V, A.GND and D.GND to the main board as well. The jack board makes the DAC's ±5 V from the ±15 V rails with its own 78L05 and 79L05 (IC14, IC15) [S].
* **Grounding.** The PSU drawing joins the D ground, the A ground and the chassis symbol at one point. Everywhere else, analog and digital returns travel on separate conductors. This is a single-point (star) ground at the supply [S]. The jack sleeves reach ground through L2 and L3 (EXC-ELDR25V) [S]. The jack-board PCB (p.24) is mostly ground-plane fill. Parasitic values cannot be extracted from a printed layout [U].

**Load and ripple [D] [C].** The jack board carries seven NE5532 packages (IC2–IC7, IC12) [S]. Each draws 6 mA typical, 16 mA maximum, unloaded (SLOS075K; the revision history notes the typical changed from 8 to 6 mA) [D]. That is 42 mA typical and 112 mA maximum on each rail, before the BA15218, the NJM4565 (IC8), the DAC regulators and the main board's ±15 V loads, all [U]. With full-wave rectification into 1000 µF, the ripple at C5 and C6 is ΔV ≈ I / (2 f_mains C):

| Load | 50 Hz mains | 60 Hz mains |
|---|---|---|
| 42 mA (5532s, typical) | 0.42 V p-p at 100 Hz | 0.35 V p-p at 120 Hz |
| 112 mA (5532s, maximum) | 1.12 V p-p | 0.93 V p-p |

These are lower bounds, because the other loads are unknown [C] [U]. The unregulated level, about 21.5 V, leaves about 6.5 V over the regulator output. The AN78M15F dropout figure is [U].

**Effect on the sound [D] [C].** Ripple that reaches the ±15 V rails appears at the MIX output through each op-amp's supply rejection (5532 kSVR: 80 dB minimum, 100 dB typical, for symmetric supply changes [D]). Each op-amp's contribution scales with its noise gain and the gain after it. At 100 Hz these factors are:

* hold buffer: 1 × 1.62 (EQ gain);
* EQ: 3.72;
* IC3a: 3.01 (with the DIRECT normalling);
* IC2a: 2.00.

The sum is 10.35 [C]. The MIX output therefore carries **1.03 µV of hum per mV of rail ripple** at the minimum kSVR, and 0.10 µV at the typical. Hum stays below the 10 µV analog noise floor (section 8; comparing peak-to-peak hum with rms noise, which errs on the safe side) if the rail ripple stays below 9.7 mV (minimum kSVR) or 97 mV (typical). From 0.42 V at the reservoir, that needs at least 33 dB (or 13 dB) of regulator ripple rejection [C]. The AN78M15F / AN79M15F datasheets were not obtained, so their rejection is [U]. Three-terminal regulators are normally specified well above 33 dB, so hum below the noise floor is the expected outcome [A]. It is not verified. The DAC sits behind two regulators in series (AN78M15F, then 78L05) [S].

The mute driver runs from the unregulated +21.5 V and carries its ripple. During play the mute transistors are held off at −15 V (section 6.8), so that ripple does not enter the signal path [S] [A].

**Mains earth [S] [C].** Except on 240 V units, the inlet has no earth pin, so the JD-800's audio ground has no direct path to mains earth through its own mains lead. On those units it cannot close a hum loop through that lead. Coupling through the transformer's capacitance and C17 remains, of unknown size [U].

**In the model.** Supply effects are below the noise floor on the figures above, so the model adds nothing for them [C] [A].

## 12. Digital vs analog origin

| Characteristic | Origin | Evidence |
|---|---|---|
| 44.1 kHz rate, aliasing in the voice and effects engine | Digital (IC21, IC22, IC24) | [S] [F] |
| Waveforms, TVF, TVA, envelopes, effects | Digital | [T] [F] |
| "Mix Out Filter" (listed among the effects on the owner's manual Specifications page) | Digital effects chain, not the jack board | Owner's manual |
| Word length into the DAC, dither | Digital (IC22) | [U] |
| DAC linearity, MSB trim residual | DAC (mixed-signal) | [S] [T] [U] |
| sinc roll-off (−3.17 dB at 20 kHz) | DAC hold (S/H) | [C] |
| Acquisition residual | S/H window timing | [U] |
| Images above 22.05 kHz | DAC hold, reduced by the LC module | [C] [U] |
| +6 dB low shelf below about 80 Hz | Analog equaliser (R84, R86, C42) | [S] [C] [Sim] |
| HF shelf and 33.9 kHz poles | Analog (R87, C41, C13, C9) | [S] [C] [Sim] |
| DIRECT brighter than MIX | Analog (two fewer poles) | [S] [C] |
| 1.5 Hz line coupling high-pass | Analog (C54, C56) | [S] [C] |
| PHONES 10.3 kHz pole and 23–120 Hz high-pass | Analog (C7, C52, load) | [S] [C] |
| Level vs load | Analog (R2, R13, R1) | [S] [C] |
| VOLUME law | Analog (loaded linear slider) | [S] [P] [C] |
| Analog noise floor (−107.6 dB) | Analog | [Sim] |
| Hum from supply ripple | Analog supply (C5, C6, AN78M15F, AN79M15F). Expected below the noise floor; regulator rejection [U]. | [S] [D] [C] [U] |
| Clipping at full-scale bass | Analog rails (phones; summed MIX + DIRECT) | [C] [U] |
| L/R level mismatch | Component tolerance | [A] [C] |
| Inter-channel skew | DAC multiplex order | [U] |
| Power-on and power-off mute | Analog (Fig.16) | [T] [S] |

## 13. Real-time model (`Source/JD800/JackBoard.h`)

### 13.1 Structure

* **`JackBoardParts`** holds the page 25 values. `ron = 45` comes from the TI stand-in datasheet.
* **`JackBoard`** holds the closed-form equations of sections 5–6:
  * `eq` (H_eq), `mixAmps` (IC3a × IC2a), `outNet` (H_out);
  * `phonesAmps` (IC3a × IC1a), `phonesNet` (C52, R9, R10 into the headphone load);
  * `analog(path, f, parts, load)` (buffer → jack) for `mixOut`, `directOut` and `phones`;
  * `sampleHold(f, window)` (H_acq × H_zoh);
  * `response(path, f, window)`: the DAC word → jack response, non-inverted and normalised to unity at 1 kHz.
* **`JackBoardFilter`** is the per-channel real-time filter at the host rate. It has three sections in series:
  1. **FIR**: 32 taps with 12 samples of delay at host rates up to 50 kHz; 32/8 up to 200 kHz; 64/16 above.
  2. **Low shelf**: first-order bilinear from Zf/R86, `(R84+R86) + s R84 R86 C42` over `R86 (1 + s R84 C42)`. It is pre-warped at √(ω_p ω_z), the geometric centre of the shelf.
  3. **Coupling high-pass**: first-order bilinear, `s τ / (1 + s τ)` with `τ = C54 (R13 + R1 ∥ (R2 + R_L))`. DIRECT uses C56, R66, R5 and R6; PHONES uses `τ = C52 (R9 ∥ (R10 + R_L))`.

  The FIR is fitted at `prepare` by weighted complex least squares over 2048 frequencies. The target is `response / (shelf × highpass) × e^(−jωD)`. The weight is 1 up to 20 kHz and 0.003 above. The Toeplitz normal equations are solved by Cholesky. The FIR therefore carries the S/H, the sinc, the HF shelf and the op-amp poles, in magnitude and phase.

### 13.2 Accuracy

Checked in `Check.cpp`, analog mode, against `JackBoard::response` from 5 Hz to 20 kHz:

| Host rate | MIX | DIRECT | PHONES, 32 Ω and 600 Ω |
|---|---|---|---|
| 44.1 kHz | 0.018 dB, 0.20° | 0.038 dB, 0.26° | 0.009 dB, 0.06° |
| 48 kHz | 0.009 dB, 0.04° | 0.018 dB, 0.17° | 0.001 dB, 0.01° |
| 88.2–384 kHz | ≤ 0.0007 dB, ≤ 0.005° | ≤ 0.0012 dB, ≤ 0.007° | ≤ 0.0018 dB, ≤ 0.021° |

A sine run through `process()` matches the filter's own `response()` to 0.0000 dB at every rate.

The test limit is 0.05 dB and 0.3°.

**Cost.** Per channel and sample: 32 multiply-adds plus two first-order sections.

**Latency.** 12 samples at 44.1 and 48 kHz (0.27 / 0.25 ms); 8 at 88.2–200 kHz; 16 above. The plug-in reports it to the host while the stage is on.

### 13.3 In the plug-in

The parameter **Analog output** is off by default.

* **Off.** The samples pass through untouched. The 64 factory auditions and the demonstration phrase are byte-identical to 0.5.7.
* **On.** Outputs 1–2 get the MIX model and outputs 3–4 (when enabled) the DIRECT model.

The plug-in's own 5 Hz DC blocker runs before the model. It is a digital element with no hardware counterpart: −0.26 dB at 20 Hz.

**Usage:**

```cpp
#include "JackBoard.h"
jd::JackBoardFilter mixL;
mixL.prepare(sampleRate, jd::JackBoard::mixOut);   // window = quarter frame, 10 kOhm load
// per sample:
float y = mixL.process(x);
// latency in samples: mixL.latency()
// other acquisition windows or loads:
mixL.prepare(sampleRate, jd::JackBoard::mixOut, 2.49e-6, 600.);
```

**Measured effect on the 64 factory auditions** (`QA/Analog.csv`, 48 kHz, stage on vs off, mean over slots) [C]:

| Band | Change |
|---|---|
| 20–60 Hz | +3.07 dB |
| 60–200 Hz | +0.91 dB |
| 200 Hz–2 kHz | +0.16 dB |
| 2–10 kHz | −0.01 dB |
| 10–20 kHz | −0.55 dB |
| 20–24 kHz | −3.57 dB |

The largest peak rose from 0.326 to 0.379. No audition reached full scale.

### 13.4 Deliberately not modelled

| Item | Reason |
|---|---|
| LC1–LC4 | Values [U] |
| FL EMI filters | Values [U]. The parts-list codes 391, 470 and 121 look like pF values; that reading is [A]. |
| Images above 22.05 kHz | The plug-in's engine output is not a 44.1 kHz staircase. The sinc is applied as a filter, not as imaging. |
| Clipping and noise injection | The level mapping is [U] |
| Inter-channel skew | Order [U] |
| Mono bridging, VOLUME | Left to the host. VOLUME is frequency-flat [C]. |
| PHONES | Modelled in `JackBoard.h` (0.5.9), but not routed: the plug-in has no PHONES output |
| Supply ripple and hum | Below the noise floor on the section 11.1 figures |
| Mute transistors | Inactive during play [S] [T] |

## 14. Validation

| Comparison | Result |
|---|---|
| Closed form vs ngspice | ≤ 0.023 dB, ≤ 0.96° (section 8) [Sim] |
| C++ PHONES stage vs ngspice | ≤ 0.023 dB at 20 Hz and 20 kHz, 32 Ω and 600 Ω (section 6.7) [Sim] |
| C++ real-time filter vs closed form | ≤ 0.038 dB, ≤ 0.26° at every supported rate, all three paths (section 13.2) |
| LC termination vs a second Roland design | DJ-70 uses the same module with the same terminations (section 6.1) [S-DJ70] |
| Plug-in, stage off, vs 0.5.7 | 64 of 64 factory auditions and the demo phrase byte-identical |
| **Hardware measurements or recordings** | **None found** |

**What was searched.** No published frequency response, output level, output impedance, noise or distortion measurement of a JD-800 was found. No recording with a known reference signal was found either. The service notes contain no level figures for the jack board. The owner's manual lists no output level or impedance. Roland's online specification page and the Sweetwater specification page could not be read (section 2, items 4 and 10). A search of owner forums found only the DAC MSB calibration note on donsolaris.com, which matches adjustment [15] of the notes, and no output measurements. For comparison only, the DJ-70 notes give that instrument's output impedance as 200 Ω, dynamic range > 87 dB and THD < 0.01 % [S-DJ70]. Those are not JD-800 figures. The model is therefore validated only up to the schematic: any error in the scan reading, in the datasheet stand-ins, or in the unmodelled LC modules is untested against hardware.

## 15. Comparison with the JD-990 model used in 0.5.4–0.5.7

The previous releases borrowed Gearmulator's JD-990 output model:

* an MFB low-pass at 22.664 kHz, Q 1.554;
* a +6 dB shelf at 43.8/87.7 Hz;
* an 8.6 % S/H residual at a 2.49 µs window.

The JD-800 differs:

* **Reconstruction filter [S].** The JD-800 has a passive LC module in place of the JD-990's active MFB.
* **Shelf [C].** It has the same shelf topology at 40.8/81.6 Hz.
* **Clock [S] [P].** Its demultiplexer is clocked differently: 28.224 MHz against 67.7376 MHz.
* **DIRECT path [S].** It has its own DIRECT path, without the summing stages.

Figure 2 compares the old target with the new model (quarter-frame window). They differ by at most 0.22 dB up to 10 kHz, then by 1.0 dB at 15 kHz and 2.0 dB at 20 kHz, where the old MFB resonance held the response up [C].

## 16. Unknowns and how to close them

| Unknown | Effect | Measurement |
|---|---|---|
| LC module 4502-069 | Top-octave response, image rejection | Read Sumida's PFB-2 datasheet (bot-protected online). Or sweep IC5b pin 7 → IC4b pin 7 in circuit, or out of circuit with a 3.3 kΩ source and 4.7 kΩ ∥ EQ load. |
| Acquisition window and slot order | 0.05–1.3 dB at 20 kHz; inter-channel skew; crosstalk | Scope IC13 INH (pin 6), A/B/C (pins 11/10/9), X (pin 3) and C43 |
| DAC word length, PCM61 grade, MSB trim residual | Noise floor, low-level distortion | Read IC11's marking. Logic-analyse DATA/SCK/LE at CN5. Use a low-level sine patch and measure THD+N. |
| Full-scale level mapping | Clipping and noise relative to the plug-in level | Play a known-level patch at maximum and measure the MIX OUT peak |
| BA15218 output limits; 5532 swing | Exact clip levels | Datasheets or a bench test |
| FL EMI filter values | Response above 100 kHz | Component measurement |
| Component tolerances | Unit-to-unit level and balance | Measure several units |
| Supply ripple, regulator rejection | Hum floor (section 11.1) | AN78M15F / AN79M15F datasheets; scope C5, C6 and the ±15 V rails |
| TC74HC4051 rON curve, charge injection | S/H linearity | Toshiba datasheet |

## 17. Reproducing

1. Run the circuit simulations, from `Tools/spice`:

   ```
   ngspice -b mix.cir; ngspice -b direct.cir; ngspice -b phones.cir; ngspice -b sh.cir
   ```

2. Regenerate the tables, from the `JD800` folder. This writes `QA/Analog-JackBoard.csv` and `QA/Analog-JackBoard-figures.txt`:

   ```
   python Tools/jackboard.py
   ```

3. Regenerate the figures (needs matplotlib):

   ```
   python Tools/jackboard_plots.py Docs/Analog
   ```

4. Run the C++ checks:

   ```
   JDCheck "Roland JD-800.vst3" analog
   ```

5. Render the auditions and compare them:

   ```
   JDCheck <vst3> original demo.wav 0 OFF_DIR
   JDCheck <vst3> analog ON_DIR
   python Tools/analog_response.py OFF_DIR ON_DIR QA/Analog.csv
   ```
