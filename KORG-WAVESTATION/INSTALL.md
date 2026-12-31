# Install (Windows 10/11, 64-bit)

1. Unzip `KORG-WAVESTATION-Windows-x64.zip`.
2. Copy the folder `KORG WAVESTATION.vst3` to `C:\Program Files\Common Files\VST3\`. Copy the whole folder, not only the file inside it.
3. In FL Studio: *Options > Manage plugins > Find installed plugins*. Then add **KORG WAVESTATION** as an instrument.

The file is not code-signed, so Windows may show a warning. You can check it against `SHA256SUMS.txt`.
No other runtime is needed. FL Studio itself has not been used to test this plug-in; see QA_REPORT.md.

## Load your own sounds

The plug-in is silent until it has waves. Two ways:

- **Automatic:** put your files in `Documents\KORG WAVESTATION\` and open the plug-in again:
  `ROMS\` (ROM files and `wavemap.csv`), `WAVES\` (numbered WAV files), `SYSEX\` (`.syx`, `.zip`).
- **By hand:** the gear at the top right has *Import SysEx*, *ROM folder*, *Wave map* and *WAV folder*. LOAD in the top bar also imports SysEx.

[ROM_REQUIREMENTS.md](ROM_REQUIREMENTS.md) lists the files. A project stores the bank data and the *paths* of your wave files, never the samples.

## Choose a performance (no ENTER needed)

| Action | Result |
|---|---|
| ◄ ► in the top bar, INC / DEC, the dial | previous / next at once |
| Arrow Up / Down on the computer keyboard | previous / next at once, on every page |
| Page Up / Page Down | previous / next bank |
| Mouse wheel over the name in the top bar | previous / next |
| Digits on the panel or the **number pad** | 5 to 9 select at once; 0 to 4 wait for a second digit, 1.2 s at most; ENTER confirms sooner |
| Click on the name, or BANK | list |
| MIDI Program Change (Bank Select CC 32 picks a pair of banks), or the *Performance* parameter | host control and automation |

The computer keyboard works after a click on the panel. Letters and the main number row stay with the DAW, except while you type a name.

## Panel

- Pages for editing open in a large display over the keys. Double-click the LCD to switch it at any time.
- Click a value in the LCD, then turn the dial, use the mouse wheel or type a number.
- JUMP/MARK: a click jumps to a marked page, a double-click marks the current one.
- Double-click the joystick to centre it. Drag the corner to resize, or choose a width behind the gear.

## Remove

Delete `KORG WAVESTATION.vst3` from the VST3 folder. Your files in *Documents* are not touched.
