"""Read JDCheck <absolute test bundle> yes holds stdout."""
from pathlib import Path
import csv,sys
import numpy as np
q=Path(__file__).resolve().parents[1]/'QA'
names={row['slot']:row['patch'] for row in csv.DictReader((q/'Audio.csv').open())}
with Path(sys.argv[1]).open() as f:
    for line in f:
        if line.startswith('slot,key,velocity'):break
    x=np.loadtxt(f,delimiter=',').reshape(64,4500,8)
assert np.isfinite(x).all() and np.max(x[:,:,4])<1 and np.min(x[:,:,4].max(axis=1))>1e-6
def db(a):return round(20*np.log10(max(float(a),1e-9)),4)
with (q/'Holds.csv').open('w',newline='') as f:
    w=csv.writer(f)
    w.writerow('slot patch attack90_ms peak_dBFS peak_block_s rms_0_1s_dBFS rms_4_8s_dBFS rms_12_16s_dBFS rms_release_0_1s_dBFS rms_release_7_8s_dBFS last_above_minus80_s_after_off mean largest_step'.split())
    for i,y in enumerate(x):
        k=str((i//8+1)*10+i%8+1)
        assert (y[:,0]==int(k)).all() and (y[:,1]==60).all() and (y[:,2]==100).all() and (y[:,3]==np.arange(4500)).all()
        p,r=y[:,4],y[:,5]
        a=r[:3000]
        onset=np.argmax(a>=a.max()*.9)
        last=np.flatnonzero(r[3000:]>1e-4)
        w.writerow([k,names[k],round(onset*256/48,2),db(max(p)),round(np.argmax(p)*256/48000,4),*[db(np.sqrt(np.mean(v**2))) for v in (r[:188],r[750:1500],r[2250:3000],r[3000:3188],r[-188:])],round((last[-1]+1)*256/48000,3) if last.size else 0,round(y[:,6].mean(),9),round(y[:,7].max(),7)])
print('All 64 long notes finite. Max peak dBFS',db(x[:,:,4].max()))

