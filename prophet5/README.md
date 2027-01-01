# Prophet-5 Rev 3.0

![The window](docs/images/window.png)

A hardware emulation of the Sequential Circuits Prophet-5 Rev 3.0 (1980) as a Windows x64 VST3 and a
standalone application. The instrument's original firmware (V8.1) runs on an emulated Z80 board; it
scans the keys and knobs, recalls programs, assigns voices and tunes the oscillators. The analog
boards are modelled from the Rev 3.0 schematics.

**The firmware is not included here.** Bring your own ROM files: `docs/ROM_MANIFEST.md`.
`tools/embed_roms.py` puts them into a private build that starts without any setup.

| | |
|---|---|
| `engine/` | the instrument, without any plugin code: `Board` (Z80, memory, 8253, DAC/ADC, latches), `Analog` (voices, modulation, output), one header per chip |
| `plugin/` | VST3 and standalone wrapper, ROM loading, program memory, the panel, drawn as vectors, and a preset browser |
| `tests/` | `dsp_tests`, `firmware_tests`, `plugin_tests`, `p5render`, `spice/` |
| `assets/`, `tools/` | wood, fonts and the scripts that made them; ROM embedding |
| `docs/` | user manual, changes, accuracy and performance reports, circuit research, source audit, build guide, FL Studio test |
| `patches/` | this project's own INIT program memory |
| `installer/` | Inno Setup script |

Licence: AGPL-3.0-only (`LICENSE`); third-party parts in `docs/THIRD_PARTY.md`. This is an independent
project, not affiliated with or endorsed by Sequential. Product names are used only to say which
hardware is being emulated.
