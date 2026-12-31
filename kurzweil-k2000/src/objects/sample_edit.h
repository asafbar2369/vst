// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
// The start, the loop and the end of a sample. Port of KurzFiler's k2-sample.js (GPL v3 or later).
// All points are places in the sound that is known, so that the user can move them out again. They count values of one
// channel from 0, and the end is the last value that plays.
#pragma once
#include "krz.h"

namespace kv::sample {
using Ptr = std::shared_ptr<const Sample>;
enum class Point { Start, Alt, Loop, End };
struct Points { int frames, start, alt, loop, end; int& at(Point p) { return p == Point::Start ? start : p == Point::Alt ? alt : p == Point::Loop ? loop : end; } bool operator==(const Points& o) const { return start == o.start && alt == o.alt && loop == o.loop && end == o.end; } };
struct View : Points { bool looped; double rate; int root; std::vector<Sound> channels; bool loops() const { return looped && loop < end; } };

std::string whyNotEditable(const Object&, int sound = 0);
View view(const Sample&, int sound = 0);
Ptr move(const Ptr&, int sound, Point, int to);
Ptr setLooped(const Ptr&, int sound, bool);
Ptr setRootKey(const Ptr&, int sound, int root);
/** the next zero crossing before (-1) or after (1) a point */
std::optional<int> nextZero(const Sound&, Point, int from, int dir);
/** the zero crossing that is nearest to a place, or the place itself */
int snap(const Sound&, Point, int to);
/** the lowest and highest value from one place up to another, which is not included */
std::pair<int, int> range(const Sound&, double from, double to);
/** all the sound that is known, not only from the start to the end */
Sound whole(const SoundHeader&);
}
