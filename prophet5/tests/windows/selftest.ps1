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
    $s = @{ FilePath = $exe; NoNewWindow = $true; PassThru = $true; RedirectStandardOutput = $file; WorkingDirectory = $Tests }
    if ($arguments) { $s.ArgumentList = $arguments }
    # A program that hangs fails; it doesn't stop the rest.
    try {
        $p = Start-Process @s; $null = $p.Handle
        if (-not $p.WaitForExit((40 + $Minutes) * 60000)) { Stop-Process $p -Force; Note $name "FAIL" "it hangs, and was ended"; return }
        $p.WaitForExit(); $code = $p.ExitCode
    } catch { Note $name "FAIL" $_.Exception.Message; return }
    $last = (Get-Content $file | Where-Object { $_.Trim() } | Select-Object -Last 1)
    if ($code -eq 0) { Note $name "PASS" $last } elseif ($code -eq 77) { Note $name "NOT RUN" "no ROM files" } else { Note $name "FAIL" "exit code $code, $last" }
}

# pluginval presses every button at random, RECORD too. So every program started here keeps its data in
# a folder made for this run (P5_DATA_DIR), and your own files are only read, to show that they stay
# as they are.
$data = Join-Path ([IO.Path]::GetTempPath()) "Prophet-5-selftest-$PID"
New-Item -ItemType Directory -Force $data | Out-Null
$env:P5_DATA_DIR = $data
function Own() { Get-ChildItem "$env:APPDATA\Prophet-5 Rev 3.0", "$env:APPDATA\P5 Rev 3", "$env:APPDATA\P5 Rev 3.settings" -Recurse -File -ErrorAction SilentlyContinue | ForEach-Object { "$($_.FullName) $((Get-FileHash $_.FullName).Hash) $($_.LastWriteTimeUtc.Ticks)" } }
$before = @(Own)
try {
$os = Get-CimInstance Win32_OperatingSystem; $cpu = (Get-CimInstance Win32_Processor | Select-Object -First 1).Name.Trim()
"$($os.Caption) $($os.Version), $cpu" | ForEach-Object { Write-Host $_; $_ } | Out-File -Encoding ascii (Join-Path $Out "system.txt")
if ($Roms) { New-Item -ItemType Directory -Force "$Tests\ROMs" | Out-Null; Copy-Item "$Roms\*" "$Tests\ROMs" -Force }

Run "Circuit models" "$Tests\dsp_tests.exe" "" "dsp.txt"
Run "Firmware, tuning, voices, programs, modulation" "$Tests\firmware_tests.exe" "`"$Tests\ROMs`"" "firmware.txt"
Run "Plugin, MIDI, state" "$Tests\plugin_tests.exe" "" "plugin.txt"
Run "Presets from the computer keyboard" "$Tests\plugin_tests.exe" "keys" "preset-keys.txt"
Run "Window: lettering, controls, lights" "$Tests\plugin_tests.exe" "gui" "window.txt"
Run "Audio thread and cost of the window" "$Tests\plugin_tests.exe" "cost" "cost.txt"
Run "Processor load" "$Tests\bench.exe" "2" "processor-load.txt"
Run "All 153 presets: 40 factory, 100 vintage, INIT, 12 patch sheets" "$Tests\plugin_tests.exe" "presets" "presets.txt"
Run "Preset library: search, sorting, favorites, playlists" "$Tests\plugin_tests.exe" "library" "library.txt"
Run "Import and export of presets and banks" "$Tests\plugin_tests.exe" "import" "import-export.txt"
Run "Several programs saving presets at once, and interrupted" "$Tests\plugin_tests.exe" "concurrent" "concurrent-saving.txt"
Run "RECORD from several instances, interrupted, with a failing disk" "$Tests\plugin_tests.exe" "programs" "recorded-programs.txt"
Run "Knobs and lights show what plays, for every sound" "$Tests\plugin_tests.exe" "sync" "knobs-and-lights.txt"
Run "Saving, INIT, tuning modes, projects" "$Tests\plugin_tests.exe" "saving" "saving.txt"
Run "Own programs in corrected pitch" "$Tests\plugin_tests.exe" "slots" "own-programs.txt"
Run "Toolbars, menus, browser" "$Tests\plugin_tests.exe" "window" "browser.txt"
Run "Window opened and closed while it plays, instances ended, with a failing display call too" "$Tests\plugin_tests.exe" "closing" "opening-and-closing.txt"
Run "Endurance, $Minutes minutes of music" "$Tests\plugin_tests.exe" "soak $Minutes" "endurance.txt"

$app = "$env:ProgramFiles\Prophet-5 Rev 3.0\Prophet-5.exe"; $vst = "$env:CommonProgramFiles\VST3\Prophet-5.vst3"; $dll = "$vst\Contents\x86_64-win\Prophet-5.vst3"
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
    Run "Its window opened, resized and closed 40 times in a host" "$Tests\vst3_host.exe" "`"$vst`" windows" "vst3-window.txt"
    Run "The same with a failing display call" "$Tests\vst3_host.exe" "`"$vst`" windows fault" "vst3-window-fault.txt"
} catch { Note "pluginval, strictness 10" "NOT RUN" "could not be downloaded: $($_.Exception.Message)" }

if (Test-Path $app) {
    $settings = "$data\Standalone.settings"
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
        else {
            $ended = 0; $slowest = 0
            foreach ($i in 1..8) {
                $b = Start-Process $app -PassThru; $null = $b.Handle; Start-Sleep 4; if ($b.HasExited) { break }
                $t = [Diagnostics.Stopwatch]::StartNew(); [void]$b.CloseMainWindow(); if (-not $b.WaitForExit(10000)) { Stop-Process $b -Force; break }
                $ended++; $slowest = [Math]::Max($slowest, $t.ElapsedMilliseconds)
            }
            Note "Application" $(if ($ended -eq 8) { "PASS" } else { "FAIL" }) "starts, keeps running, closes; then $ended of 8 times more, ended after at most $slowest ms"; Run "Application runs the firmware" "$Tests\plugin_tests.exe" "appstate `"$settings`"" "application.txt" }
    }
}
if ($Uninstall -and (Test-Path "$env:ProgramFiles\Prophet-5 Rev 3.0\unins000.exe")) {
    Start-Process "$env:ProgramFiles\Prophet-5 Rev 3.0\unins000.exe" -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" -Wait; Start-Sleep 3
    if ((Test-Path $app) -or (Test-Path $dll)) { Note "Uninstaller" "FAIL" "files are left" } else { Note "Uninstaller" "PASS" "both removed" }
}
} finally {
    Get-Process "Prophet-5" -ErrorAction SilentlyContinue | Where-Object { $a -and $_.Id -eq $a.Id } | Stop-Process
    Remove-Item -Recurse -Force $pv, $data -ErrorAction SilentlyContinue
    Remove-Item Env:P5_DATA_DIR
    $after = @(Own)
    if (($before -join "`n") -ceq ($after -join "`n")) { Note "Your own programs and settings" "PASS" "$($before.Count) files, none changed, none added" } else { Note "Your own programs and settings" "FAIL" "something in $env:APPDATA changed" }
}
$results | Format-Table -AutoSize -Wrap | Out-String -Width 200 | Out-File -Encoding ascii (Join-Path $Out "SUMMARY.txt")
if ($results | Where-Object { $_.Result -eq "FAIL" }) { exit 1 }
exit 0
