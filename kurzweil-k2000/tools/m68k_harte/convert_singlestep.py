"""SingleStepTests/m68000 .json.bin -> .m68t (tools/m68k_harte/convert_harte.py describes the format)."""
import os, struct, sys
from multiprocessing import Pool
U = struct.unpack_from
def state(c, p):
    p += 8
    r = U("<21I", c, p); p += 84   # d0-7 a0-6 usp ssp sr pc pf0 pf1
    n = U("<I", c, p)[0]; p += 4
    out = struct.pack("<18I", *r[:17], (r[18] - 4) & 0xFFFFFFFF) + struct.pack("<HHH", r[17], r[19] & 0xFFFF, r[20] & 0xFFFF) + struct.pack("<I", 2 * n)
    ram, known = [], []
    for _ in range(n):
        a, d = U("<IH", c, p); p += 6
        known += [a, a | 1]
        ram.append(struct.pack("<IBIB", a, d >> 8, a | 1, d & 255))
    return p, out + b"".join(ram), known
def one(job):
    src, dst = job
    c = open(src, "rb").read()
    magic, n = U("<II", c, 0); assert magic == 0x1A3F5D71
    p, out, skipped = 8, [], 0
    for _ in range(n):
        assert U("<I", c, p + 4)[0] == 0xABC12367
        p += 8 + 8
        k = U("<I", c, p)[0]; p += 4
        name = c[p:p + k]; p += k
        ia, p0 = p, p
        p, a, known = state(c, p); p, b, _ = state(c, p)
        size = U("<I", c, p)[0]
        cycles, count = U("<II", c, p + 8)
        q, extra, seen, odd = p + 16, [], set(known), False
        for _ in range(count):   # what the CPU read from places that the initial RAM does not list
            kind, _n = U("<BI", c, q); q += 5
            if kind == 0: continue
            fc, ad, da, uds, lds = U("<5I", c, q); q += 20
            ad &= 0xFFFFFE
            odd = odd or kind in (4, 5)
            for lo, on, v in ((0, uds, da >> 8), (1, lds, da)):
                if on and ad + lo not in seen:
                    seen.add(ad + lo)
                    if kind in (2, 3): extra.append(struct.pack("<IB", ad + lo, v & 255))
        head = len(a) - 5 * len(known) - 4
        a = a[:head] + struct.pack("<I", len(known) + len(extra)) + a[head + 4:] + b"".join(extra)
        p += size
        if odd: skipped += 1; continue
        out.append(struct.pack("<H", k) + name + a + b + struct.pack("<I", cycles))
    assert p == len(c), (src, p, len(c))
    open(dst, "wb").write(b"M68T" + struct.pack("<II", 1, n - skipped) + b"".join(out))
    return n - skipped
if __name__ == "__main__":
    s, d = sys.argv[1:3]; os.makedirs(d, exist_ok=True)
    jobs = [(os.path.join(s, f), os.path.join(d, f[:-9] + ".m68t")) for f in sorted(os.listdir(s)) if f.endswith(".json.bin")]
    with Pool(4) as pool: print(len(jobs), "files", sum(pool.imap_unordered(one, jobs)), "tests")
