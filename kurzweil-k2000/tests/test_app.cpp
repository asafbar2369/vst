// The part between the machine and an audio callback (src/app).
#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>
#include <vector>

#include "app/engine.h"
#include "app/host_clock.h"
#include "app/midi_split.h"
#include "app/resampler.h"
#include "app/rom_id.h"
#include "check.h"
#include "k2/output.h"
#include "k2_firmware.h"

namespace {

using Frame = std::array<double, 8>;
constexpr double kPi = 3.14159265358979323846;

double (*raw(std::vector<Frame>& v, size_t at = 0))[8] { return reinterpret_cast<double(*)[8]>(v.data() + at); }

using Wide = std::array<double, k2::app::Resampler::kChannels>;
double (*raw(std::vector<Wide>& v, size_t at = 0))[k2::app::Resampler::kChannels] {
    return reinterpret_cast<double(*)[k2::app::Resampler::kChannels]>(v.data() + at);
}

// The input converted, taken out in pieces of the given size.
std::vector<Wide> converted(std::vector<Wide> in, double rate, int piece) {
    k2::app::Resampler r(rate);
    std::vector<Wide> out;
    for (size_t used = 0;;) {
        const int n = r.needed(piece);
        if (used + size_t(n) > in.size()) return out;
        r.push(raw(in, used), n);
        used += size_t(n);
        out.resize(out.size() + size_t(piece));
        r.pull(raw(out, out.size() - size_t(piece)), piece);
    }
}

std::vector<Wide> noise(size_t frames) {
    std::vector<Wide> v(frames);
    uint32_t x = 1;
    for (Wide& f : v)
        for (double& y : f) y = double(int32_t(x = x * 1664525 + 1013904223)) / 2147483648.;
    return v;
}

bool same(const std::vector<Wide>& a, const std::vector<Wide>& b, size_t frames) {
    return a.size() >= frames && b.size() >= frames && !std::memcmp(a.data(), b.data(), frames * sizeof(Wide));
}

using k2::Control;
using k2::app::Engine;
using Bytes = std::vector<uint8_t>;

std::unique_ptr<Engine> started(const Bytes& ram, double rate = 48000) {
    std::string err;
    if (!need(Any)) return nullptr;
    auto e = Engine::create(socketRoms(), ram, savedSamples(), err);
    CHECK(e != nullptr);
    if (e) e->prepare(rate);
    return e;
}
std::unique_ptr<Engine> started(double rate = 48000) { return started(savedRam(), rate); }

struct Event {
    int frame;
    Bytes data;
};
using Audio = std::array<std::vector<float>, 10>;

// Plays the events, their frames counted from here, in blocks of the sizes given, one after the other and again.
Audio play(Engine& e, int frames, const std::vector<Event>& events = {}, const std::vector<int>& blocks = {512}) {
    Audio a;
    for (auto& v : a) v.resize(size_t(frames));
    size_t next = 0, block = 0;
    for (int at = 0; at < frames;) {
        const int end = std::min(frames, at + blocks[block++ % blocks.size()]);
        while (at < end) {
            for (; next < events.size() && events[next].frame == at; ++next)
                CHECK(e.midi(events[next].data.data(), int(events[next].data.size())));
            const int stop = next < events.size() ? std::min(end, events[next].frame) : end;
            float* out[10];
            for (size_t k = 0; k < 10; ++k) out[k] = a[k].data() + at;
            e.render(out, stop - at);
            at = stop;
        }
    }
    return a;
}

float loudest(const std::vector<float>& v, size_t from = 0) {
    float most = 0;
    for (size_t i = from; i < v.size(); ++i) most = std::max(most, std::abs(v[i]));
    return most;
}

// The line of the program chosen on channel 1.
std::string chosen(Engine& e) { return e.machine().lcd.line(3).substr(20); }

void click(Engine& e, Button b) {
    for (int16_t down : {int16_t(1), int16_t(0)}) CHECK(e.post({k2::app::PanelEvent::Button, uint8_t(b), down}));
    play(e, 19200);
}

}  // namespace

TEST(resampler_same_rate) {
    CHECK_EQ(k2::app::Resampler(48000).delay(), 0.);
    const auto in = noise(5000);
    CHECK(same(converted(in, 48000, 100), in, 5000));
}

TEST(resampler_sine) {
    for (double rate : {44100., 88200., 96000., 192000.})
        for (double f : {1000., 15000.}) {
            std::vector<Wide> in(24000);
            for (size_t i = 0; i < in.size(); ++i)
                for (size_t c = 0; c < 10; ++c) in[i][c] = double(c + 1) / 8 * std::sin(2 * kPi * f * double(i) / 48000);
            const auto out = converted(in, rate, 64);
            for (size_t c : {0u, 9u}) {  // the best fitting sine, and what is left
                const size_t from = size_t(rate / 100), n = size_t(rate * .4);  // a whole number of waves
                double s = 0, k = 0, left = 0;
                for (size_t i = from; i < from + n; ++i) {
                    s += out[i][c] * std::sin(2 * kPi * f * double(i) / rate) * 2 / double(n);
                    k += out[i][c] * std::cos(2 * kPi * f * double(i) / rate) * 2 / double(n);
                }
                for (size_t i = from; i < from + n; ++i) {
                    const double w = 2 * kPi * f * double(i) / rate, d = out[i][c] - s * std::sin(w) - k * std::cos(w);
                    left += d * d * 2 / double(n);
                }
                const double level = std::hypot(s, k), want = double(c + 1) / 8;
                CHECK(std::abs(20 * std::log10(level / want)) < .05);
                CHECK(std::sqrt(left) < 1e-4 * want);
            }
        }
}

TEST(resampler_chunks) {
    for (double rate : {44100., 96000.}) {
        const auto in = noise(8000), one = converted(in, rate, 1);
        CHECK(one.size() > 7000);
        for (int piece : {7, 512}) CHECK(same(converted(in, rate, piece), one, 7000));
    }
}

TEST(resampler_delay) {
    for (double rate : {44100., 96000.}) {
        std::vector<Wide> in(2000);
        in[0][3] = 1;
        const auto out = converted(in, rate, 1);
        const auto peak = std::max_element(out.begin(), out.end(), [](const Wide& a, const Wide& b) { return a[3] < b[3]; });
        CHECK(std::abs(double(peak - out.begin()) - k2::app::Resampler(rate).delay() * rate / 48000) <= 1);
    }
}

TEST(pair_filter_is_output) {
    k2::PairFilter<10> filter;
    k2::Output output;
    double worst = 0;
    for (Wide f : noise(48000)) {
        float mix[2];
        output.process(f.data(), mix);
        filter.process(f.data());
        for (size_t side = 0; side < 2; ++side) worst = std::max(worst, std::abs(f[side] + f[side + 2] + f[side + 4] + f[side + 6] - double(mix[side])));
    }
    CHECK(worst < 3e-7);  // the mix is a float
}

TEST(midi_split) {
    k2::app::MidiSplit split;
    const auto fed = [&](const Bytes& bytes) {
        std::vector<Bytes> out;
        for (uint8_t b : bytes) split.feed(b, [&](const uint8_t* d, int n) { out.emplace_back(d, d + n); });
        return out;
    };
    using Messages = std::vector<Bytes>;
    CHECK(fed({0x55, 0x11}).empty());
    CHECK(fed({0x90, 0x3C, 0x64, 0x3E, 0x64}) == (Messages{{0x90, 0x3C, 0x64}, {0x90, 0x3E, 0x64}}));
    CHECK(fed({0xF0, 0x01, 0xF8, 0x02, 0xF7}) == (Messages{{0xF8}, {0xF0, 0x01, 0x02, 0xF7}}));
    CHECK(fed({0x3C, 0xC5, 0x07, 0xD0, 0x10, 0x11}) == (Messages{{0xC5, 0x07}, {0xD0, 0x10}, {0xD0, 0x11}}));
    CHECK(fed({0xF2, 0x01, 0x02, 0x03, 0xF6, 0xF7}) == (Messages{{0xF2, 0x01, 0x02}, {0xF6}}));
    CHECK(fed({0xF0, 0x01, 0x80, 0x3C, 0x40}) == (Messages{{0x80, 0x3C, 0x40}}));  // a SysEx cut off
    Bytes sysex(65536, 0x11);
    sysex.front() = 0xF0;
    sysex.back() = 0xF7;
    CHECK(fed(sysex) == Messages{sysex});
    sysex.insert(sysex.begin() + 1, 5000, 0x22);
    CHECK(fed(sysex).empty());
    CHECK(fed({0x90, 0x3C, 0x64}) == (Messages{{0x90, 0x3C, 0x64}}));
}

TEST(lcd_picture_is_pixels) {
    auto m = running();
    if (!m) return;
    for (Button b : {Button::Program, Button::Edit, Button::Song}) {
        press(*m, b);
        std::array<uint8_t, k2::Lcd::kPictureSize> p;
        m->lcd.picture(p.data());
        int wrong = 0, lit = 0;
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 240; ++x) {
                const bool on = p[size_t(y * 30 + x / 8)] >> (7 - x % 8) & 1;
                wrong += on != m->lcd.pixel(x, y);
                lit += on;
            }
        CHECK(wrong == 0 && lit > 500);
    }
}

TEST(engine_equals_machine) {
    auto e = started();
    if (!e) return;
    auto m = firmwareMachine();
    m->setRam(savedRam());
    m->setSamples(savedSamples());
    m->powerOn();
    while (!shows(*m, "ProgramMode")) m->run(100 * kMs);
    m->run(500 * kMs);
    const Bytes notes{0x90, 60, 100, 0x90, 64, 100};
    m->midi(notes.data(), int(notes.size()));
    const Audio a = play(*e, 48000, {{0, notes}});
    k2::PairFilter<10> filter;
    int wrong = 0;
    const auto late = size_t(k2::app::MixStage::look(48000));
    for (size_t i = late; i < 48000; ++i) {
        double x[1][8], dry[1][2];
        m->render(x, 1, dry);
        double wide[10];
        std::copy(x[0], x[0] + 8, wide);
        std::copy(dry[0], dry[0] + 2, wide + 8);
        filter.process(wide);
        std::copy(wide, wide + 8, x[0]);
        for (size_t k = 0; k < 8; ++k) wrong += a[k + 2][i] != float(wide[k < 2 ? k + 8 : k]);
        for (size_t side = 0; side < 2; ++side) wrong += a[side][i] != float((x[0][side] + x[0][side + 2] + x[0][side + 4] + x[0][side + 6]) * .25);
    }
    CHECK_EQ(wrong, 0);
    CHECK(loudest(a[0]) > .02f);
}

TEST(engine_block_sizes) {
    std::vector<Event> events{{0, {0xC0, 9}}};
    for (int i = 0; i < 12; ++i) {
        events.push_back({5000 + i * 6007, {0x90, uint8_t(48 + i * 3), 100}});
        events.push_back({5001 + i * 6007, {0xE0, 0, uint8_t(64 + i)}});
        events.push_back({9000 + i * 6007, {0x80, uint8_t(48 + i * 3), 64}});
        if (i == 6) events.push_back({9000 + i * 6007, {0xC0, 23}});
    }
    for (double rate : {48000., 44100., 96000.}) {
        Audio first;
        for (const std::vector<int>& blocks : {std::vector<int>{64}, {1}, {441}, {4096}, {3, 1000, 17, 5000}}) {
            auto e = started(rate);
            if (!e) return;
            const Audio a = play(*e, int(rate * 1.8), events, blocks);
            CHECK(loudest(a[0]) > .02f);
            if (first[0].empty()) first = a;
            CHECK(a == first);
        }
    }
}

TEST(engine_latency) {
    auto m = running();
    if (!m) return;
    m->effects = false;
    double threshold = 1e-5;
    const auto first = [&](const auto& level, int n) {
        for (int i = 0; i < n; ++i)
            if (std::abs(level(i)) > threshold) return i;
        return -1;
    };
    const uint8_t note[] = {0x90, 60, 127};
    m->midi(note, 3);
    std::vector<Frame> dry(4800);
    m->render(raw(dry), 4800);
    // Early enough to be the start, late enough not to be the filter's ringing before it.
    for (const Frame& f : dry) threshold = std::max(threshold, std::abs(f[0]) * .05);
    const int plain = first([&](int i) { return dry[size_t(i)][0]; }, 4800);
    CHECK(plain > 0);
    for (double rate : {44100., 48000., 96000.}) {
        auto e = started(rate);
        const Audio a = play(*e, int(rate / 10), {{0, {0x90, 60, 127}}});
        const int late = first([&](int i) { return a[2][size_t(i)]; }, int(rate / 10));
        std::printf("  %.0f Hz: %d frames, plus the machine's %d at 48000\n", rate, Engine::latency(rate), plain);
        CHECK(std::abs(late - plain * rate / 48000 - Engine::latency(rate)) <= 12 * rate / 48000);  // the filter's slope, and the OS's own time
    }
}

TEST(engine_controls) {
    auto e = started();
    if (!e) return;
    std::mt19937 random(1);
    Bytes last(128);  // by controller; 0: pressure, 1..: as sent, 100, 101: pitch wheel
    const auto listen = [&] {
        e->midiOut([&](int, const uint8_t* d, int) {
            if (d[0] == 0xD0) last[0] = d[1];
            if (d[0] == 0xB0) last[d[1]] = d[2];
            if (d[0] == 0xE0) last[100] = d[1], last[101] = d[2];
        });
    };
    for (int i = 0; i < 10000; ++i) {
        e->set(Control(random() % 7), int(random() % 16384) & (i % 7 ? 127 : 16383));
        if (i == 5000) e->post({k2::app::PanelEvent::Button, uint8_t(Button::Master), 1});
        if (i == 5300) e->post({k2::app::PanelEvent::Button, uint8_t(Button::Master), 0});
        if (i % 100 == 0) play(*e, 480), listen();
    }
    const int final[] = {5000, 11, 22, 127, 44, 127, 0};
    for (int i = 0; i < k2::kControls; ++i) e->set(Control(i), final[i]);
    play(*e, 24000);
    listen();
    CHECK(last[100] == (5000 & 127) && last[101] == 5000 >> 7 && last[1] == 11 && last[6] == 22 && last[0] == 127);
    // Which switch is the sustain pedal is a setting of the OS: test_firmware.cpp, fw_wheels_reach_midi_out.
    CHECK(last[4] == 44 && ((last[64] == 127 && last[66] == 0) || (last[66] == 127 && last[64] == 0)));
    CHECK(shows(e->machine(), "MasterMode"));
}

TEST(engine_quick_clicks) {  // down and up in the same block
    auto e = started();
    if (!e) return;
    const std::string before = chosen(*e);
    click(*e, Button::Plus);
    CHECK(chosen(*e) != before);
    click(*e, Button::Minus);
    CHECK(chosen(*e) == before);
    e->post({k2::app::PanelEvent::Wheel, 0, 3});
    play(*e, 19200);
    CHECK_EQ(std::atoi(chosen(*e).c_str()), 4);
    e->post({k2::app::PanelEvent::Key, 60, 100});
    CHECK(loudest(play(*e, 72000)[0]) > .003f);
    for (int i = 0; i < 256; ++i) CHECK(e->post({k2::app::PanelEvent::Key, 60, 0}));
    CHECK(!e->post({k2::app::PanelEvent::Key, 60, 0}));
}

TEST(engine_keys_pass_automation) {  // a key is heard as soon with all controls moving
    int heard[2] = {};
    for (bool moving : {false, true}) {
        auto e = started();
        if (!e) return;
        const uint8_t change[] = {0xC0, 1};
        e->midi(change, 2);
        play(*e, 48000);
        for (int i = 0; i < 150; ++i) {
            for (int c = 0; c < k2::kControls && moving; ++c)
                if (c != int(Control::DataSlider)) e->set(Control(c), i * 37 % 128);
            if (i == 100) e->post({k2::app::PanelEvent::Key, 60, 127});
            if (loudest(play(*e, 480)[0]) > .001f && !heard[moving]) heard[moving] = i;
        }
    }
    std::printf("  heard after %d and %d ms\n", heard[0] * 10 - 1000, heard[1] * 10 - 1000);
    CHECK(heard[0] >= 100 && heard[1] >= 100 && heard[1] - heard[0] <= 5);
}

TEST(engine_picture) {
    auto e = started();
    if (!e) return;
    k2::app::Picture p;
    CHECK(e->picture(p));  // before any sound
    CHECK(!e->picture(p));
    p = {};
    CHECK(e->picture(p, true) && p.leds == 1 && p.contrast == e->machine().scanner.contrast());
    for (int i = 0; i < 50; ++i) {  // nobody reads for 10 s
        e->post({k2::app::PanelEvent::Wheel, 0, 1});
        play(*e, 9600);
    }
    play(*e, 1600);
    CHECK(e->picture(p));
    std::array<uint8_t, k2::Lcd::kPictureSize> now;
    e->machine().lcd.picture(now.data());
    CHECK(p.pixels == now);
    CHECK(!e->picture(p));
    int news = 0;
    for (int i = 0; i < 48; ++i) {
        e->post({k2::app::PanelEvent::Wheel, 0, 1});
        play(*e, 1000);
        news += e->picture(p);
    }
    CHECK(news > 10 && news <= 31);
}

// The browser and the editors talk to the running machine: what they ask comes back whole, the notes and the host's MIDI go on.
TEST(engine_object_link) {
    auto e = started();
    if (!e) return;
    auto& link = e->objects();
    std::vector<Bytes> toHost;
    int blocks = 0;
    const auto ask = [&](const Bytes& question, std::initializer_list<int> last) {
        std::vector<Bytes> messages;
        Bytes all;
        CHECK(link.ask(question, last));
        CHECK(!link.ask(question, last));
        for (blocks = 0; blocks < 3000 && !link.take(all); ++blocks) {
            const uint8_t note[] = {uint8_t(blocks % 40 < 20 ? 0x90 : 0x80), uint8_t(60 + blocks / 40 % 12), 100};
            if (blocks % 20 == 0) CHECK(e->midi(note, 3));
            if (blocks == 3) e->post({k2::app::PanelEvent::Key, 72, 100}), e->post({k2::app::PanelEvent::Key, 72, 0});
            play(*e, 480);
            e->midiOut([&](int, const uint8_t* d, int n) { toHost.emplace_back(d, d + n); });
        }
        CHECK(!all.empty() || last.size() == 0);
        for (size_t i = 0; i < all.size();) {
            const auto end = std::find(all.begin() + std::ptrdiff_t(i), all.end(), 0xF7);
            messages.emplace_back(all.begin() + std::ptrdiff_t(i), end + 1);
            i = size_t(end + 1 - all.begin());
        }
        return messages;
    };
    using namespace kv;
    const auto bank = ask({0xF0, 7, 0, 0x78, 12, 1, 4, 1, 0, 0xF7}, {sysex::EndOfBank});
    std::printf("  bank 1: %d messages in %d ms\n", int(bank.size()), blocks * 10);
    CHECK(bank.size() == 101 && sysex::parse(bank[7])->id == 107 && !sysex::parse(bank[7])->name.empty());
    const auto program = ask(sysex::readObject(0, makeHash(50, Program_)), {sysex::Write, sysex::Dnak});
    std::printf("  a program read in %d ms\n", blocks * 10);
    CHECK_EQ(program.size(), size_t(1));
    if (program.size() == 1) {
        const auto a = sysex::parse(program[0]);
        CHECK(a && a->ok && a->data.size() > 100);
        const auto written = ask(sysex::write(0, makeHash(250, Program_), "Copy of 50", a->data), {sysex::Info, sysex::Dack, sysex::Dnak});
        std::printf("  and written in %d ms\n", blocks * 10);
        CHECK(written.size() == 1 && sysex::parse(written[0])->msg != sysex::Dnak);
        const auto again = ask(sysex::readObject(0, makeHash(250, Program_)), {sysex::Write, sysex::Dnak});
        CHECK(again.size() == 1 && sysex::parse(again[0])->data == a->data && sysex::parse(again[0])->name == "Copy of 50");
    }
    int keys = 0;
    for (const auto& m : toHost) {
        CHECK(m[0] != 0xF0);  // answers stay in here
        keys += m[0] >> 4 == 9;
    }
    CHECK(keys >= 3);
    CHECK(link.ask(sysex::readObject(0, makeHash(50, Program_)), {31}));  // an answer that never comes
    play(*e, 48000);
    CHECK(link.busy());
    link.giveUp();
    play(*e, 4800);
    CHECK(!link.busy());
    CHECK_EQ(e->machine().midiGap, 5120u);
}

TEST(engine_volume) {
    auto a = started(), b = started();
    if (!a) return;
    const std::vector<Event> note{{0, {0x90, 60, 100}}};
    a->setVolume(.5f);
    const Audio x = play(*a, 24000, note), y = play(*b, 24000, note);
    int wrong = 0;
    for (size_t i = size_t(480 + k2::app::MixStage::look(48000)); i < 24000; ++i) wrong += std::abs(x[0][i] - y[0][i] * .25f) > 1e-7f || x[2][i] != y[2][i];
    CHECK_EQ(wrong, 0);
    a->setVolume(0);
    CHECK(loudest(play(*a, 4800)[0], size_t(480 + k2::app::MixStage::look(48000))) == 0);
}

TEST(engine_boost) {  // softer sounds come up; the peaks stay below full scale
    auto plain = started(), twice = started(), most = started();
    if (!plain) return;
    std::vector<Event> soft{{0, {0x90, 60, 30}}}, loud;
    for (int k : {36, 43, 48, 52, 55, 60, 64, 67}) loud.push_back({0, {0x90, uint8_t(k), 127}});
    twice->setVolume(1, 2);
    most->setVolume(1, 8);
    const Audio x = play(*plain, 24000, soft), y = play(*twice, 24000, soft);
    int wrong = 0;
    for (size_t i = size_t(480 + k2::app::MixStage::look(48000)); i < 24000; ++i) wrong += std::abs(y[0][i] - x[0][i] * 2) > 1e-6f || x[2][i] != y[2][i];
    CHECK_EQ(wrong, 0);
    const float peak = loudest(play(*plain, 48000, loud)[0]), held = loudest(play(*most, 48000, loud)[0], 480);
    std::printf("  a loud chord: %.2f, boosted by 18 dB: %.2f\n", double(peak), double(held));
    CHECK(peak * 8 > 1 && held > .5f && held <= .981f);
}

TEST(engine_ram_any_time) {
    auto e = started();
    if (!e) return;
    std::mt19937 random(7);
    for (int copy = 0; copy < 12; ++copy) {
        std::vector<Event> events{{int(random() % 100), {0xC0, uint8_t(random() % 99 + 1)}}};
        for (int i = 0; i < 10; ++i) events.push_back({100 + i * 1000, {uint8_t(random() % 3 ? 0x90 : 0x80), uint8_t(36 + random() % 48), 90}});
        play(*e, 11000 + int(random() % 5000), events);
        auto again = started(e->ram());
        play(*e, 9600);
        CHECK(shows(again->machine(), "ProgramMode"));
        CHECK(chosen(*again) == chosen(*e));
    }
}

TEST(engine_restart_is_silent) {
    auto e = started();
    if (!e) return;
    CHECK(loudest(play(*e, 24000, {{0, {0xB0, 64, 127, 0x90, 60, 100, 0x90, 64, 100}}})[0]) > .02f);
    auto again = started(e->ram());
    const Audio a = play(*again, 240000);
    for (const auto& v : a) CHECK(loudest(v) < 1e-5f);
}

TEST(engine_first_start_without_setup_rom) {  // playable with nothing but the engine ROM, and no factory sound is imitated
    if (!need(V3, "3.87C")) return;
    std::string err;
    k2::Roms roms = loadRoms(K2_ROM_DIR, "3.87C");
    for (auto* v : {&roms.setupHi, &roms.setupLo, &roms.fx, &roms.font}) v->clear();
    for (auto& v : roms.pcm) v.clear();
    const auto empty = k2::app::emptySockets(roms);
    CHECK(empty.setup && empty.pcm && empty.fx && empty.font);
    Engine::Names names;
    const Bytes ram = Engine::factoryRam(roms, err, &names);
    CHECK(!ram.empty());
    CHECK(names.size() == 3 && names[0].first == 200 && names[0].second == "Init Saw");  // for the browser
    auto e = Engine::create(roms, ram, {}, err);
    if (!e) return;
    e->prepare(48000);
    CHECK(empty.font && k2::app::plainLettering().size() == 0x400);
    CHECK(shows(e->machine(), "Init Saw") && chosen(*e).find("200") != std::string::npos);
    const uint32_t restarts = e->machine().cpu.exceptionCount(3);
    for (uint8_t program : {0, 1, 2}) {
        const Audio a = play(*e, 48000, {{0, {0xB0, 32, 2, 0xC0, program}}, {24000, {0x90, 60, 100}}, {40000, {0x80, 60, 0}}});
        CHECK(loudest(a[0]) > .02f);
        for (float v : a[0]) CHECK(std::isfinite(v));
    }
    play(*e, 24000, {{0, {0xB0, 32, 0, 0xC0, 1}}, {9600, {0x90, 60, 100}}});  // a program that is not there
    CHECK_EQ(e->machine().cpu.exceptionCount(3), restarts);
    CHECK(shows(e->machine(), "ProgramMode"));
}

TEST(engine_first_start) {
    std::string err;
    if (!need(Any)) return;
    const Bytes ram = Engine::factoryRam(socketRoms(), err);
    CHECK(!ram.empty());
    CHECK(ram.size() == 0x42000 || ram.size() == 0x102000);
    auto e = started(ram);
    CHECK(shows(e->machine(), "ProgramMode") && std::atoi(chosen(*e).c_str()) == (noFactoryBank() ? 200 : 1));
    CHECK(!Engine::create(socketRoms(), Bytes(100), {}, err) && err.find("100 bytes") != std::string::npos);
    CHECK(!Engine::create({}, ram, {}, err) && err.find("eng_hi.bin") != std::string::npos);
}

TEST(rom_id) {
    k2::Roms roms = loadRoms(K2_ROM_DIR), found;
    if (roms.engHi.empty()) { SKIP("no ROMs"); return; }
    for (const char* name : k2::app::kRomNames) {
        auto* slot = k2::app::romSlot(roms, name);
        if (!slot || slot->empty()) continue;  // another OS, or an optional expansion not installed
        Bytes& file = *slot;
        const char* what = k2::app::romName(file);
        CHECK(what && std::string(what) == name);
        file[file.size() / 2] ^= 1;
        CHECK(!k2::app::romName(file));
    }
    CHECK(!k2::app::romSlot(roms, "pcm5h") && !k2::app::romName({}));
    CHECK(!k2::app::romNeeded("rm1_1", "1.0C") && !k2::app::romNeeded("rm2_4", "1.0C"));
}

TEST(rom_id_setup_pair) {  // the halves of v1.2TS and of the larger K2000 + ROM are not mixed
    const Bytes any(1);
    CHECK_EQ(k2::app::setupPair({{0x20000, any}, {0x80000, any}}, {{0x20000, any}, {0x80000, any}}), size_t(0x80000));
    CHECK_EQ(k2::app::setupPair({{0x20000, any}, {0x80000, any}}, {{0x20000, any}}), size_t(0x20000));
    CHECK_EQ(k2::app::setupPair({{0x20000, any}}, {{0x20000, any}, {0x80000, any}}), size_t(0x20000));
    CHECK_EQ(k2::app::setupPair({{0x80000, any}}, {{0x20000, any}}), size_t(0));
    CHECK_EQ(k2::app::setupPair({}, {}), size_t(0));
}

TEST(rom_id_expansions_are_optional) {
    k2::Roms roms = loadRoms(K2_ROM_DIR);
    bool any = false;
    for (const char* name : {"rm1_1", "rm1_2", "rm1_3", "rm1_4", "rm2_1", "rm2_2", "rm2_3", "rm2_4"}) {
        const auto* slot = k2::app::romSlot(roms, name);
        if (!slot || slot->empty()) continue;
        any = true;
        const char* identified = k2::app::romName(*slot);
        CHECK(identified && std::string(identified) == name);
        CHECK(!k2::app::romNeeded(name, "1.0C"));
    }
    if (!any) BLOCKED("RM-1 or RM-2 expansion ROMs");
}

TEST(rom_dump_of_a_larger_chip) {
    const Bytes rom = {1, 2, 3, 0xFF};
    Bytes dump(8, 0xFF);  // empty, then the ROM twice
    for (int i = 0; i < 2; ++i) dump.insert(dump.end(), rom.begin(), rom.end());
    CHECK(k2::app::halveDump(dump) && k2::app::halveDump(dump) && dump == rom);
    CHECK(!k2::app::halveDump(dump) && dump == rom);
    Bytes none, one = {0xFF};
    CHECK(!k2::app::halveDump(none) && !k2::app::halveDump(one));
}

TEST(rom_id_387) {
    k2::Roms roms = loadRoms(K2_ROM_DIR, "3.87C");
    if (!need(V3, "3.87C")) return;
    for (const char* name : {"eng387_hi", "eng387_lo", "su_hi", "fx"}) {
        const auto& file = *k2::app::romSlot(roms, name, "3.87C");
        if (file.empty()) continue;
        const char* what = k2::app::romName(file);
        CHECK(what && std::string(what) == name);
    }
    for (const auto& [os, setup] : {std::pair<std::string, std::string>{"3.87C-1.2TS", "su"}, {"3.87C-6.0", "su6"}, {"3.87C-1.0", "su1"}, {"3.87C-VX", "suvx"}})
        for (const std::string other : {"su", "su6", "su1", "suvx"})
            CHECK(k2::app::romNeeded(other + "_hi", os) == (other == setup) && k2::app::romNeeded("eng387_hi", os) && !k2::app::romNeeded(other + "_lo", "1.0C"));
    CHECK(!k2::app::romSlot(roms, "eng_hi", "3.87C") && !k2::app::romSlot(roms, "eng387_hi"));
}

TEST(host_clock_late_in_a_long_song) {  // the position message ends at 4096 quarter notes, the clock does not
    for (double ppq : {4095., 4096., 4800., 14400.}) {
        k2::app::HostClock clock;
        int ticks = 0, positions = 0;
        clock.run(true, ppq, 1 / 24000., 2000, [&](int, const uint8_t* d, int n) { ticks += d[0] == 0xF8; positions += n == 3 && d[1] < 128 && d[2] < 128; });
        CHECK(ticks == 2 && positions == 1);
    }
}

TEST(host_clock_nonsense) {  // from a host: at most a message a frame, and it ends
    const double inf = INFINITY, nan = NAN;
    for (double ppq : {0., 1e300, inf, nan, -inf})
        for (double step : {0., -1., .001, 5., 1e300, inf, nan}) {
            k2::app::HostClock clock;
            int sent = 0;
            for (int i = 0; i < 3; ++i) clock.run(true, ppq, step, 100, [&](int frame, const uint8_t*, int) { sent += frame >= 0 && frame < 100 ? 1 : 1000; if (sent > 5000) std::abort(); });
            CHECK(sent < 400);
        }
}

TEST(host_clock) {
    using Messages = std::vector<std::pair<int, Bytes>>;  // frame since the start
    const auto play = [](k2::app::HostClock& clock, Messages& to, bool playing, double ppq, int from, int frames, int block) {
        for (int at = 0; at < frames; at += block)
            clock.run(playing, ppq + at / 24000., 1 / 24000., std::min(block, frames - at),
                      [&](int frame, const uint8_t* d, int n) { to.push_back({from + at + frame, Bytes(d, d + n)}); });
    };
    Messages want{{0, {0xFA}}};
    for (int i = 0; i < 48; ++i) want.push_back({i * 1000, {0xF8}});
    for (int block : {1, 64, 480, 48000}) {
        k2::app::HostClock clock;
        Messages got;
        play(clock, got, true, 0, 0, 48000, block);  // 120 BPM
        CHECK(got == want);
        got.clear();
        play(clock, got, true, 2.001, 0, 480, 480);  // the host's own small drift
        CHECK(got.size() <= 1);
        got.clear();
        play(clock, got, true, 8, 0, 100, 100);
        CHECK(got == (Messages{{0, {0xFC}}, {0, {0xF2, 0x20, 0}}, {0, {0xFB}}, {0, {0xF8}}}));
        got.clear();
        play(clock, got, false, 8, 0, 1000, 100);
        CHECK(got == (Messages{{0, {0xFC}}}));
        got.clear();
        play(clock, got, true, 4.1, 0, 4000, 4000);  // between two sixteenths: from the next one on
        CHECK(got == (Messages{{0, {0xF2, 17, 0}}, {0, {0xFB}}, {3600, {0xF8}}}));
        got.clear();
        play(clock, got, false, 0, 0, 100, 100);
        got.clear();
        play(clock, got, true, -.01, 0, 1000, 10);  // a count-in
        CHECK(got == (Messages{{240, {0xFA}}, {240, {0xF8}}}));
    }
}
