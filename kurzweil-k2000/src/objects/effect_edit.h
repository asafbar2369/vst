// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
// The parameters of a K2000 effect: a type (the "configuration") and up to 21 values that depend on it.
// The layout and the texts were read from the display of the original OS, and the limits are those of the manual (chapter 9).
#pragma once
#include "krz.h"

namespace kv::effect {
using Ptr = std::shared_ptr<const Plain>;
constexpr int Types = 27, Values = 21;
/** how a value is shown. The names have the limits where one unit has more than one */
enum class Kind { Level, Speed, Depth, Nine, Feedback, Ms10, Ms60, Ms70, Ms80, Delay750, Delay1500, Band1, Band2, Band3, Gain, LowPass, Source, Damping, RoomTime, HallTime, UltimateTime, Volume, Size, Position, GrossTime, Shape, GateTime, Accent };
struct Field { std::string group, label; Kind kind; int index; bool list() const { return kind == Kind::Source || kind == Kind::Damping || kind == Kind::Size || kind == Kind::Position || kind == Kind::Shape; } };

const std::string& typeName(int type);         // 1 to 27
const std::vector<Field>& fields(int type);    // the fields of one group are together
std::string whyNotEditable(const Object&);
int type(const Plain&);
int get(const Plain&, const Field&);
int maximum(const Field&);                     // the minimum is always 0
Ptr set(const Ptr&, const Field&, int value);
/** another type. Values that both types have, such as the chorus of two types, are kept */
Ptr setType(const Ptr&, int type);
/** the time of the room simulator depends on the size of the room, so it needs the effect */
std::string text(const Plain&, const Field&, int value);
/** the value that is nearest to a text, such as "340" for a delay */
std::optional<int> parse(const Plain&, const Field&, const std::string&);
Ptr newEffect(int hash, const std::string& name, int type = 24);
}
