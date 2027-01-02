# FL Studio 25: test list

Not run by the developer. Please go through it and note the result of each step.

1. Run the installer. In FL Studio: Options > Manage plugins > Find installed plugins. `Prophet-5` appears
   under VST3 generators. Open a project made with 1.3.0: as before. Open one made with 1.2.0: same presets, now in tune with a piano. Click *PITCH: CORRECTED*: it sounds as it did in 1.2.0.
2. Add it to a channel. The display shows 11 and a key sounds at once. Play C5 in 1-1, 2-3 and a VINTAGE preset beside FL Keys: the same C.
3. Press A-440 and play the A above middle C on a saw program: no beating beyond slow drift.
4. Play six keys: the first stops, the other five sound.
5. Draw notes in the piano roll with pitch bend and modulation; both wheels move.
6. Automate Filter Cutoff (right-click > Create automation clip) and play.
7. Change the preset several times, also by program change and by an automation clip on the program: the knobs jump to each sound, and no automation is written. Press INIT: the knobs show the plain sound.
   Turn some knobs, save the project, close FL Studio, open it again: same program, same sound, same knob positions.
8. Click into the plugin window. Down, Down, Right select preset 2-3 (amber) and the sound stays; Enter loads it (red).
   Press the space bar: FL Studio starts or stops. Hold a key on your MIDI keyboard while you use the arrows: the note goes on.
9. Click into the playlist. The arrows now do nothing in the plugin.
10. Add three more instances; play all. Note the CPU meter with one and with four instances, window open and closed.
11. Change the sample rate to 44.1, 96 and 192 kHz and the buffer to 64 and 2048: pitch stays the same.
12. Resize the window at its lower right corner and with the size at the top right; Shift and the mouse wheel turn knobs finely.
13. Render to WAV twice. Level and pitch agree. The files are not identical bit for bit, because the
    oscillators run free.
14. Open MENU, every submenu, and the browser; close and reopen the window ten times while the song plays.
15. Two instances: SAVE AS in both, one after the other. Both presets are in USER after reopening the browser. Then RECORD a program in each, 5-1 and 5-2: a third, new instance has both.
    In the browser, PATCH SHEETS 2-8 S: one key sounds a fifth.
16. Bypass, mute, clone and delete the channel.

If something fails, note the step, the buffer size and the sample rate.
