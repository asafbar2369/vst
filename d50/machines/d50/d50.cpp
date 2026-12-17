#include "machines/drivers.h"
#include "Source/PluginProcessor.h"
#include "Source/PcmRom.h"

namespace lemus::drivers {
const MachineInfo& d50()
{
    static const MachineInfo info {
        "d50", "D-50 / LA", "Private LA synthesis prototype", Kind::Instrument,
        {{la50pcm::image, 524288, la50pcm::digest, "e2aed2d9", true,
          "Generated waves take the place of the PCM ROM", "PCM ROM", "Synthetic PCM",
          "D-50 PCM (IC30 or IC30 + IC29). This private build supports your embedded 512 KiB image. In external-ROM builds the PCM is not included: Lemus uses your own dump.",
          {"Synthesis: Four partials, editing, MIDI and SysEx", "Samples: Optional WAV and AIFF overrides"},
          {"PCM: Original data unavailable"}, {}}}, {},
        [](const RomSet& roms) { auto p=std::make_unique<La50Processor>(la50pcm::load(roms.find(la50pcm::image)));
            p->setCurrentProgram(La50Processor::firstLibraryProgram);
            return p; }
    };
    return info;
}
}


