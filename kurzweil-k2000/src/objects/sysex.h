// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
// The K2000's own MIDI messages, and objects in the form that the instrument has in memory.
// Port of parts of KurzFiler's k2-sysex.js and k2-objects.js (GPL v3 or later).
#pragma once
#include "krz.h"

namespace kv::sysex {
enum Msg { Dump = 0, Load = 1, Dack = 2, Dnak = 3, Dir = 4, Info = 5, New = 6, Del = 7, Write = 9, Read = 10, DirBank = 12, EndOfBank = 13 };
/** the type number of an object in a message */
int messageType(int objectType);
Bytes write(int dev, int hash, const std::string& name, const Bytes& data);
Bytes dir(int dev, int hash);
Bytes readObject(int dev, int hash);
Bytes del(int dev, int hash);
/** asks for a part of an object. The answer is a Load message. */
Bytes dump(int dev, int hash, int offset, int size);
struct Answer { int msg = -1, dev = 0, type = 0, id = 0, size = 0, code = 0, offset = 0; bool inRam = false, ok = false; std::string name; Bytes data; };
/** nullopt if it is not a complete message of a K2000 */
std::optional<Answer> parse(const Bytes&);
/** the two program changes that select a program from 0 to 999 */
std::array<uint8_t, 4> selectProgram(int channel, int id);

/** the bytes of a program in the form of the K2000, which has all segments. unused: also with the data of segments that Globals switches off */
Bytes programBytes(const Program&, bool unused = false);
/** the segments of a program that the K2000 sent, without the unused ones, as in a file */
std::optional<std::vector<Segment>> fileSegments(const Bytes&);
/** true if the object has all the data that it needs from the sample memory */
bool hasSound(const Sample&);
int64_t framesOf(const Sample&);
/** the headers of a sample as they are in memory, when its sound starts at an address */
Bytes sampleBody(const Sample&, int64_t start);
/** any object in the form for a message; address: the place of the sound of a sample */
Bytes objectBytes(const Object&, int64_t address = 0);
}
