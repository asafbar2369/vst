#include "machines/drivers.h"
#include "Source/PluginProcessor.h"
#include "Source/PcmRom.h"

namespace lemus::drivers {
const MachineInfo& d50()
{
    static const MachineInfo info {
        "d50", "D-50 / LA", "Private LA synthesis prototype", Kind::Instrument,
        {{la50pcm::image, 524288, la50pcm::digest, la50pcm::crc, true,
          "PCM partials stay silent without the PCM ROM", "PCM ROM", "Synth partials only",
          "D-50 PCM (IC30 or IC30 + IC29). This private build supports your embedded 512 KiB image. In external-ROM builds the PCM is not included: Lemus uses your own dump.",
          {"Synthesis: Synth partials, ring modulation, effects, editing, MIDI and SysEx", "Samples: Optional WAV and AIFF overrides per PCM number"},
          {"PCM: Silent until your own ROM dump is supplied (nothing replaces Roland's waves)"}, {}}}, {},
        [](const RomSet& roms) { auto p=std::make_unique<La50Processor>(la50pcm::load(roms.find(la50pcm::image)));
            p->setCurrentProgram(La50Processor::firstLibraryProgram);
            return p; }
    };
    return info;
}
}


