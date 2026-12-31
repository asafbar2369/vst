#pragma once
// The files behind the K2000's three drives. Its thread answers the machine's ports; the audio thread never waits for it,
// except in an offline render.
#include <juce_core/juce_core.h>

#include <array>
#include <functional>
#include <memory>

#include "app/image.h"
#include "k2/machine.h"

class Drives : private juce::Thread {
public:
    // changed: gives the machine now running the drive's medium() as it is by then, one call at a time.
    explicit Drives(std::function<void(k2::Drive)> changed);
    ~Drives() override;

    // On failure the drive keeps the disk it had. So it does while the K2000 writes on it: the OS would go on on the next one.
    bool insert(k2::Drive, const juce::File&, juce::String& err);          // a disk image, .iso or .cue
    bool insertFiles(const juce::Array<juce::File>&, juce::String& err);   // K2000 files or folders: a read-only disk at SCSI 1.
                                                                           // When true, err names what was left out
    bool drop(const juce::Array<juce::File>&, juce::String& err);          // either, by what they are
    bool createEmpty(k2::Drive, const juce::File&, juce::String& err);     // formatted; never over an existing file
    bool eject(k2::Drive, juce::String& err);
    static bool isK2000File(const juce::File&);  // by its extension
    juce::String text(k2::Drive) const;  // "disk.img (read only)", "3 files", or empty
    k2::Medium medium(k2::Drive) const;
    juce::String problem() const;        // disks of the project that could not be put in
    std::unique_ptr<juce::XmlElement> toXml() const;  // which files, also those not found
    void fromXml(const juce::XmlElement*);            // null: all drives empty

    void attach(k2::Machine&);         // puts the disks in; from now on this machine is served. Before it starts to run
    void finish(k2::Machine& m);       // offline render: until the machine has its sectors, a second at most

private:
    struct Slot {
        juce::Array<juce::File> files;
        juce::StringArray paths;  // as the project has them, which may be from another system
        bool loose = false;
        juce::String text, problem;
        std::shared_ptr<void> lock;  // Linux and macOS: of the file, against a second writer
        std::unique_ptr<juce::InputStream> in;
        std::unique_ptr<juce::FileOutputStream> out;  // null: read only
        k2::app::Layout layout;
        k2::Medium medium;
        juce::uint32 wrote = 0;  // when, in ms; 0: never
    };
    static constexpr int kDrives = 3;
    static bool open(k2::Drive, const juce::File&, Slot&, juce::String& err);
    static bool gather(const juce::Array<juce::File>&, Slot&, juce::String& err);
    void put(k2::Drive, Slot);
    bool writing(k2::Drive, juce::String& err) const;
    bool holds(k2::Drive, const juce::File&) const;
    void serve(Slot&, k2::SectorPort&);
    void run() override;

    const std::function<void(k2::Drive)> changed_;
    juce::CriticalSection lock_;  // all below; never taken by the audio thread, and nothing else is taken while it is held
    std::array<Slot, kDrives> slots_;
    k2::Machine* machine_ = nullptr;
    uint8_t buffer_[k2::SectorPort::kRun * k2::SectorPort::kSector];
};
