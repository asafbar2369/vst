param([string]$BuildDirectory=(Join-Path $PSScriptRoot 'Build-x64'))
$ErrorActionPreference = 'Stop'
cmake -S (Join-Path $PSScriptRoot 'Source/JD800') -B $BuildDirectory -G 'Visual Studio 17 2022' -A x64 '-DCMAKE_CXX_FLAGS=/EHsc /MP3 /utf-8'
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
cmake --build $BuildDirectory --config Release --parallel 2 --target JD800_VST3 JD800_Standalone PanelCheck JDCheck JDSetup
if ($LASTEXITCODE -ne 0) { throw 'Release build failed' }
& (Join-Path $BuildDirectory 'JDCheck_artefacts/Release/JDCheck.exe') (Join-Path $BuildDirectory 'JD800_artefacts/Release/VST3/Roland JD-800.vst3') original
if ($LASTEXITCODE -ne 0) { throw 'Discovery or playback failed' }

