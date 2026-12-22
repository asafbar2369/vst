from pathlib import Path
from hashlib import sha256
import sys,zipfile,csv,wave
base=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path(__file__).resolve().parents[1]
def verify(folder):
 items=(folder/'SHA256SUMS.txt').read_text(encoding='utf8').splitlines()
 for row in items:
    expected,name=row.split('  ',1)
    if sha256((folder/name).read_bytes()).hexdigest()!=expected:raise ValueError(name)
 for fn in ['Roland JD-800.exe','Roland JD-800.vst3/Contents/x86_64-win/Roland JD-800.vst3','Docs/Manual.pdf','Docs/JD800-vs-JD990.md','QA/Full-pluginval.txt','QA/Audio.csv','Source/JD800/CMakeLists.txt','Source/vendor/JUCE/CMakeLists.txt','Build.ps1','Dependencies.md','CHANGELOG.md','README.md']:
    if not (folder/fn).stat().st_size:raise ValueError(fn)
 if len(list((folder/'Auditions').glob('*.wav')))!=64:raise ValueError('Auditions')
 for file,count in [('Factory-trials',960),('Audio',64),('Holds',64),('LongSpectra',7),('PCM-C4',108),('PCM-Zones',669),('Comparison',64),('Ranges',64),('All64',64),('Focus',4)]:
    with (folder/'QA'/(file+'.csv')).open(encoding='utf-8-sig') as f:
        if len(list(csv.reader(f)))!=count+1:raise ValueError(file)
 for sub,slots,frames in [('Auditions',[str(i)+str(j) for i in range(1,9) for j in range(1,9)],409600),('LongNotes','11 13 15 37 38 51 61'.split(),1152000)]:
    for slot in slots:
        with wave.open(str(folder/sub/(slot+'.wav')),'rb') as f:
            if (f.getnframes(),f.getnchannels(),f.getframerate(),f.getsampwidth())!=(frames,2,48000,3):raise ValueError(slot)
 for file,needle in [('Steinberg','47 tests passed, 0 tests failed'),('Pluginval','SUCCESS'),('Full-pluginval','SUCCESS'),('Extended','PASS extended offline VST3 run'),('Validation','PASS 960 factory'),('Reproduction','64/64 WAV files identical'),('Independent','64/64 WAV files identical')]:
    if needle not in (folder/'QA'/(file+'.txt')).read_text(errors='replace'):raise ValueError(file)
 if (folder/'QA/Factory-split.txt').read_text().count('PASS temporary patch identical')!=64:raise ValueError('Split import')
 print(len(items),'SHA-256 checks passed.')
if __name__=='__main__':verify(base)

