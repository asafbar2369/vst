// The SCSI chip and its disks, driven register by register as the OS does it (v3.87C $6598-$7010).
#include "check.h"
#include "disk_host.h"
#include "k2/scsi.h"

using k2::SectorPort;

namespace {

using Bytes = std::vector<uint8_t>;

Bytes numbered(uint32_t sectors) {
    Bytes v(size_t(sectors) * 512);
    for (size_t i = 0; i < v.size(); ++i) v[i] = uint8_t(i / 512 * 31 + i);
    return v;
}

enum Phase { DataOut = 0, DataIn = 1, Command = 2, Status = 3, MessageOut = 6, MessageIn = 7 };

struct Rig {
    SectorPort ports[2];
    DiskHost hosts[2];
    k2::Scsi scsi{ports[0], ports[1]};
    int own = 6;     // the K2000's ID
    int stalls = 0;  // how often DRQ or REQ had to wait

    void insert(int id, Bytes image, bool readOnly = false, bool cd = false) {
        hosts[id].insert(std::move(image), readOnly, cd);
        scsi.insert(id, hosts[id].medium);
    }
    void serve() {
        for (int i = 0; i < 2; ++i) hosts[i].serve(ports[i]);
    }
    bool until(int reg, uint8_t mask, bool high) {
        for (int i = 0; i < 20; ++i) {
            if (((scsi.read(reg) & mask) != 0) == high) return true;
            ++stalls;
            serve();
        }
        return false;
    }
    bool phase(int p) {
        scsi.write(3, uint8_t(p));
        return until(5, 0x08, true);
    }
    bool select(int id, bool attention = false) {
        scsi.write(0, uint8_t(1 << own));
        scsi.write(2, 1);
        CHECK(until(1, 0x40, true));  // arbitration goes on
        CHECK_EQ(scsi.read(1) & 0x20, 0);
        CHECK_EQ(scsi.read(0), 1 << own);
        scsi.write(1, attention ? 0x0E : 0x0C);
        scsi.write(0, uint8_t(1 << own | 1 << id));
        scsi.write(1, attention ? 0x0F : 0x0D);
        scsi.write(2, 0);
        scsi.write(4, 0);
        scsi.write(1, scsi.read(1) & 0xF7);
        const bool there = scsi.read(4) & 0x40;
        if (!there) scsi.write(1, scsi.read(1) & 0xFD);
        scsi.write(1, scsi.read(1) & 0xFB);
        scsi.write(1, scsi.read(1) & 0xFE);
        return there;
    }
    bool send(uint8_t v) {
        if (!until(4, 0x20, true)) return false;
        scsi.write(0, v);
        scsi.write(1, 0x11);
        CHECK(until(4, 0x20, false));
        scsi.write(1, 0x01);
        return true;
    }
    int receive() {
        if (!until(4, 0x20, true)) return -1;
        const int v = scsi.read(0);
        scsi.write(1, 0x10);
        CHECK(until(4, 0x20, false));
        scsi.write(1, 0);
        return v;
    }
    bool command(int id, const Bytes& cdb) {
        if (!select(id)) return false;
        CHECK(phase(Command));
        for (uint8_t b : cdb) CHECK(send(b));
        scsi.write(1, 0);
        return true;
    }
    int status() {
        if (!phase(Status)) return -1;
        const int s = receive();
        CHECK(phase(MessageIn));
        CHECK_EQ(receive(), 0);
        scsi.write(3, 0);
        CHECK_EQ(scsi.read(4) & 0x40, 0);  // the bus is free
        return s;
    }
    Bytes in(size_t bytes) {  // by hand
        Bytes v;
        CHECK(phase(DataIn));
        while (v.size() < bytes) v.push_back(uint8_t(receive()));
        return v;
    }
    Bytes dmaIn(size_t blocks) {
        Bytes v;
        CHECK(phase(DataIn));
        scsi.write(2, scsi.read(2) | 2);
        scsi.write(7, 0);
        for (size_t b = 0; b < blocks && until(5, 0x40, true); ++b)
            for (int i = 0; i < 512; ++i) v.push_back(scsi.dmaRead());
        scsi.write(2, scsi.read(2) & 0xFD);
        return v;
    }
    size_t dmaOut(const Bytes& v) {
        CHECK(phase(DataOut));
        scsi.write(1, 1);
        scsi.write(2, scsi.read(2) | 2);
        scsi.write(5, 0);
        size_t n = 0;
        while (n < v.size() && until(5, 0x40, true))
            for (int i = 0; i < 512; ++i) scsi.dmaWrite(v[n++]);
        scsi.write(2, scsi.read(2) & 0xFD);
        scsi.write(1, 0);
        return n;
    }
    std::pair<int, int> sense(int id) {
        CHECK(command(id, {3, 0, 0, 0, 18, 0}));
        const Bytes s = in(18);
        CHECK_EQ(status(), 0);
        CHECK_EQ(s[0] & 0x7F, 0x70);
        return {s[2], s[12]};
    }
    void settle(int id) {  // the report of a new disk
        CHECK(command(id, {0, 0, 0, 0, 0, 0}));
        CHECK_EQ(status(), 2);
        CHECK(sense(id) == std::make_pair(6, 0x28));
    }
};

}  // namespace

TEST(scsi_select) {
    Rig r;
    CHECK(!r.select(0));
    CHECK(!r.select(1));
    CHECK_EQ(r.scsi.read(4) & 0x40, 0);
    r.insert(1, numbered(100));
    CHECK(!r.select(0));
    CHECK(!r.select(5));
    r.settle(1);
    CHECK(r.command(1, {0, 0, 0, 0, 0, 0}));  // once only
    CHECK_EQ(r.status(), 0);
    CHECK(r.sense(1) == std::make_pair(0, 0));
    r.insert(1, numbered(50));
    r.settle(1);
    r.scsi.insert(1, {});
    CHECK(!r.select(1));
}

// The K2000's own ID is on the bus as well. It was taken for a disk's when it was set to 0 or 1, and so a save to one went to the other.
TEST(scsi_select_with_another_own_id) {
    for (int own = 0; own < 8; ++own) {
        Rig r;
        r.own = own;
        r.insert(0, Bytes(512 * 8, 0xA0));
        r.insert(1, Bytes(512 * 8, 0xA1));
        for (int id = 0; id < 2; ++id) {
            CHECK_EQ(r.select(id), id != own);
            r.scsi.write(1, 0x80);  // reset
            r.scsi.write(1, 0);
            if (id == own) continue;
            r.settle(id);
            CHECK(r.command(id, {0x08, 0, 0, 0, 1, 0}));
            CHECK(r.dmaIn(1) == Bytes(512, uint8_t(0xA0 + id)));
            CHECK_EQ(r.status(), 0);
        }
    }
}

TEST(scsi_message_out) {
    Rig r;
    r.insert(0, numbered(100));
    r.settle(0);
    CHECK(r.select(0, true));
    CHECK(r.phase(MessageOut));
    r.scsi.write(1, 0x03);
    CHECK(r.until(4, 0x20, true));
    r.scsi.write(0, 0x80);  // identify
    r.scsi.write(1, 0x01);
    r.scsi.write(1, 0x11);
    CHECK(r.until(4, 0x20, false));
    r.scsi.write(1, 0x01);
    CHECK(r.phase(Command));
    for (int i = 0; i < 6; ++i) CHECK(r.send(0));
    CHECK_EQ(r.status(), 0);
}

TEST(scsi_answers) {
    Rig r;
    r.insert(0, numbered(65536));
    r.insert(1, numbered(4000), true);  // whatever is read only answers as a CD: the OS then says "write protected"
    CHECK(r.command(0, {0x12, 0, 0, 0, 36, 0}));  // before anything else
    Bytes a = r.in(36);
    CHECK_EQ(r.status(), 0);
    CHECK_EQ(a[0], 0);
    CHECK_EQ(a[4], 31);
    CHECK(r.command(1, {0x12, 0, 0, 0, 5, 0}));  // a shorter answer
    a = r.in(5);
    CHECK_EQ(a[0], 5);
    CHECK_EQ(a[1], 0x80);
    CHECK_EQ(r.status(), 0);
    r.settle(0);
    r.settle(1);
    CHECK(r.command(0, {0x25, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    CHECK(r.in(8) == (Bytes{0, 0, 0xFF, 0xFF, 0, 0, 2, 0}));
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(1, {0x1A, 0, 0, 0, 12, 0}));
    a = r.in(12);
    CHECK_EQ(a[2], 0x80);  // write-protected
    CHECK_EQ(a[10], 2);    // 512-byte blocks
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(0, {0x15, 0, 0, 0, 12, 0}));
    CHECK(r.phase(DataOut));
    for (int i = 0; i < 12; ++i) CHECK(r.send(uint8_t(i == 3 ? 8 : i == 10 ? 2 : 0)));
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(0, {0x1B, 0, 0, 0, 1, 0}));
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(0, {0x04, 0, 0, 0, 0, 0}));
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(0, {0xC0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));  // v1.0C sends this to a CD: a maker's own, 10 bytes
    CHECK_EQ(r.status(), 2);
    CHECK(r.sense(0) == std::make_pair(5, 0x20));
    CHECK(r.command(0, {0, 0x20, 0, 0, 0, 0}));  // LUN 1
    CHECK_EQ(r.status(), 2);
}

TEST(scsi_reads) {
    Rig r;
    r.insert(0, numbered(3000));
    r.settle(0);
    CHECK(r.command(0, {0x28, 0, 0, 0, 1, 0x20, 0, 0, 100, 0}));  // 288, over two runs of the port
    r.stalls = 0;
    CHECK(r.dmaIn(100) == Bytes(r.hosts[0].image.begin() + 288 * 512, r.hosts[0].image.begin() + 388 * 512));
    CHECK_EQ(r.stalls, 2);  // DRQ stayed low while the port had nothing, twice
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(0, {0x08, 0, 5, 220, 1, 0}));
    CHECK(r.in(512) == Bytes(r.hosts[0].image.begin() + 1500 * 512, r.hosts[0].image.begin() + 1501 * 512));
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(0, {0x08, 0, 0, 0, 0, 0}));  // 0 = 256
    CHECK_EQ(r.dmaIn(256).size(), size_t(256 * 512));
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(0, {0x28, 0, 0, 0, 0, 0, 0, 0, 0, 0}));  // 0 = none
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(0, {0x28, 0, 0, 0, 0x0B, 0xB7, 0, 0, 2, 0}));  // one past the end
    CHECK_EQ(r.status(), 2);
    CHECK(r.sense(0) == std::make_pair(5, 0x21));
    CHECK(r.command(0, {0x28, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 2, 0}));
    CHECK_EQ(r.status(), 2);
}

TEST(scsi_writes) {
    Rig r;
    r.insert(0, numbered(3000));
    r.insert(1, numbered(3000), true);
    r.settle(0);
    r.settle(1);
    Bytes want = r.hosts[0].image;
    const Bytes data(want.begin() + 1000 * 512, want.begin() + 1070 * 512);
    CHECK(r.command(0, {0x2A, 0, 0, 0, 0, 10, 0, 0, 70, 0}));
    CHECK_EQ(r.dmaOut(data), data.size());
    CHECK_EQ(r.status(), 0);
    std::copy(data.begin(), data.end(), want.begin() + 10 * 512);
    CHECK(r.hosts[0].image == want);
    CHECK_EQ(r.hosts[0].writes, 70);  // all of them there when the drive says "good"
    CHECK(r.command(0, {0x0A, 0, 0, 5, 1, 0}));
    CHECK(r.phase(DataOut));
    for (int i = 0; i < 512; ++i) CHECK(r.send(9));
    CHECK_EQ(r.status(), 0);
    CHECK(Bytes(512, 9) == Bytes(r.hosts[0].image.begin() + 5 * 512, r.hosts[0].image.begin() + 6 * 512));
    CHECK(r.command(1, {0x2A, 0, 0, 0, 0, 10, 0, 0, 2, 0}));
    CHECK(!r.phase(DataOut));  // refused before the data: the OS shows no error after it
    CHECK_EQ(r.status(), 2);
    CHECK(r.sense(1) == std::make_pair(7, 0x27));
    CHECK_EQ(r.hosts[1].writes, 0);
}

TEST(scsi_failures) {
    Rig r;
    r.insert(0, numbered(1000));
    r.settle(0);
    r.hosts[0].broken = true;
    CHECK(r.command(0, {0x08, 0, 0, 0, 2, 0}));
    CHECK_EQ(r.dmaIn(2).size(), size_t(0));
    CHECK_EQ(r.status(), 2);
    CHECK(r.sense(0) == std::make_pair(3, 0x11));
    CHECK(r.command(0, {0x0A, 0, 0, 0, 2, 0}));
    CHECK_EQ(r.dmaOut(Bytes(1024)), size_t(512));
    CHECK_EQ(r.status(), 2);
    CHECK(r.sense(0) == std::make_pair(3, 0x0C));
    r.hosts[0].broken = false;
    CHECK(r.command(0, {0x0A, 0, 0, 0, 1, 0}));  // from now on none is taken: the OS doesn't see the error of a last sector
    CHECK(!r.phase(DataOut));
    CHECK_EQ(r.status(), 2);
    CHECK(r.sense(0) == std::make_pair(3, 0x0C));
    CHECK(r.command(0, {0x08, 0, 0, 0, 2, 0}));
    CHECK_EQ(r.dmaIn(1).size(), size_t(512));
    r.insert(0, numbered(1000));  // another disk in the middle of it
    CHECK_EQ(r.status(), 2);
    CHECK(r.sense(0) == std::make_pair(6, 0x28));
    CHECK(r.command(0, {0, 0, 0, 0, 0, 0}));
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(0, {0x08, 0, 0, 0, 1, 0}));
    CHECK_EQ(r.dmaIn(1).size(), size_t(512));
    CHECK_EQ(r.status(), 0);
    CHECK(r.command(0, {0x0A, 0, 0, 0, 1, 0}));  // a new disk takes writes again
    CHECK_EQ(r.dmaOut(Bytes(512)), size_t(512));
    CHECK_EQ(r.status(), 0);
    r.insert(0, numbered(1000));
    r.settle(0);
    for (int i = 0; i < 2; ++i) {  // but not when its first sector was not read before, and then never
        CHECK(r.command(0, {0x0A, 0, 0, 0, 1, 0}));
        CHECK_EQ(r.status(), 2);
        CHECK(r.sense(0) == std::make_pair(6, 0x28));
        CHECK(r.command(0, {0x08, 0, 0, 0, 1, 0}));
        CHECK_EQ(r.dmaIn(1).size(), size_t(512));
        CHECK_EQ(r.status(), 0);
    }
}

TEST(scsi_bus_reset) {
    for (int stage = 0; stage < 6; ++stage) {
        Rig r;
        r.insert(0, numbered(1000));
        r.settle(0);
        if (stage == 0) r.select(0);
        if (stage == 1) { r.select(0); r.phase(Command); r.send(8); }
        if (stage == 2) { r.command(0, {0x08, 0, 0, 0, 2, 0}); r.scsi.read(5); }  // a request is out
        if (stage == 3) { r.command(0, {0x08, 0, 0, 0, 2, 0}); r.dmaIn(1); }
        if (stage == 4) { r.command(0, {0, 0, 0, 0, 0, 0}); r.phase(Status); }
        if (stage == 5) { r.command(0, {0x0A, 0, 0, 0, 2, 0}); r.phase(DataOut); r.send(1); }
        r.scsi.write(1, 0x80);
        CHECK_EQ(r.scsi.read(4) & 0xC0, 0x80);
        r.scsi.write(1, 0x00);
        r.scsi.write(2, 0);
        CHECK_EQ(r.scsi.read(4) & 0x40, 0);
        CHECK(r.command(0, {0x08, 0, 0, 3, 1, 0}));
        CHECK(r.dmaIn(1) == Bytes(r.hosts[0].image.begin() + 3 * 512, r.hosts[0].image.begin() + 4 * 512));
        CHECK_EQ(r.status(), 0);
    }
}
