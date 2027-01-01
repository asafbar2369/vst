# FL Studio 25: test list

Not run by the developer. Please go through it and note the result of each step.

1. Run the installer. In FL Studio: Options > Manage plugins > Find installed plugins. `P5 Rev 3` appears
   under VST3 generators.
2. Add it to a channel. The display shows 11 and a key sounds at once.
3. Press A-440 and play the A above middle C on a saw program: no beating beyond slow drift.
4. Play six keys: the first stops, the other five sound.
5. Draw notes in the piano roll with pitch bend and modulation; both wheels move.
6. Automate Filter Cutoff (right-click > Create automation clip) and play.
7. Change program, turn some knobs, save the project, close FL Studio, open it again: same program, same sound.
8. Add three more instances; play all. Watch the CPU meter.
9. Change the sample rate to 44.1, 96 and 192 kHz and the buffer to 64 and 2048: pitch stays the same.
10. Render to WAV twice. Level and pitch agree. The files are not identical bit for bit, because the
    oscillators run free.
11. Bypass, mute, clone and delete the channel.

If something fails, note the step, the buffer size and the sample rate.
