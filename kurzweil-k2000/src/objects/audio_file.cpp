// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
#include "audio_file.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace kv::audio {
namespace {
struct In {
    const Bytes& b;
    int u8(size_t p) const { if (p >= b.size()) throw Error("The audio file is incomplete."); return b[p]; }
    int le16(size_t p) const { return u8(p) | u8(p + 1) << 8; }
    int be16(size_t p) const { return u8(p) << 8 | u8(p + 1); }
    uint32_t le32(size_t p) const { return uint32_t(le16(p)) | uint32_t(le16(p + 2)) << 16; }
    uint32_t be32(size_t p) const { return uint32_t(be16(p)) << 16 | uint32_t(be16(p + 2)); }
    bool is(size_t p, const char* s) const { return p + 4 <= b.size() && !memcmp(b.data() + p, s, 4); }
    double ext80(size_t p) const { int e = (u8(p) & 127) << 8 | u8(p + 1); double m = 0; for (size_t i = 0; i < 8; ++i) m = m * 256 + u8(p + 2 + i); return e == 0 && m == 0 ? 0 : (u8(p) & 128 ? -1 : 1) * std::ldexp(m, e - 16383 - 63); }
};
int16_t clamp16(double v) { return int16_t(std::max(-32768.0, std::min(32767.0, std::floor(v + .5)))); }
float asFloat(uint32_t v) { float f; memcpy(&f, &v, 4); return f; }
using Channels = std::vector<std::vector<int16_t>>;

std::shared_ptr<const Sample> wav(const Bytes& b, const std::string& name) {
    In in{ b }; if (!in.is(8, "WAVE")) throw Error("Unknown file format (expected WAVE).");
    size_t p = 12, end = std::min(b.size(), size_t(in.le32(4)) + 8), data = 0, dataLen = 0; int tag = 0, ch = 0, align = 0, bits = 0; uint32_t rate = 0; bool fmt = false, smpl = false; Info info;
    while (p + 8 <= end) {
        size_t body = p + 8, len = in.le32(p + 4); if (body + len > b.size()) len = b.size() - body;
        if (in.is(p, "fmt ")) { tag = in.le16(body); bits = in.le16(body + 14); if (tag == 0xfffe && len >= 26) tag = in.le16(body + 24); ch = in.le16(body + 2); rate = in.le32(body + 4); align = in.le16(body + 12); fmt = true; }
        else if (in.is(p, "data") && !data) { data = body; dataLen = len; }
        else if (in.is(p, "smpl") && !smpl && len >= 36) {
            smpl = true; info.period = int32_t(in.le32(body + 8)); info.root = in.u8(body + 12) & 127;
            if (in.le32(body + 28) >= 1 && len >= 60) info.loop = { { in.le32(body + 44), in.le32(body + 48) } };
        }
        p = body + len + (len & 1);
    }
    if (!fmt) throw Error("The WAV file has no format chunk.");
    if (!data) throw Error("The WAV file has no audio data.");
    if (tag != 1 && tag != 3) throw Error("Unsupported WAV format (compressed audio). Please use PCM.");
    if (rate > 44098 && rate < 44102) rate = 44100; else if (rate > 22048 && rate < 22052) rate = 22050;
    int bps = bits / 8; if (ch < 1 || rate < 1) throw Error("The WAV file has no channels.");
    if (bps < 1 || (tag == 3 && bps != 4 && bps != 8) || (tag == 1 && bps > 4)) throw Error("Unsupported WAV bit depth: " + std::to_string(bits));
    size_t step = align ? size_t(align) : size_t(bps * ch), frames = dataLen / step; Channels c(size_t(std::min(ch, 2)), std::vector<int16_t>(frames));
    for (size_t i = 0; i < frames; ++i) for (size_t k = 0; k < c.size(); ++k) {
        size_t q = data + i * step + k * size_t(bps); int16_t v;
        if (tag == 3) { double x; if (bps == 8) { uint64_t u = uint64_t(in.le32(q + 4)) << 32 | in.le32(q); memcpy(&x, &u, 8); } else x = double(asFloat(in.le32(q))); v = std::isnan(x) ? 0 : clamp16(x * 32767); }
        else if (bps == 1) v = int16_t((in.u8(q) - 128) * 256); else v = int16_t(in.le16(q + size_t(bps) - 2));
        c[k][i] = v;
    }
    return build(name, c, rate, info);
}
std::shared_ptr<const Sample> aiff(const Bytes& b, const std::string& name) {
    In in{ b }; bool aifc = in.is(8, "AIFC"); size_t p = 12, data = 0, dataLen = 0; int ch = 0, bits = 0; uint32_t frames = 0; double rate = 0; std::string comp = "NONE"; std::map<int, uint32_t> marks; bool inst = false; int base = 0, mode = 0, from = 0, to = 0;
    while (p + 8 <= b.size()) {
        size_t len = in.be32(p + 4), q = p + 8;
        if (in.is(p, "COMM")) { ch = in.be16(q); frames = in.be32(q + 2); bits = in.be16(q + 6); rate = in.ext80(q + 8); if (aifc && len >= 22) { in.be32(q + 18); comp.assign(b.begin() + long(q) + 18, b.begin() + long(q) + 22); } }
        else if (in.is(p, "SSND")) { data = q + 8 + in.be32(q); size_t e = std::min(b.size(), q + len); dataLen = e > data ? e - data : 0; }
        else if (in.is(p, "MARK")) { int n = in.be16(q); size_t m = q + 2; for (int i = 0; i < n; ++i) { marks[in.be16(m)] = in.be32(m + 2); size_t s = size_t(in.u8(m + 6)); m += 7 + s + ((s + 1) & 1); } }
        else if (in.is(p, "INST")) { inst = true; base = in.u8(q); mode = in.be16(q + 8); from = in.be16(q + 10); to = in.be16(q + 12); }
        p = q + len + (len & 1);
    }
    if (!ch || !data || rate <= 0) throw Error("The AIFF file is incomplete.");
    bool fl = comp == "fl32" || comp == "FL32", little = comp == "sowt"; if (comp != "NONE" && comp != "twos" && !little && !fl) throw Error("Unsupported AIFF-C compression: " + comp);
    size_t bps = size_t((bits + 7) / 8), step = bps * size_t(ch); if (!bps) throw Error("The AIFF file is incomplete.");
    size_t n = std::min(size_t(frames), dataLen / step); Channels c(size_t(std::min(ch, 2)), std::vector<int16_t>(n));
    for (size_t i = 0; i < n; ++i) for (size_t k = 0; k < c.size(); ++k) {
        size_t q = data + i * step + k * bps;
        c[k][i] = fl ? clamp16(double(asFloat(in.be32(q))) * 32767) : bps == 1 ? int16_t(in.u8(q) << 8) : little ? int16_t(in.le16(q + bps - 2)) : int16_t(in.be16(q));
    }
    Info info; if (inst) { info.root = base & 127; if (mode && marks.count(from) && marks.count(to) && marks[to] > marks[from]) info.loop = { { marks[from], int64_t(marks[to]) - 1 } }; }
    return build(name, c, rate, info);
}
std::shared_ptr<const Sample> iff(const Bytes& b, std::string name) {
    In in{ b }; if (name.size() > 4 && name.compare(name.size() - 4, 4, ".iff") == 0) name.resize(name.size() - 4);
    size_t p = 12, body = 0, n = 0; bool head = false; uint32_t one = 0, repeat = 0; int rate = 0;
    while (p + 8 <= b.size()) {
        size_t len = in.be32(p + 4), q = p + 8;
        if (in.is(p, "VHDR")) { head = true; one = in.be32(q); repeat = in.be32(q + 4); rate = in.be16(q + 12); if (in.u8(q + 14) != 1) throw Error("Number of octaves not supported"); if (in.u8(q + 15)) throw Error("Compression not supported"); }
        else if (in.is(p, "BODY")) { body = q; n = std::min(b.size(), q + len) - q; }
        else if (in.is(p, "NAME")) { name.clear(); for (size_t i = q; i < std::min(b.size(), q + len) && b[i]; ++i) name += char(b[i]); }
        p = q + len + (len & 1);
    }
    if (!head) throw Error("Could not find IFF-VHDR information");
    if (!body || !rate) throw Error("Could not find IFF-BODY information");
    Channels c(1); for (size_t i = 0; i < n; ++i) c[0].push_back(int16_t(b[body + i] << 8));
    if (!repeat && one && one < n) c[0].resize(one);
    Info info; if (repeat) info.loop = { { one, int64_t(one) + repeat - 1 } };
    return build(name, c, rate, info);
}
}
bool isAudio(const Bytes& b) { In in{ b }; return in.is(0, "RIFF") || (in.is(0, "FORM") && (in.is(8, "AIFF") || in.is(8, "AIFC") || in.is(8, "8SVX"))); }
std::shared_ptr<const Sample> build(const std::string& name, const Channels& channels, double rate, const Info& info) {
    int64_t frames = channels.empty() ? 0 : int64_t(channels[0].size()); if (frames < 1) throw Error("The audio file contains no samples.");
    auto s = std::make_shared<Sample>(makeHash(200, Sample_), cleanName(name).substr(0, 16)); s->flags = channels.size() == 2;
    for (auto& c : channels) {
        SoundHeader h; h.period = info.period > 0 ? info.period : std::max(1, int32_t(std::floor(1e9 / rate))); h.setRootKey(info.root.value_or(60));
        h.end = int32_t(info.loop ? std::min(info.loop->second, frames - 1) : frames - 1); h.loop = int32_t(info.loop ? std::max<int64_t>(0, std::min<int64_t>(info.loop->first, h.end)) : h.end);
        Bytes d; d.reserve(size_t(h.end + 1) * 2); for (int32_t i = 0; i <= h.end; ++i) { d.push_back(uint8_t(c[size_t(i)] >> 8)); d.push_back(uint8_t(c[size_t(i)])); }
        h.sound = Sound::of(std::move(d)); s->headers.push_back(std::move(h));
    }
    return s;
}
std::shared_ptr<const Sample> read(const Bytes& b, const std::string& fileName) {
    std::string n = fileName; for (char& c : n) c = char(tolower(uint8_t(c)));
    In in{ b };
    if (in.is(0, "RIFF")) return wav(b, n);
    if (in.is(0, "FORM") && (in.is(8, "AIFF") || in.is(8, "AIFC"))) return aiff(b, n);
    if (in.is(0, "FORM") && in.is(8, "8SVX")) return iff(b, n);
    throw Error("Don't know how to load \"" + fileName + "\".");
}
std::vector<Wav> toWav(const Sample& s) {
    std::vector<Wav> out; std::string base = s.name; while (!base.empty() && base.back() == ' ') base.pop_back(); while (!base.empty() && base[0] == ' ') base.erase(0, 1); if (base.empty()) base = "Sample " + std::to_string(s.id());
    for (int hi : s.soundIndexes()) {
        auto& h = s.headers[size_t(hi)]; if (!h.sound) continue;
        const SoundHeader* h2 = s.stereo() && size_t(hi) + 1 < s.headers.size() ? &s.headers[size_t(hi) + 1] : nullptr;
        uint32_t rate = uint32_t(1000000000 / h.period), ch = s.stereo() ? 2 : 1; if (rate > 44098 && rate < 44102) rate = 44100; else if (rate > 22048 && rate < 22052) rate = 22050;
        Bytes b; auto str = [&](const char* t) { b.insert(b.end(), t, t + 4); }; auto u16 = [&](uint32_t v) { b.push_back(uint8_t(v)); b.push_back(uint8_t(v >> 8)); }; auto u32 = [&](uint32_t v) { u16(v & 0xffff); u16(v >> 16); };
        uint32_t pcm = uint32_t(h.sound.frames()) * 2 * ch, sm = h.looped() ? 60 : 36;
        str("RIFF"); u32(12 + 24 + 8 + pcm + 8 + sm - 8); str("WAVE"); str("fmt "); u32(16); u16(1); u16(ch); u32(rate); u32(rate * ch * 2); u16(ch * 2); u16(16); str("data"); u32(pcm);
        for (int i = 0; i < h.sound.frames(); ++i) { u16(uint32_t(h.sound.at(i)) & 0xffff); if (ch == 2) u16(h2 && h2->sound && i < h2->sound.frames() ? uint32_t(h2->sound.at(i)) & 0xffff : 0); }
        str("smpl"); u32(sm); u32(0); u32(0); u32(uint32_t(h.period)); u32(uint32_t(h.rootKey & 255)); u32(0); u32(0); u32(0); u32(h.looped()); u32(0);
        if (h.looped()) { u32(0); u32(0); u32(uint32_t(h.loop)); u32(uint32_t(h.end)); u32(0); u32(0); }
        out.push_back({ base + " " + noteName(h.rootKey) + ".wav", std::move(b) });
    }
    return out;
}
}
