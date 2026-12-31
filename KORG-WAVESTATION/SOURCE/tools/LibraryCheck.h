// Checks a factory library that the user supplies: framing, checksums, documented value ranges, bit-exact round trips, dependencies and rendering.
#pragma once
#include "Control.h"
namespace ws {
struct LibraryCheck {
    int romBanks = 0; std::set<std::string> skipped; SysexReport import; int performances = 0, patches = 0, sequences = 0, steps = 0;          // in the banks that are present
    int outOfRange = 0; std::map<std::string, int> fields;                                     // documented field -> values outside its documented range
    int fxChanged = 0, seqChanged = 0, derivedChanged = 0; std::map<int, int> derivedAt;       // after decoding and encoding again: performances, sequences, patches; byte -> patches
    int exportChanged = -1;                                                                   // bytes that differ when the banks are dumped again, -1: not compared
    std::set<int> waves, fxTypes; std::map<std::string, int> missing; int complete = 0, partly = 0;                         // PCM waves and effects in use; what is not available -> number of performances
    int rendered = 0, silent = 0, broken = 0;                                                 // performances played with the given waves
    std::vector<std::string> banks; std::string report(bool names, const Control&) const;
};
// Factory banks of a firmware in the control's ROM manager are imported first. waves may be null: then nothing is rendered.
LibraryCheck checkLibrary(Control&, std::vector<NamedData> sysex, std::shared_ptr<const WaveSet> waves);
}
