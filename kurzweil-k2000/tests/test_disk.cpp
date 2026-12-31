// Sector port, disk images made in memory, floppy controller.
#include <atomic>
#include <string>
#include <thread>

#include "app/image.h"
#include "check.h"
#include "disk_host.h"
#include "k2/fdc.h"

using k2::Fdc;
using k2::Medium;
using k2::SectorPort;
using namespace k2::app;

namespace {

using Bytes = std::vector<uint8_t>;

// Sector n holds n in its first four bytes and a pattern of its own behind them.
Bytes numbered(uint32_t sectors) {
    Bytes v(size_t(sectors) * 512);
    for (size_t i = 0; i < v.size(); ++i) v[i] = uint8_t(i / 512 * 31 + i);
    for (uint32_t s = 0; s < sectors; ++s)
        for (int i = 0; i < 4; ++i) v[size_t(s) * 512 + size_t(i)] = uint8_t(s >> 8 * i);
    return v;
}

struct Rig {
    SectorPort port;
    Fdc fdc{port};
    DiskHost host;
    void insert(Bytes v, bool readOnly = false) {
        host.insert(std::move(v), readOnly);
        fdc.insert(host.medium);
    }
    uint8_t status() {
        host.serve(port);
        return fdc.status();
    }
    void command(std::initializer_list<int> bytes) {
        for (int b : bytes) {
            CHECK_EQ(status() & 0xC0, 0x80);
            fdc.write(uint8_t(b));
        }
    }
    Bytes result() {
        Bytes r;
        while ((status() & 0xD0) == 0xD0 && r.size() < 9) r.push_back(fdc.read());
        CHECK_EQ(status(), 0x80);
        return r;
    }
    Bytes data(size_t limit = 100000) {  // the bytes of a read command
        Bytes v;
        while (v.size() < limit) {
            const uint8_t s = status();
            if (!(s & 0x20)) break;
            CHECK_EQ(s & 0x50, 0x50);
            if (s & 0x80) v.push_back(fdc.read());
        }
        return v;
    }
    int send(const Bytes& v) {  // to a write or format command; -> how many it took
        size_t n = 0;
        for (;;) {
            const uint8_t s = status();
            if (!(s & 0x20)) return int(n);
            CHECK_EQ(s & 0x40, 0);
            if (s & 0x80) {
                if (n == v.size()) return int(n);
                fdc.write(v[n++]);
            }
        }
    }
    Bytes sense() {
        command({0x08});
        return result();
    }
};

}  // namespace

TEST(port_read_and_write) {
    SectorPort p;
    DiskHost h;
    h.insert(numbered(100));
    SectorPort::Request r;
    CHECK(!p.pending(r));
    CHECK(p.read(1, 40));
    CHECK(p.state() == SectorPort::State::Waiting);
    CHECK(!p.read(1, 50));  // one at a time
    CHECK(!p.write(1, 50, h.image.data()));
    CHECK(!p.data(1, 40));
    CHECK(h.serve(p));
    CHECK(!h.serve(p));
    CHECK(p.state() == SectorPort::State::Done);
    CHECK(p.data(1, 99) && std::equal(p.data(1, 99), p.data(1, 99) + 512, &h.image[99 * 512]));
    CHECK(!p.data(1, 39));
    CHECK(!p.data(1, 100));
    CHECK(!p.data(2, 40));  // another disk
    const Bytes sector(512, 0xAB);
    CHECK(p.write(1, 41, sector.data()));
    CHECK(h.serve(p));
    CHECK(p.state() == SectorPort::State::Done);
    CHECK(std::equal(sector.begin(), sector.end(), &h.image[41 * 512]));
    CHECK(!p.data(1, 41));  // what was read before is out of date
}

TEST(port_stale_replies) {
    SectorPort p;
    DiskHost h;
    h.insert(numbered(100));
    p.reply(true, h.image.data(), 64);  // nobody asked
    CHECK(!p.data(1, 0));
    CHECK(p.read(1, 0));
    h.insert(numbered(100));  // the disk is exchanged before the answer
    CHECK(h.serve(p));
    CHECK(p.state() == SectorPort::State::Failed);
    CHECK(!p.data(1, 0));
    CHECK(!p.data(2, 0));
}

TEST(port_two_threads) {
    SectorPort p;
    DiskHost h;
    h.insert(numbered(3000));
    std::atomic<bool> stop{false};
    std::thread worker([&] {
        while (!stop.load(std::memory_order_relaxed))
            if (!h.serve(p)) std::this_thread::yield();
    });
    uint32_t bad = 0, x = 1;
    uint8_t sector[512] = {};
    for (int i = 0; i < 1'000'000; ++i) {
        x = x * 1664525 + 1013904223;
        const uint32_t s = (x >> 8) % 3000, id = 1;
        const bool write = !(x >> 28);
        if (write) {
            for (int k = 0; k < 4; ++k) sector[k] = uint8_t(s >> 8 * k);
            p.write(id, s, sector);
        } else {
            p.read(id, s);
        }
        while (p.state() == SectorPort::State::Waiting) {}
        if (p.state() != SectorPort::State::Done) ++bad;
        if (write) continue;
        const uint8_t* d = p.data(id, s);
        if (!d || (d[0] | d[1] << 8) != int(s)) ++bad;
    }
    stop = true;
    worker.join();
    CHECK_EQ(bad, 0u);
}

TEST(image_layout) {
    const uint8_t plain[16] = {}, raw1[16] = {0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 2, 0, 1};
    uint8_t raw2[16];
    std::copy(raw1, raw1 + 16, raw2);
    raw2[15] = 2;
    Layout l;
    std::string err;
    CHECK(imageLayout(737280, false, plain, l, err) && l.sectors == 1440 && l.stride == 512 && l.skip == 0);
    CHECK(imageLayout(1474560, false, plain, l, err) && l.sectors == 2880);
    CHECK(imageLayout(33553920, false, plain, l, err) && l.sectors == 65535);
    CHECK(imageLayout(2048 * 10, true, plain, l, err) && l.sectors == 40 && l.stride == 2048 && l.skip == 0);
    CHECK(imageLayout(2352 * 10, true, raw1, l, err) && l.sectors == 40 && l.stride == 2352 && l.skip == 16);
    CHECK(imageLayout(2352 * 10, true, raw2, l, err) && l.sectors == 40 && l.stride == 2352 && l.skip == 24);
    CHECK(err.empty());
    CHECK(!imageLayout(0, false, plain, l, err) && !err.empty());
    CHECK(!imageLayout(1000, false, plain, l, err));
    CHECK(!imageLayout(2048 * 10 + 512, true, plain, l, err));
    CHECK(!imageLayout(2352 * 10 + 1, true, raw1, l, err));
    CHECK(!imageLayout(uint64_t(512) << 32, false, plain, l, err));
}

TEST(dos_disk) {
    for (uint32_t size : {1440u, 2880u, 0u, 65536u}) {
        std::string err;
        const Bytes empty = dosDisk({}, size, err);
        CHECK(err.empty());
        CHECK(size ? empty.size() == size * 512u : !empty.empty());
        CHECK(dosFiles(empty).empty());
        const Bytes one = dosDisk({{"A.KRZ", Bytes(5000, 7)}}, size, err);
        CHECK_EQ(dosFiles(one).at("A       KRZ") == Bytes(5000, 7), true);
    }
    std::string err;
    Bytes big(1455616);
    for (size_t i = 0; i < big.size(); ++i) big[i] = uint8_t(i * 7 + i / 512);
    CHECK_EQ(dosFiles(dosDisk({{"BIG.KRZ", big}}, 2880, err)).at("BIG     KRZ") == big, true);
    std::vector<DosFile> many;
    for (int i = 0; i < 300; ++i) many.push_back({"F" + std::to_string(i) + ".KRZ", Bytes(size_t(i) * 997, uint8_t(i))});
    const auto files = dosFiles(dosDisk(many, 0, err));
    CHECK(err.empty());
    CHECK_EQ(files.size(), size_t(300));
    CHECK_EQ(files.at("F299    KRZ") == many[299].data, true);
    CHECK_EQ(files.at("F0      KRZ").size(), size_t(0));
    CHECK(dosDisk(many, 2880, err).empty());
    CHECK(err.find("224") != std::string::npos);
    CHECK(dosDisk({{"BIG.KRZ", big}, {"B.KRZ", Bytes(5000)}}, 2880, err).empty());
    CHECK(err.find("1.5 MB") != std::string::npos);
    err.clear();
    CHECK(dosDisk(std::vector<DosFile>(600, {"X.KRZ", {}}), 0, err).empty());
    CHECK(err.find("512") != std::string::npos);
}

TEST(dos_names) {
    std::string err;
    const auto files = dosFiles(dosDisk({{"\xC3\x9Cn\xC3\xAF" "code long name.krz", {1}}, {"my sounds one.krz", {2}}, {"My Sounds Two.KRZ", {3}},
                                         {"mysounds.krz", {4}}, {"noext", {5}}, {".krz", {6}}, {"a.b.k25x", {7}}}, 2880, err));
    CHECK(err.empty());
    CHECK_EQ(files.at("_N_CODELKRZ")[0], 1);
    CHECK_EQ(files.at("MYSOUNDSKRZ")[0], 2);
    CHECK_EQ(files.at("MYSOUN~1KRZ")[0], 3);
    CHECK_EQ(files.at("MYSOUN~2KRZ")[0], 4);
    CHECK_EQ(files.at("NOEXT      ")[0], 5);
    CHECK_EQ(files.at("_       KRZ")[0], 6);
    CHECK_EQ(files.at("A_B     K25")[0], 7);
}

TEST(fdc_seek_and_sense) {
    Rig r;
    r.insert(numbered(2880));
    CHECK_EQ(r.status(), 0x80);
    r.command({0x03, 0xDF, 0x03});
    CHECK_EQ(r.status(), 0x80);
    CHECK(!r.fdc.irq());
    r.command({0x0F, 0, 30});
    CHECK(r.fdc.irq());
    CHECK(r.sense() == (Bytes{0x20, 30}));
    CHECK(!r.fdc.irq());
    CHECK(r.sense() == Bytes{0x80});  // nothing to report
    r.command({0x04, 0});
    CHECK_EQ(r.result().at(0) & 0x50, 0x00);  // not write-protected, not on track 0
    r.command({0x07, 0});
    CHECK(r.sense() == (Bytes{0x20, 0}));
    r.command({0x04, 0});
    CHECK_EQ(r.result().at(0) & 0x50, 0x10);
    r.command({0x90});
    CHECK(r.result() == Bytes{0x90});  // enhanced controller
    r.command({0x5F});
    CHECK_EQ(r.result().size(), size_t(1));
    r.command({0x36});
    CHECK_EQ(r.status(), 0x80);
}

TEST(fdc_reads) {
    Rig r;
    r.insert(numbered(2880));
    r.command({0x0F, 0, 2});
    r.sense();
    r.command({0x46, 4, 2, 1, 5, 2, 6, 27, 255});  // cylinder 2, head 1, sectors 5 and 6
    const size_t at = (2 * 36 + 18 + 4) * 512;
    CHECK(r.data() == Bytes(r.host.image.begin() + at, r.host.image.begin() + at + 1024));
    Bytes res = r.result();
    CHECK_EQ(res.size(), size_t(7));
    CHECK_EQ(res[0] & 0xF8, 0x40);  // ended by the last sector, not by a terminal count
    CHECK_EQ(res[1], 0x80);
    r.command({0x46, 0, 2, 0, 10, 2, 18, 27, 255});  // to the end of the track
    CHECK_EQ(r.data().size(), size_t(9 * 512));
    CHECK_EQ(r.result()[1], 0x80);
    r.command({0x46, 0, 2, 0, 19, 2, 19, 27, 255});  // no such sector
    CHECK_EQ(r.data().size(), size_t(0));
    CHECK_EQ(r.result()[1], 0x04);
    r.command({0x46, 0, 80, 0, 1, 2, 18, 27, 255});  // no such cylinder
    CHECK_EQ(r.data().size(), size_t(0));
    CHECK(r.result()[0] & 0x40);
    r.command({0x4A, 4});
    res = r.result();
    CHECK_EQ(res[0] & 0xC0, 0);
    CHECK_EQ(res[3], 2);
    CHECK_EQ(res[4], 1);
    CHECK(res[5] >= 1 && res[5] <= 18);
    CHECK_EQ(res[6], 2);
}

TEST(fdc_pause_before_result) {  // the OS takes everything as data until bit 6 falls
    Rig r;
    r.insert(numbered(2880));
    r.command({0x46, 0, 0, 0, 1, 2, 2, 27, 255});
    CHECK_EQ(r.data(1024).size(), size_t(1024));
    CHECK_EQ(r.status() & 0xE0, 0);
    CHECK_EQ(r.status(), 0xD0);
    CHECK_EQ(r.result().size(), size_t(7));
}

TEST(fdc_reads_track) {  // the OS checks a disk with this after formatting it
    Rig r;
    r.insert(numbered(2880));
    r.command({0x0F, 0, 7});
    r.sense();
    r.command({0x42, 4, 7, 1, 1, 2, 18, 27, 255});
    CHECK(r.data() == Bytes(r.host.image.begin() + 270 * 512, r.host.image.begin() + 288 * 512));
    CHECK_EQ(r.result()[1], 0x80);
}

TEST(fdc_density) {
    Rig r;
    r.insert(numbered(1440));
    r.command({0x46, 0, 0, 0, 1, 2, 1, 27, 255});  // a 720K disk at the 1.44M rate
    CHECK_EQ(r.data().size(), size_t(0));
    CHECK_EQ(r.result()[1], 0x01);
    r.fdc.rate(2);
    r.command({0x46, 4, 79, 1, 9, 2, 9, 27, 255});
    CHECK(r.data() == Bytes(r.host.image.end() - 512, r.host.image.end()));
    CHECK_EQ(r.result()[1], 0x80);
}

TEST(fdc_writes) {
    Rig r;
    r.insert(numbered(2880));
    Bytes want = r.host.image;
    const Bytes data = numbered(9);
    r.command({0x45, 0, 1, 0, 3, 2, 4, 27, 255});
    CHECK_EQ(r.send(Bytes(data.begin(), data.begin() + 1024)), 1024);
    CHECK_EQ(r.result()[1], 0x80);
    std::copy(data.begin(), data.begin() + 1024, want.begin() + 38 * 512);
    CHECK(r.host.image == want);
    r.command({0x0F, 0, 5});
    r.sense();
    r.command({0x4D, 4, 2, 18, 84, 0xE5});
    Bytes ids;
    for (int s = 1; s <= 18; ++s) ids.insert(ids.end(), {5, 1, uint8_t(s), 2});
    CHECK_EQ(r.send(ids), 72);
    const Bytes res = r.result();
    CHECK_EQ(res[0] & 0xC0, 0);
    CHECK_EQ(res[1], 0);
    std::fill(want.begin() + (5 * 36 + 18) * 512, want.begin() + (5 * 36 + 36) * 512, uint8_t(0xE5));
    CHECK(r.host.image == want);
}

TEST(fdc_errors) {
    Rig r;
    CHECK(r.fdc.changed());
    r.command({0x07, 0});  // no disk: the head still moves, as the OS expects
    CHECK(r.sense() == (Bytes{0x20, 0}));
    CHECK(r.fdc.changed());
    r.command({0x46, 0, 0, 0, 1, 2, 1, 27, 255});
    CHECK_EQ(r.data().size(), size_t(0));
    CHECK_EQ(r.result()[0] & 0xC0, 0x40);
    r.insert(numbered(2880), true);
    CHECK(r.fdc.changed());
    r.command({0x0F, 0, 1});
    r.sense();
    CHECK(!r.fdc.changed());
    r.command({0x04, 0});
    CHECK_EQ(r.result().at(0) & 0x40, 0x40);
    r.command({0x45, 0, 0, 0, 1, 2, 1, 27, 255});
    CHECK_EQ(r.send(Bytes(512)), 0);
    CHECK_EQ(r.result()[1], 0x02);
    r.command({0x4D, 0, 2, 18, 84, 0xE5});
    CHECK_EQ(r.send(Bytes(72)), 0);
    CHECK_EQ(r.result()[1], 0x02);
    CHECK_EQ(r.host.writes, 0);
    r.command({0x46, 0, 0, 0, 1, 2, 18, 27, 255});
    CHECK_EQ(r.data(700).size(), size_t(700));
    r.host.insert({});
    r.fdc.insert({});  // pulled out while it reads
    CHECK_EQ(r.data().size(), size_t(0));
    CHECK_EQ(r.result()[0] & 0xC8, 0x48);
    r.insert(numbered(2880));
    r.command({0x45, 0, 0, 0, 1, 2, 2, 27, 255});  // the OS doesn't know this disk yet
    CHECK_EQ(r.send(Bytes(1024)), 0);
    CHECK_EQ(r.result()[0] & 0xC8, 0x48);
    r.command({0x46, 0, 0, 0, 1, 2, 1, 27, 255});
    CHECK_EQ(r.data().size(), size_t(512));
    r.result();
    r.host.broken = true;
    r.command({0x46, 0, 10, 0, 1, 2, 18, 27, 255});
    CHECK_EQ(r.data().size(), size_t(0));
    Bytes res = r.result();
    CHECK_EQ(res[0] & 0xC0, 0x40);
    CHECK_EQ(res[1], 0x20);
    r.command({0x45, 0, 0, 0, 1, 2, 2, 27, 255});
    CHECK_EQ(r.send(Bytes(1024)), 512);
    CHECK_EQ(r.result()[1], 0x20);
}

TEST(fdc_first_after_last) {  // such a command never ended, and wrote over the tracks that follow
    Rig r;
    r.insert(numbered(2880));
    r.command({0x45, 0, 0, 0, 5, 2, 4, 27, 255});
    CHECK_EQ(r.send(Bytes(100 * 512)), 0);
    CHECK_EQ(r.result()[1], 0x04);
    r.command({0x46, 0, 0, 0, 5, 2, 4, 27, 255});
    CHECK_EQ(r.data().size(), size_t(0));
    CHECK_EQ(r.result()[1], 0x04);
    r.command({0x4D, 0, 2, 0, 84, 0xE5});
    CHECK_EQ(r.send(Bytes(72)), 0);
    CHECK_EQ(r.result()[1], 0x04);
    CHECK_EQ(r.host.writes, 0);
    r.command({0x4A, 0});  // read ID has no last sector, and no size: that was the format's 0xE5
    CHECK_EQ(r.result()[0] & 0xC0, 0);
}

TEST(fdc_refused_write_shows_execution) {  // the OS waits for bit 5 after every write command, whatever comes of it
    Rig r;
    r.insert(numbered(2880), true);
    for (int command : {0x45, 0x49, 0x4D}) {
        if (command == 0x4D) r.command({command, 0, 2, 18, 84, 0xE5});
        else r.command({command, 0, 0, 0, 1, 2, 1, 27, 255});
        CHECK_EQ(r.status(), 0x30);
        CHECK_EQ(r.status(), 0xD0);
        r.result();
    }
    r.insert(numbered(2880));
    r.command({0x45, 0, 0, 0, 1, 2, 1, 27, 255});
    r.fdc.insert({});  // pulled out before the first look
    CHECK_EQ(r.status(), 0x30);
    CHECK_EQ(r.status(), 0xD0);
}

TEST(fdc_reset) {
    Rig r;
    r.insert(numbered(2880));
    r.command({0x46, 0, 0, 0, 1, 2, 18, 27, 255});
    r.data(100);
    r.fdc.control(0x00);
    r.fdc.control(0x0C);
    CHECK_EQ(r.status(), 0x80);
    r.command({0x46, 0, 0, 0, 1, 2, 1, 27, 255});
    CHECK_EQ(r.data().size(), size_t(512));
    r.result();
    r.command({0x46, 0, 70, 0, 1, 2, 1, 27, 255});  // a request is out when the reset comes
    r.fdc.status();
    r.fdc.control(0x00);
    r.fdc.control(0x0C);
    r.command({0x46, 0, 3, 0, 1, 2, 1, 27, 255});
    const Bytes d = r.data();
    CHECK(d == Bytes(r.host.image.begin() + 108 * 512, r.host.image.begin() + 109 * 512));
    r.result();
}
