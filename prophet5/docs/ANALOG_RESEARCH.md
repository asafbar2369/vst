# Circuit research

Sources, in order of weight: Sequential Circuits Technical Manual TM1000D.2 (Rev 3.0 schematics SD334, SD430, SD431 and
the service procedures; these sheets cover Rev 3.0, and the separate Rev 3.1/3.2 sheets were not used); Curtis and RCA
data sheets as quoted in MAME and Lemus; the firmware itself. **S** = read on the schematic, **D** = data sheet,
**F** = measured from the firmware, **A** = assumption.

## Modules

| Circuit | Parts | Model | Basis |
|---|---|---|---|
| Oscillators A, B | U454, U441 CEM3340; 1000 pF, 2.21 M, 357 K, 100 K inputs, 1.82 K, 5.62 K | exponential converter with its temperature multiplier; exact segments with band-limited edges | S, D |
| Sync | U446C, 200 pF, 10 K, 47 K, Q401 at pin 10 | triangle reset at each fall of B's saw, then held down for 2.6 us, the time the 200 pF keeps Q401 on | S; a [1999 synth-diy report](https://synth-diy.org/pipermail/synth-diy/1999-January/016095.html) says this circuit behaves like ordinary hard sync (known from a search excerpt; the page itself was unreachable) |
| Pulse width | U432, 52.3 K / 100 K / 30.1 K; pulse loads 10 K | summer, comparator against the saw | S, D |
| Mixer | U464 CA3280, 150 K / 200 K / 330; 33 K | open-loop OTAs with tanh transfer, passive input networks with their mutual loading | S, D |
| Noise | U427, U375 MM5837 | 17-bit shift register, sequence 131071 | S; clock rate A |
| Filter | U469 CEM3320; 100 K, 91 K, 240 K, 150 pF; U474 x 3.4; 51 K / 3 K | four current cells with their exponential inputs, resonance OTA, solved together each sample | S, D; resonance gain from Lemus, confirmed by the manual's 7 to 9-1/2 |
| Filter control | U433, 162 K + 50 K trim, 187 K / 1.82 K, 249 K + 100 K trim | summer with its lag; trimmers set by procedure 4-20 | S |
| Envelopes | U412, U417 CEM3310; 24.3 K, .039 uF; 24.3 K / 13 K / 806 | attack towards 6.5 V, exponential decay and release | S, D |
| Envelope VCAs | U422 CA3280, 120 K / 121 K, 22 K / 47.5 K | linearised OTA; each diode carries I_D, so the gain is half of MAME's (`HARDWARE_COMPARISON.md`) | S, D, recordings |
| Poly-Mod | U428, U422 into 30 K; 301 K, 30.1 K, 54.9 K | per sample, before the destinations | S |
| Supply limits | CA3280: +13.7 / -14.3 V; LM348 (U431): +-13 V, typical at +-15 V | at the voice VCAs (25 K and 39 K, with the common node), the Poly-Mod buffer, the filter's output stage and the master VCA. None of the supplied programs reaches one | D; the softness of the last 0.3 V is A |
| Final VCA, output | U477, U479, U480, U481; 39 K, 15 K, 20 K, 2.2 uF, 100 K | as drawn; volume trimmers set by procedure 4-22, the louder voices down to the softest; the NE5534 swings 26 V peak to peak | S, D |
| Glide | U381, Q309, .1 uF | the OTA's own slew equation, solved exactly | S |
| LFO, wheel modulation | U376 CEM3340 with .1 uF; U378 | as drawn | S; mod wheel travel A |
| Converters, sample and hold | DAC71, 14 bits; 7 bits for panel values; 38 holds | quantisation and update timing from the firmware; droop left out (at most 0.6 cent by the manual's limit) | S, F |

## Firmware or circuit?

Firmware: keyboard scan and its latency, voice assignment, note priority, 7-bit knob values, program recall, tuning table,
display, RELEASE switch, cassette. Circuit: everything audible between the sample-and-holds and the output jack, the glide
curve, envelope shapes, and the errors Auto-Tune cannot remove (filters, MASTER TUNE, temperature).

## Tolerances and drift

Each of 16 units draws its parts within their marked tolerances (1 % resistors, 5 % capacitors), then is trimmed like a
serviced one. What the trimmers leave, and the drift (a slow random walk, 0.4 cent/K for the board and 0.3 cent rms per
oscillator), are **estimates**. The filters follow the same board temperature uncompensated, as the manual says they do: no drift data for this instrument was found. Auto-Tune then works on these errors as it
does on real ones.

## Numerical method

Internal rate 176.4 to 192 kHz, 4x at 44.1 and 48 kHz. That is needed by the filter's resonance loop and the OTAs' curvature,
not by the oscillators, whose edges are band-limited in themselves.
The filter is integrated with the trapezoidal rule, which puts a pole at w where tan(w T / 2) belongs; since 1.3.1 each cell's conductance carries the first
correction term, 1 + x^2 / 3 with x = w T / 2. This is a correction of the arithmetic, not of the circuit: the component values are as before. ngspice, which uses tiny steps, confirms it (`tests/spice/compare.py`). No other processing is added: no saturation stage, no
reverb, no stereo effect. The output is mono, as on the instrument.
