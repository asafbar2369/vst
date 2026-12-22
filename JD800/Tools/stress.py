import ctypes as ct,subprocess as sp,sys,time
from pathlib import Path
from ctypes import wintypes as w
class Metrics(ct.Structure):
 _fields_=[('cb',w.DWORD),('faults',w.DWORD)]+[(i,ct.c_size_t) for i in 'peak current pool1 pool2 pool3 pool4 page peakPage'.split()]
b=Path(sys.argv[1]).resolve()
d=Path(__file__).resolve().parents[1]
with (d/'QA/Extended.txt').open('w') as f:
 start=time.perf_counter()
 p=sp.Popen([b/'JDCheck_artefacts/Release/JDCheck.exe',b/'Test/Roland JD-800.vst3','yes','soak'],stdout=f,stderr=sp.STDOUT,creationflags=sp.CREATE_NO_WINDOW)
 h=w.HANDLE(p._handle)
 data=Metrics()
 used=[]
 while p.poll() is None:
    if ct.windll.psapi.GetProcessMemoryInfo(h,ct.byref(data),ct.sizeof(data)):used.append(data.current)
    time.sleep(.25)
 t=[w.FILETIME() for _ in range(4)]
 assert ct.windll.kernel32.GetProcessTimes(h,*[ct.byref(x) for x in t])
 cpu=sum((x.dwHighDateTime<<32)+x.dwLowDateTime for x in t[2:])/1e7
 f.seek(0,2)
 print('Wall seconds %.3f, CPU seconds %.3f, peak working set %.2f MiB, last sample %.2f MiB'%(time.perf_counter()-start,cpu,data.peak/1048576,used[-1]/1048576),file=f)
 sys.exit(p.returncode)
