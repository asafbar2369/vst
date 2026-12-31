# Builds the standalone app and the VST3 (MSVC x64, static C++ runtime) in build-dist and makes the release:
# dist\K2000 Reborn-<version>-windows, and the same as a .zip. No ROMs go in.
#
#   powershell -ExecutionPolicy Bypass -File tools\dist.ps1 -AsioSdk <folder> [-JuceSource <JUCE checkout>]
#
# Without -JuceSource the first configure downloads JUCE.
param([Parameter(Mandatory)][string]$AsioSdk, [string]$JuceSource)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
if (-not (Test-Path -LiteralPath "$AsioSdk\common\asio.h")) { throw "No ASIO SDK in $AsioSdk" }
$version = [regex]::Match((Get-Content app\CMakeLists.txt -Raw), 'VERSION (\d+\.\d+\.\d+)').Groups[1].Value
$config = @('-S', '.', '-B', 'build-dist', '-G', 'Visual Studio 17 2022', '-A', 'x64', '-DK2_BUILD_APP=ON',
            '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded', "-DK2_ASIO_SDK_DIR=$AsioSdk")
if ($JuceSource) { $config += "-DFETCHCONTENT_SOURCE_DIR_JUCE=$JuceSource" }
# JUCE doesn't make this again for a new version: the files would keep the old one in their properties.
$rc = 'build-dist\app\K2000Reborn_artefacts\JuceLibraryCode\K2000Reborn_resources.rc'
if (Test-Path -LiteralPath $rc) { Remove-Item -LiteralPath $rc }
& cmake @config
if ($LASTEXITCODE) { throw 'configure failed' }
& cmake --build build-dist --config Release --target K2000Reborn_Standalone K2000Reborn_VST3 -- '-m' '-v:m' '-nologo'
if ($LASTEXITCODE) { throw 'build failed' }

$built = 'build-dist\app\K2000Reborn_artefacts\Release'
$out = "dist\K2000 Reborn-$version-windows"
foreach ($old in $out, "$out.zip") { if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force } }
New-Item -ItemType Directory -Force "$out\docs" | Out-Null
Copy-Item -LiteralPath "$built\Standalone\K2000 Reborn.exe" $out
Copy-Item -LiteralPath "$built\VST3\K2000 Reborn.vst3" $out -Recurse
Copy-Item -LiteralPath README.md, LICENSE, CHANGELOG.md $out
Copy-Item -LiteralPath docs\guide.md, docs\panel.png "$out\docs"
Compress-Archive -LiteralPath $out -DestinationPath "$out.zip"
Write-Host "dist: $root\$out.zip"
