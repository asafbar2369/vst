# Builds the standalone app and the VST3 (MSVC x64, static C++ runtime) in build-dist and makes the release:
# dist\KURZWEIL K2000-<version>-windows, and the same as a .zip. No ROMs go in.
#
#   powershell -ExecutionPolicy Bypass -File tools\dist.ps1 [-AsioSdk <folder>] [-JuceSource <JUCE checkout>]
#
# Without -JuceSource the first configure downloads JUCE; without -AsioSdk the app has no ASIO. With NSIS (makensis) in the PATH it
# makes the installer too.
param([string]$AsioSdk, [string]$JuceSource)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
if ($AsioSdk -and -not (Test-Path -LiteralPath "$AsioSdk\common\asio.h")) { throw "No ASIO SDK in $AsioSdk" }
$version = [regex]::Match((Get-Content app\CMakeLists.txt -Raw), 'VERSION (\d+\.\d+\.\d+)').Groups[1].Value
$config = @('-S', '.', '-B', 'build-dist', '-G', 'Visual Studio 17 2022', '-A', 'x64', '-DK2_BUILD_APP=ON',
            '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded')
if ($AsioSdk) { $config += "-DK2_ASIO_SDK_DIR=$AsioSdk" }
if ($JuceSource) { $config += "-DFETCHCONTENT_SOURCE_DIR_JUCE=$JuceSource" }
# JUCE doesn't make this again for a new version: the files would keep the old one in their properties.
$rc = 'build-dist\app\K2000Unofficial_artefacts\JuceLibraryCode\K2000Unofficial_resources.rc'
if (Test-Path -LiteralPath $rc) { Remove-Item -LiteralPath $rc }
& cmake @config
if ($LASTEXITCODE) { throw 'configure failed' }
& cmake --build build-dist --config Release --target K2000Unofficial_Standalone K2000Unofficial_VST3 k2rom -- '-m' '-v:m' '-nologo'
if ($LASTEXITCODE) { throw 'build failed' }

$built = 'build-dist\app\K2000Unofficial_artefacts\Release'
$out = "dist\KURZWEIL K2000-$version-windows"
foreach ($old in $out, "$out.zip", "$out-setup.exe") { if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force } }
New-Item -ItemType Directory -Force "$out\docs" | Out-Null
Copy-Item -LiteralPath "$built\Standalone\KURZWEIL K2000.exe" $out
Copy-Item -LiteralPath "$built\VST3\KURZWEIL K2000.vst3" $out -Recurse
Copy-Item -LiteralPath 'build-dist\app\k2rom_artefacts\Release\k2rom.exe' $out
Copy-Item -LiteralPath README.md, LICENSE, CHANGELOG.md, NOTICE.md, HARDWARE_ACCURACY_REPORT.md, KNOWN_LIMITATIONS.md, QA_REPORT.md, CODEX_QA_REPORT.md, STATUS.md $out
Copy-Item -LiteralPath docs\guide.md, docs\panel.png "$out\docs"
Compress-Archive -LiteralPath $out -DestinationPath "$out.zip"
Write-Host "dist: $root\$out.zip"

$nsis = Get-Command makensis -ErrorAction SilentlyContinue
if (-not $nsis -and (Test-Path "${env:ProgramFiles(x86)}\NSIS\makensis.exe")) { $nsis = "${env:ProgramFiles(x86)}\NSIS\makensis.exe" }
if ($nsis) {
    & $nsis '-V2' "-DVERSION=$version" "-DFROM=$root\$out" "-DTO=$root\$out-setup.exe" tools\installer.nsi
    if ($LASTEXITCODE) { throw 'the installer failed' }
    Write-Host "dist: $root\$out-setup.exe"
}
