# Hardware facts used here

Sources and confidence: `RESEARCH/WEB_SOURCES.md`. ROM data: MAME `korgws.cpp`, a driver that MAME marks as not working.

| Item | Value | Confidence |
|---|---|---|
| Main processor | Hitachi HD641016 (H16), 20 MHz | service notes, MAME |
| Tone generator TG88 | Fujitsu MB87726 | service notes |
| Filter, envelopes, voice mixing DF88 | Fujitsu MB87727 | service notes |
| Effects MDE | Fujitsu MB87405 | service notes |
| D/A converter | PCM54HP | service notes |
| Panel processor | Mitsubishi M37450M4; its mask ROM has no verified dump | MAME |
| Master clock of the sound chips | 32 MHz | service notes |
| Sample rate | 31.25 kHz (32 MHz / 1024) inferred; 32 kHz also quoted | open |
| Voices | 32 | high |
| Display of the original, EX and A/D | 240 x 64 dots | high |
| Display of the SR | 2 x 16 characters | high |
| Effects | 47 programs on the original, 55 on the others | high |

## From MAME (`korgws.cpp`, `hd641016.cpp`, commit 7a9fbaed)

| Item | EX, A/D | SR |
|---|---|---|
| Crystal of the main processor | 20 MHz; the instruction clock is half of it | same |
| Reset vectors at 000000: stack pointer, then start address, 32 bits each | first 8 bytes of the system ROM | same |
| System ROM | C00000 to C3FFFF | C00000 to C7FFFF |
| Layout of the system ROM | two chips, 8 bits each: first chip even, second odd addresses, big-endian | same |
| Panel processor | M37450M4-233FP, 10 MHz | same |
| Wave ROMs | EX expansion: ws3p7, ws3p8 one after the other, then ws3p9 and ws4p0 interleaved | 814 to 817 one after the other, 4 MB |

The H16 itself has 24 address bits, a 16-bit bus, 1 KB of fast RAM on the chip that also holds the register banks, two serial ports, two timers and four
DMA channels. **MAME executes nothing on it**: its processor is a stub that reads the vectors and stops. MAME also has no map of the RAM, the display or the
sound chips, no sound, and no wave data for the A/D or for the EX's basic set. A complete, tested H16 disassembler does exist there and is used here by the
development tool `ws_firmware`.

## Not documented anywhere

The register interfaces of TG88, DF88 and MDE, the coding of the PCM and the directory of the waves are not documented.
