# Runs every test on a real Windows computer and writes the logs to a folder.
# Results are PASS, FAIL or NOT RUN. A test without the ROM files is NOT RUN, never PASS.
# SPDX-License-Identifier: AGPL-3.0-only
param([string]$Setup, [string]$Tests = $PSScriptRoot, [string]$Roms = "", [string]$Out = "$PSScriptRoot\results",
      [double]$Minutes = 5, [switch]$Screenshot, [switch]$Uninstall)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path; $Tests = (Resolve-Path $Tests).Path
$results = New-Object System.Collections.ArrayList
function Note($name, $state, $detail) {
    [void]$results.Add([pscustomobject]@{ Test = $name; Result = $state; Detail = $detail })
    Write-Host ("{0,-8} {1}  {2}" -f $state, $name, $detail)
}
function Run($name, $exe, $arguments, $log) {
    $file = Join-Path $Out $log
    $s = @{ FilePath = $exe; NoNewWindow = $true; PassThru = $true; Wait = $true; RedirectStandardOutput = $file; WorkingDirectory = $Tests }
    if ($arguments) { $s.ArgumentList = $arguments }
    try { $code = (Start-Process @s).ExitCode } catch { Note $name "FAIL" $_.Exception.Message; return }
    $last = (Get-Content $file | Where-Object { $_.Trim() } | Select-Object -Last 1)
    if ($code -eq 0) { Note $name "PASS" $last } elseif ($code -eq 77) { Note $name "NOT RUN" "no ROM files" } else { Note $name "FAIL" "exit code $code, $last" }
}

# pluginval presses every button at random, RECORD too. Your stored presets and settings are set aside
# and put back at the end. If a run was cut off, the next one puts them back.
$own = "$env:APPDATA\P5 Rev 3\Programs.bin", "$env:APPDATA\P5 Rev 3.settings"
foreach ($f in $own) { if ((Test-Path $f) -and -not (Test-Path "$f.before-test")) { Move-Item $f "$f.before-test" } }
try {
$os = Get-CimInstance Win32_OperatingSystem; $cpu = (Get-CimInstance Win32_Processor | Select-Object -First 1).Name.Trim()
"$($os.Caption) $($os.Version), $cpu" | ForEach-Object { Write-Host $_; $_ } | Out-File -Encoding ascii (Join-Path $Out "system.txt")
if ($Roms) { New-Item -ItemType Directory -Force "$Tests\ROMs" | Out-Null; Copy-Item "$Roms\*" "$Tests\ROMs" -Force }

Run "Circuit models" "$Tests\dsp_tests.exe" "" "dsp.txt"
Run "Firmware, tuning, voices, programs, modulation" "$Tests\firmware_tests.exe" "`"$Tests\ROMs`"" "firmware.txt"
Run "Plugin, MIDI, state" "$Tests\plugin_tests.exe" "" "plugin.txt"
Run "Presets from the computer keyboard" "$Tests\plugin_tests.exe" "keys" "preset-keys.txt"
Run "All 40 programs" "$Tests\plugin_tests.exe" "presets" "programs.txt"
Run "Endurance, $Minutes minutes of music" "$Tests\plugin_tests.exe" "soak $Minutes" "endurance.txt"

$app = "$env:ProgramFiles\P5 Rev 3\P5 Rev 3.exe"; $vst = "$env:CommonProgramFiles\VST3\P5 Rev 3.vst3"; $dll = "$vst\Contents\x86_64-win\P5 Rev 3.vst3"
if ($Setup) {
    $p = Start-Process $Setup -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" -PassThru -Wait
    if ($p.ExitCode -eq 0 -and (Test-Path $app) -and (Test-Path $dll)) { Note "Installer" "PASS" "VST3 and application are in place" } else { Note "Installer" "FAIL" "exit code $($p.ExitCode)" }
}
$inside = $true
foreach ($f in $app, $dll) {
    if (-not (Test-Path $f)) { $inside = $false; continue }
    $b = New-Object byte[] 16; $s = [IO.File]::OpenRead($f); [void]$s.Seek(-16, "End"); [void]$s.Read($b, 0, 16); $s.Close()
    if ([Text.Encoding]::ASCII.GetString($b, 0, 12) -ne "P5R3-ROM-SET") { $inside = $false }
}
if ($inside) { Note "ROM files inside the installed programs" "PASS" "both" } else { Note "ROM files inside the installed programs" "NOT RUN" "a build without ROM files" }

$pv = Join-Path $Out "pluginval"
try {
    if (-not (Test-Path "$pv\pluginval.exe")) {
        [Net.ServicePointManager]::SecurityProtocol = "Tls12"
        Invoke-WebRequest "https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_Windows.zip" -OutFile "$pv.zip" -UseBasicParsing
        Expand-Archive "$pv.zip" $pv -Force; Remove-Item "$pv.zip"
    }
    $what = "pluginval 1.0.4, strictness 10, " + $(if ($inside) { "firmware running" } else { "without firmware" })
    Run $what "$pv\pluginval.exe" "--strictness-level 10 --validate-in-process --validate `"$vst`"" "pluginval.txt"
    Run "The installed VST3 in a host" "$Tests\vst3_host.exe" "`"$vst`"" "vst3-host.txt"
} catch { Note "pluginval, strictness 10" "NOT RUN" "could not be downloaded: $($_.Exception.Message)" }

if (Test-Path $app) {
    $settings = "$env:APPDATA\P5 Rev 3.settings"
    $a = Start-Process $app -PassThru; Start-Sleep 10
    if ($a.HasExited) { Note "Application" "FAIL" "it ended by itself" }
    else {
        if ($Screenshot) {
            Add-Type -AssemblyName System.Windows.Forms, System.Drawing
            $r = [Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = New-Object Drawing.Bitmap $r.Width, $r.Height
            [Drawing.Graphics]::FromImage($i).CopyFromScreen(0, 0, 0, 0, $i.Size); $i.Save("$Out\application.png")
        }
        [void]$a.CloseMainWindow()
        if (-not $a.WaitForExit(10000)) { Stop-Process $a; Note "Application" "FAIL" "it doesn't close" }
        else { Note "Application" "PASS" "starts, keeps running, closes"; Run "Application runs the firmware" "$Tests\plugin_tests.exe" "appstate `"$settings`"" "application.txt" }
    }
}
if ($Uninstall -and (Test-Path "$env:ProgramFiles\P5 Rev 3\unins000.exe")) {
    Start-Process "$env:ProgramFiles\P5 Rev 3\unins000.exe" -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" -Wait; Start-Sleep 3
    if ((Test-Path $app) -or (Test-Path $dll)) { Note "Uninstaller" "FAIL" "files are left" } else { Note "Uninstaller" "PASS" "both removed" }
}
} finally {
    Get-Process "P5 Rev 3" -ErrorAction SilentlyContinue | Where-Object { $a -and $_.Id -eq $a.Id } | Stop-Process
    foreach ($f in $own) {
        Remove-Item $f -ErrorAction SilentlyContinue
        if (Test-Path "$f.before-test") { Move-Item "$f.before-test" $f }
    }
    Remove-Item -Recurse -Force $pv -ErrorAction SilentlyContinue
}
$results | Format-Table -AutoSize -Wrap | Out-String -Width 200 | Out-File -Encoding ascii (Join-Path $Out "SUMMARY.txt")
if ($results | Where-Object { $_.Result -eq "FAIL" }) { exit 1 }
exit 0
