// Diagnostic benchmark of the real firmware and V.A.S.T. with privately supplied ROMs.
// Timings are observations, not FL Studio compatibility or a hardware-fidelity verdict.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#if defined(__linux__)
#include <time.h>
#endif
#include <vector>
#include "k2_firmware.h"
#include "hobbes_ref.h"

namespace {
double threadCpuMs() {
#if defined(__linux__)
    timespec t{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t) == 0)
        return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
#endif
    return -1;
}
}
int main(int argc, char** argv) {
    const int blocks = argc > 1 ? std::atoi(argv[1]) : 1500;
    if (blocks < 10 || blocks > 100000) return 2;
    auto m = running("3.87C");
    if (!m || ens_test::failures()) return 2;
    m->effects = false;
    constexpr int frames = 128;
    constexpr double budget = 1000.0 * frames / 48000;
    double audio[frames][8];
    for (int program : {2, 98, 24, 99}) {
        // Use original test sound bank when factory ROMs are absent; never label it factory.
        const auto sel = kv::sysex::selectProgram(0, program);
        if (!m->midi(sel.data(), int(sel.size()))) return 2;
        m->run(500 * kMs);
        for (int n = 0; n < 24; ++n) {
            const uint8_t msg[] = {0x90, uint8_t(40 + 2 * n), 100};
            if (!m->midi(msg, 3)) return 2;
        }
        m->run(500 * kMs);
        const auto active = m->hobbes.sounding();
        if (!active) { std::fprintf(stderr, "Program %d did not sound\n", program); return 2; }
        unsigned voices = 0;
        for (unsigned b = active; b; b >>= 1) voices += b & 1;
        std::vector<double> times;
        times.reserve(blocks);
        Fnv hash;
        double total = 0, peak = 0, cpuTotal = 0, cpuWorst = 0;
        int late = 0, cpuLate = 0, measuredCpu = 0;
        for (int i = 0; i < blocks; ++i) {
            const double cpuStart = threadCpuMs();
            const auto start = std::chrono::steady_clock::now();
            m->render(audio, frames);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const double cpuEnd = threadCpuMs();
            if (cpuStart >= 0 && cpuEnd >= cpuStart) {
                const double cpuMs = cpuEnd - cpuStart;
                cpuTotal += cpuMs;
                cpuWorst = std::max(cpuWorst, cpuMs);
                cpuLate += cpuMs > budget;
                ++measuredCpu;
            }
            total += ms;
            late += ms > budget;
            times.push_back(ms);
            for (const auto& frame : audio)
                for (double sample : frame) {
                    peak = std::max(peak, std::abs(sample));
                    hash.add(int64_t(sample * 2147483648.0));
                }
        }
        std::sort(times.begin(), times.end());
        std::printf("program %d, voices %u: wall budget %.1f%%, p50 %.3f ms, p99 %.3f ms, max %.3f ms, late %d/%d, peak %.4f, hash %016llx\n",
                    program, voices, 100 * total / (blocks * budget), times[times.size()/2],
                    times[(times.size()-1)*99/100], times.back(), late, blocks, peak, (unsigned long long)hash.h);
        if (measuredCpu)
            std::printf("  thread CPU budget %.1f%%, worst %.3f ms, over budget %d/%d (Linux only)\n",
                        100 * cpuTotal / (measuredCpu * budget), cpuWorst, cpuLate, measuredCpu);
        std::fflush(stdout);
        if (peak == 0) return 2;
        for (int n = 0; n < 24; ++n) {
            const uint8_t msg[] = {0x80, uint8_t(40 + 2*n), 64};
            if (!m->midi(msg, 3)) return 2;
        }
        m->run(2000 * kMs);
    }
}
