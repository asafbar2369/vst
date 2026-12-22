"""Full pluginval on a separate, non-interactive desktop. Never switches desktops."""
from pathlib import Path
import subprocess as sp,ctypes as c,os,sys,tempfile
from ctypes import wintypes as w
d=Path(__file__).resolve().parents[1]
user=c.WinDLL('user32',use_last_error=True)
user.CreateDesktopW.restype=w.HANDLE
name='JD800Test_'+str(os.getpid())
desk=user.CreateDesktopW(name,None,None,0,0x1ff,None)
if not desk:raise c.WinError(c.get_last_error())
try:
 class Startup(c.Structure):
    _fields_=[('cb',w.DWORD),('reserved',w.LPWSTR),('lpDesktop',w.LPWSTR),('title',w.LPWSTR),('coords',w.DWORD*7),('flags',w.DWORD),('show',w.WORD),('size',w.WORD),('data',w.LPVOID),('stdin',w.HANDLE),('stdout',w.HANDLE),('stderr',w.HANDLE)]
 class Process(c.Structure):
    _fields_=[('process',w.HANDLE),('thread',w.HANDLE),('pid',w.DWORD),('tid',w.DWORD)]
 import msvcrt
 si=Startup()
 si.cb=c.sizeof(si)
 si.lpDesktop=name
 with tempfile.TemporaryDirectory() as tmp,(d/'QA/Full-pluginval.txt').open('wb') as f:
    env=dict(os.environ,APPDATA=tmp,LOCALAPPDATA=tmp,USERPROFILE=tmp,TEMP=tmp,TMP=tmp)
    args=[sys.argv[1],'--strictness-level','10','--validate-in-process','--validate',d/'Roland JD-800.vst3']
    block=c.create_unicode_buffer('\0'.join(k+'='+v for k,v in sorted(env.items()))+'\0\0')
    si.stdout=si.stderr=msvcrt.get_osfhandle(f.fileno())
    os.set_handle_inheritable(si.stdout,True)
    si.flags=0x100
    pi=Process()
    api=c.WinDLL('kernel32',use_last_error=True)
    if not api.CreateProcessW(None,c.create_unicode_buffer(sp.list2cmdline(args)),None,None,True,0x400|sp.CREATE_NO_WINDOW,block,tmp,c.byref(si),c.byref(pi)):raise c.WinError(c.get_last_error())
    h=w.HANDLE(pi.process)
    api.CloseHandle(w.HANDLE(pi.thread))
    if api.WaitForSingleObject(h,300000)==258:
        api.TerminateProcess(h,124)
        api.WaitForSingleObject(h,5000)
    code=w.DWORD()
    api.GetExitCodeProcess(h,c.byref(code))
    api.CloseHandle(h)
    sys.exit(code.value)
finally:user.CloseDesktop(w.HANDLE(desk))
