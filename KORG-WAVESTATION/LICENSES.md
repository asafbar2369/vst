# Licences

This program: GNU Affero General Public License v3 (`LICENSE`, `AGPL-3.0.txt`). Source: folder `KORG-WAVESTATION` of <https://github.com/asafbar2369/vst>.

| Component | Use | Licence |
|---|---|---|
| JUCE 9.0.4, Raw Material Software Limited | plug-in framework, linked | AGPLv3 (chosen from its dual licence) |
| Steinberg VST 3 SDK, as it comes with JUCE. Copyright (c) 2025 Steinberg Media Technologies GmbH | plug-in interface, linked | MIT |
| Archivo Narrow SemiBold, The Archivo Project Authors | panel lettering, embedded | SIL Open Font License 1.1 (`SOURCE/plugin/fonts/OFL.txt`) |
| Edisyn, Sean Luke | names, ranges and positions of parameters in the SysEx data, turned into `Generated.cpp` | Apache 2.0 |
| K2000 project in this repository | build workflow and plug-in host test, adapted | AGPLv3 |
| Lemus, MDE effects chip model, lemus-dev | changed copy in `SOURCE/third_party/lemus`, in the plug-in | AGPLv3 |
| MAME `korgws.cpp` | file names, sizes and checksums of the ROMs (facts, no code) | BSD-3-Clause |
| MAME H16 disassembler, copyright AJR | development tool `ws_firmware` only, not in the plug-in | BSD-3-Clause (`SOURCE/third_party/mame/LICENSE.txt`) |

Read for reference only, no code taken: the rest of Lemus (see LEMUS_ARCHITECTURE_ANALYSIS.md), JADE (GPLv3, its README). Used for tests only: pluginval (GPLv3), Steinberg's validator. The installer is made with Inno Setup.

The substitute waves and demonstration performances are this project's own work, under the licence of the program.

VST is a registered trademark of Steinberg Media Technologies GmbH. KORG and WAVESTATION are trademarks of KORG Inc., used to say what is emulated.
A public product under these names may need KORG's permission, whatever the licence of the code says.

No KORG firmware, sample, sound program, picture or manual is in the source or in a release.

## MIT licence of the VST 3 SDK

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions: The above
copyright notice and this permission notice shall be included in all copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS",
WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
