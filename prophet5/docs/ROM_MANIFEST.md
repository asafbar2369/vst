# ROM files

| File | Size | CRC32 | SHA-1 | Needed |
|---|---|---|---|---|
| `0.v8.1.u312` | 1024 | `6337d2ae` | `bad79f6475dc0a8bb139ea0a12258cb3e5bfa0be` | yes |
| `1.v8.1.u313` | 1024 | `1e334fd3` | `276b7abf4a13fbae0d09e869f786b3073ee82504` | yes |
| `2.v8.1.u314` | 1024 | `ffafaa95` | `9d119fb22270d45e34c1f16899453ae7469d7d20` | yes |
| `nvram.bin` | 1024 | `42f0ebe4` | `65be6b2d649cbbb0d41f62063322dff5678a6ff0` | no |

A single 3072-byte image of the three firmware parts works too. Names don't matter: files are
recognised by size, CRC32 and SHA-1, loose or inside a ZIP. An altered file is refused.

## Where they are looked for

1. `ROMs` beside the application or the plugin's DLL
2. `ROMs` in the VST3 bundle's `Contents\Resources`, and `ROMs` beside the bundle
3. `C:\ProgramData\P5 Rev 3\ROMs` (the installer puts them here)
4. `%APPDATA%\P5 Rev 3\ROMs`
5. `Documents\P5 Rev 3\ROMs`

If a `ROMs` folder lies next to the setup program, the installer copies its files to (3) and nothing
else has to be done. Without the three firmware files the instrument stays silent and its window lists
what is missing and every folder it searched.

## About nvram.bin

This is the battery-backed program memory: 40 programs of 24 bytes. MAME marks its dump as `BAD_DUMP`,
because it was read from a used instrument and cannot be proved to be the factory set. All 40 programs
are structurally sound and play, but **nothing here establishes that they are the original factory
presets**. Without this file the 40 programs are copies of the project's own INIT sound.
