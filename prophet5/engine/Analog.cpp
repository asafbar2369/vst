// SPDX-License-Identifier: AGPL-3.0-only
#include "Analog.h"

namespace p5 {

namespace {

constexpr double kR4367 = 100 * K; // noise into the filter
const PnpTable vcaCurrent (3.3 * K, 5.2);  // Q410, R4496; the envelope reaches 5 V
constexpr double kPitchWheelRange = 7.0 / 12; // owner's manual: up or down a fifth

// Rate CVs of both CEM3310s: 24.3K from the sample-and-hold, 13K to -5 V, 806 to ground.
double egRate (double cv)
{
    constexpr double scale = divider (24.3 * K, par (13 * K, 806.0));
    constexpr double offset = -5 * divider (13 * K, par (24.3 * K, 806.0));
    return cv * scale + offset;
}

// Glide current: PNP pair Q309, base divider R3124 100K / R3125 2.7K, tail R3126 30K, collector
// resistor R3123 100K, into U381A's I_ABC pin two diode drops above -15 V.
double glideCurrent (double cv)
{
    constexpr double vd = 0.6, tail = (kVplus - vd) / (30 * K);
    constexpr double iMax = ((vd - 0.1) - (kVminus + 2 * vd)) / (100 * K);
    return std::min (tail / (1 + std::exp (cv * divider (100 * K, 2.7 * K) / kVT)), iMax);
}

// LFO VCA current: Q308's emitter node, R3128 10K to +15 V and R3130 20K to ground.
double lfoVcaCurrent (double cv)
{
    constexpr double vd = 0.6, r1 = 10 * K, r2 = 20 * K;
    const double ve = std::min (cv + vd, kVplus * divider (r1, r2));
    return (kVplus - ve) / r1 - ve / r2;
}

// Pitch wheel wiper through the anti-parallel "deadband" diodes into R3100 || R3102 (50K). Returns
// the load's voltage for a source voltage vs behind rs.
double diodeDeadband (double vs, double rs, double rl)
{
    const double a = std::fabs (vs);
    constexpr double is = 4e-9, nvt = 1.85 * kVT; // 1N914
    double i = 0;
    // a = i (rs + rl) + n V_T ln(1 + i / I_S), by bisection in current: runs only when the wheel moves
    double lo = 0, hi = a / (rs + rl);
    for (int k = 0; k < 60; ++k)
    {
        i = 0.5 * (lo + hi);
        (i * (rs + rl) + nvt * std::log1p (i / is) < a ? lo : hi) = i;
    }
    return std::copysign (i * rl, vs);
}

double wheelVolts (double x, double travel)
{
    // +15 V - 4.7K - R1 100K - 4.7K (trimmed) - -15 V
    constexpr double rp = 100 * K, rEnd = 4.7 * K;
    const double top = rEnd + rp * (0.5 - 0.5 * travel * x), bottom = rEnd + rp * (0.5 + 0.5 * travel * x);
    const double vs = (kVplus * bottom + kVminus * top) / (top + bottom);
    return diodeDeadband (vs, par (top, bottom), 50 * K);
}

double wheelTravel()
{
    // The stops' angle is not documented; it is set here so full travel gives the owner's manual's
    // range with the diodes in circuit.
    static const double t = []
    {
        double lo = 0, hi = 1;
        for (int i = 0; i < 50; ++i) { const double m = 0.5 * (lo + hi); (wheelVolts (1, m) < kPitchWheelRange ? lo : hi) = m; }
        return 0.5 * (lo + hi);
    }();
    return t;
}

} // namespace

// ------------------------------------------------------------------------------------------ unit

UnitSpread UnitSpread::make (uint32_t seed, double amount)
{
    UnitSpread u;
    Rng r (seed);
    for (auto& v : u.voice)
    {
        for (int o = 0; o < 2; ++o)
        {
            v.oscCf[o]    = 1000 * pF * (1 + 0.05 * amount * r.bi());  // C4119, C481: 5 % assumed
            v.oscRr[o]    = 2.21 * M * (1 + 0.01 * amount * r.bi());   // R4326, R4209: 1 %
            v.oscScale[o] = 0.0008 * amount * r.bi();                  // what the SCALE trim leaves
            v.envCx[o]    = 0.039 * uF * (1 + 0.05 * amount * r.bi()); // C443, C427: 5 %
            v.mixGain[o]  = 1 + 0.03 * amount * r.bi();                // split of I_ABC between voices
        }
        v.filtCp     = 150 * pF * (1 + 0.05 * amount * r.bi());        // C4151: 5 %
        v.filtScale  = 1 + 0.004 * amount * r.bi();                    // FILT SCALE trim residue
        v.filtOffset = 0.0004 * amount * r.bi();                       // FILT OFFSET residue, volts at pin 12
        v.ctlBleed   = 0.002 * amount * r.bi();                        // FILT ENV BAL residue
        v.vcaBleed   = 0.0008 * amount * r.bi();                       // VCA BAL residue
        v.resGain    = 1 + 0.03 * amount * r.bi();                     // resonance OTA; the manual allows voices 1.5 marks apart
    }
    return u;
}

void Analog::setUnit (const UnitSpread& u)
{
    unit = u;
    for (int i = 0; i < kVoices; ++i)
    {
        auto& v = voices[i];
        const auto& p = u.voice[i];
        for (int o = 0; o < 2; ++o) { v.osc[o].configure (p.oscCf[o], p.oscRr[o], p.oscScale[o]); v.mixGain[o] = p.mixGain[o]; }
        v.filtEg.tau0 = 24.3 * K * p.envCx[0];
        v.ampEg.tau0  = 24.3 * K * p.envCx[1];
        v.vcf.cP = p.filtCp;
        v.ctlBleed = p.ctlBleed;
        // U422A, U422B, U477A with their balance trimmers set; signal and reference resistances
        v.pmodEnvVca.set (120 * K, 22 * K, 22 * K, 0);           // R446, R445, R447
        v.filtEnvVca.set (121 * K, 47.5 * K, 47.5 * K, p.ctlBleed); // R451, R452, R450
        v.finalVca.set (68 * K, 20 * K, 20 * K, p.vcaBleed);     // R4546, R4548, R4547

        // U433B's summer and the network into pin 12. FILT SCALE (R4133 in series with R4145 162K)
        // for one octave per volt: 100K inputs, 187K / 1.82K || 249K+R4501 after it.
        constexpr double r4458 = 187 * K, r4459 = 1.82 * K;
        // R4502 + R4501 as service procedure 4-20 leaves it: FILT CV 2 V, key A3, the filter
        // oscillating at 440 Hz. The trimmer also takes out the voice's own capacitors.
        constexpr double rOff = 249 * K + 75.6 * K;
        const double atten = divider (r4458, par (r4459, rOff));
        const double rFb = 100 * K * (kVT * std::log (2.0)) / atten * p.filtScale;
        v.cutoffGain = rFb;
        v.cutoffLag.set (fs, rFb * 0.001 * uF); // C464
        v.cutoffScale = atten;
        v.cutoffOffset = kVplus * divider (rOff, par (r4458, r4459))
                       - kVT * std::log (p.filtCp / (150 * pF)) + p.filtOffset;
        v.resGain = p.resGain;
        v.vcf.prepare (fs);
        filters.prepare (i, v.vcf);
        // B's saw falls 10 V and C4107 pulls Q401's base from pin 9's 5 V to -5 V behind R4297. The
        // transistor holds A's core down until that current has decayed to what R4296 47K supplies.
        v.osc[0].holdLen = 200 * pF * 10 * K * std::log ((4.4 / (10 * K)) / (5.6 / (47 * K))) * fs;
        v.lastI[0] = v.lastI[1] = 1e9;
    }
    // Service procedure 4-22: with oscillator A alone, the louder voices are turned down to the softest.
    double softest = 1e9;
    for (const auto& v : voices) softest = std::min (softest, v.mixGain[0]);
    for (auto& v : voices) v.volumeTrim = softest / v.mixGain[0];
    cvDirty = true;
}

void Analog::prepare (double rate)
{
    fs = rate;
    dtS = 1 / rate;
    wheelTravel(); // computed once, off the audio thread
    modNoise.prepare (rate, 131.6e3 / 2);
    audioNoise.prepare (rate, 131.6e3 / 2);
    audioNoise.reg = 0x0acd5;
    modNoiseLag.set (rate, 100 * K * 0.01 * uF);  // R393, C372
    pitchLag.set (rate, 100 * K * 0.1 * uF);      // R378, C368
    sumALag.set (rate, 100 * K * 0.01 * uF);      // R363, C364
    sumBLag.set (rate, 100 * K * 0.01 * uF);      // R360, C362
    filtSumLag.set (rate, 100 * K * 0.01 * uF);   // R357, C363
    noiseHp.set (rate, 210 * K * 0.1 * uF);       // R4131+R4132, C458
    outHp.set (rate, (20 * K + 100 * K) * 2.2 * uF); // R4562, R4543, C4189
    masterVca.set (68 * K, 15 * K, 15 * K, 0);    // R4561, R4564, R4563

    // Passive voice summing into U480B with the volume trimmers full up (update_voice_volume()).
    constexpr double rVoice = 39 * K, rTrim = 25 * K, r4498 = 10 * K, r4519 = 20 * K, c4183 = 0.1 * uF;
    constexpr double rIn = rVoice + rTrim;
    constexpr double rOther = par (rIn / 4, r4498 + r4519);
    voiceGain = rTrim * rOther / (rTrim + rVoice + rOther);
    nodeOwn = par (rTrim, rVoice); nodeMix = divider (rVoice, rTrim);
    constexpr double all = rIn / 5;
    a440Gain = divider (r4498 + r4519, all);
    const double req = par (r4498, r4519 + all);
    a440Lag.set (rate, req * c4183);
    shelfLag.set (rate, req * c4183);
    shelfGain = -(1 - par (all, r4519) / par (all, r4519 + r4498));

    // CEM3320 "low noise": about 16 pA/sqrt(Hz) at its summing node.
    filterNoise = 16e-12 * std::sqrt (rate / 2);
    masterNoise = std::sqrt (4 * 1.602e-19 * rate / 2);
    setUnit (unit);
}

void Analog::setNoiseSeed (uint64_t seed)
{
    rng = Rng (seed);
    modNoise.reg = uint32_t (rng.next() & 0x1ffff) | 1;
    audioNoise.reg = uint32_t (rng.next() & 0x1ffff) | 1;
    prngState = uint32_t (rng.next()) | 1;
    for (auto& v : voices)
        for (auto& o : v.osc) { o.phase = rng.uni(); o.high = true; }
    lfoPhase = rng.uni();
    boardT = 0;
    filterT = 1;
    for (auto& d : oscDrift) for (auto& x : d) x = 0;
}

void Analog::reset()
{
    for (auto& v : voices)
    {
        v.filtEg.v = v.ampEg.v = 0;
        v.filtEg.phase = v.ampEg.phase = Cem3310::release;
        v.filtEg.gate = v.ampEg.gate = false;
        v.vcf.reset();
        v.cutoffLag.y = 0;
        v.pmod = v.vca = 0;
        for (auto& o : v.osc)
            for (int i = 0; i < 4; ++i) o.saw[i] = o.tri[i] = o.pul[i] = 0;
    }
    filters.reset();
    for (Lag* l : { &modNoiseLag, &pitchLag, &sumALag, &sumBLag, &filtSumLag, &noiseHp, &a440Lag, &shelfLag, &outHp }) l->y = 0;
    glide = 0;
    wmod = 0;
    cvDirty = controlsDirty = true;
    lastGates = 0;
}

// --------------------------------------------------------------------------------------- control

void Analog::updateCv (const AnalogControl& c)
{
    const auto& cv = c.cv;
    iGlide = glideCurrent (cv[cvGlide]);
    glideTarget = cv[cvUnison];
    glideK = std::exp (-kCa3280Iout * iGlide / (0.1 * uF) * dtS / (2 * kVT)); // C376

    // LFO, U376: R3135 487K to +15 V, R3136 110K, C382 .1 uF, R3138 2.21M, 30.1K / 5.62K.
    {
        static const Cem3340 chip = [] { Cem3340 o; o.cF = 0.1 * uF; o.rR = 2.21 * M; o.rZ = 30.1 * K;
            const double iT = 22 * kVT / o.rT; o.base = kVplus / o.rR / (10 * o.cF) * std::exp (-iT * o.rS / kVT); o.slope = iT * o.rZ / 3 * o.rS / kVT; return o; }();
        lfoFreq = chip.frequency (kVplus / (487 * K) + cv[cvLfoFreq] / (110 * K));
    }
    iLfoVca = lfoVcaCurrent (cv[cvWmodSrcMix]);
    iModNoiseVca = pnpCurrent (cv[cvWmodSrcMix], 8.2 * K);    // Q307, R3116

    // One transistor each feeds the five voices' I_ABC pins.
    iPmodEnv = pnpCurrent (cv[cvPmodEnvAmt], 3 * K) / kVoices;     // Q304, R326
    iPmodOsc = pnpCurrent (cv[cvPmodOscB], 5.6 * K) / kVoices;     // Q303, R320
    iFiltEnv = pnpCurrent (cv[cvFiltEnvAmt], 5.1 * K) / kVoices;   // Q301, R321
    iMix[0]  = pnpCurrent (cv[cvMixOscA], 33 * K) / kVoices;       // Q306, R328
    iMix[1]  = pnpCurrent (cv[cvMixOscB], 33 * K) / kVoices;       // Q302, R322
    iMixNoise = pnpCurrent (cv[cvMixNoise], 75 * K);               // Q305, R327
    iRes = std::max (cv[cvFiltResonance], 0.0) / (200 * K);        // R4414

    for (auto& v : voices)
    {
        v.filtEg.rates (fs, egRate (cv[cvFiltAttack]), egRate (cv[cvFiltDecay]), cv[cvFiltSustain] * 0.5, egRate (cv[cvFiltRelease]));
        v.ampEg.rates (fs, egRate (cv[cvAmpAttack]), egRate (cv[cvAmpDecay]), cv[cvAmpSustain] * 0.5, egRate (cv[cvAmpRelease]));
    }

    // Waveform switches into the passive mixing networks. CEM3340 levels: saw 0-10 V, triangle
    // 0-5 V, pulse 0-13.5 V.
    constexpr double vSaw = 10, vPul = 13.5;
    const bool aS = c.prog0 & 2, aP = c.prog0 & 1, bS = c.prog0 & 8, bT = c.prog0 & 16, bP = c.prog0 & 32;
    aSaw = aS ? vSaw * divider (150 * K, 330.0) : 0;                // R4364, R4363
    aPul = aP ? vPul * divider (200 * K, 330.0) : 0;                // R4366, R4365
    bSaw = bS ? vSaw * divider (150 * K, 330.0) : 0;                // R4241, R4370
    bPul = bP ? vPul * divider (200 * K, par (330.0, 150 * K)) : 0; // R4250, R4371 || R4285
    bTri = divider (150 * K, bP ? par (330.0, 200 * K) : 330.0);    // R4285
    {
        // R4243 150K saw, R4251 200K pulse, R4280 150K triangle, R4105 330 to ground
        const double g0 = 1 / 330.0 + 1 / (150 * K);
        const double g = g0 + (bS ? 1 / (150 * K) : 0) + (bP ? 1 / (200 * K) : 0);
        pSaw = bS ? vSaw / (150 * K) / g : 0;
        pPul = bP ? vPul / (200 * K) / g : 0;
        pTri = 1 / (150 * K) / g;
    }
    triOffset = bT ? -4.601 : 0;                                    // U451A level shifter
    triScale  = bT ? 5.386 + 4.601 : 0;

    const bool lS = c.prog1 & 8, lT = c.prog1 & 16, lQ = c.prog1 & 32;
    {
        // R3133 160K saw, R3132 200K square, R3131 160K triangle, R3140 330
        const double g = 1 / 330.0 + 1 / (160 * K) + (lS ? 1 / (160 * K) : 0) + (lQ ? 1 / (200 * K) : 0);
        lSaw = lS ? vSaw / (160 * K) / g : 0;
        lSqr = lQ ? vPul / (200 * K) / g : 0;
        lTri = 1 / (160 * K) / g;
    }
    lfoTriOffset = lT ? -4.889 : 0;                                 // U380B
    lfoTriScale  = lT ? 4.941 + 4.889 : 0;
}

// Auto-Tune calibrates with a fixed current in place of MASTER TUNE's (R375, R376 to +5 V). The
// panel is at concert pitch where R104 gives the same current: a little below the middle.
double Analog::a440TunePosition()
{
    constexpr double want = kV5 / (1 * K + 2.21 * M);
    double lo = 0.01, hi = 0.99;
    for (int i = 0; i < 50; ++i)
    {
        const double m = 0.5 * (lo + hi), rb = 100 * K * m, rt = 100 * K - rb;
        (kV5 * divider (rt, par (rb, 1 * M)) / (1 * M) < want ? lo : hi) = m;
    }
    return 0.5 * (lo + hi);
}

double Analog::polyModRise (double amountCv, bool saw, bool triangle, bool pulse, double pulseWidthCv)
{
    // The networks, levels and OTA of updateCv() and tick(), over one cycle of oscillator B.
    const double iAbc = pnpCurrent (amountCv, 5.6 * K) / kVoices;
    if (iAbc <= 0 || ! (saw || triangle || pulse)) return 0;
    const double g = 1 / 330.0 + 1 / (150 * K) + (saw ? 1 / (150 * K) : 0) + (pulse ? 1 / (200 * K) : 0);
    const double width = std::clamp (pulseWidthCv * 0.523, 0.0, 5.0) * 0.2;
    constexpr int n = 400;
    double sum = 0;
    for (int i = 0; i < n; ++i)
    {
        const double x = (i + 0.5) / n;
        const double v = (saw ? 10 * x / (150 * K) : 0) + (pulse && x < width ? 13.5 / (200 * K) : 0)
                       + (triangle ? ((5.386 + 4.601) * (1 - std::fabs (2 * x - 1)) - 4.601) / (150 * K) : 0);
        const double out = swing (ota (iAbc, v / g) * 30 * K, -kLm348, kLm348);
        sum += std::exp2 (1.0105 * out / (301 * K) * (100 * K)); // R4357; 10 uA an octave, less the 1 % Auto-Tune takes out of the key voltages
    }
    return 1200 * std::log2 (sum / n);
}

void Analog::updateControls (const AnalogControl& c)
{
    // Mod wheel: the VCAs' current into R3113 10K || R2 100K, and the part of R2 below the wiper.
    // The wheel does not reach the pot's ends; a tenth of it is MAME's estimate by ear.
    constexpr double r2 = 100 * K, r3113 = 10 * K, travel = 0.1;
    i2vWheel = par (r3113, r2) * modWheel * travel;

    if (c.tuning)
        iPitch = kV5 / (1 * K + 2.21 * M); // R375, R376 in place of the wheel and MASTER TUNE
    else
    {
        const double rb = 100 * K * masterTune, rt = 100 * K - rb;
        const double iTune = rb <= 0 ? 0 : kV5 * divider (rt, par (rb, 1 * M)) / (1 * M); // R104, R377
        iPitch = iTune + wheelVolts (pitchWheel, wheelTravel()) / (100 * K);              // R3102
        iPitch += iOffset;
    }

    // Master volume: R113 loaded by R4535, from +5 V through R345 or the AMPLIFIER CV input.
    double vol = 0;
    if (volume > 0)
    {
        const double rTop = ampCvConnected ? 0 : 100.0, src = ampCvConnected ? ampCv : kV5;
        const double rb = 100 * K * volume, rt = 100 * K - rb;
        vol = src * divider (rTop + rt, par (rb, 100 * K));
    }
    iMaster = pnpCurrent (vol, 4.7 * K); // Q411, R4542
}

void Analog::commonControls (const AnalogControl& c, bool full)
{
    if (c.revision != lastRevision) { lastRevision = c.revision; cvDirty = true; }
    if (c.tuning != lastTuning) { lastTuning = c.tuning; controlsDirty = true; }
    if (c.gates != lastGates)
    {
        lastGates = c.gates;
        for (int i = 0; i < kVoices; ++i)
        {
            const bool g = (c.gates >> i) & 1;
            voices[i].filtEg.setGate (g);
            voices[i].ampEg.setGate (g);
        }
    }
    if (cvDirty) { updateCv (c); cvDirty = false; }
    if (controlsDirty) { updateControls (c); controlsDirty = false; }

    // Drift: one temperature walk for the board and a smaller one per oscillator, an
    // Ornstein-Uhlenbeck process with a ten minute time constant, stepped every 4096 samples.
    if (driftAmount > 0 && full && ++driftCount >= 4096)
    {
        driftCount = 0;
        const double k = 4096 * dtS / 600, n = std::sqrt (2 * k);
        boardT += -boardT * k + n * rng.gauss();
        for (auto& v : oscDrift) for (auto& x : v) x += -x * k + n * rng.gauss();
        // "There is also no temperature compensation" (service manual, 4-20): the CEM3320's cutoff
        // follows exp (-V / V_T), and V_T the absolute temperature. 13 cents per kelvin at 1 kHz.
        filterT = 298.15 / (298.15 + driftAmount * boardT);
    }

    // Glide, U381A: an OTA charging C376. sinh(dv / 2V_T) decays exponentially, so this is exact.
    {
        const double x = (glideTarget - glide) / (2 * kVT);
        if (std::fabs (x) > 1e-9)
        {
            const double a = std::fabs (x);
            double y;
            if (a > 30) { y = a + std::log (glideK); if (y < 20) y = std::asinh (std::sinh (std::min (a, 300.0)) * glideK); }
            else y = std::asinh (std::sinh (a) * glideK);
            glide = glideTarget - std::copysign (std::max (y, 0.0), x) * 2 * kVT;
        }
        else glide = glideTarget;
    }

    // Wheel modulation.
    double w = 0;
    if (full)
    {
        lfoPhase += lfoFreq * dtS;
        if (lfoPhase >= 1) lfoPhase -= std::floor (lfoPhase);
        const double t = lfoPhase < 0.5 ? 2 * lfoPhase : 2 - 2 * lfoPhase;
        const double lfo = lSaw * lfoPhase + (lfoPhase < 0.5 ? lSqr : 0) + lTri * (lfoTriScale * t + lfoTriOffset);
        // U374B: 0 / -15 V noise through R395 47K and R394 300K into R393 100K, clipped at 13 V,
        // centred by its trimmer, low-passed by C372.
        constexpr double nMin = -5.0, nMax = 13.0;
        const double n = modNoiseLag ((modNoise.tick() - 0.5) * (nMax - nMin));
        w = i2vWheel * (ota (iLfoVca, lfo) + ota (iModNoiseVca, n * divider (20 * K, 330.0)));
    }
    wmod = w;

    // Master summers.
    const double pitch = pitchLag (iPitch * 100 * K); // U367C, volts
    const bool wA = c.prog2 & 1, wB = c.prog2 & 2, wPa = c.prog2 & 4, wPb = c.prog2 & 8, wF = c.prog2 & 16, lo = c.prog2 & 32;
    const bool kbB = c.prog0 & 64, kbF = c.prog1 & 64;
    // U367C inverts the pitch sources and U368B inverts again; the glide and modulation pass two
    // inversions: everything adds.
    sumA = sumALag ((c.tuning ? 0 : glide) + (wA ? w * (100.0 / 182) : 0) + pitch);
    sumB = sumBLag ((kbB ? glide : 0) + (wB ? w * (100.0 / 182) : 0) + pitch - (lo ? kVplus * 100 / 200 : 0));
    filtSum = filtSumLag ((kbF ? glide : 0) + (wF ? w * (100 / 13.3) : 0) + c.cv[cvFiltCutoff] + filterCv - kVplus * 100 / 261);
    pwA = c.cv[cvOscAPw] + (wPa ? w * (100.0 / 15) : 0);
    pwBsum = (c.cv[cvOscBPw] + (wPb ? w * (100.0 / 15) : 0)) * 0.523;
}

void Analog::oscFreqs (Voice& v, int index, const AnalogControl& c, double pmod)
{
    constexpr double iFix = kVplus / (357 * K); // R4324, R4204
    for (int o = 0; o < 2; ++o)
    {
        double i = ((o ? sumB : sumA) + c.cv[size_t (cvOsc1A + 2 * index + o)]) / (100 * K) + iFix;
        if (o == 0) i += pmod;
        // Residual tempco after the chip's own compensation, estimated from the parts' kinds as
        // Lemus does for the Pro-One: 0.4 cent/K for the board, 0.3 cent rms per oscillator.
        i += driftAmount * (0.4 * boardT + 0.3 * oscDrift[index][o]) * (10e-6 / 1200);
        if (i != v.lastI[o]) { v.lastI[o] = i; v.freq[o] = v.osc[o].frequency (i); }
    }
}

void Analog::comparator (const Cem3340& o, double before, double step, double resetAt)
{
    // U435 compares the routed saw (0-10 V) with about 1.48 V: low above it, high below.
    constexpr double th = 0.148;
    if (step <= 0) return;
    if (before < th && before + step >= th) edges[edgeCount++] = { (th - before) / step, false };
    if (resetAt >= 0)
    {
        edges[edgeCount++] = { resetAt, true };
        const double t = resetAt + th / step;
        if (t < 1) edges[edgeCount++] = { t, false };
    }
    (void) o;
}

// ------------------------------------------------------------------------------------ one sample

void Analog::tickTuning (const AnalogControl& c)
{
    edgeCount = 0;
    commonControls (c, false);
    if (c.tuneOsc < 0) return;
    const int vi = c.tuneOsc >> 1, o = c.tuneOsc & 1;
    auto& v = voices[vi];
    oscFreqs (v, vi, c, 0);
    auto& osc = v.osc[o];
    const double step = std::min (v.freq[o] * dtS, 0.49), before = osc.phase;
    const double at = before + step >= 1 ? (1 - before) / step : -1;
    comparator (osc, before, step, at);
    osc.phase = before + step >= 1 ? before + step - 1 : before + step;
}

// U481, the output amplifier: a follower on +-15 V that swings 26 V peak to peak into R4544's 1K
// (NE5534 data sheet, typical; 24 V at least). Reached with VOLUME near 10 and loud chords.
static double ne5534 (double v)
{
    constexpr double top = 13, knee = 0.5;
    const double a = std::fabs (v);
    return a < top - knee ? v : std::copysign (top - knee * std::exp (-(a - (top - knee)) / knee), v);
}

// U477's outputs drive 25K trimmers and, through 39K, the common node. Such a current source gives
// less once its own output reaches the supply: V = i (25K || 39K) + 25/64 of the common voltage.
void Analog::limitVoices (double (&i)[kVoices]) const
{
    double sum = 0, most = 0;
    for (double x : i) { sum += x; most = std::max (most, std::fabs (x)); }
    if (most * nodeOwn + std::fabs (sum) * voiceGain * nodeMix < kOtaHigh - 0.3) return; // nearly always
    double want[kVoices];
    std::copy (i, i + kVoices, want);
    for (int round = 0; round < 6; ++round) // the common voltage depends on all five; settles quickly
    {
        sum = 0; for (double x : i) sum += x;
        const double common = sum * voiceGain * nodeMix;
        for (int k = 0; k < kVoices; ++k) i[k] = (swing (want[k] * nodeOwn + common, kOtaLow, kOtaHigh) - common) / nodeOwn;
    }
}

double Analog::tick (const AnalogControl& c, bool a440)
{
    edgeCount = 0;
    commonControls (c, true);

    // White noise, U430B: far into the OTA's limits, 10K load.
    const double nRaw = (0.5 - audioNoise.tick()) * 15;
    const double nAc = nRaw - noiseHp (nRaw);
    const double noiseV = iMixNoise > 0 ? 10 * K * ota (iMixNoise, nAc * divider (200 * K, 10 * K)) : 0;

    const bool pF = c.prog1 & 1, pP = c.prog1 & 2, pC = c.prog1 & 4;
    const bool sync = c.prog0 & 4;
    const double nIn = noiseV / kR4367;

    // Per voice for the parts worked out together; the spare lane repeats the last voice.
    double oscA[kLanes] {}, oscB[kLanes] {}, in[kLanes], pin12[kLanes], iCr[kLanes], ae[kLanes], y[kLanes];
    for (int i = 0; i < kVoices; ++i)
    {
        auto& v = voices[i];
        const double fe = v.filtEnv = v.filtEg.tick();
        ae[i] = v.ampEnv = v.ampEg.tick();

        oscFreqs (v, i, c, pF ? v.pmod / (301 * K) : 0); // R4357

        // Oscillator B first: the fall of its saw goes through U446C, C4107 200 pF and R4297 10K to
        // Q401, which pulls A's triangle (pin 10) to ground and restarts it. Pin 6, the chip's own hard
        // sync that only reverses the triangle, is not connected (SD431). It stays down for 2.6 us.
        const double stepB = std::min (v.freq[1] * dtS, 0.49), stepA = std::min (v.freq[0] * dtS, 0.49);
        const double beforeA = v.osc[0].phase, beforeB = v.osc[1].phase;
        double sB, tB, pB, sA, tA, pA;
        v.osc[1].tick (stepB, std::clamp (pwBsum, 0.0, 5.0) * 0.2, -1, Cem3340::none, sB, tB, pB);
        const double syncAt = v.osc[1].syncAt;
        const double pwAv = 52.3 * (pwA / 100 + (pP ? v.pmod / 30.1 : 0)); // R4162, R4163, R4172
        v.osc[0].tick (stepA, std::clamp (pwAv, 0.0, 5.0) * 0.2, syncAt, sync ? Cem3340::reset : Cem3340::none, sA, tA, pA);
        if (c.tuneOsc >= 0 && (c.tuneOsc >> 1) == i)
        {
            const int o = c.tuneOsc & 1;
            comparator (v.osc[o], o ? beforeB : beforeA, o ? stepB : stepA, v.osc[o].syncAt);
        }

        const double tV = triScale * tB + triOffset;

        // Poly-Mod, U422A and U428A into R4108 30K, buffered by U431A.
        double pm = 0;
        if (iPmodOsc > 0) pm += ota (iPmodOsc, pSaw * sB + pPul * pB + pTri * tV);
        if (iPmodEnv > 0) pm += v.pmodEnvVca (iPmodEnv, fe);
        v.pmod = swing (pm * 30 * K, -kLm348, kLm348); // U431A; the OTAs themselves go a little further

        // Mixer OTAs U464A and U464B: their output currents and the noise meet at U469 pin 1.
        oscA[i] = aSaw * sA - aPul * pA;
        oscB[i] = bSaw * sB - bPul * pB - bTri * tV;
        prngState ^= prngState << 13; prngState ^= prngState >> 17; prngState ^= prngState << 5;
        in[i] = nIn + filterNoise * 1.732 * (double (prngState) * (2.0 / 4294967296.0) - 1);

        // Cutoff: U433B sums and inverts, R4458/R4459 and FILT OFFSET set pin 12.
        const double iCut = (filtSum + c.cv[size_t (cvFilt1 + i)]) / (100 * K)
                          + v.filtEnvVca (iFiltEnv, fe)
                          + (pC ? v.pmod / (54.9 * K) : 0);          // R4181
        v.pin12 = v.cutoffLag (-std::clamp (iCut * v.cutoffGain, -13.5, 13.5)) * v.cutoffScale + v.cutoffOffset;

        pin12[i] = v.pin12 * filterT;
        iCr[i] = iRes * v.resGain;
    }
    for (const int o : { 0, 1 })
        if (iMix[o] > 0)
        {
            double t[kLanes];
            vtanh (Vec::load (o ? oscB : oscA) * Vec (1 / (2 * kVT))).store (t);
            for (int i = 0; i < kVoices; ++i) in[i] += kCa3280Iout * iMix[o] * voices[i].mixGain[o] * t[i];
        }
    for (int i = kVoices; i < kLanes; ++i) { in[i] = in[kVoices - 1]; pin12[i] = pin12[kVoices - 1]; iCr[i] = iCr[kVoices - 1]; }
    if (P5_REFERENCE & 1) for (int i = 0; i < kVoices; ++i) y[i] = voices[i].vcf.tick (in[i], 1 / kR4367, pin12[i], iCr[i]);
    else filters.tick (in, 1 / kR4367, pin12, iCr, y);

    double iVoice[kVoices];
    for (int i = 0; i < kVoices; ++i)
    {
        auto& v = voices[i];
        v.vcf.out = y[i];
        // Final VCA U477A, its current from Q410 through R4496 3.3K.
        const double iAmp = vcaCurrent (ae[i]);
        iVoice[i] = iAmp > 0 ? v.finalVca (iAmp, y[i]) : 0;
    }
    limitVoices (iVoice);
    double mix = 0;
    for (int i = 0; i < kVoices; ++i)
    {
        voices[i].vca = iVoice[i];
        mix += iVoice[i] * voices[i].volumeTrim;
    }
    // U480B and the output amplifier.
    const double tone = a440Lag ((c.a440 && a440) ? kV5 : 0) * a440Gain;
    const double vs = mix * voiceGain;
    const double shelf = (vs - shelfLag (vs)) * shelfGain;
    const double sum = vs + shelf + tone;
    // U477B's shot noise into the same load: all that is heard with the
    // voices closed. 4 q I over half the sample rate.
    const double hiss = iMaster > 0 ? masterNoise * std::sqrt (iMaster) * 1.732 * rng.bi() : 0;
    const double o = par (20 * K, 100 * K) * (masterVca (iMaster, sum) + hiss); // R4562, R4543 behind C4189
    const double u = swing (o, kOtaLow, kOtaHigh);
    return ne5534 (u - outHp (u));
}

} // namespace p5
