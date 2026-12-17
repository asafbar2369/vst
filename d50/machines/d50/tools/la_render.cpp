// la_render: offline renders of the D-50 engine, without a plug-in host or JUCE.
//
//   la_render [options] -o out.wav
//     --patch FILE      raw D-50 patches, 448 bytes each (a bank as written by tools/d50_bank.py, or a
//                       single temporary area); default: the built-in neutral init patch
//     --syx FILE        a D-50 bulk dump (.syx); patches are read from its Patch Memory DT1 messages
//     --index N         which patch of the file, 0-based (default 0)
//     --pcm FILE        the user's own PCM ROM: the 512 KiB IC30, or IC30 and IC29 given as two --pcm
//     --rate HZ         output rate (default 32000: the chip's own samples, no resampling)
//     --note N --vel V  note (default 60) and velocity 1..127 (default 100); repeat --note for chords
//     --hold SEC        key down time (default 2), --tail SEC after release (default 2)
//     --wheel V --at V  mod wheel / aftertouch 0..127 held for the whole render
//     --bend V          pitch bend -8192..8191 held for the whole render
//     --raw             also print the peak and RMS of the result
// Writes 32-bit float stereo WAV. Every render is deterministic: same arguments, same bytes.

#include "D50Engine.h"
#include "PcmSpace.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace
{
std::vector<uint8_t> readFile (const std::string& path)
{
    std::ifstream f (path, std::ios::binary);
    return std::vector<uint8_t> ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
}

float decodeWord (unsigned x)
{
    const unsigned n = (x & 0x8000u) | ((x << 8) & 0x4000u) | ((x >> 1) & 0x3f80u) | ((x << 1) & 0x7eu) | ((x >> 7) & 1u);
    const float level = std::exp2 (float (int (n & 32767u) - 32767) / 2048.f);
    return (n & 32768u) ? -level : level;
}

// Patch memory from Roland DT1 messages (model 14H, address 02 00 00 upwards).
std::vector<uint8_t> patchesFromSyx (const std::vector<uint8_t>& d)
{
    std::vector<uint8_t> mem;
    for (size_t i = 0; i < d.size(); ++i)
    {
        if (d[i] != 0xF0) continue;
        size_t j = i;
        while (j < d.size() && d[j] != 0xF7) ++j;
        if (j >= d.size()) break;
        if (j - i > 10 && d[i + 1] == 0x41 && d[i + 3] == 0x14 && d[i + 4] == 0x12)
        {
            const uint32_t addr = (uint32_t (d[i + 5]) << 14) | (uint32_t (d[i + 6]) << 7) | d[i + 7];
            const uint32_t base = 0x02u << 14;
            if (addr >= base)
                for (size_t k = i + 8; k < j - 1; ++k)
                {
                    const size_t at = addr - base + (k - i - 8);
                    if (at >= 64 * 448) break;
                    if (mem.size() <= at) mem.resize (at + 1);
                    mem[at] = d[k];
                }
        }
        i = j;
    }
    return mem;
}

void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int rate)
{
    std::ofstream f (path, std::ios::binary);
    auto u32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); };
    auto u16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    const uint32_t n = (uint32_t) l.size(), data = n * 8;
    f.write ("RIFF", 4); u32 (36 + data); f.write ("WAVE", 4);
    f.write ("fmt ", 4); u32 (16); u16 (3); u16 (2); u32 ((uint32_t) rate); u32 ((uint32_t) rate * 8); u16 (8); u16 (32);
    f.write ("data", 4); u32 (data);
    for (uint32_t i = 0; i < n; ++i) { f.write ((const char*) &l[i], 4); f.write ((const char*) &r[i], 4); }
}

// A neutral patch: one sawtooth synth partial per tone, open filter, organ envelope. Not a Roland sound.
void initPatch (uint8_t* p)
{
    std::memset (p, 0, 448);
    for (int t = 0; t < 2; ++t)
    {
        for (int q = 0; q < 2; ++q)
        {
            uint8_t* b = p + t * 192 + q * 64;
            b[0] = 36; b[1] = 50; b[2] = 11; b[3] = 1; b[4] = 0; b[5] = 2; b[6] = 1; b[8] = 0;
            b[13] = 100; b[14] = 0; b[15] = 8; b[18] = 0;
            b[35] = 100; b[36] = 50; b[38] = 12;
            b[39] = 0; b[40] = 50; b[41] = 50; b[42] = 50; b[43] = 0;    // TVA T1..T5
            b[44] = 100; b[45] = 100; b[46] = 100; b[47] = 100; b[48] = 0; // L1..L3, sustain, end
        }
        uint8_t* c = p + t * 192 + 128;
        for (int k = 0; k < 10; ++k) c[k] = 0;
        c[10] = 0;           // structure 1
        c[20] = 50; c[21] = 50; c[22] = 50; // P-ENV levels neutral
        c[46] = 3; c[47] = 50;
    }
    uint8_t* pb = p + 384;
    pb[18] = 0; pb[19] = 24; pb[21] = 2; pb[22] = 24; pb[23] = 24; pb[24] = 50; pb[25] = 50; pb[26] = 2; pb[27] = 12;
    pb[32] = 100; pb[33] = 50;
}
} // namespace

int main (int argc, char** argv)
{
    std::string out, patchPath, syxPath;
    std::vector<std::string> pcmPaths;
    int index = 0, rate = 32000, vel = 100, wheel = 0, at = 0, bend = 0;
    std::vector<int> notes;
    double hold = 2.0, tail = 2.0;
    bool raw = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&] { if (i + 1 >= argc) { std::fprintf (stderr, "missing value for %s\n", a.c_str()); std::exit (2); } return std::string (argv[++i]); };
        if (a == "-o") out = next();
        else if (a == "--patch") patchPath = next();
        else if (a == "--syx") syxPath = next();
        else if (a == "--index") index = std::atoi (next().c_str());
        else if (a == "--pcm") pcmPaths.push_back (next());
        else if (a == "--rate") rate = std::atoi (next().c_str());
        else if (a == "--note") notes.push_back (std::atoi (next().c_str()));
        else if (a == "--vel") vel = std::atoi (next().c_str());
        else if (a == "--hold") hold = std::atof (next().c_str());
        else if (a == "--tail") tail = std::atof (next().c_str());
        else if (a == "--wheel") wheel = std::atoi (next().c_str());
        else if (a == "--at") at = std::atoi (next().c_str());
        else if (a == "--bend") bend = std::atoi (next().c_str());
        else if (a == "--raw") raw = true;
        else { std::fprintf (stderr, "unknown option %s\n", a.c_str()); return 2; }
    }
    if (out.empty()) { std::fprintf (stderr, "usage: la_render [options] -o out.wav (see source)\n"); return 2; }
    if (notes.empty()) notes.push_back (60);

    uint8_t patch[448];
    initPatch (patch);
    if (! patchPath.empty() || ! syxPath.empty())
    {
        const auto data = ! syxPath.empty() ? patchesFromSyx (readFile (syxPath)) : readFile (patchPath);
        if (data.size() < size_t (index + 1) * 448) { std::fprintf (stderr, "no patch %d in the file\n", index); return 1; }
        std::memcpy (patch, data.data() + size_t (index) * 448, 448);
    }

    std::unique_ptr<dc::PcmSpace> pcm;
    if (! pcmPaths.empty())
    {
        std::vector<uint8_t> rom;
        for (auto& p : pcmPaths) { auto d = readFile (p); rom.insert (rom.end(), d.begin(), d.end()); }
        if (rom.size() != 524288) { std::fprintf (stderr, "PCM ROM must total 524288 bytes (got %zu)\n", rom.size()); return 1; }
        pcm = std::make_unique<dc::PcmSpace>();
        pcm->words.resize (dc::PcmSpace::kWords);
        for (size_t k = 0; k < dc::PcmSpace::kWords; ++k) pcm->words[k] = decodeWord (unsigned (rom[k * 2]) * 256u + rom[k * 2 + 1]);
    }

    dc::D50Engine engine;
    engine.prepare (rate, 512);
    engine.setPcm (pcm.get());
    engine.setPatch (patch);
    engine.setModWheel (float (wheel) / 127.0f);
    engine.setAftertouch (float (at) / 127.0f);
    engine.setPitchBend (float (bend) / (bend < 0 ? 8192.0f : 8191.0f));

    const size_t onSamples = size_t (hold * rate), total = onSamples + size_t (tail * rate);
    std::vector<float> l (total, 0.0f), r (total, 0.0f);
    for (int n : notes) engine.noteOn (n, float (vel) / 127.0f);
    engine.render (l.data(), r.data(), (int) onSamples);
    for (int n : notes) engine.noteOff (n);
    engine.render (l.data() + onSamples, r.data() + onSamples, (int) (total - onSamples));
    writeWav (out, l, r, rate);
    if (raw)
    {
        double peak = 0, sum = 0;
        for (size_t i = 0; i < total; ++i)
        {
            peak = std::max ({ peak, (double) std::fabs (l[i]), (double) std::fabs (r[i]) });
            sum += double (l[i]) * l[i] + double (r[i]) * r[i];
        }
        std::printf ("peak %.6f rms %.6f\n", peak, std::sqrt (sum / (2.0 * double (total))));
    }
    return 0;
}
