# Local, read-only checks. Use the same verified chip archive as the instrument.
import sys,csv,hashlib,re
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parents[1]
expected=set(re.findall('[a-f0-9]{64}',(root/'Source/JD800/InternalPCM.h').read_text()))
rows=[]
import zipfile
f=zipfile.ZipFile(sys.argv[1])
for i in f.infolist():
 if i.file_size!=1048576:continue
 expected.remove(hashlib.sha256(f.read(i)).hexdigest())
 v=np.arange(1048576)
 a=sum(((v>>j)&1)<<k for j,k in enumerate([1,4,0,2,3,15,10,17,14,5,7,12,16,6,18,11,13,9,8]))+(v&0x80000)
 dat=np.frombuffer(f.read(i),np.uint8)
 b=np.zeros_like(dat)
 b[a]=sum(((dat>>j)&1)<<k for j,k in enumerate([1,7,0,6,2,3,5,4]))
 be=lambda off,n:int.from_bytes(b[off:off+n].tobytes(),'big')
 desc=be(128,4)
 for w in range(be(98,2)):
  r=be(132,4)+60*w
  name=b[r:r+12].tobytes().decode().strip()

  for j in range(16):
   d=desc+be(r+28+2*j,2)*16
   start=be(d+1,3);last=be(d+4,4);a=np.arange(start,start+last+1);shift=((b[a>>5]>>((a&16)//4))&15)
   x=(b[a].view('i1').astype('i8')<<shift).cumsum()
   z=(abs(np.fft.rfft((x-x.mean())*np.hanning(len(x))))**2)
   if len(x)<4 or z.sum()<=0:raise ValueError(name)
   rows.append([name,j+1,int(b[d+11]),int(b[d+10]),len(x),int(shift.max()),int(x.min()),int(x.max()),round(z.argmax()*44100/len(x),2),round(100*z[np.fft.rfftfreq(len(x),1/44100)>=4000].sum()/z.sum(),5)])
   rows[-1].extend([0 if j==0 else int(b[r+11+j])+1,int(b[r+12+j]),int(x[-1]-x[-be(d+8,2)-2]) if b[d+10]!=2 and be(d+8,2)+2<=len(x) else ''])
   if b[r+12+j]==127:break
assert not expected and len(rows)==669 and len(set(r[0] for r in rows))==108
for file,selected in [('PCM-C4',[r for r in rows if r[10]<=60<=r[11]]),('PCM-Zones',rows)]:
 with (root/('QA/'+file+'.csv')).open('w',newline='') as out:
  csv.writer(out).writerows([['wave','zone','root','mode','length','max_shift','min_acc','max_acc','raw_peak_Hz_at_44100','raw_above4k_pct_at_44100','key_lo','key_hi','forward_delta_sum'],*sorted(selected)])
 print(file,len(selected),'zones, unbounded decoder excursions',sum(r[6]<-65536 or r[7]>65535 for r in selected),'nonzero forward delta sums',sum(r[-1] not in (0,'') and r[3]==0 for r in selected))
