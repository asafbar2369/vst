#pragma once
// Programs, keymaps and samples of the tests' own, put into a running K2000 the way an owner would: over its own SysEx, so the
// original OS checks and plays them. No factory content is needed for this.
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>
#include <vector>

#include "app/loader.h"
#include "check.h"
#include "k2/machine.h"
#include "objects/audio_file.h"
#include "objects/effect_edit.h"
#include "objects/keymap_edit.h"
#include "objects/program.h"
#include "objects/sysex.h"

namespace vast {

using namespace kv;
constexpr uint64_t kMilli = 16000;

using k2::app::Loader;

inline prog::Ptr with(const prog::Ptr& p, int layer, const char* group, const char* id, int raw) { return prog::set(p, layer, prog::field(group, id), raw); }

// The input field of a DSP page of the function at a block: 0 is its first value (coarse).
inline prog::Ptr page(const prog::Ptr& p, int layer, int block, const char* name, size_t field, int raw) {
    for (const auto& b : prog::blocks(*p, layer))
        for (const auto& x : b.pages)
            if (x.block == block && x.page == name) return prog::set(p, layer, prog::inputFields(block, name).at(field), raw);
    return p;
}

// Full level at once, held, and off with the key: attack, decay and release at 0 but for a release of about 0.1 s.
inline prog::Ptr plainEnvelope(prog::Ptr p, int layer = 0, int release = 5) {
    p = prog::set(p, layer, prog::ampModeField(), 0);
    const auto& e = prog::envelope(prog::AMPENV);
    for (size_t i = 0; i < e.points.size(); ++i) {
        if (e.points[i].level) p = prog::set(p, layer, *e.points[i].level, i < 4 ? 100 : 0);
        p = prog::set(p, layer, e.points[i].time, i == 4 ? release : 0);
    }
    return p;
}

inline std::shared_ptr<const Sample> wave(int id, const std::vector<std::vector<int16_t>>& channels, double rate = 48000, audio::Info info = {}) {
    return std::dynamic_pointer_cast<const Sample>(audio::build("Test wave " + std::to_string(id), channels, rate, info)->withHash(makeHash(id, Sample_)));
}
inline std::vector<int16_t> sine(double hz, int frames, double rate = 48000, double level = 20000) {
    std::vector<int16_t> v;
    for (int i = 0; i < frames; ++i) v.push_back(int16_t(std::lround(level * std::sin(6.283185307179586 * hz * i / rate))));
    return v;
}

}  // namespace vast
