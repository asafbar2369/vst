# Notice

KURZWEIL K2000 (this program) is an **unofficial emulator** of the Kurzweil K2000. It is not made by, affiliated with or endorsed by
Kurzweil Music Systems, Young Chang, HDC, DigiTech or Harman. Their names and marks belong to them and are used only to say what is
emulated. Whoever passes the program on to the public should know that using a maker's mark as a product's name can need the maker's
permission, whatever the licence of the code says.

## Licence

GNU Affero General Public License, version 3 ([LICENSE](LICENSE)). You may use, change and pass on this program under its terms.
Whoever gets the program must be able to get its complete source: it is the folder `kurzweil-k2000` of
<https://github.com/asafbar2369/vst>, with the scripts that build it. There is no warranty.

## Based on

- **K2000 Reborn 1.3.0**, Copyright (C) 2026 Anthony C. Bartman, AGPLv3,
  <https://github.com/rommix0/kurzweil-k2000-reborn>. The emulation of the machine is that one, corrected and extended here. What was
  changed is in [CHANGELOG.md](CHANGELOG.md) from 1.4.0 on, with dates in the history of the repository.
- **K2VAST** by leonardolopezchavira, AGPLv3, <https://github.com/leonardolopezchavira/k2vast>. The code in `src/objects/` for the
  K2000's programs, keymaps, samples, effects, files and SysEx is from its folder `core`. So are the corrections of the sample chip and
  the measurements of a real K2000 that came in with K2000 Reborn 1.3.0.
- **KurzFiler**, GPLv3 or later, Copyright (C) Marc Halbrügge, with work by Sven Thoennissen. K2VAST's object code is a port of it.
  Section 13 of the GPLv3 and of the AGPLv3 allows the two to be combined.
- **JUCE 8.0.16**, Copyright (c) Raw Material Software Limited, used under the AGPLv3, <https://juce.com>.
- **Steinberg VST 3 SDK**, as it comes with JUCE, and **Steinberg ASIO SDK** (its GPLv3 option), in the Windows app only.
  VST is a registered trademark and ASIO a trademark of Steinberg Media Technologies GmbH.
- **Barlow** and **Barlow Condensed**, **Sofia Sans Condensed** and **Semi Condensed**, **Encode Sans Condensed**, **Fira Sans Condensed**, **Arimo**:
  the SIL Open Font License 1.1, with the copyright lines in `app/resources/fonts/README.txt`.
- **The panel's artwork** (`app/resources/art`) is made from the design picture that the owner of this project supplied, enlarged with ESRGAN (the
  models of UpscalerJS, MIT) by the scripts in `tools/gui`.

Used for checking only, and not part of the program: the 68000 vectors of <https://github.com/SingleStepTests/m68000>, made with MAME.

## ROMs

No ROM of Kurzweil, DigiTech or Toshiba is in this repository, in any release or in the installer, and no permission to pass them on is
known. The installer copies the ROM files that its user has to that computer, and nowhere else. Use dumps of chips that you own.
