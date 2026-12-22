"""Split a private JD-800 internal bank into temporary patches. No MIDI I/O."""
from pathlib import Path
from hashlib import sha256
import sys,csv,re
BASE=5<<14
def read(data,temporary=False):
    size=384 if temporary else 64*384
    result=[None]*size
    device=None
    while data:
        frame,stop,data=data.partition(b'\xf7')
        if not stop or len(frame)<10 or frame[:2]!=b'\xf0A' or frame[2]>31 or frame[3:5]!=b'=\x12':
            raise ValueError('Expected complete Roland JD-800 DT1 messages')
        if device is None:device=frame[2]
        if frame[2]!=device or max(frame[5:])>127 or sum(frame[5:])%128:
            raise ValueError('Mixed device IDs, non-MIDI bytes or incorrect checksum')
        pos=frame[5]*16384+frame[6]*128+frame[7]
        buf=frame[8:-1]
        if not temporary and 32768<=pos and pos+len(buf)<=BASE:continue
        pos-=0 if temporary else BASE
        if pos<0 or pos+len(buf)>size:raise ValueError('Unexpected address')
        for i,value in enumerate(buf,pos):
            if result[i] not in (None,value):raise ValueError('Conflicting fragments')
            result[i]=value
    if None in result:raise ValueError('Incomplete patch data')
    return device,bytes(result)
def encode(device,patch):
    out=bytearray()
    for i in range(3):
        body=bytes([0,i,0])+patch[128*i:128*(i+1)]
        out.extend(bytes([240,65,device,61,18])+body+bytes([-sum(body)%128,247]))
    return bytes(out)
def split(src,dest):
    device,bank=read(src.read_bytes())
    files=[]
    for n in range(64):
        patch=bank[384*n:384*(n+1)]
        name=re.sub(r'[^A-Za-z0-9 +#()._-]','_',patch[:16].decode()).strip(' .')
        key=str(n//8+1)+str(n%8+1)
        path=dest/('A-'+key+' '+name+'.syx')
        payload=encode(device,patch)
        if read(payload,True)!=(device,patch):raise ValueError('Round trip failed')
        files.append((key,path,payload))
    dest.mkdir(parents=True,exist_ok=False)
    rows=[]
    for key,path,payload in files:
        path.write_bytes(payload)
        rows.append((key,path.name,sha256(payload).hexdigest()))
    restored=b''.join(read(p.read_bytes(),True)[1] for _,p,_ in files)
    if restored!=bank:raise ValueError('Disk verification failed')
    with (dest/'Manifest.csv').open('w',newline='') as f:
        csv.writer(f).writerows([('slot','filename','SHA256'),*rows])
    print('64 temporary patches read back. 24576/24576 patch bytes identical.')
    print('Patch payload SHA-256',sha256(bank).hexdigest())
if __name__=='__main__':
    if len(sys.argv)!=3:sys.exit('python factory.py Internal.syx NEW_OUTPUT_FOLDER')
    split(Path(sys.argv[1]),Path(sys.argv[2]))

