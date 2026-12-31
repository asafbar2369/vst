#include "Drives.h"

#ifndef _WIN32
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace {

using k2::Drive;
constexpr const char* kNames[] = {"floppy", "scsi0", "scsi1"};
constexpr int kMostFiles = 512;                       // in the directory of a DOS disk
constexpr juce::int64 kMostBytes = 512 * 1024 * 1024;  // of loose files, which are held in memory

uint32_t newId() {
    static std::atomic<uint32_t> last{0};
    return ++last;
}

// The image that a .cue names: beside it, whatever folder and case the .cue says.
juce::File fileOfCue(const juce::File& cue) {
    for (const auto& line : juce::StringArray::fromLines(cue.loadFileAsString())) {
        if (!line.trimStart().startsWithIgnoreCase("FILE ")) continue;
        const auto named = line.containsChar('"') ? line.fromFirstOccurrenceOf("\"", false, false).upToLastOccurrenceOf("\"", false, false)
                                                   : line.trim().substring(5).upToLastOccurrenceOf(" ", false, false).trim();  // the last word is the type
        const auto name = named.replaceCharacter('\\', '/').fromLastOccurrenceOf("/", false, false);
        for (const auto& f : cue.getParentDirectory().findChildFiles(juce::File::findFiles, false))
            if (f.getFileName().equalsIgnoreCase(name)) return f;
        return cue.getSiblingFile(name.isEmpty() ? "?" : name);
    }
    return {};
}

}  // namespace

Drives::Drives(std::function<void(Drive)> changed) : Thread("K2000 drives"), changed_(std::move(changed)) { startThread(); }
bool Drives::isK2000File(const juce::File& f) { return f.hasFileExtension("krz;k25;k26;mid;wav;aif;aiff"); }
Drives::~Drives() { stopThread(-1); }

bool Drives::open(Drive d, const juce::File& file, Slot& s, juce::String& err) {
    juce::File image = file;
    if (file.hasFileExtension("cue")) {
        image = file.existsAsFile() ? fileOfCue(file) : file;
        if (image == juce::File()) return err = file.getFileName() + " names no image file", false;
    }
    if (!image.existsAsFile()) return err = image.getFullPathName() + " was not found", false;
    auto in = std::make_unique<juce::FileInputStream>(image);
    if (in->failedToOpen()) return err = image.getFullPathName() + " could not be opened: " + in->getStatus().getErrorMessage(), false;
    uint8_t head[16] = {};
    in->read(head, 16);
    const bool raw = head[0] == 0 && head[1] == 0xFF && head[10] == 0xFF && head[11] == 0;  // how every sector of a raw CD begins
    const bool cd = raw || file.hasFileExtension("iso;cue");
    std::string why;
    if (!k2::app::imageLayout(uint64_t(in->getTotalLength()), cd, head, s.layout, why)) return err = image.getFileName() + ": " + juce::String(why), false;
    if (d == Drive::Floppy && (cd || (s.layout.sectors != 1440 && s.layout.sectors != 2880)))
        return err = image.getFileName() + " is not a floppy image. It must have 737,280 or 1,474,560 bytes.", false;
    if (!cd && image.hasWriteAccess()) {
#ifdef _WIN32
        auto out = std::make_unique<juce::FileOutputStream>(image, 16);  // Windows lets one in; such a small buffer is not used
        if (out->openedOk()) s.out = std::move(out);
#else
        if (const int fd = ::open(image.getFullPathName().toRawUTF8(), O_RDWR | O_CLOEXEC); fd >= 0) {
            s.lock = std::shared_ptr<void>(nullptr, [fd](void*) { ::close(fd); });
            if (!::flock(fd, LOCK_EX | LOCK_NB) || errno != EWOULDBLOCK) s.out = std::make_unique<juce::FileOutputStream>(image, 16);
            if (s.out && !s.out->openedOk()) s.out = nullptr;
        }
#endif
    }
    s.in = std::move(in);
    s.files = {file};
    s.medium = {newId(), s.layout.sectors, !s.out, cd};
    s.text = file.getFileName() + (s.out || cd ? "" : " (read only)");
    return true;
}

bool Drives::gather(const juce::Array<juce::File>& from, Slot& s, juce::String& err) {
    juce::Array<juce::File> files;
    juce::StringArray left, gone;
    int others = 0;
    const auto take = [&](const juce::File& f) {
        if (isK2000File(f)) files.add(f);
        else if (++others <= 5) left.add(f.getFileName());
    };
    for (const auto& f : from) {
        if (f.isDirectory()) {
            for (const auto& e : juce::RangedDirectoryIterator(f, true, "*", juce::File::findFiles)) {
                if (e.getFile().getFileName().startsWithChar('.')) continue;  // macOS leaves .DS_Store, and ._NAME.KRZ beside NAME.KRZ
                take(e.getFile());
                if (files.size() > kMostFiles || others > 10000) break;
            }
        } else if (f.existsAsFile()) {
            take(f);
        } else {
            gone.add(f.getFullPathName());
        }
    }
    files.sort();
    if (others > 5) left.add("and " + juce::String(others - 5) + " more");
    if (files.size() > kMostFiles) return err = "More than " + juce::String(kMostFiles) + " files are too many for one disk", false;
    if (files.isEmpty()) return err = gone.isEmpty() ? "No K2000 files (.KRZ) among them" : gone.joinIntoString(", ") + " was not found", false;
    juce::int64 bytes = 0;
    for (const auto& f : files) bytes += f.getSize();
    if (bytes > kMostBytes) return err = "More than 512 MB of files are too much for one disk", false;
    std::vector<k2::app::DosFile> contents;
    for (const auto& f : files) {
        juce::MemoryBlock data;
        if (!f.loadFileAsData(data)) {
            left.add(f.getFileName() + " (could not be read)");
            continue;
        }
        const auto* p = static_cast<const uint8_t*>(data.getData());
        contents.push_back({f.getFileName().toStdString(), {p, p + data.getSize()}});
    }
    std::string why;
    const auto disk = k2::app::dosDisk(contents, 0, why);
    if (disk.empty()) return err = juce::String(why), false;
    s.in = std::make_unique<juce::MemoryInputStream>(juce::MemoryBlock(disk.data(), disk.size()));
    s.layout = {uint32_t(disk.size() / 512), 512, 0};
    s.loose = true;
    s.files = from;
    s.medium = {newId(), s.layout.sectors, true, false};
    s.text = contents.size() == 1 ? juce::String(contents[0].name) : juce::String(contents.size()) + " files";
    if (!gone.isEmpty()) s.problem = gone.joinIntoString(", ") + " was not found";
    if (!left.isEmpty()) err = "Not K2000 files, left out: " + left.joinIntoString(", ");
    return true;
}

void Drives::put(Drive d, Slot s) {
    if (s.paths.isEmpty())
        for (const auto& f : s.files) s.paths.add(f.getFullPathName());
    {
        const juce::ScopedLock lock(lock_);
        std::swap(slots_[size_t(d)], s);
    }
    changed_(d);
    notify();
}

bool Drives::holds(Drive d, const juce::File& f) const {
    const juce::ScopedLock lock(lock_);
    return slots_[size_t(d)].files.contains(f);
}

bool Drives::writing(Drive d, juce::String& err) const {
    const juce::ScopedLock lock(lock_);
    const auto& s = slots_[size_t(d)];
    if (!s.wrote || juce::Time::getMillisecondCounter() - s.wrote >= 3000) return false;
    err = "The K2000 is writing on " + s.text + ". Wait until it is done.";
    return true;
}

bool Drives::insert(Drive d, const juce::File& file, juce::String& err) {
    if (writing(d, err)) return false;
    if (holds(d, file)) {  // looked at first, then taken out: else the drive itself would be the other program that has it open
        Slot trial;
        if (!open(d, file, trial, err)) return false;
        trial = {};
        if (!eject(d, err)) return false;
    }
    Slot s;
    if (!open(d, file, s, err)) return false;
    put(d, std::move(s));
    return true;
}

bool Drives::insertFiles(const juce::Array<juce::File>& files, juce::String& err) {
    Slot s;
    if (writing(Drive::Scsi1, err) || !gather(files, s, err)) return false;
    put(Drive::Scsi1, std::move(s));
    return true;
}

bool Drives::drop(const juce::Array<juce::File>& files, juce::String& err) {
    if (files.size() != 1 || files[0].isDirectory() || isK2000File(files[0])) return insertFiles(files, err);
    const auto size = files[0].getSize();
    return insert(size == 1440 * 512 || size == 2880 * 512 ? Drive::Floppy : Drive::Scsi0, files[0], err);
}

bool Drives::createEmpty(Drive d, const juce::File& file, juce::String& err) {
    if (writing(d, err)) return false;
    if (file.exists()) return err = file.getFileName() + " exists already. Choose another name.", false;
    std::string why;
    const auto disk = k2::app::dosDisk({}, d == Drive::Floppy ? 2880 : 65536, why);
    if (!file.replaceWithData(disk.data(), disk.size())) return err = file.getFullPathName() + " could not be written", false;
    return insert(d, file, err);
}

bool Drives::eject(Drive d, juce::String& err) {
    if (writing(d, err)) return false;
    put(d, {});
    return true;
}

juce::String Drives::text(Drive d) const {
    const juce::ScopedLock lock(lock_);
    return slots_[size_t(d)].text;
}

k2::Medium Drives::medium(Drive d) const {
    const juce::ScopedLock lock(lock_);
    return slots_[size_t(d)].medium;
}

juce::String Drives::problem() const {
    const juce::ScopedLock lock(lock_);
    juce::StringArray all;
    for (const auto& s : slots_)
        if (s.problem.isNotEmpty()) all.add(s.problem);
    return all.joinIntoString(". ");
}

std::unique_ptr<juce::XmlElement> Drives::toXml() const {
    const juce::ScopedLock lock(lock_);
    auto xml = std::make_unique<juce::XmlElement>("DISKS");
    for (size_t d = 0; d < kDrives; ++d)
        for (const auto& path : slots_[d].paths) {
            auto* e = xml->createNewChildElement("DISK");
            e->setAttribute("drive", kNames[d]);
            e->setAttribute("file", path);
            if (slots_[d].loose) e->setAttribute("loose", true);
        }
    return xml;
}

void Drives::fromXml(const juce::XmlElement* xml) {
    for (int d = 0; d < kDrives; ++d) put(Drive(d), {});
    if (!xml) return;
    for (int d = 0; d < kDrives; ++d) {
        juce::Array<juce::File> files;
        juce::StringArray paths;
        bool loose = false;
        for (const auto* e : xml->getChildIterator()) {
            const auto path = e->getStringAttribute("file");
            if (e->getStringAttribute("drive") != kNames[d] || path.isEmpty()) continue;
            paths.add(path);
            files.add(juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File::getCurrentWorkingDirectory().getChildFile(path));
            loose = e->getBoolAttribute("loose");
        }
        if (files.isEmpty()) continue;
        Slot s;
        juce::String err;
        if (!(loose ? gather(files, s, err) : open(Drive(d), files[0], s, err))) {
            s = {};
            s.files = files;
            s.loose = loose;
            s.problem = "Disk not in: " + err;
        }
        s.paths = paths;
        put(Drive(d), std::move(s));
    }
}

void Drives::attach(k2::Machine& m) {
    {
        const juce::ScopedLock lock(lock_);
        machine_ = &m;
        for (int d = 0; d < kDrives; ++d)
            if (slots_[size_t(d)].medium.id) m.insert(Drive(d), slots_[size_t(d)].medium);
    }
    notify();
}

void Drives::finish(k2::Machine& m) {
    const auto start = juce::Time::getMillisecondCounter();
    for (int d = 0; d < kDrives; ++d)
        while (m.port(Drive(d)).state() == k2::SectorPort::State::Waiting && juce::Time::getMillisecondCounter() - start < 1000) {
            notify();
            Thread::yield();
        }
}

void Drives::serve(Slot& s, k2::SectorPort& port) {
    using Port = k2::SectorPort;
    Port::Request r;
    if (!port.pending(r)) return;
    if (r.medium != s.medium.id || r.sector >= s.medium.sectors) return port.reply(false);
    if (r.write) s.wrote = std::max(juce::uint32(1), juce::Time::getMillisecondCounter());
    if (r.write) return port.reply(s.out && s.out->setPosition(juce::int64(r.sector) * 512) && s.out->write(r.data, 512));
    const auto n = int(std::min<uint32_t>(Port::kRun, s.medium.sectors - r.sector));
    const uint32_t unit = s.medium.cd ? 4 : 1;
    const bool plain = s.layout.stride == unit * 512;
    int good = 0, step = plain ? n : 1;
    while (good < n) {
        const uint32_t sector = r.sector + uint32_t(good);
        const auto at = juce::int64(sector / unit) * s.layout.stride + s.layout.skip + sector % unit * 512;
        if (!s.in->setPosition(at) || s.in->read(buffer_ + good * 512, step * 512) != step * 512) {
            if (step == 1) break;
            step = 1;  // one by one, for those before the bad one
        } else {
            good += step;
        }
    }
    port.reply(good > 0, buffer_, good);  // a bad sector later in the run is asked for again, and fails then
}

void Drives::run() {
    while (!threadShouldExit()) {
        bool any = false;
        {
            const juce::ScopedLock lock(lock_);
            for (size_t d = 0; machine_ && d < kDrives; ++d) {
                serve(slots_[d], machine_->port(Drive(d)));
                any = any || slots_[d].medium.id;
            }
        }
        wait(any ? 1 : -1);
    }
}
