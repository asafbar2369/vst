#pragma once
// Which of the K2000's ROMs a file is, whatever its name.
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "k2/machine.h"

namespace k2::app {

inline constexpr const char* kRomNames[] = {"eng_hi", "eng_lo", "eng387_hi", "eng387_lo", "su_hi", "su_lo", "su6_hi", "su6_lo",
                                            "su1_hi", "su1_lo", "suvx_hi", "suvx_lo", "lcd_font", "pcm1h", "pcm1l",
                                            "pcm2h", "pcm2l", "pcm3h", "pcm3l", "pcm4h", "pcm4l", "fx",
                                            "rm1_1", "rm1_2", "rm1_3", "rm1_4", "rm2_1", "rm2_2", "rm2_3", "rm2_4"};
// By size and content; null: none of them. Setup ROMs: su v1.2TS, su6 v6.0, su1 v1.0, suvx K2VX v5.00.
const char* romName(const std::vector<uint8_t>& file);
// A dump read as a larger chip: takes away a first half that is empty or the same as the second. False when it is neither.
bool halveDump(std::vector<uint8_t>& dump);
// Setup ROMs v1.2TS and "K2000 + ROM" are both su_hi and su_lo, and halves of different ones don't fit. By size: the largest that
// has both halves; 0: none.
size_t setupPair(const std::map<size_t, std::vector<uint8_t>>& hi, const std::map<size_t, std::vector<uint8_t>>& lo);
// Where it goes in the set for that OS; null: not in that set. "1.0C", or v3.87C by its setup ROM: "3.87C-1.2TS" (or just "3.87C"),
// "3.87C-6.0", "3.87C-1.0", "3.87C-VX".
std::vector<uint8_t>* romSlot(Roms& roms, const std::string& name, const std::string& os = "1.0C");
// v1.0C has its programs in the engine ROMs; its K2000s left the setup ROMs' sockets empty.
bool romNeeded(const std::string& name, const std::string& os);
// Only the engine ROMs are needed to start: v3.87C runs without any other chip, as a K2000 with empty sockets would. This puts
// what an empty socket reads in place of every other ROM that is missing or not whole, and says which. No sound and no data is made
// up: without sample ROMs their keymaps are silent, and without the effects ROM the unit is mute and MIX is dry.
struct EmptySockets {
    bool setup = false, pcm = false, fx = false, font = false;
    bool any() const { return setup || pcm || fx || font; }
};
std::vector<uint8_t> plainLettering();  // for the display when its own font ROM is missing: ours, with only the letters of ASCII
EmptySockets emptySockets(Roms& roms);

}  // namespace k2::app
