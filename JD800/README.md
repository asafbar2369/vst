# Roland JD-800 • independent Windows x64 build 0.5.8

This is an experimental instrument for evaluation. Hardware equivalence, clean Windows installation and production readiness remain open. Roland has not endorsed this package.

1. Extract the whole folder to a short path. Start with Docs/Manual.pdf. Auditions.html plays all 64 factory performances. Listen-ABX.html compares the previous and current builds on eight patches. Docs/Audition.mid reproduces the phrase at 60 BPM. Play at a low monitor level first.
2. Standalone users can run Roland JD-800.exe. For a DAW, copy the whole Roland JD-800.vst3 directory into a VST3 scan location or use JD-800 Setup.exe beside the bundle. The optional copy utility targets %LOCALAPPDATA%/Programs/Common/VST3 and declines an existing destination. Close the host before changing files. Remove the copied bundle to uninstall. Keep a backup of personal presets and resources.
3. The instrument holds only the 64 factory patches, A-11 Millennium to A-88 Doo Pipes. They are read from the IC31 program ROM inside your authorized jd800.zip, beside the three matching 1 MiB wave images, and accepted only as the verified factory bank. Without the archive every slot starts as INIT. Import jd800.zip, or pick any one extracted ROM file and the rest of its folder is used. For automatic startup put jd800.zip beside the EXE or inside the installed bundle under Contents/Resources before instantiation. Alternatively import jd800.zip once. A verified archive is then kept at %APPDATA%/Independent Instruments/JD-800/jd800.zip and every later instance and version starts with it. An Internal.syx beside the archive replaces the factory bank. Delete the folder to stop. Set JD800_IGNORE_USER_PCM=1 to run checks without it. No Roland bank, raw PCM or firmware is supplied. SYX carries parameters only. User WAV and ROM data can be included in saved project state. Protect that data when sharing projects.
4. Open Presets for Read, Write, Rename, Load INIT and tuning. Use Readable view for parameter editing. The main photographic panel was preserved. Use the DAW parameter list for Multi, Special, routing, extended polyphony and the optional Analog output stage (off by default, a model of the JD-800 jack board, see Docs/Analog/JD-800-jack-board.md).
5. See QA/Results.md, QA/Audio.csv, QA/Focus.csv and Docs/JD800-vs-JD990.md before relying on this build. The WAV extension has no guaranteed hardware counterpart. Converted banks can lose data.

## Rebuild and reproduce

Use a disposable Windows x64 build environment with Visual Studio 2022 C++ tools, a Windows SDK, CMake 3.22+ on PATH and a short extract path. Run ./Build.ps1 from PowerShell or use the windows-x64 and release presets in Source/JD800. With Source/vendor/JUCE present no network fetch is required. Without it, CMake uses -DJD800_JUCE_DIR=<JUCE 9.0.5 tree> or downloads the public 9.0.5 tag. Build-x64/JD800_artefacts/Release contains Standalone and VST3. JDSetup is under Build-x64/Release. The optional private compile-time archive flag also requires an authorized Source/JD800/Factory/Internal.syx and a file named PCM.zip. Keep this flag empty for a public build.

Run the following from a scratch copy of the extracted package. QA overwrites reports and auditions. Supply local paths to authorized inputs and external testing tools. QA copies private assets into Build-x64/Test. Do not distribute that folder. Python 3 with numpy and soundfile is needed for audio analysis. The blind comparison generator additionally needs the 0.5.2 Auditions folder as input. Eight lossless comparison clips are included.

    python Tools/qa.py Build-x64 PCM.zip Internal.syx pluginval.exe validator.exe
    python Tools/isolated_val.py C:/qa/pluginval.exe
    python Tools/stress.py Build-x64
    python Tools/analyze.py C:/qa/reference_mp3
    python Tools/fx.py Internal.syx

The reference directory is optional. Its files use names 11.mp3 through 88.mp3 from SynthMania. Analysis without references produces the instrument columns only. Full pluginval needs permission to create a private desktop. Its log is separate from the headless pass. QA uses the shipped bundle. To test a rebuild, substitute the newly built bundle first. Verify the original package with python Tools/verify.py before changing any files.

See Dependencies.md and Licenses for source terms and provenance. Full third-party source notices are preserved alongside the source. No guarantee is made regarding rights to redistribute Roland branding, photographic artwork, user resources or recordings.

## Private factory workflow

To split a licensed full internal patch bank into individual temporary-patch SYX files, run the following with Python 3. The target must be a new directory.

    python Tools/factory.py Internal.syx MyFactory

Import a single resulting file at the desired slot after loading your wave archive. Back up edits first. Each file targets temporary memory and keeps the original device ID. The utility verifies the 24,576 patch bytes. It skips system data. It never transmits MIDI.

## Extended diagnostics

LongNotes contains 24-second C4 examples for 11, 13, 15, 37, 38, 51 and 61. See QA/Holds.csv for the entire bank. After qa.py has populated the isolated test bundle, run in PowerShell 7.4+ with absolute paths.

    $check = "$pwd/Build-x64/JDCheck_artefacts/Release/JDCheck.exe"
    $vst = "$pwd/Build-x64/Test/Roland JD-800.vst3"
    & $check $vst check-splits "$pwd/MyFactory"
    & $check $vst yes holds "$pwd/LongNotes" > holds.txt
    python Tools/holds.py holds.txt
    python Tools/long_spectra.py
    python Tools/listen.py C:/qa/0.5.2/Auditions

Listen-ABX compares software versions. In several slots both versions sound virtually identical. Reference recordings use different performances. Auditions.html links to both YouTube chapters per patch. No YouTube audio is included.

Run python Tools/pcm_review.py PCM.zip with a verified matching archive to regenerate QA/PCM-C4.csv and QA/PCM-Zones.csv. These files cover all 669 regions before transposition.
