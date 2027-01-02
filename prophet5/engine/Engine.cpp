// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include <cstring>

namespace p5 {

namespace {

double besselI0 (double x)
{
    double s = 1, t = 1;
    for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; }
    return s;
}

} // namespace

Engine::Engine() { analog.setUnit (UnitSpread::make (1, 1)); }

void Engine::prepare (double hostRate)
{
    host = hostRate;
    factor = hostRate > 150000 ? 1 : hostRate > 75000 ? 2 : hostRate > 30000 ? 4 : 8;
    rate = host * factor;
    perSample = kCpuClock / rate;
    analog.prepare (rate);

    // Linear phase decimator: flat to 20 kHz (or 0.45 of the host rate), 90 dB down where it would
    // fold below that, with the oscillators' B-spline kernel (sinc^4) undone in the pass band.
    if (factor == 1) { fir.assign (1, 1.0f); latency = 2; }
    else
    {
        const double fp = std::min (20000.0, 0.45 * host), fsb = host - fp, fc = 0.5 * (fp + fsb);
        const double att = 90, beta = 0.1102 * (att - 8.7);
        int taps = int (std::ceil ((att - 8) / (2.285 * 2 * kPi * (fsb - fp) / rate))) | 1;
        taps = std::min (taps, 511);
        taps = (taps / (2 * factor)) * (2 * factor) + 1; // whole samples of delay at the host rate
        fir.assign (size_t (taps), 0.0f);
        std::vector<double> h (size_t (taps), 0.0);
        const int mid = taps / 2, grid = 2048;
        double sum = 0;
        for (int i = 0; i < taps; ++i)
        {
            double acc = 0;
            for (int g = 0; g < grid; ++g)
            {
                const double f = (g + 0.5) / grid * fc, x = kPi * f / rate;
                const double s = std::sin (x) / x;
                acc += std::cos (2 * kPi * f / rate * (i - mid)) / (s * s * s * s);
            }
            const double w = besselI0 (beta * std::sqrt (1 - std::pow (double (i - mid) / (mid + 0.5), 2))) / besselI0 (beta);
            h[size_t (i)] = acc * w;
            sum += h[size_t (i)];
        }
        for (size_t i = 0; i < h.size(); ++i) fir[i] = float (h[i] / sum);
        latency = (mid + 2 + factor / 2) / factor;
    }
    hist.assign (fir.size() * 2, 0.0f);
    histPos = 0;
}

void Engine::loadRoms (const RomSet& r) { board.loadRom (r); }

void Engine::setUnit (uint32_t seed, double spread)
{
    analog.setUnit (UnitSpread::make (seed, spread));
    analog.setNoiseSeed (seed);
}

void Engine::tuneTick()
{
    analog.tickTuning (board.control());
    for (int i = 0; i < analog.edgeCount; ++i)
        board.queueComparator (uint64_t (cycle + analog.edges[i].at * perSample), analog.edges[i].level);
    cycle += perSample;
    board.runUntil (uint64_t (cycle));
}

bool Engine::powerOn (bool fast)
{
    leaveLibrary();
    board.powerOn (false);
    analog.reset();
    cycle = 0;
    scriptLen = scriptPos = 0;
    std::fill (hist.begin(), hist.end(), 0.0f);
    if (! ready() || ! fast) return ready();

    // Auto-Tune takes about 6.5 s of machine time.
    bool started = false;
    const int64_t limit = int64_t (rate * 30);
    for (int64_t i = 0; i < limit; ++i)
    {
        tuneTick();
        if (tuning()) started = true;
        else if (started)
        {
            for (int64_t k = 0; k < int64_t (rate * 0.15); ++k) tuneTick(); // recall program 1-1
            return true;
        }
    }
    return false;
}

void Engine::stepScript()
{
    scriptLeft -= 1 / rate;
    if (scriptLeft > 0) return;
    if (scriptPos >= scriptLen) { scriptLen = scriptPos = 0; board.protectMemory (false); if (lendOnce) leaveLibrary(); return; }
    const auto& p = script[scriptPos++];
    if (p.sw >= 0) board.setSwitch (p.sw, p.down);
    scriptLeft = p.seconds;
}

void Engine::beginScript()
{
    for (int i = 0; i < kSwitchBits; ++i)
        if (i == swBankSelect || i == swRecord || (i >= swPs1 && i <= swPs8)) board.setSwitch (i, false);
    scriptPos = 0;
    scriptLen = 0;
    scriptLeft = 0;
    script[scriptLen++] = { -1, false, 0.01 };
}

void Engine::addPress (int sw)
{
    script[scriptLen++] = { sw, true, 0.03 };
    script[scriptLen++] = { sw, false, 0.03 };
}

void Engine::selectProgram (int p)
{
    p = std::clamp (p, 0, 39);
    leaveLibrary();
    beginScript();
    // Each press of BANK SELECT steps to the next bank; the firmware keeps the bank in RAM at 1090h.
    const int bank = std::min<int> (board.ram()[0x90], 4);
    for (int i = (p / 8 - bank + 5) % 5; i > 0; --i) addPress (swBankSelect);
    addPress (swPs1 + p % 8);
}

void Engine::selectLibrary (int id, const Board::Program& data)
{
    const int slot = currentProgram();
    libraryId = id;
    board.lend (slot, data);
    board.protectMemory (true);
    beginScript();
    if (board.ram()[0x84] & 1) addPress (swRecord); // RECORD is lit: put it out, or the next press would store
    addPress (swPs1 + slot % 8);
}

void Engine::recallInstead (const Board::Program& data)
{
    selectLibrary (-1, data);
    lendOnce = true;
}

void Engine::resumeLibrary (int id, const Board::Program& data)
{
    libraryId = id;
    board.lend (currentProgram(), data);
}

void Engine::pressSwitch (int sw, bool down)
{
    if (down && (sw == swBankSelect || (sw >= swPs1 && sw <= swPs8))) leaveLibrary();
    board.setSwitch (sw, down);
}

double Engine::tick()
{
    if (scriptLen) stepScript();
    if (cassPlay)
    {
        const auto i = size_t (cassPlayPos);
        if (i >= cassPlayLen) { cassPlay = nullptr; board.setCassetteIn (true); }
        else
        {
            const float x = cassPlay[i];
            if (x > 0.05f) cassLevel = true; else if (x < -0.05f) cassLevel = false;
            board.setCassetteIn (cassLevel);
            cassPlayPos += cassPlayStep;
        }
    }
    // Both halves cover the same interval: the analog boards take the control voltages as the
    // firmware left them, then the CPU runs through the interval and sees the comparator's edges
    // at their own times.
    const double y = analog.tick (board.control(), board.control().a440 && board.a440Level());
    for (int i = 0; i < analog.edgeCount; ++i)
        board.queueComparator (uint64_t (cycle + analog.edges[i].at * perSample), analog.edges[i].level);
    cycle += perSample;
    board.runUntil (uint64_t (cycle));
    return y;
}

void Engine::process (float* out, int n)
{
    const size_t taps = fir.size();
    const float scale = float (1 / kVoltsFullScale);
    for (int i = 0; i < n; ++i)
    {
        for (int k = 0; k < factor; ++k)
        {
            const float y = float (tick());
            hist[histPos] = hist[histPos + taps] = y;
            if (++histPos == taps) histPos = 0;
        }
        const float acc = dot (hist.data() + histPos, fir.data(), taps);
        out[i] = acc * scale; // as it is: no limiter, no clipping
        if (cassRec && cassRecLen < cassRecCap) cassRec[cassRecLen++] = board.cassetteOut() ? 0.5f : -0.5f;
    }
}

void Engine::keyOn (int note, int velocity)
{
    const int k = note - kLowestNote;
    if (k < 0 || k >= kKeys) return;
    if (velocity == 0) { keyOff (note); return; }
    ++heldCount[k];
    board.setKey (k, true);
}

void Engine::keyOff (int note)
{
    const int k = note - kLowestNote;
    if (k < 0 || k >= kKeys) return;
    if (heldCount[k] > 0 && --heldCount[k] > 0) return;
    board.setKey (k, false);
}

void Engine::allKeysUp()
{
    for (auto& h : heldCount) h = 0;
    board.allKeysUp();
}

Engine::Saved Engine::save()
{
    Saved v;
    v.board = board.save();
    v.glide = analog.glideVolts();
    return v;
}

void Engine::restore (const Saved& v)
{
    leaveLibrary();
    scriptLen = scriptPos = 0;
    board.restore (v.board);
    cycle = double (v.board.cycles);
    allKeysUp();
    for (int i = 0; i < kSwitchBits; ++i) board.setSwitch (i, false);
    analog.reset();
}

} // namespace p5
