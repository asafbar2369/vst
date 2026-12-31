// ROM management and PCM import, independent of any file format library or GUI.
#pragma once
#include "Waves.h"
#include <map>
#include <span>
namespace ws {
enum class RomStatus : uint8_t { Verified, WrongContents, Unknown };
struct RomCheck { RomStatus status = RomStatus::Unknown; std::string message; };
struct MemoryRegion { std::string name; uint32_t base = 0; std::vector<uint8_t> data; std::vector<bool> loaded; };   // loaded: per known part

class RomManager {
public:
    // Accepts any file. Identification is by size + CRC-32 + SHA-1; SHA-256 is computed and reported for the record.
    RomCheck add(std::string fileName, std::vector<uint8_t> data);
    void clear() { files.clear(); }
    const std::vector<RomFile>& loaded() const { return files; }
    struct SetStatus { std::string set; Model model; RomKind kind; int parts = 0, present = 0; std::vector<std::string> missing; bool complete() const { return parts == present; } };
    std::vector<SetStatus> status() const;
    std::vector<Model> detectedModels() const;            // models with a complete system ROM set
    // Interleaves a set's parts into one image as the board maps them (0xFF where a part is missing). System ROMs sit at 0xC00000.
    MemoryRegion image(const std::string& set) const;
    struct Firmware { bool valid = false; std::string set; uint32_t initialPc = 0, initialSp = 0; std::vector<std::string> notes; };
    Firmware inspectFirmware(const std::string& set) const;   // H16 reset vector and sanity checks; the firmware is never executed
    static Firmware inspectImage(const MemoryRegion&);
    std::string report() const;
private:
    std::vector<RomFile> files;
};
Model modelOfRomSet(const std::string& set);

// Wave map: CSV with a header line; columns by name, unknown columns ignored, '#' starts a comment.
//   wave,rom,offset,length,loopStart,loopEnd,format,rate,root,hiKey,alternating,gain,name
struct WaveMapFile { std::vector<MapEntry> entries; std::map<int, std::string> names; std::vector<std::string> errors; };
WaveMapFile parseWaveMap(const std::string& csv);

// WAV import (PCM 8/16/24/32, float; 'smpl' chunk for root note and loop; first channel of stereo files).
struct WavData { std::vector<float> samples; double rate = 0, root = 60; int loopStart = -1, loopEnd = -1; bool alternating = false; std::string error; };
WavData parseWav(std::span<const uint8_t>);
// "032 name.wav", or several zones per wave: "032_k72 name.wav" (highest key 72). Returns false if the name carries no wave number.
bool parseWaveFileName(const std::string& name, int& wave, int& hiKey);
struct NamedWav { std::string name; WavData data; };
std::shared_ptr<const WaveSet> buildFromWavs(std::vector<NamedWav>, std::vector<std::string>& errors);
}
