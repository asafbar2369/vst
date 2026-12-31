#include "calvin/calvin.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace k2 {

namespace {

constexpr int kTaps = 16, kPhases = 512, kCoefBits = 24;
constexpr int kReach = 6;  // the filter is 0 from here on, in words

// One row per fraction of a word: a sum of cosines, 12 words wide. From the fork by leonardolopezchavira, who measured the
// response on recordings of a K2000 (OS 3.87): the harmonics
// of its Default Program at four pitches, and the white noise of this chip at three rates, all on one curve. Of half the rate of the
// words, 0.2 is 0.45 dB up, 0.5 is 0.4 dB down, 0.78 1.7 dB, 0.86 5 dB and 0.94 10 dB down. Whole numbers, so that every compiler
// gives the same sound.
std::vector<int32_t> makeFilter() {
    constexpr double pi = 3.14159265358979323846;
    constexpr double cosines[] = {.083192, .176284, .168198, .161124, .168857, .10973, .027981, .001094,
                                  .00003, -.000023, .000015, -.000013, 0, .000007, -.000013};
    std::vector<int32_t> table;
    for (int q = 0; q <= kPhases; ++q) {
        double h[kTaps] = {}, sum = 0;
        for (int k = 0; k < kTaps; ++k) {
            const double d = double(q) / kPhases - (k + 1 - kTaps / 2);
            for (int n = 0; std::abs(d) < kReach && n < int(std::size(cosines)); ++n) h[k] += cosines[n] * std::cos(pi * n * d / kReach);
            sum += h[k];
        }
        for (double v : h) table.push_back(int32_t(std::lround(v / sum * (1 << kCoefBits))));
    }
    return table;
}

}  // namespace

Calvin::Calvin(std::vector<int16_t> rom, const int16_t* ram, size_t ramWords)
    : rom_(std::move(rom)), ram_(ram), ramWords_(ramWords), filter_(makeFilter()), words_(0x8000) {
    reset();
}

void Calvin::reset() {
    std::fill(words_.begin(), words_.end(), uint16_t(0));
    for (int n = 0; n < kVoices; ++n) {
        voices_[n] = Voice{};
        voices_[n].random = 0x9E3779B9u * uint32_t(n + 1);
    }
}

uint16_t Calvin::read(uint32_t offset) const {
    // What the K2000's own diagnostic in the engine ROM expects of the chip: a number of its own (ROM $B4524), and its work memory of
    // 192 long words, which are written as one and read back as two halves, each in the low word of a long word (ROM $B3DDC).
    if (offset == 0x4A0) return 0x0531;
    if (offset == 0x4A2) return 0x5109;
    if (offset >= 0x800 && offset < 0xE00) return offset & 2 ? words_[((offset & ~7u) | (offset >> 1 & 2)) >> 1] : uint16_t(0);
    return offset == 0x402 ? uint16_t(words_[offset >> 1] | 0x40) : words_[offset >> 1];
}

void Calvin::write(uint32_t offset, uint16_t value) {
    words_[offset >> 1] = value;
    if (offset >= kVoices * 32) return;
    Voice& v = voices_[offset >> 5];
    if ((offset & 31) == 0x02) {
        // The glide of a running voice can reach another sample. The OS then writes the loop point, the end and, last, the
        // start, and then the rate for the new sample. The voice goes on there at once.
        if (v.running && v.mode != 3) {
            begin(v, &words_[offset >> 5 << 4]);
            v.moved = true;
        }
    } else if ((offset & 31) == 0x12) {  // 1.15; glides while the voice runs. The chip's own way there is not known
        v.from = v.rate;
        v.to = int64_t(value) << 17;
        v.step = 0;
        if (!v.running || v.moved) {  // the old rate belongs to the old sample
            v.moved = false;
            v.rate = v.to;
            v.step = kRamp;
        }
    } else if ((offset & 31) == 0x16) {
        const bool run = value & 1;
        if (run && !v.running) begin(v, &words_[offset >> 5 << 4]);
        v.running = run;
        // Bit 5 starts the next voice too: the other side of a stereo layer. The OS gives that voice all its numbers but no
        // run bit of its own, and stops it by itself.
        if (const uint32_t next = (offset >> 5) + 1; run && value & 0x20 && next < kVoices && !voices_[next].running) {
            begin(voices_[next], &words_[next << 4]);
            voices_[next].running = true;
        }
    }
}

void Calvin::begin(Voice& v, const uint16_t* reg) {
    const auto address = [reg](int i) { return uint32_t(reg[i]) << 16 | reg[i + 1]; };
    const bool ram = address(2) >= kRam;
    const int64_t base = ram ? kRam : 0, size = int64_t(ram ? ramWords_ : rom_.size());
    v.data = ram ? ram_ : rom_.data();
    v.start = address(0) - base;
    v.end = address(2) - base;
    v.loop = address(4) - base;
    v.mode = reg[11] >> 1 & 3;
    v.sounding = v.end < size && std::min(v.loop, v.start) >= 0 && v.loop <= v.end;
    // Backwards, the start may lie above the end: some drums of setup ROM v6.0 play once down to a loop of a single word.
    v.sounding = v.sounding && (v.mode == 1 ? v.start >= v.loop && v.start < size && v.start <= v.loop + v.end : v.start <= v.end);
    if (v.mode == 1) {  // down from the start to the loop point, then again from the end
        v.mirror = v.loop + v.end;
        v.start = v.mirror - v.start;
    } else if (v.mode == 2) {  // up to the end and down again; neither turning point is played twice
        v.mirror = v.end;
        v.end = std::max(v.end, 2 * v.end - v.loop - 1);
    } else if (v.mode == 3) {
        v.start = v.drawn = kTaps;
        v.loop = 0;
        v.end = UINT32_MAX;
        v.sounding = true;
    }
    v.position = uint64_t(v.start) << 32;
    v.looped = v.moved = false;
    if (v.mode == 3) draw(v);
}

// Random words up to the last one the filter needs. How the chip makes them is not known; these are Marsaglia's xorshift.
void Calvin::draw(Voice& v) {
    for (; int32_t(v.drawn - uint32_t(v.position >> 32)) <= kTaps / 2; ++v.drawn) {
        v.random ^= v.random << 13;
        v.random ^= v.random >> 17;
        v.random ^= v.random << 5;
        v.noise[v.drawn % kTaps] = int16_t(v.random >> 16);
    }
}

int Calvin::word(const Voice& v, int64_t at) const {
    if (v.mode == 3) return v.noise[at % kTaps];
    if (v.mode == 1 || (v.mode == 2 && at > v.mirror)) at = (v.mode == 1 ? v.mirror : 2 * v.mirror) - at;
    return v.data[at];
}

int32_t Calvin::interpolate(const Voice& v) const {
    const int64_t at = int64_t(v.position >> 32) - (kTaps / 2 - 1);
    const int64_t loop = v.loop, end = v.end, first = v.looped ? loop : std::min(v.loop, v.start);
    const uint32_t fraction = uint32_t(v.position);
    const int32_t* row = &filter_[size_t(fraction >> 23) * kTaps];
    const int64_t blend = fraction & 0x7FFFFF;
    int64_t sum = 0;
    const auto coefficient = [&](int k) { return row[k] + ((row[k + kTaps] - row[k]) * blend >> 23); };
    // Nearly always the 16 words lie side by side in memory. The rest is the general case; both give the same number.
    const bool inside = at >= first && at + kTaps - 1 <= end;
    if (inside && (v.mode == 0 || (v.mode == 2 && at + kTaps - 1 <= v.mirror))) {
        for (int k = 0; k < kTaps; ++k) sum += coefficient(k) * v.data[at + k];
    } else if (inside && v.mode == 1) {
        for (int k = 0; k < kTaps; ++k) sum += coefficient(k) * v.data[v.mirror - at - k];
    } else {  // across an end: before the start its first word stands still, and behind the end the loop goes round
        const int64_t length = end - loop + 1;
        int64_t i = at > end ? loop + (at - loop) % length : at >= first || !v.looped ? at : end - (end - at) % length;
        for (int k = 0; k < kTaps; ++k) {
            const int64_t place = std::max(i, first);
            sum += coefficient(k) * (v.mode == 0 ? v.data[place] : word(v, place));
            if (++i > end) i = loop;
        }
    }
    // 16-bit words to 2^31 full scale, less 6 dB: the level into the DSP that fits the recordings (NOTES.md)
    return int32_t(std::clamp<int64_t>(sum >> (kCoefBits - 15), INT32_MIN, INT32_MAX));
}

void Calvin::sample(int32_t out[kVoices], const bool asleep[kVoices]) {
    for (int n = 0; n < kVoices; ++n) {
        Voice& v = voices_[n];
        out[n] = 0;
        if (!v.running || !v.sounding) continue;
        if (!asleep || !asleep[n]) out[n] = interpolate(v);
        advance(v);
    }
}

void Calvin::advance(Voice& v) {
    if (v.step < kRamp) v.rate = v.from + (v.to - v.from) * ++v.step / kRamp;
    v.position += uint64_t(v.rate);
    while (int64_t(v.position >> 32) > v.end) {
        v.position -= uint64_t(v.end - v.loop + 1) << 32;
        v.looped = true;
    }
    if (v.mode == 3) draw(v);
}

void Calvin::past(int n, int32_t* out, int count) const {
    Voice v = voices_[n];
    if (!v.running || !v.sounding) return void(std::fill(out, out + count, 0));
    if (v.mode != 3) {
        const int64_t first = (v.looped ? v.loop : std::min(v.loop, v.start)) << 32, length = (v.end - v.loop + 1) << 32;
        int64_t at = int64_t(v.position) - v.rate * count;
        if (at < first) at = v.looped ? first + ((at - first) % length + length) % length : first;
        v.position = uint64_t(at);
    }
    for (int i = 0; i < count; ++i) {
        out[i] = interpolate(v);
        advance(v);
    }
}

}  // namespace k2
