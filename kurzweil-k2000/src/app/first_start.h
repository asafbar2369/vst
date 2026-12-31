#pragma once
// The setup ROM holds the settings and programs that a new K2000 starts with. Without it the OS starts with settings of 0 and no
// program at all. This makes that state usable, and nothing more: no factory sound is imitated.
#include "k2/machine.h"

namespace k2::app {

constexpr int kFirstOwn = 200;  // the first number of the user's bank

bool setupMissing(const Roms& roms);
bool setReceivePage(Machine& m, bool localKeyboard);  // SCSI ID 6 as with a setup ROM; without a local keyboard channel, or as the OS starts: 1
// On a machine that shows its program page after the hard reset: SCSI ID 6 as every K2000 has it (0 is the first drive's), an
// empty keymap, without which v3.87C follows a null pointer and restarts at a note, and the Init programs, made of the K2000's own
// oscillators. Ends on the first of them, after a power cycle.
bool startWithoutSetup(Machine& m);
bool samplesMissing(const Roms& roms);  // all of the K2000's own; most factory programs are silent then
bool addInitPrograms(Machine& m);       // the three Init programs alone, chosen after a power cycle: something that sounds

}  // namespace k2::app
