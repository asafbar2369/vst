"""Python 3 + numpy and soundfile. Optional directory of SynthMania NN.mp3 references."""
from pathlib import Path
import numpy as np,soundfile as sf,sys,csv,html
d=Path(__file__).resolve().parents[1]
qa=d/'QA'
factory=list(csv.reader((d/'Source/JD800/Factory/Factory-patches.tsv').read_text(encoding='utf-8-sig').splitlines(),delimiter='\t'))[1:]
def db(x):return 10*np.log10(max(1e-15,x))
def rms(x):return db(np.mean(x*x))
def spec(x,sr):
 a=x[:len(x)//4096*4096].reshape(-1,4096,2)
 y=(abs(np.fft.rfft(a*np.hanning(4096)[None,:,None],axis=1))**2).sum(axis=2)
 f=np.fft.rfftfreq(4096,1/sr)
 e=y.sum(1)
 y=y[e>e.max()/100].sum(0)
 return (f*y).sum()/y.sum(),100*y[f>=4000].sum()/y.sum(),f[np.searchsorted(np.cumsum(y),y.sum()*.9)]
def describe(x,sr):
 l,r=x.T
 return [rms(x),db(np.max(x*x)),np.mean(l),np.mean(r),rms(l-r)-rms(l+r),*spec(x,sr),np.max(abs(np.diff(x,axis=0)))]
def output(name,rows):
 with (qa/name).open('w',newline='',encoding='utf-8') as f:
    csv.writer(f).writerows([[round(float(x),7) if isinstance(x,(float,np.floating)) else x for x in row] for row in rows])
cols='RMS_dBFS peak_dBFS DC_L DC_R side_mid_dB centroid_Hz above4k_pct rolloff90_Hz max_adjacent_delta'.split()
rows=[['slot','patch']+cols+(['ref_'+s for s in cols] if len(sys.argv)>1 else [])]
focus=[['slot','patch','C3_first90_ms','C4_first90_ms','A4_first90_ms','A4_strongest_Hz','energy_435_to_445_pct','A4_centroid_start_Hz','A4_centroid_end_Hz','A4_env_peak_Hz','A4_env_p90_minus_p10_dB','tail_first250_dB','tail_last250_dB','tail_side_mid_dB']+['H'+str(i)+'_440_band_pct' for i in range(2,9)]]
def attack(x):
 a=np.sqrt((x[:len(x)//240*240].reshape(-1,240,2)**2).mean((1,2)))
 return int(np.argmax(a>=a.max()*.9)*5)
def section(a,b):return x[a*256:b*256]
index=['<!doctype html><html lang="en"><meta charset="utf-8"><title>JD-800 | Factory auditions</title><style>body{margin:5% auto;padding:0 16px;max-width:880px;background:#151c23;color:#eee;font:16px system-ui}article{display:flex;align-items:center;gap:20px;flex-wrap:wrap;border-bottom:1px solid #485460;padding:12px 0}b{min-width:210px}a,h2{color:#ffbe7c}summary{cursor:pointer;color:#9bdbce;padding:9px 0}details{margin-bottom:12px}audio{max-width:100%}</style><h1>JD-800 / Factory auditions</h1><p>VST3 render &nbsp; / &nbsp; 48 kHz, 24-bit &nbsp; / &nbsp; Three notes and a held chord. Reference performances differ. Expand Long C4 on seven featured patches to hear the full attack and release.</p>']
links=list(csv.reader((d/'Docs/Listening.csv').read_text(encoding='utf-8-sig').splitlines()))[1:]
for i,(slot,name,tones,waves) in enumerate(factory):
 k=slot[-2:]
 path=d/'Auditions'/(k+'.wav')
 x,sr=sf.read(path,always_2d=True)
 assert x.shape==(409600,2) and sr==48000 and np.isfinite(x).all() and 0<np.max(abs(x))<1 and sf.info(path).subtype=='PCM_24'
 row=[k,name]+describe(x,sr)
 if len(sys.argv)>1:
    z,s=sf.read(Path(sys.argv[1])/(k+'.mp3'),always_2d=True)
    if z.shape[1]==1:z=np.repeat(z,2,axis=1)
    row+=describe(z,s)
 rows.append(row)
 if k in ('11','13','15','51'):
    a=section(390,570)
    u=a[4800:];v=(abs(np.fft.rfft(u*np.hanning(len(u))[:,None],n=96000,axis=0))**2).sum(1)
    f=np.arange(len(v))/2
    env=np.sqrt((u[:len(u)//240*240].reshape(-1,240,2)**2).mean((1,2)))
    mod=abs(np.fft.rfft((env-env.mean())*np.hanning(len(env)),2000))
    tail=section(1230,1600)
    hz=lambda j:100*v[np.abs(f-440*j)<=5*j].sum()/v.sum()
    focus.append([k,name,attack(section(0,124)),attack(section(180,325)),attack(a),f[np.argmax(v)],hz(1),spec(a[:14400],sr)[0],spec(a[-14400:],sr)[0],(np.argmax(mod[20:121])+20)/10,rms(np.percentile(env,90))-rms(np.percentile(env,10)),rms(tail[:12000]),rms(tail[-12000:]),rms(tail[:,0]-tail[:,1])-rms(tail.sum(1))]+[hz(j) for j in range(2,9)])
 if not i%8:index.append('<h2>Bank '+k[0]+'</h2>')
 index.append(f'<article><b>{k} &nbsp; {html.escape(name)}</b><audio controls preload="none" src="Auditions/{k}.wav"></audio><a href="{html.escape(links[i][2])}">SynthMania</a><a href="{html.escape(links[i][3])}">Whitmore</a></article>')
 if (d/'LongNotes'/(k+'.wav')).is_file():
    index.append(f'<details><summary>{k} &nbsp; Long C4 &nbsp; / &nbsp; 16 s hold + 8 s release</summary><audio controls preload="none" src="LongNotes/{k}.wav"></audio></details>')
index.append('<script>document.addEventListener("play",e=>document.querySelectorAll("audio").forEach(a=>{if(a!==e.target)a.pause()}),true)</script></html>')
(d/'Auditions.html').write_text('\n'.join(index),encoding='utf8')
output('Audio.csv',rows)
output('Focus.csv',focus)
print('64 WAVs. Highest peak dBFS',max(r[3] for r in rows[1:]),'max |DC|',max(max(abs(r[4]),abs(r[5])) for r in rows[1:]))

