#!/usr/bin/env python3
"""hardware_compare.py <folder of recordings as 11.f32 ..> <ROM folder> <program> <note_render> [<another>]

Compares recordings of a real instrument with the engine, harmonics relative to their sum, so gain doesn't matter.
The notes are found without any knowledge of the engine: McLeod's normalised autocorrelation, then a check that the
spectrum holds only harmonics of the pitch. The recordings are not in this repository (docs/HARDWARE_COMPARISON.md);
P5_JSON=file writes the median harmonics. P5_KEY_OFFSET (semitones from key to pitch) overrules the
engine's own, when the two oscillators' interval makes the octave ambiguous. Convert each with: ffmpeg -i x.mp3 -ac 1 -ar 48000 -f f32le 11.f32   SPDX-License-Identifier: AGPL-3.0-only"""
import os, subprocess, sys, tempfile
import numpy as np
SR=48000; N=4096; HOP=480
def load(f): return np.fromfile(f,'<f4').astype(float)
def nsdf(x):
    n=len(x); F=np.fft.rfft(x,2*n); r=np.fft.irfft(abs(F)**2)[:n]; c=np.concatenate([[0],np.cumsum(x*x)])
    m=np.array(c[n]-c[:n])+c[n:0:-1]; return 2*r/np.maximum(m,1e-12)
def pitch(x,lo=45,hi=2200):
    d=nsdf(x)[:N//2]; a,b=int(SR/hi),min(int(SR/lo),N//2-2); z=np.argmax(d<0) or a; a=max(a,z)
    k=[i for i in range(a,b) if d[i]>d[i-1] and d[i]>=d[i+1] and d[i]>0]
    if not k: return 0,0
    top=max(d[k]); i=next(i for i in k if d[i]>=.93*top)
    p=i+.5*(d[i-1]-d[i+1])/(d[i-1]-2*d[i]+d[i+1]); return SR/p,d[i]
def purity(x,f): # share of the energy within 3 % of a harmonic
    S=np.abs(np.fft.rfft(x*np.blackman(len(x)),4*len(x)))**2; fr=np.fft.rfftfreq(4*len(x),1/SR); k=np.round(fr/f); ok=(k>0)&(abs(fr-k*f)<np.maximum(.03*f,30)); return S[ok].sum()/S[fr>30].sum()
def notes(x,clear=.95,mind=.12):
    T=[];out=[]
    for i in range(0,len(x)-N,HOP):
        w=x[i:i+N]; f,c=pitch(w) if w.std()>2e-3 else (0,0); T.append((f,c,w.std()))
    T=np.array(T); i=0
    while i<len(T):
        j=i
        while j<len(T) and T[j,1]>clear and abs(1200*np.log2(T[j,0]/T[i,0]))<40: j+=1
        if (j-i)*HOP/SR>=mind:
            a,b=i*HOP,j*HOP+N-HOP; f=np.median(T[i:j,0]); m=x[(a+b)//2-N//2:(a+b)//2+N//2]
            if purity(m,f)>.97: out.append((a/SR,b/SR,f,np.median(T[i:j,1]),T[i:j,2].max()))
        i=max(j,i+1)
    return out
def harm(x,f):
    S=np.abs(np.fft.rfft(x*np.blackman(len(x)),4*len(x))); d=SR/(4*len(x)); K=int(min(12000/f,60)); o=[]
    for k in range(1,K+1): c=k*f/d; w=max(3,.25*f/d); o.append(np.sqrt((S[int(c-w):int(c+w)+1]**2).sum()))
    return np.array(o)
def play(tool,p,events,seconds,trim=0):
    with tempfile.TemporaryDirectory() as d:
        open(d+'/ev','w').write('\n'.join(events)); subprocess.run([tool,sys.argv[2],p,d+'/ev',f'{seconds:.2f}',d+'/o','1',str(trim)],check=True); return load(d+'/o')
def scale(p): return play(sys.argv[4],p,[l for k in range(61) for l in (f'{2.5*k:.2f} {36+k} 1',f'{2.5*k+1.6:.2f} {36+k} 0')],152.5)
def offset(p): # key -> pitch in this program, from the engine's own scale, same detector
    x=scale(p); o=[]
    for k in range(0,61,3):
        i=int((2.5*k+.5)*SR); f,c=pitch(x[i:i+N]); 
        if c>.95: o.append(1200*np.log2(f/440)/100+69-(36+k))
    o=np.array(o); 
    if len(o)<8: return None
    r=np.round(o); v,n=np.unique(r,return_counts=True); return (int(v[n.argmax()]),n.max()/len(o))
def rel(h): h=h[:16]; return np.maximum(20*np.log10(h/np.sqrt((h**2).sum())+1e-9),-45)
def slope(x,a,b):
    a,b=a+.25*(b-a),b-.1*(b-a); n=int((b-a)*SR)//480; L=20*np.log10(x[int(a*SR):int(a*SR)+n*480].reshape(n,480).std(1)+1e-6); return np.polyfit(np.arange(n)*.01,L,1)[0]
render=sys.argv[4:]; p=sys.argv[3]; x=load(f'{sys.argv[1]}/{p}.f32'); off=(int(os.environ['P5_KEY_OFFSET']),1) if 'P5_KEY_OFFSET' in os.environ else offset(p); c=[]
if off is None or off[1]<.6: print(p,'-'); sys.exit()
for a,b,f,cl,l in notes(x,mind=.15):
    q=12*np.log2(f/440)+69-off[0]; k=int(round(q-.2)); h=harm(x[int((a+b)/2*SR)-N//2:][:N],f)
    if 36<=k<=96 and abs(q-.2-k)<.25 and h[0]>h.max()*.05: c.append((l,a,b,f,k,100*(q-k)))
c.sort(key=lambda z:-(z[2]-z[1])); sel=c[:24]
if len(sel)<8: print(p,len(sel),'notes, too few'); sys.exit()
t=0;L=[];at=[]
for l,a,b,f,k,ct in sel: L+=[f'{t:.3f} {k} 1',f'{t+b-a:.3f} {k} 0']; at.append(t); t+=b-a+1.2
R2={}
for eng in range(len(render)):
    for d in (0,-3,-6):
        y=play(render[eng],p,L,t,d); e=[]; s=[]; H=[]
        for (l,a,b,f,k,ct),t0 in zip(sel,at):
            i=int((a+b)/2*SR)-N//2; j=int((t0+(b-a)/2)*SR)-N//2; h=rel(harm(x[i:i+N],f)); g=rel(harm(y[j:j+N],f*2**(-ct/1200))); n=min(len(h),len(g)); H.append([np.pad(q[:n],(0,16-n),constant_values=np.nan) for q in (h,g)]); e.append(np.sqrt(((h[:n]-g[:n])**2).mean()))
            if b-a>.45: s.append((slope(x,a,b),slope(y,t0,t0+b-a)))
        R2[eng,d]=np.median(e); 
        if d==0:
            S=np.array(s)
            if 'P5_JSON' in os.environ: import json; json.dump(dict(program=p,notes=len(sel),error=float(np.median(e)),recording=np.nanmedian(np.array(H)[:,0],0).tolist(),engine=np.nanmedian(np.array(H)[:,1],0).tolist()),open(os.environ['P5_JSON'],'w'))
k=np.array([z[4] for z in sel]); ct=np.array([z[5] for z in sel]); m=np.median(ct); st=np.polyfit(k/12,ct,1)[0]
print(p,'%2d notes | error dB, filter trim 0/-3/-6: %s | tuning %+.0f c, %+.1f c/oct, spread %.1f c | decay dB/s rec %s ours %s (%d)'%(len(sel),'   '.join(' '.join('%5.1f'%R2[q,d] for d in (0,-3,-6)) for q in range(len(render))),m,st,np.std(ct-np.polyval(np.polyfit(k/12,ct,1),k/12)),*( ('%.0f'%np.median(S[:,0]),'%.0f'%np.median(S[:,1])) if len(S) else ('-','-')),len(S)))
