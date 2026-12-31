// OS v1.0C playing its factory programs through the emulated sound chips.
#include <algorithm>
#include <cmath>
#include <vector>

#include "check.h"
#include "hobbes_ref.h"
#include "k2/output.h"
#include "k2_firmware.h"

namespace {

using Frame = std::array<double, 8>;

std::vector<Frame> render(k2::Machine& m, double seconds, int block = 4096) {
    std::vector<Frame> v(size_t(seconds * 48000));
    for (size_t i = 0; i < v.size(); i += size_t(block))
        m.render(reinterpret_cast<double(*)[8]>(v.data() + i), int(std::min(size_t(block), v.size() - i)));
    return v;
}

std::vector<std::array<float, 2>> mix(const std::vector<Frame>& v) {
    k2::Output o;
    std::vector<std::array<float, 2>> out(v.size());
    for (size_t i = 0; i < v.size(); ++i) o.process(v[i].data(), out[i].data());
    return out;
}

double rms(const std::vector<std::array<float, 2>>& v, int side, double from, double to) {
    double sum = 0;
    const auto a = size_t(from * 48000), b = std::min(size_t(to * 48000), v.size());
    for (size_t i = a; i < b; ++i) sum += double(v[i][size_t(side)]) * v[i][size_t(side)];
    return std::sqrt(sum / double(b - a));
}

void send(k2::Machine& m, std::initializer_list<int> bytes) {
    std::vector<uint8_t> v;
    for (int b : bytes) v.push_back(uint8_t(b));
    CHECK(m.midi(v.data(), int(v.size())));
}

void choose(k2::Machine& m, int program) {
    send(m, {0xB0, 0, program / 100, 0xB0, 32, program / 100, 0xC0, program % 100});
    m.run(1000 * kMs);
}

std::unique_ptr<k2::Machine> playing(int program) {
    auto m = running();
    if (m) m->effects = false;
    if (m) choose(*m, program);
    return m;
}

uint64_t hashOf(const std::vector<Frame>& v, double scale = 2147483648.) {  // dry sound is whole numbers of 1 / 2^31
    Fnv f;
    for (const Frame& x : v)
        for (double y : x) f.add(int64_t(y * scale));
    return f.h;
}

uint64_t loadedEffect(const k2::Machine& m) {
    Fnv f;
    for (int k = 0; k < 240; ++k)
        if (k != 2 && k != 3 && k != 8 && k != 9) f.add(m.fx.effect()[k]);  // those four belong to the sweep
    return f.h;
}

uint64_t effectRef(uint32_t number) {
    for (const RefCase& c : refCases("load", "fx_ref.txt"))
        if (c.a == number) return c.hash;
    return 0;
}

std::unique_ptr<k2::Machine> withEffects(int program) {
    auto m = running(testOs(), Factory | Effects);
    if (m) choose(*m, program);
    return m;
}

}  // namespace

TEST(snd_note_sounds_and_ends) {
    auto m = playing(98);
    if (!m) return;
    send(*m, {0x90, 60, 100});
    const auto on = mix(render(*m, 1));
    CHECK(rms(on, 0, .5, 1) > .01 && rms(on, 1, .5, 1) > .01);
    send(*m, {0x80, 60, 64});
    const auto off = mix(render(*m, 5.5));
    CHECK(rms(off, 0, 5, 5.5) < 1e-4 && rms(off, 1, 5, 5.5) < 1e-4);
}

TEST(snd_pitch) {
    auto m = playing(31);
    if (!m) return;
    send(*m, {0x90, 69, 100});
    const auto v = mix(render(*m, 1));
    double best = 0, at = 0;
    for (int f = 100; f < 3000; ++f) {
        double re = 0, im = 0;
        for (size_t i = 4800; i < v.size(); i += 4) {
            const double p = 2 * 3.14159265358979 * f * double(i) / 48000;
            re += double(v[i][0]) * std::cos(p);
            im += double(v[i][0]) * std::sin(p);
        }
        if (re * re + im * im > best) best = re * re + im * im, at = f;
    }
    if (at < 435 || at > 445) std::printf("  strongest at %.0f Hz\n", at);
    CHECK(at >= 435 && at <= 445);
}

TEST(snd_stereo) {
    auto m = playing(84);
    if (!m) return;
    send(*m, {0x90, 60, 100});
    const auto v = mix(render(*m, 2));
    int crossings = 0;
    bool left = false;
    for (int i = 1; i < 40; ++i) {
        const bool now = rms(v, 0, i * .05, i * .05 + .05) > rms(v, 1, i * .05, i * .05 + .05);
        crossings += i > 1 && now != left;
        left = now;
    }
    CHECK(crossings >= 2);
    auto n = playing(98);
    send(*n, {0x90, 60, 100});
    for (const Frame& x : render(*n, 1)) CHECK(x[0] == x[1]);
}

TEST(snd_block_size) {
    uint64_t seen[3];
    int i = 0;
    for (int block : {1, 64, 4096}) {
        auto m = playing(84);
        if (!m) return;
        m->effects = true;
        send(*m, {0x90, 60, 100});
        seen[i++] = hashOf(render(*m, 1, block));
    }
    CHECK(seen[0] == seen[1] && seen[1] == seen[2]);
}

TEST(snd_too_many_notes) {
    auto m = playing(98);
    if (!m) return;
    for (int k = 40; k < 80; ++k) send(*m, {0x90, k, 100});
    CHECK(rms(mix(render(*m, 1)), 0, .5, 1) > .01);
    for (int k = 40; k < 80; ++k) send(*m, {0x80, k, 64});
    CHECK(rms(mix(render(*m, 8)), 0, 7.5, 8) < 1e-4);
    send(*m, {0x90, 60, 100});
    CHECK(rms(mix(render(*m, 1)), 0, .5, 1) > .01);
}

TEST(snd_broken_midi) {
    auto m = playing(98);
    if (!m) return;
    const auto silentThenPlays = [&] {
        CHECK(rms(mix(render(*m, 1)), 0, 0, 1) < 1e-4);  // or the check below would hear something else
        send(*m, {0x90, 60, 100});
        CHECK(rms(mix(render(*m, 1)), 0, .5, 1) > .01);
        send(*m, {0x80, 60, 64});
        m->run(5000 * kMs);
    };
    send(*m, {60, 100, 3, 0x90, 60});  // stray data, half a note
    silentThenPlays();
    std::vector<uint8_t> endless(1000, 0x11);  // SysEx without an end
    endless[0] = 0xF0;
    CHECK(m->midi(endless.data(), 1000));
    silentThenPlays();
    Draws draw;
    for (uint8_t& b : endless) b = uint8_t(uint32_t(draw.next()) >> 24);  // leaves notes on
    CHECK(m->midi(endless.data(), 1000));
    m->run(2000 * kMs);
    m->powerOn();
    m->run(3000 * kMs);
    choose(*m, 98);
    silentThenPlays();
}

TEST(snd_hash) {  // changes only with the sound; the same on every compiler
    // Of the factory programs, and of the tests' own (own_bank.h), as this emulator made them: no measure of a real K2000.
    struct Known { int program; uint64_t hash; };
    const std::vector<Known> known = noFactoryBank() ? std::vector<Known>{{98, 0xBA841E0A75AB3B71}, {84, 0x553816943DDE0E70}} : std::vector<Known>{{98, 0x16C5C167AF5D0C85}, {84, 0x1018426E5B88FD85}};
    for (const auto& k : known) {
        auto m = playing(k.program);
        if (!m) return;
        send(*m, {0x90, 60, 100});
        const uint64_t h = hashOf(render(*m, 1));
        if (h != k.hash) std::printf("  FAIL program %d: hash 0x%016llX\n", k.program, static_cast<unsigned long long>(h));
        CHECK(h == k.hash);
    }
}

TEST(snd_hash_effect) {  // the same with the effects unit
    if (!need(V1 | Factory | Effects)) return;
    const struct { int program; uint64_t hash; } known[] = {{98, 0xA5E6A5D24EB0F3B3}, {84, 0x88AF5FDCC3CD48B1}};
    for (const auto& k : known) {
        auto m = withEffects(k.program);
        if (!m) return;
        m->fx.arithmetic().exact = true;  // the hashes are from before the 20-bit words
        send(*m, {0x90, 60, 100});
        const uint64_t h = hashOf(render(*m, 1), 1099511627776.);
        if (h != k.hash) std::printf("  FAIL program %d: hash 0x%016llX\n", k.program, static_cast<unsigned long long>(h));
        CHECK(h == k.hash);
    }
}

TEST(snd_effect_follows_program) {
    auto m = running(testOs(), Factory | Effects);
    if (!m) return;
    const int cases[][2] = {{98, 1}, {17, 9}, {4, 32}, {31, 2}};  // program, effect; none of them moves a parameter
    for (const auto& c : cases) {
        choose(*m, c[0]);
        CHECK_EQ(loadedEffect(*m), effectRef(uint32_t(c[1])));
    }
    const int levels[][3] = {{98, 0x78, 0x7A}, {84, 0x7B, 0x77}};  // 51 and 48 % wet: OS table $536E
    for (const auto& c : levels) {
        choose(*m, c[0]);
        CHECK_EQ(m->scanner.dry(), c[1]);
        CHECK_EQ(m->scanner.effect(), c[2]);
    }
}

TEST(snd_reverb_tail) {
    double after[2];
    for (bool effects : {false, true}) {
        auto m = withEffects(98);
        if (!m) return;
        m->effects = effects;
        send(*m, {0x90, 60, 100});
        const double loud = rms(mix(render(*m, 1)), 0, .5, 1);
        send(*m, {0x80, 60, 64});
        after[effects] = 20 * std::log10(rms(mix(render(*m, 2.1)), 0, 2, 2.1) / loud + 1e-10);
    }
    std::printf("  effect: 2 s after key-up %.0f dB, without the unit %.0f\n", after[1], after[0]);
    CHECK(after[1] > -60 && after[1] - after[0] > 20);
}

TEST(snd_fast_program_changes) {
    for (bool notes : {false, true}) {
        auto m = withEffects(98);
        if (!m) return;
        for (int i = 0; i < 40; ++i) {
            const int program = i < 39 ? i * 37 % 99 + 1 : 31;
            send(*m, {0xB0, 0, 0, 0xB0, 32, 0, 0xC0, program});
            if (notes) send(*m, {0x90, 40 + i, 100});
            m->run(30 * kMs);
        }
        for (int i = 0; notes && i < 40; ++i) send(*m, {0x80, 40 + i, 64});
        m->run(2000 * kMs);  // no further change: nothing repairs what the burst broke
        CHECK_EQ(loadedEffect(*m), effectRef(2));
        send(*m, {0x90, 60, 100});
        CHECK(rms(mix(render(*m, 1)), 0, 0, 1) > .01);
    }
}

TEST(snd_power_cycle_effect) {
    auto m = withEffects(98);
    if (!m) return;
    send(*m, {0x90, 60, 100});
    m->run(1000 * kMs);
    const uint64_t effect = loadedEffect(*m);
    CHECK(rms(mix(render(*m, .5)), 0, 0, .5) > .01);
    m->powerOn();
    CHECK(rms(mix(render(*m, 4)), 0, 0, 4) < 1e-6);
    choose(*m, 98);
    CHECK_EQ(loadedEffect(*m), effect);
}

TEST(snd_finished_voices_sleep) {
    auto a = running(), b = running();
    if (!a) return;
    b->hobbes.sleeps = false;
    a->effects = b->effects = false;
    uint32_t x = 5;
    int slept = 0;
    double p[480][8], q[480][8], worst = 0, loudest = 0;
    for (int i = 0; i < 1500; ++i) {  // 15 s: bursts of notes from 5 programs, with gaps in which voices finish
        const int burst = i % 300;
        x = x * 1664525 + 1013904223;
        std::vector<uint8_t> v{0xFE};
        if (burst == 0) v = {0xB0, 64, 0, 0xB0, 123, 0, 0xC0, uint8_t(x >> 20 & 63)};
        else if (burst < 100 && x >> 30) v = {uint8_t(x >> 29 & 1 ? 0x90 : 0x80), uint8_t(36 + (x >> 8 & 31)), uint8_t(1 + (x >> 16 & 126))};
        else if (burst < 100 && x >> 28 == 0) v = {0xE0, 0, uint8_t(x >> 16 & 127)};
        else if (burst == 100) v = {0xB0, 123, 0};
        for (auto* m : {a.get(), b.get()}) m->midi(v.data(), int(v.size()));
        a->render(p, 480);
        b->render(q, 480);
        for (int f = 0; f < 480; ++f)
            for (int c = 0; c < 8; ++c) {
                worst = std::max(worst, std::abs(p[f][c] - q[f][c]));
                loudest = std::max(loudest, std::abs(q[f][c]));
            }
        int asleep = 0;
        for (int n = 0; n < 24; ++n) asleep += a->hobbes.asleep(n);
        slept = std::max(slept, asleep);
    }
    std::printf("  up to %d voices asleep, at most %.0f dB of difference\n", slept, 20 * std::log10(worst + 1e-12));
    CHECK(slept >= 12);
    CHECK(loudest > .05 && worst < 1e-6);  // -120 dB
}

TEST(snd_held_voice_stays_awake) {  // the OS keeps writing to it: only its key-up ends it
    auto m = playing(1);
    if (!m) return;
    send(*m, {0x90, 60, 100});
    render(*m, 1);
    const auto awake = [&] { int c = 0; for (int n = 0; n < 24; ++n) c += (m->hobbes.read(1, uint32_t(n) * 32 + 6) | m->hobbes.read(1, uint32_t(n) * 32 + 22)) && !m->hobbes.asleep(n); return c; };
    CHECK(awake() > 0);
    send(*m, {0x80, 60, 64});
    render(*m, 20);
    CHECK_EQ(awake(), 0);
}
