from pathlib import Path
import csv,sys,struct,shutil,numpy as np,soundfile as sf
d=Path(__file__).resolve().parents[1]
old=Path(sys.argv[1])
idx={'11':'Millennium','13':'Crystal Rhodes','15':'Wailing Guitar','51':'Hearts of Space','42':'Pulse Pad','37':'Iceman','38':'Ming Dynasty','61':'2-way Slide'}
out=d/'Docs/Baseline'
out.mkdir(exist_ok=True)
with (d/'QA/Versions.csv').open('w',newline='') as f:
 w=csv.writer(f);w.writerow('slot name old_RMS_dBFS new_RMS_dBFS old_DC_L new_DC_L old_peak new_peak difference_RMS_dBFS'.split())
 db=lambda x:10*np.log10((x*x).mean()) if np.any(x) else "-inf"
 for k,name in idx.items():
    file=old/(k+'.wav')
    a,r=sf.read(file);b,s=sf.read(d/'Auditions'/(k+'.wav'))
    assert a.shape==b.shape and r==s
    w.writerow([k,name,db(a),db(b),a[:,0].mean(),b[:,0].mean(),abs(a).max(),abs(b).max(),db(b-a)])
    sf.write(out/(k+'.flac'),a,r,subtype='PCM_24')
# PPQ 375, 60 BPM. Two ticks per 256-sample block at 48 kHz.
def vlq(n):
 a=[n&127]
 while n>127:
    n>>=7;a.insert(0,128|(n&127))
 return bytes(a)
t=bytearray.fromhex('00 ff 51 03 0f 42 40')
last=0
for block,notes,v in [(0,[48],64),(124,[48],0),(180,[60],96),(325,[60],0),(390,[69],112),(570,[69],0),(660,[48,55,60,64],88),(1230,[48,55,60,64],0)]:
 for key in notes:
    t+=vlq((block-last)*2)+bytes([144 if v else 128,key,v]);last=block
t+=vlq(740)+bytes.fromhex('ff 2f 00')
(d/'Docs/Audition.mid').write_bytes(b'MThd'+struct.pack('>IHHH',6,0,1,375)+b'MTrk'+struct.pack('>I',len(t))+t)

