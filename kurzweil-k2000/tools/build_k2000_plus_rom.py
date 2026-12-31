"""Builds the "K2000 + ROM" setup ROM: the original v1.2TS setup ROM, its objects untouched, plus programs and
setups 600..999 of K2VX v5.00 with their keymaps, samples and effects under free numbers.
python build_k2000_plus_rom.py SU_HI SU_LO K2VX_HI K2VX_LO OUTFOLDER"""
import struct,sys,pathlib,collections

OFFS=(12,8)  # a layer's two keymap numbers, in its CAL segment


def rom(hi,lo):
    a,b=pathlib.Path(hi).read_bytes(),pathlib.Path(lo).read_bytes()
    o=bytearray(2*len(a)); o[0::2],o[1::2]=a,b
    return bytes(o)


def key(h): return (h>>10,h&1023) if h>>10>=36 else (h>>8,h&255)


PROGRAM,KEYMAP,SAMPLE,SETUP,FX=36,37,38,39,113
oghi,oglo,vxhi,vxlo,dest=sys.argv[1:6]
vxrom=rom(vxhi,vxlo); ogrom=rom(oghi,oglo)
def walk(d):
    end=32-struct.unpack_from('>i',d,32)[0]; p,out=36,[]
    while p+6<=end:
        h,z=struct.unpack_from('>HH',d,p)
        if not h or not z: break
        out.append((key(h),bytes(d[p:p+z]))); p+=z+(z&1)
    return out
og=walk(ogrom); G=dict(og); V=dict(walk(vxrom))
data=lambda o:4+struct.unpack_from('>H',o,4)[0]
def renum(o,t,n): return struct.pack('>H',t<<(10 if t<64 else 8)|n)+o[2:]
def segs(o):
    a=data(o)
    while a+1<len(o) and o[a]:
        t=o[a]; yield t,a; a+=8 if t==15 else {8:16,16:8,24:4,32:16,64:32,80:16}[t&0x78]
new={}; maps={}
def place(t,n,o,limit):
    """put a K2VX object beside the K2000's; returns its number there"""
    if (t,n) in maps: return maps[t,n]
    same=lambda x:x is not None and x[2:]==o[2:]
    if same(G.get((t,n))): m=n
    elif (t,n) not in G and (t,n) not in new: m=n
    else: m=next(i for i in range(200 if limit>255 else 128,limit) if (t,i) not in G and (t,i) not in V and (t,i) not in new)
    if not same(G.get((t,m))): new[t,m]=renum(o,t,m)
    maps[t,n]=m; return m
def sample(n): return place(SAMPLE,n,V[SAMPLE,n],1024) if (SAMPLE,n) in V else n
def keymap(n):
    if (KEYMAP,n) not in V: return n
    if (KEYMAP,n) in maps: return maps[KEYMAP,n]
    o=bytearray(V[KEYMAP,n]); d=data(o)
    sid,m,bp,c,epv,es=struct.unpack_from('>6H',o,d)
    if not m&2: struct.pack_into('>H',o,d,sample(sid))
    else:
        at=2 if m&16 else 1 if m&8 else 0
        at+=1 if m&4 else 0
        tables={12+2*i+struct.unpack_from('>H',o,d+12+2*i)[0] for i in range(8)}
        for tb in tables:
            for e in range(epv+1):
                p=d+tb+e*es+at
                s=struct.unpack_from('>H',o,p)[0]
                if s: struct.pack_into('>H',o,p,sample(s))
    return place(KEYMAP,n,bytes(o),1024)
def fx(n): return place(FX,n,V[FX,n],256) if (FX,n) in V else n
for (t,n),o in V.items():
    if n<600 or t not in (PROGRAM,SETUP): continue
    o=bytearray(o)
    if t==PROGRAM:
        for tag,a in segs(o):
            if tag==15: struct.pack_into('>H',o,a+1,fx(struct.unpack_from('>H',o,a+1)[0]))
            if tag==64:
                for off in OFFS:
                    k=struct.unpack_from('>H',o,a+off)[0]
                    if k: struct.pack_into('>H',o,a+off,keymap(k))
    else:
        a=data(o); struct.pack_into('>H',o,a+1,fx(struct.unpack_from('>H',o,a+1)[0]))
    new[t,n]=bytes(o)
objs=list(og)+[(k,o) for k,o in new.items()]
order=[]
for k,_ in objs:
    if k[0] not in order: order.append(k[0])
objs.sort(key=lambda x:(order.index(x[0][0]),x[0][1]))
assert len(dict(objs))==len(objs) and all(dict(objs)[k]==o for k,o in og)
body=b''.join(o+b'\0'*(len(o)&1) for _,o in objs); end=36+len(body)
assert end+4<=0x100000, end
out=bytearray(0x100000); out[:32]=ogrom[:32]
struct.pack_into('>I',out,4,end+4); struct.pack_into('>i',out,32,32-end); out[36:end]=body
p=pathlib.Path(dest); p.mkdir(parents=True,exist_ok=True)
for name,half in (('K2000+ROM HI.BIN',out[0::2]),('K2000+ROM LO.BIN',out[1::2])):
    (p/name).write_bytes(half)
    h=0xCBF29CE484222325
    for byte in half: h=((h^byte)*0x100000001B3)&(2**64-1)
    print(name,hex(h))
print(collections.Counter(t for t,n in new),'bytes',end)
