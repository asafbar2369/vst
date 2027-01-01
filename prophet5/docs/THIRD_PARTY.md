# Third-party parts and attribution

| Part | Use | Licence |
|---|---|---|
| [JUCE 9.0.4](https://github.com/juce-framework/JUCE) | plugin and application framework, linked | AGPL-3.0 (used under it) or commercial |
| VST3 SDK, in JUCE | linked | MIT, Steinberg |
| ASIO headers, in JUCE | linked | see `third_party/licenses/ASIO-LICENSE.txt`. ASIO is a trademark of Steinberg Media Technologies GmbH |
| [superzazu/z80](https://github.com/superzazu/z80) | CPU core, `third_party/z80` | MIT |
| [MAME](https://github.com/mamedev/mame) `prophet5.cpp` and sound devices, by m1macrophage | memory map, latches and component values followed; comparison reference. No MAME file is included | BSD-3-Clause |
| [Saira](https://github.com/Omnibus-Type/Saira), Omnibus-Type | panel lettering, cut down to the needed characters and renamed "P5 Panel" | OFL-1.1, `assets/P5Panel-OFL.txt` |
| [Uncial Antiqua](https://github.com/google/fonts/tree/main/ofl/uncialantiqua), Astigmatic | the badge | OFL-1.1, `assets/UncialAntiqua-OFL.txt` |
| [Lemus](https://github.com/lemus-dev/lemus), Pro-One | structure of the filter solution (`engine/Cem3320`), resonance gain anchor, temperature estimates | AGPL-3.0-only |

Because of JUCE and Lemus the whole program is AGPL-3.0-only: whoever receives the binaries is entitled to
this source. Licence texts are in `LICENSE`, `third_party/z80/LICENSE` and `third_party/licenses/`.

Not included and not covered: the Prophet-5 firmware and program memory. Their rights belong to their
owners. ROM files next to a private copy are the recipient's own responsibility; don't pass them on.
"Prophet" and "Sequential" are trademarks of their owner. This project is not affiliated with or endorsed by Sequential; the
name says which instrument is emulated. The badge is lettered in an open font, not a copy of the logo.
The service manual was read for this work and is not included.
