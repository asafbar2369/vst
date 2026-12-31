#include "hobbes/hobbes.h"

#include <cstring>

namespace k2 {

void Hobbes::reset() {
    std::memset(words_, 0, sizeof words_);
    for (auto& chip : program_)
        for (auto& routine : chip)
            for (Step& s : routine) s = decodeStep(0);
    for (auto& chip : rows_)
        for (Row& r : chip) r = {0, 0, 0, kRamp, 0};
    for (bool& s : stale_) s = true;
    for (int& i : idle_) i = 0;
}

void Hobbes::write(int chip, uint32_t offset, uint16_t v) {
    const uint16_t previous = words_[chip][offset >> 1];
    const bool changed = previous != v;
    words_[chip][offset >> 1] = v;
    if (offset >= 0x400) {
        const uint32_t i = (offset - 0x400) >> 1;
        program_[chip][i >> 3][i & 7] = decodeStep(uint32_t(words_[chip][0x300 >> 1] & 0x3F) << 16 | v);
        for (bool& s : stale_) s = true;
        for (int& idle : idle_) idle = 0;
    } else if (offset < 0x300) {
        Row& r = rows_[chip][offset >> 4];
        idle_[offset >> 5] = 0;
        // translate() depends on the row's +4 configuration and whether
        // either output on chip 1 is enabled, not the live pan/gain bits.
        // A pan/gain change that keeps an output enabled does not require
        // rebuilding its DSP program on the audio thread.
        if (changed && ((offset & 15) == 4 ||
                        ((offset & 15) == 6 && chip == 1 && ((previous == 0) != (v == 0)))))
            stale_[offset >> 5] = true;
        switch (offset & 15) {
            case 0: r = {r.code, unwrapCode(v), r.code, 0, r.state}; break;
            case 2: r.from = r.to = r.code = unwrapCode(v); r.step = kRamp; break;
            case 4: r.state = 0; break;  // inferred: oscillators start at phase 0 with the note
        }
    }
}

// The way from one coefficient to the next. The chip's own is not known: the OS writes averages of the raw codes
// between its 20 ms ticks, so a straight line in codes is the likely one.
int32_t Hobbes::glide(int32_t from, int32_t to, int step) { return from + int32_t(int64_t(to - from) * step / kRamp); }

void Hobbes::renew(int n) {
    const uint16_t config[4] = {words_[0][n * 16 + 2], words_[0][n * 16 + 10], words_[1][n * 16 + 2], words_[1][n * 16 + 10]};
    const bool heard[2] = {words_[1][n * 16 + 3] != 0, words_[1][n * 16 + 11] != 0};
    good_[n] = translate(program_, config, heard, n, compact_[n]);
    stale_[n] = false;
}

bool Hobbes::asleep(int n) const {
    const int32_t lowest = unwrapCode(0x4000);
    return sleeps && idle_[n] >= kSleep && rows_[1][2 * n].code == lowest && rows_[1][2 * n + 1].code == lowest;
}

void Hobbes::catchUp(int n, const int32_t in[kCatchUp]) {
    int64_t unheard[8] = {};
    if (connected(n))
        for (int i = 0; i < kCatchUp; ++i) voice(n, in[i], unheard);
}

int Hobbes::interpreted() const {
    int count = 0;
    for (int n = 0; n < kVoices; ++n) count += connected(n) && !stale_[n] && !good_[n];
    return count;
}

int Hobbes::longest() const {
    int most = 0;
    for (int n = 0; n < kVoices; ++n)
        if (connected(n) && !stale_[n] && compact_[n].count > most) most = compact_[n].count;
    return most;
}

void Hobbes::sample(const int32_t in[kVoices], int64_t out[8], const bool asleepSnapshot[kVoices]) {
    std::memset(out, 0, 8 * sizeof *out);
    for (int n = 0; n < kVoices; ++n) {
        if (connected(n) && !(asleepSnapshot ? asleepSnapshot[n] : asleep(n))) voice(n, in[n], out);
        if (idle_[n] < kSleep) ++idle_[n];
    }
}

void Hobbes::voice(int n, int64_t in, int64_t out[8]) {
    Row* rows[4] = {&rows_[0][2 * n], &rows_[0][2 * n + 1], &rows_[1][2 * n], &rows_[1][2 * n + 1]};
    for (Row* r : rows)
        if (r->step < kRamp) r->code = glide(r->from, r->to, ++r->step);
    if (stale_[n]) renew(n);
    int64_t y[2];
    bool valid[2];
    if (translates && good_[n]) {
        VoiceProgram& p = compact_[n];
        const int32_t code[4] = {rows[0]->code, rows[1]->code, rows[2]->code, rows[3]->code};
        int64_t state[4] = {rows[0]->state, rows[1]->state, rows[2]->state, rows[3]->state};
        runVoice(p, in, code, state, y);
        for (int k = 0; k < 4; ++k) rows[k]->state = state[k];
        valid[0] = p.hasOut[0];
        valid[1] = p.hasOut[1];
    } else {
        interpret(n, in, y, valid);
    }
    for (int k = 0; k < 2; ++k) {
        const int w = words_[1][n * 16 + 3 + 8 * k];
        if (!w || !valid[k]) continue;
        const int less = w & 7, gain = w >> 4 & 7, pair = w >> 6 & 6;
        out[pair] += y[k] * 16 >> (gain + (w & 8 ? 0 : less));
        out[pair + 1] += y[k] * 16 >> (gain + (w & 8 ? less : 0));
    }
}

// The microcode step by step: what translate() must agree with.
void Hobbes::interpret(int n, int64_t in, int64_t heard[2], bool valid[2]) {
    struct { bool valid; int bus; int64_t value; } wrote[4];
    int64_t previous = 0;
    RowRegs regs;
    for (int k = 0; k < 4; ++k) {
        const int chip = k >> 1, index = 2 * n + (k & 1);
        Row& row = rows_[chip][index];
        const int config = words_[chip][index * 8 + 2], bus = config >> 4 & 7;

        int64_t main = bus == n % 3 * 2 ? in : 0;
        if (bus == 6) main = previous;
        else
            for (int m = 0; m < k; ++m)  // a write comes too late for the next row of the same chip
                if (wrote[m].valid && wrote[m].bus == bus && (m < k - 1 || m >> 1 < chip)) main = wrote[m].value;

        if (!(k & 1)) regs = RowRegs{};
        int64_t y = 0;
        wrote[k].valid = runRow(program_[chip][config >> 10 & 31], regs, main >> (config >> 8 & 3), previous, row.state,
                                rows_[chip][index ^ 1].state, row.code, y);
        wrote[k].bus = config >> 1 & 7;
        wrote[k].value = y;
        if (wrote[k].valid) previous = y;
        if (chip) heard[k & 1] = y, valid[k & 1] = wrote[k].valid;
    }
}

}  // namespace k2
