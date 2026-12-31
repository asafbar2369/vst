#include "app/engine.h"

#include <algorithm>
#include <cmath>

#include "app/first_start.h"
#include "app/loader.h"
#include "k2/buttons.h"

namespace k2::app {

namespace {

constexpr uint64_t kMs = 16000;

bool programPage(Machine& m, int seconds) {
    for (int i = 0; i < seconds * 10; ++i) {
        m.run(100 * kMs);
        if (m.screen().find("ProgramMode") != std::string::npos) return true;
    }
    return false;
}

}  // namespace

std::vector<uint8_t> Engine::factoryRam(const Roms& roms, std::string& err, Names* programs) {
    auto m = Machine::create(roms, err);
    if (!m) return {};
    m->powerOn();
    m->run(3000 * kMs);
    const bool asks = m->screen().find("HARD RESET") != std::string::npos;  // v3.87C with blank memory does it without asking
    for (bool down : {true, false}) {  // ENTER in the hard reset menu
        if (!asks) break;
        m->scanner.button(uint8_t(Button::Enter), down);
        m->run(100 * kMs);
    }
    if (!programPage(*m, 180)) {
        err = "the K2000 did not finish its hard reset";
        return {};
    }
    m->run(1000 * kMs);
    if (setupMissing(roms) && !startWithoutSetup(*m)) {
        err = "the K2000 did not take its first programs";
        return {};
    }
    if (!setupMissing(roms) && samplesMissing(roms) && !addInitPrograms(*m)) {
        err = "the K2000 did not take the Init programs";
        return {};
    }
    auto ram = m->ram();
    if (programs) *programs = Loader(*m).list(kv::Program_);
    return ram;
}

std::unique_ptr<Engine> Engine::create(const Roms& roms, const std::vector<uint8_t>& ram, const std::vector<int16_t>& samples, std::string& err) {
    auto m = Machine::create(roms, err);
    if (!m) return nullptr;
    if (!m->setRam(ram)) {
        err = "memory of " + std::to_string(ram.size()) + " bytes, expected " + std::to_string(m->ram().size());
        return nullptr;
    }
    if (!m->setSamples(samples)) {
        err = "more samples than fit";
        return nullptr;
    }
    m->powerOn();
    programPage(*m, 10);
    m->run(500 * kMs);
    for (uint8_t b; m->midiOut(b);) {}  // what it said while starting
    return std::unique_ptr<Engine>(new Engine(std::move(m)));
}

Engine::Engine(std::unique_ptr<Machine> m) : machine_(std::move(m)) {
    for (int i = 0; i < kControls; ++i) want_[size_t(i)] = told_[size_t(i)] = i == int(Control::PitchWheel) ? 8192 : 0;
    prepare(rate_);
    show();
}

void Engine::prepare(double rate) {
    rate_ = std::max(rate, 8000.);
    resampler_ = std::make_unique<Resampler>(rate_);
    MixStage mix(rate_);
    mix.copyVolume(mix_);
    mix_ = std::move(mix);
}

int Engine::latency(double rate) { return int(std::lround((Resampler::half(rate) + Fx::kDelay) * rate / 48000)) + MixStage::look(rate); }

bool Engine::picture(Picture& p, bool any) {
    const bool fresh = ready_.load(std::memory_order_relaxed) & 4;
    if (!fresh && !any) return false;
    if (fresh) reading_ = ready_.exchange(reading_, std::memory_order_acq_rel) & 3;
    p = pictures_[size_t(reading_)];
    return true;
}

bool Engine::midi(const uint8_t* data, int size) {
    if (!link_.sending()) return machine_->midi(data, size);
    if (size > int(held_.size()) - heldCount_) return false;
    std::copy(data, data + size, held_.begin() + heldCount_);
    heldCount_ += size;
    return true;
}

void Engine::tick() {
    link_.pump(*machine_);
    if (heldCount_ && !link_.sending() && machine_->midi(held_.data(), heldCount_)) heldCount_ = 0;
    Scanner& panel = machine_->scanner;
    PanelEvent e;
    while (panel.room() > 64 && events_.pop(e)) {
        if (e.kind == PanelEvent::Button) panel.button(e.code, e.value != 0);
        else if (e.kind == PanelEvent::Wheel) panel.wheel(e.value);
        else panel.key(e.code, uint8_t(e.value));
    }
    const uint64_t n = frames_ / kTick;
    if (n % 3 == 0 && !panel.waiting())  // so that keys and buttons never wait behind them
        for (size_t i = 0; i < size_t(kControls); ++i) {
            const int v = want_[i].load(std::memory_order_relaxed);
            if (v == told_[i]) continue;
            told_[i] = v;
            panel.control(Control(i), v);
        }
    if (n % 10 == 0) {
        voices_.store(machine_->hobbes.sounding(), std::memory_order_relaxed);
        show();
    }
}

void Engine::show() {
    Picture& p = pictures_[size_t(writing_)];
    machine_->lcd.picture(p.pixels.data());
    p.leds = machine_->scanner.leds();
    p.contrast = machine_->scanner.contrast();
    machine_->lcd.text(p.text.data());
    if (p == shown_) return;
    shown_ = p;
    writing_ = ready_.exchange(writing_ | 4, std::memory_order_acq_rel) & 3;
}

void Engine::render(float* const out[10], int frames) {
    for (int done = 0; done < frames;) {
        const int n = std::min(kPiece, frames - done);
        for (int left = resampler_->needed(n); left > 0;) {
            if (frames_ % kTick == 0) tick();
            double made[kTick][8], dry[kTick][2], wide[kTick][10];
            const int count = std::min(left, int(kTick - frames_ % kTick));
            machine_->render(made, count, dry);
            for (int i = 0; i < count; ++i) {
                std::copy(made[i], made[i] + 8, wide[i]);
                std::copy(dry[i], dry[i] + 2, wide[i] + 8);
                filter_.process(wide[i]);
            }
            resampler_->push(wide, count);
            frames_ += uint64_t(count);
            left -= count;
        }
        for (uint8_t b; machine_->midiOut(b);)
            if (!link_.hear(b) && sentCount_ < int(sent_.size())) sent_[size_t(sentCount_++)] = {done, b};
        double pairs[kPiece][10];
        resampler_->pull(pairs, n);
        for (int i = 0; i < n; ++i, ++done) {
            float made[10];
            mix_.process(pairs[i], made);
            for (int k = 0; k < 10; ++k)
                if (out[k]) out[k][done] = made[k];
        }
    }
}

}  // namespace k2::app
