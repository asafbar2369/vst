# Blockers

| No. | Blocked | Needed | From | Work meanwhile |
|---:|---|---|---|---|
| B1 | Any authentic sound | the four SR wave ROMs (814 to 817) | owner | WAV import and wave map work with test data |
| B2 | Decoding the wave ROMs | B1, and then analysis of the directory and sample coding, perhaps with the firmware (B3) | owner, then development | the CSV wave map; `ws_firmware` looks for the directory |
| B3 | Firmware-based behaviour | 920305.ic22 and 920405.ic23; an H16 core; the register maps of the sound chips, which are not published | owner; register maps: nobody known | identification, image assembly and a disassembler (`ws_firmware`) are ready |
| B4 | Factory performances | `.syx` of RAM1 to 3, ROM4 to 11 | owner | import, export and manifest are ready |
| B5 | Accuracy measurements | the recordings listed in HARDWARE_COMPARISON.md | owner | constants are in one file |
| B6 | FL Studio 25 | a person with FL Studio; the owner's computer is not to be accessed | owner | host test, pluginval, validator |

Access notes: the shared session page (claude.ai) answers 403 to automated access; its contents were reached another way (REUSE_MANIFEST.md). Not tried again.
