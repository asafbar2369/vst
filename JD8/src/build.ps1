# SPDX-License-Identifier: AGPL-3.0-only
param([string]$Rom,[string]$Bank,[string]$Juce,[switch]$ConfigureOnly)
$ErrorActionPreference='Stop'
# -Bank replaces the 64 patches of the ROM in a private build with a SysEx bank dump of your own.
if($Bank){
 if(!$Rom){throw '-Bank needs -Rom'}
 $Bank=(Resolve-Path $Bank).Path
 if((Get-Item $Bank).Length -ne 25536){throw 'Expected a bank dump of 96 DT1 messages, 25536 bytes'}
}
$root=Split-Path $PSScriptRoot -Parent
Set-Location $root
function Confirm-Exit { if($LASTEXITCODE -ne 0){ throw "Build step failed $LASTEXITCODE" } }
$rev='80d60cd3c5f22d78b7db9f125845f4a0386767b1'
if(!(Test-Path lemus)){
 git init lemus
 Confirm-Exit
 git -C lemus fetch --depth 1 https://github.com/lemus-dev/lemus.git $rev
 Confirm-Exit
 git -C lemus checkout --detach FETCH_HEAD
 Confirm-Exit
}
# The source package carries Lemus and JUCE as plain folders, so there is nothing to fetch.
if(Test-Path lemus/.git){
 if((git -C lemus rev-parse HEAD) -ne $rev){throw 'Use a dedicated checkout of the pinned Lemus revision'}
 git -C lemus submodule update --init --depth 1 third_party/JUCE
 Confirm-Exit
}
if(!$Juce){$Juce='lemus/third_party/JUCE'}
$Juce=(Resolve-Path $Juce).Path
$dir='lemus/machines/jd800'
New-Item -ItemType Directory -Force $dir | Out-Null
Get-ChildItem $PSScriptRoot -File | Where-Object Extension -in '.h','.cpp','.cmake' | ForEach-Object {
 $dest=Join-Path $dir $_.Name
 if(!(Test-Path $dest) -or (Get-FileHash $dest).Hash -ne (Get-FileHash $_.FullName).Hash){Copy-Item -LiteralPath $_.FullName -Destination $dest}
}
function Edit-Host([string]$file,[string]$a,[string]$b){
 $p=(Resolve-Path $file).Path
 $s=[IO.File]::ReadAllText($p)
 if($s.Contains($a)){[IO.File]::WriteAllText($p,$s.Replace($a,$b))}
 elseif(!$s.Contains($b)){throw "Incompatible Lemus host at $file"}
}
# A folder left by an earlier build has its older edits. Take them back first.
$p=(Resolve-Path lemus/host/LemusProcessor.h).Path
[IO.File]::WriteAllText($p,[IO.File]::ReadAllText($p).Replace('kSlots = 384; // JD8 build','kSlots = 128;'))
$p=(Resolve-Path lemus/CMakeLists.txt).Path
$s=[IO.File]::ReadAllText($p)
foreach($branch in 'codex/jd800-lemus','claude/blissful-franklin-z8sb4l'){
 $s=$s.Replace("https://github.com/asafbar2369/vst/tree/$branch/JD8",'https://github.com/lemus-dev/lemus')
}
[IO.File]::WriteAllText($p,$s)
Edit-Host lemus/host/LemusProcessor.h 'kSlots = 128;' 'kSlots = 448; // JD8 build'
Edit-Host lemus/host/LemusProcessor.h 'int getNumPrograms() override { return 1; }' 'int getNumPrograms() override { return m_machine ? m_machine->getNumPrograms() : 1; }'
Edit-Host lemus/host/LemusProcessor.h 'int getCurrentProgram() override { return 0; }' 'int getCurrentProgram() override { return m_machine ? m_machine->getCurrentProgram() : 0; }'
Edit-Host lemus/host/LemusProcessor.h 'void setCurrentProgram(int) override {}' 'void setCurrentProgram(int n) override { if(m_machine) m_machine->setCurrentProgram(n); }'
Edit-Host lemus/host/LemusProcessor.h 'getProgramName(int) override { return "Default"; }' 'getProgramName(int n) override { auto s=m_machine ? m_machine->getProgramName(n) : juce::String(); return s.isNotEmpty() ? s : "Init"; }'
Edit-Host lemus/host/LemusProcessor.h 'void changeProgramName(int, const juce::String &) override {}' 'void changeProgramName(int n, const juce::String &s) override { if(m_machine) m_machine->changeProgramName(n,s); }'
Edit-Host lemus/host/LemusProcessor.cpp 'else if (art.pack.data.isEmpty())' 'else if (info.id != "jd800" && art.pack.data.isEmpty())'
Edit-Host lemus/CMakeLists.txt 'LEMUS_UPDATE_CHECK=1' 'LEMUS_UPDATE_CHECK=0'
Edit-Host lemus/CMakeLists.txt 'juce::juce_recommended_lto_flags' '# no LTO in JD8 build'
Edit-Host lemus/CMakeLists.txt 'set(LEMUS_SOURCE "https://github.com/lemus-dev/lemus")' 'set(LEMUS_SOURCE "https://github.com/asafbar2369/vst/tree/claude/jd800-integration/JD8")'
# JD-800 local JUCE patch. Program selector values are a list of named patches.
$localClient=Join-Path $Juce 'modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp'
# Without it the Steinberg validator reports "kIsProgramChange, but not a kIsList". Edit-Host throws if the line changed.
Edit-Host $localClient 'info.flags = Vst::ParameterInfo::kIsProgramChange | Vst::ParameterInfo::kCanAutomate;' 'info.flags = Vst::ParameterInfo::kIsProgramChange | Vst::ParameterInfo::kIsList | Vst::ParameterInfo::kCanAutomate;'
$private=''
$out='build'
if($Rom){
 $out='win64'
 $private=(New-Item -Force -ItemType Directory private).FullName
 Add-Type -AssemblyName System.IO.Compression.FileSystem
 $ids=@{'7ac9943f1769913d7bbf95c5cca76ca711179641'='a';'5c364e3b9c1b206fe94fbaa190caa17b01189937'='b';'2861baa9a6f42a1257c241927815ed366becd7dc'='c'}
 $z=[IO.Compression.ZipFile]::OpenRead($Rom)
 try{
  foreach($e in $z.Entries){
   if($e.Length -eq 262144){
    $r=[IO.BinaryReader]::new($e.Open())
    try{$chip=$r.ReadBytes(262144)}finally{$r.Dispose()}
    $h=[Security.Cryptography.SHA1]::Create()
    try{$sha=[BitConverter]::ToString($h.ComputeHash($chip)).Replace('-','')}finally{$h.Dispose()}
    if($sha -eq '08c0fdc79e6d8d1b5cd3261c977da0244428057c'){$program=$chip}
    continue
   }
   if($e.Length -ne 1048576){continue}
   $inputStream=$e.Open()
   try{$id=(Get-FileHash -InputStream $inputStream -Algorithm SHA1).Hash}finally{$inputStream.Dispose()}
   if($ids.ContainsKey($id)){
    $filename=Join-Path $private ($ids[$id]+'.bin')
    if(!(Test-Path $filename) -or (Get-FileHash $filename -Algorithm SHA1).Hash -ne $id){
     [IO.Compression.ZipFileExtensions]::ExtractToFile($e,$filename,$true)
    }
    $ids.Remove($id)
   }
  }
 }finally{$z.Dispose()}
 if($ids.Count){throw 'Missing recognized PCM chips'}
 if(!$program){throw 'Expected IC31 v1.01'}
 # IC31 stores 382 bytes per patch, omitting the two reserved DT1 bytes.
 $factory=[Collections.Generic.List[byte]]::new()
 foreach($slot in 0..63){
  $start=136828+382*$slot
  foreach($i in 0..383){
   if($i -eq 49 -or $i -eq 95){$factory.Add(0);continue}
   $v=$program[$start++]
   if($v -gt 127){throw 'Invalid patch data'}
   $factory.Add($v)
  }
 }
 $syx=[Collections.Generic.List[byte]]::new()
 for($a=0;$a -lt 24576;$a+=256){
  $address=81920+$a
  $syx.AddRange([byte[]](240,65,16,61,18))
  $sum=0
  foreach($shift in 14,7,0){$v=($address -shr $shift) -band 127;$sum+=$v;$syx.Add($v)}
  for($i=0;$i -lt 256;$i++){$v=$factory[$a+$i];$sum+=$v;$syx.Add($v)}
  $syx.Add((-$sum) -band 127);$syx.Add(247)
 }
 [IO.File]::WriteAllBytes("$private/bank.syx",$syx.ToArray())
 # Effect coefficients and delay addresses, IC31 0x35F24 to 0x37CB3. Private, never commit.
 [IO.File]::WriteAllBytes("$private/fx.bin",[byte[]]$program[220964..228531])
 # Factory Special Setup and the Multi mode effects after it, IC31 0x20168 to 0x2167B. Private, never commit.
 [IO.File]::WriteAllBytes("$private/special.bin",[byte[]]$program[131432..136827])
}
cmake -S lemus -B $out -G 'Visual Studio 17 2022' -A x64 "-DJUCE_DIR=$($Juce.Replace('\','/'))" "-DJ8_PRIVATE=$($private.Replace('\','/'))" -DLEMUS_MACHINES=jd800 -DLEMUS_TOOLS=OFF -DLEMUS_COPY_PLUGINS=OFF
Confirm-Exit
if($ConfigureOnly){return}
cmake --build $out --config Release --target j8test
Confirm-Exit
if($Rom){ & "./$out/Release/j8test.exe" $private }else{ & "./$out/Release/j8test.exe" }
Confirm-Exit
if($Bank){Copy-Item -LiteralPath $Bank -Destination "$private/bank.syx"}
cmake --build $out --config Release --target plugin_jd800_VST3 plugin_jd800_Standalone -- /m:1 /p:CL_MPCount=3
Confirm-Exit
