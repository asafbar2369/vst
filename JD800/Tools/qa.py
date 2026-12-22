"""Run only in an isolated Windows QA environment. Supply a private scratch path for test data."""
import subprocess as sp,sys,shutil,hashlib,time,ctypes
from pathlib import Path as P
root=P(__file__).resolve().parents[1]
b,pcm,bank,val,stein=map(lambda x:P(x).resolve(),sys.argv[1:6])
qa=root/'QA'
v=root/'Roland JD-800.vst3'
t=b/'Test'
t.mkdir(exist_ok=True)
private=t/v.name
shutil.copytree(v,private,dirs_exist_ok=True)
for f,n in [(pcm,'jd800.zip'),(bank,'Internal.syx')]:shutil.copy2(f,private/'Contents/Resources'/n)
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
assert digest(private/'Contents/x86_64-win'/v.name)==digest(v/'Contents/x86_64-win'/v.name)
host=b/'JDCheck_artefacts/Release/JDCheck.exe'
panel=b/'PanelCheck_artefacts/Release/PanelCheck.exe'
tasks={'Pluginval':[val,'--strictness-level','10','--skip-gui-tests','--validate-in-process','--validate',v],
'Steinberg':[stein,v],
'Validation':[panel,t/'Panel.png',t/'Readable.png',pcm,bank,t/'fx.f32',t/'INIT.syx',t/'Factory-trials.csv'],
'NoROM':[host,v,'original'],
'FactoryHost':[host,private,'yes',t/'phrase.wav','0',root/'Auditions']}
jobs=[]
for k,args in tasks.items():
 if sys.argv[6:] and k not in sys.argv[6:]:continue
 for i in range(300):
    if P(args[0]).exists():break
    time.sleep(1)
 f=(qa/(k+'.txt')).open('wb')
 jobs.append((k,sp.Popen(args,stdout=f,stderr=sp.STDOUT,creationflags=sp.CREATE_NO_WINDOW,cwd=t),f))
failed=False
for k,p,f in jobs:
 code=p.wait(timeout=900)
 f.close()
 print(k,code,flush=True)
 failed|=bool(code)
 if k=='Validation' and not code:
    for n in ('Factory-trials.csv','JD990-roundtrip.csv'):shutil.copy2(t/n,qa/n)
    shutil.copy2(t/'Panel.png',root/'Docs/Panel.png')
    shutil.copy2(t/'Readable.png',root/'Docs/Readable.png')
sys.exit(int(failed))

