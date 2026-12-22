from pathlib import Path as P
import numpy as np,soundfile as sf,csv
d=P(__file__).resolve().parents[1]
def measure(x):
    y=x[:len(x)//4096*4096].reshape(-1,4096,2)
    p=(abs(np.fft.rfft(y*np.hanning(4096)[None,:,None],axis=1))**2).sum(axis=2)
    p=p[p.sum(1)>p.sum(1).max()*.01].sum(axis=0)
    f=np.fft.rfftfreq(4096,1/48000)
    return [round(float(np.dot(f,p)/p.sum()),2),round(float(100*p[f>=4000].sum()/p.sum()),4)]
with (d/'QA/LongSpectra.csv').open('w',newline='') as out:
    w=csv.writer(out)
    w.writerow(['slot']+[t+'_'+m for t in ('first_second','4_to_8s','12_to_16s','full_hold') for m in ('centroid_Hz','above4k_pct')])
    for k in ['11','13','15','37','38','51','61']:
        x,s=sf.read(d/'LongNotes'/(k+'.wav'))
        assert x.shape==(24*48000,2) and s==48000 and np.isfinite(x).all() and 0<abs(x).max()<1
        w.writerow([k]+sum([measure(x[a*s:b*s]) for a,b in [(0,1),(4,8),(12,16),(0,16)]],[]))
