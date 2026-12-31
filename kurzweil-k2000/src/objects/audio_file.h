// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
// Reads WAV, AIFF and IFF-8SVX files as samples, and writes samples as WAV files. Port of parts of KurzFiler's krz-core.js (GPL v3 or later).
#pragma once
#include "krz.h"

namespace kv::audio {
bool isAudio(const Bytes&);
std::shared_ptr<const Sample> read(const Bytes&, const std::string& fileName);
struct Info { std::optional<int> root; std::optional<std::pair<int64_t, int64_t>> loop; int32_t period = 0; };
/** one or two channels of the same length */
std::shared_ptr<const Sample> build(const std::string& name, const std::vector<std::vector<int16_t>>& channels, double rate, const Info&);
struct Wav { std::string name; Bytes data; };
/** one file for each mono or stereo sound */
std::vector<Wav> toWav(const Sample&);
}
