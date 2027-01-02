# ROM files

| File | Size | CRC32 | SHA-1 | Needed |
|---|---|---|---|---|
| `0.v8.1.u312` | 1024 | `6337d2ae` | `bad79f6475dc0a8bb139ea0a12258cb3e5bfa0be` | yes |
| `1.v8.1.u313` | 1024 | `1e334fd3` | `276b7abf4a13fbae0d09e869f786b3073ee82504` | yes |
| `2.v8.1.u314` | 1024 | `ffafaa95` | `9d119fb22270d45e34c1f16899453ae7469d7d20` | yes |
| `nvram.bin` | 1024 | `42f0ebe4` | `65be6b2d649cbbb0d41f62063322dff5678a6ff0` | no |

A single 3072-byte image of the three firmware parts works too. Names don't matter: files are
recognised by size, CRC32 and SHA-1, loose or inside a ZIP. An altered file is refused.

## Private build: inside the programs

`tools/embed_roms.py` checks the files against the table above and appends them to the plugin and the application.
Such a build starts by itself, needs no ROM folder, and verifies the embedded copies again at every start.

    python tools/embed_roms.py <ROM folder> "Prophet-5.vst3\Contents\x86_64-win\Prophet-5.vst3" "Prophet-5.exe"
    python tools/embed_roms.py --check <files>

**Rights.** The firmware belongs to its owners, and nothing in this project grants a right to copy it. Whoever makes a private
build is responsible for holding the rights to do so. The public repository and its builds contain no ROM data; the
build fails if any is found.

## Public build: where they are looked for

1. `ROMs` beside the application or the plugin's DLL
2. `ROMs` in the VST3 bundle's `Contents\Resources`, and `ROMs` beside the bundle
3. `C:\ProgramData\Prophet-5 Rev 3.0\ROMs` (the setup program copies a `ROMs` folder lying next to it to here)
4. `%APPDATA%\Prophet-5 Rev 3.0\ROMs`
5. `Documents\Prophet-5 Rev 3.0\ROMs`

Without the three firmware files the instrument stays silent and its window lists what is missing and every folder it searched.

## About nvram.bin

This is the battery-backed program memory: 40 programs of 24 bytes. It is **not read from an instrument**. MAME marks it as `BAD_DUMP` and says: "Handcrafted from diagrams in the
owner's manual. Won't match factory settings exactly." (Earlier versions of this document said otherwise; that was wrong.) Compared with the same manual, all switches and all but four knobs agree as far as the
drawings can be read, but the oscillators of twelve programs are one to six semitones from the pitches printed there in words. `PRESETS.md` has the list, and PATCH SHEETS the twelve
programs with the printed pitches. The data itself is used as it is, and never changed. Without this file the 40 programs are copies of the project's own INIT sound.
