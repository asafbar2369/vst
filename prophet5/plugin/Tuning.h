// Concert pitch: which note a program plays when C is pressed, and the transposition that makes it a C.
//
// The root is read from the program, not from a spectrum: the lowest oscillator that is heard and follows
// the keyboard. An oscillator A synced to B has B's pitch. The transposition is the shortest way to C,
// in whole semitones, so octaves, intervals and detuning stay as they are. It is applied to a copy when a
// program is recalled. Both oscillators move, and with the filter's KEYBOARD switch on the cutoff moves
// along: the result is the original program as it sounds a few keys away. Oscillator B modulating A through
// POLY MOD at audio rate raises the average pitch of A, by the same interval on every key; where A is the
// root this counts, and what is left beside whole semitones becomes the preset's own tuning offset, next to
// MASTER TUNE. The modulation itself is not touched. Programs without a pitch of
// their own, and those that sweep it, are left alone.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Patch.h"
#include "../engine/Analog.h"

namespace pitch {

struct Root
{
    enum Why : int { pitched, silent, sweeping, fixed } why = pitched;
    int  semitones = 0;         // from the note played to the root
    int  shift = 0;             // the correction
    double rise = 0;            // cents by which POLY MOD raises A, 0 if it doesn't
    double cents = 0;           // the rest of the correction: for Analog::setTuneOffset
    int  interval = 0;          // between the two oscillators, 0 if only one is heard
    bool ambiguous = false;     // they form neither octaves nor fifths: C is then the lower one's
    bool cutoffFollows = false, cutoffLimited = false;
};
constexpr double kFineCents = 94.9 / 120; // one step of FINE, measured

inline Root find (const Patch& p)
{
    Root r;
    const bool bTracks = p.on[Patch::bKbd] && ! p.on[Patch::bLow];
    const bool aHeard = p.step[Patch::mixA] > 0 && (p.on[Patch::aSaw] || p.on[Patch::aPulse]);
    const bool bHeard = p.step[Patch::mixB] > 0 && (p.on[Patch::bSaw] || p.on[Patch::bTri] || p.on[Patch::bPulse]);
    const auto semis = [&p] (int knob) { return double (std::min (p.step[knob], 96) / 2 - 24); }; // the firmware's law
    const double b = semis (Patch::freqB) + p.step[Patch::fineB] * kFineCents / 100;
    double a = semis (Patch::freqA);
    if (! aHeard && ! (bHeard && bTracks)) { r.why = bHeard ? Root::fixed : Root::silent; return r; }
    if (aHeard && p.on[Patch::aSync]) { if (! bTracks) { r.why = Root::fixed; return r; } a = b; }
    else if (aHeard && p.on[Patch::pmodFreqA] && p.step[Patch::pmodEnv] > 0) { r.why = Root::sweeping; return r; }
    else if (aHeard && p.on[Patch::pmodFreqA] && ! p.on[Patch::bLow]) // a slow B is a vibrato around the note
    {
        r.rise = p5::Analog::polyModRise (p.step[Patch::pmodB] / 12.0, p.on[Patch::bSaw], p.on[Patch::bTri], p.on[Patch::bPulse], p.step[Patch::pwB] / 12.0);
        a += r.rise / 100;
    }
    const bool both = aHeard && bHeard && bTracks;
    const double root = both ? std::min (a, b) : aHeard ? a : b;
    if (r.rise > 0.5 && root == a) r.cents = 100 * (double (std::lround (root)) - root);
    if (both)
    {
        r.interval = int (std::lround (b - a));
        const int i = std::abs (r.interval) % 12;
        r.ambiguous = i != 0 && i != 7;
    }
    r.semitones = int (std::lround (root));
    const int over = ((r.semitones % 12) + 12) % 12;         // above the next C below
    r.shift = over <= 6 ? -over : 12 - over;
    const auto fits = [&] (int s)
    {
        const int x = std::min (p.step[Patch::freqA], 96) + 2 * s, y = std::min (p.step[Patch::freqB], 96) + 2 * s;
        return ((! aHeard && ! p.on[Patch::aSync]) || (x >= 0 && x <= 97)) && (! bTracks || (y >= 0 && y <= 97));
    };
    if (r.shift != 0 && ! fits (r.shift)) r.shift += r.shift < 0 ? 12 : -12;
    if (! fits (r.shift)) r.shift = 0;
    r.cutoffFollows = r.shift != 0 && p.on[Patch::filtKbd];
    r.cutoffLimited = r.cutoffFollows && (p.step[Patch::cutoff] + r.shift < 0 || p.step[Patch::cutoff] + r.shift > Patch::kSteps);
    return r;
}

inline p5::Board::Program transposed (const p5::Board::Program& data, int shift)
{
    if (shift == 0) return data;
    auto p = Patch::from (data);
    const auto move = [shift] (int step) { return std::clamp (std::min (step, 97) + 2 * shift, 0, Patch::kSteps); };
    p.step[Patch::freqA] = move (p.step[Patch::freqA]);
    if (p.on[Patch::bKbd] && ! p.on[Patch::bLow]) p.step[Patch::freqB] = move (p.step[Patch::freqB]);
    if (p.on[Patch::filtKbd]) p.step[Patch::cutoff] = std::clamp (p.step[Patch::cutoff] + shift, 0, Patch::kSteps); // a step is a semitone here
    return p.bytes();
}
// What the cutoff could not follow because the knob ends at 0 or 10, as a voltage for the FILTER CV input.
inline double filterCv (const p5::Board::Program& data, int shift)
{
    const auto p = Patch::from (data);
    if (shift == 0 || ! p.on[Patch::filtKbd]) return 0;
    const int want = p.step[Patch::cutoff] + shift;
    return (want - std::clamp (want, 0, Patch::kSteps)) / 12.0;
}
inline p5::Board::Program atConcertPitch (const p5::Board::Program& p) { return transposed (p, find (Patch::from (p)).shift); }

} // namespace pitch
