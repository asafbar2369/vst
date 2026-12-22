from pathlib import Path
from reportlab.pdfgen import canvas
from reportlab.lib.colors import HexColor
from reportlab.lib.utils import simpleSplit
from reportlab.lib.pagesizes import A4
import csv
D=Path(__file__).resolve().parents[1]
P=D/'Docs'
c=canvas.Canvas(str(P/'Manual.pdf'),pagesize=A4)
c.setTitle('JD-800 | Instrument guide and validation record')
c.setAuthor('Independent Instruments')
W,H=A4
ink='#182837'; accent='#af4526'; grey='#405b69';paper='#f5f6f2'
n=0
def rect(x,y,w,h,col):
 c.setFillColor(HexColor(col));c.rect(x,y,w,h,fill=1,stroke=0)
def txt(x,y,s,size=10,col=ink,b=False):
 font='Helvetica-Bold' if b else 'Helvetica'
 assert x+c.stringWidth(s,font,size)<W-25,(s,n)
 c.setFillColor(HexColor(col));c.setFont(font,size);c.drawString(x,y,s)
def page(section,title):
 global y,n
 if n:
    assert y>36,(n,y)
    c.showPage()
 n+=1;c.bookmarkPage(str(n));c.addOutlineEntry(title,str(n))
 rect(0,H-7,W,7,accent);txt(40,798,'JD-800    /    '+section.upper(),10,accent,True)
 txt(465,798,'WINDOWS   0.5.3',9,grey,True)
 txt(40,745,title,26,ink,True)
 rect(40,48,515,1,'#bdc9ce')
 txt(40,29,'INDEPENDENT INSTRUMENTS     /     RESEARCH EDITION',8,grey,True)
 txt(514,29,'%02d'%n,9,ink,True);y=710
def h(t):
 global y
 txt(40,y,t,14,accent,True);y-=22
def para(s):
 global y
 for line in simpleSplit(s,'Helvetica',11,505):
    txt(40,y,line,11);y-=15
 y-=12
def table(rows,widths,sz=10,step=24):
 global y
 for j,row in enumerate(rows):
    rect(40,y-step+5,515,step,ink if not j else (paper if j%2 else '#e7edf0'))
    x=40
    for a,w in zip(row,widths):
        s=str(a);font='Helvetica-Bold' if not j else 'Helvetica'
        assert c.stringWidth(s,font,sz)<w-8,(s,w,n)
        txt(x+6,y-step+13,s,sz,'#ffffff' if not j else ink,not j);x+=w
    y-=step
 y-=17
def panel(file):
 global y
 c.drawImage(str(P/file),40,y-230,width=515,height=230,preserveAspectRatio=True,mask='auto')
 y-=254
page('Instrument guide','JD-800   /   Windows x64')
panel('Panel.png')
h('Start with the sound source')
para('Open the standalone instrument or insert the VST3 on a MIDI track. A new instance starts with the 64 factory patches at Millennium A-11 when your wave archive is present, and with INIT in every slot without it. Choose Presets and Load INIT for a neutral starting point. Use the on-screen keys to check the output at low level.')
para('For the factory bank, import an authorized PCM archive, then the original patch bank. A patch dump contains settings. The samples are a separate resource. The package includes 64 rendered demonstrations, with no factory bank, firmware or ROM images.')
table([['Section','Pages'],['Installation, editing and sound design','02 - 04'],['Synthesis, effects, MIDI and multi-part operation','05 - 07'],['Files, sessions and troubleshooting','08'],['Factory index and priority listening','09 - 11'],['Rack comparison, QA, source and licenses','12 - 15']],[425,90])
para('Independent reconstruction for evaluation. Hardware equivalence and production readiness remain open. Roland has not endorsed this release.')
page('Setup','Installation and first playback')
h('01   Extract the complete archive')
para('Choose a short writable path such as C:/JD800. Keep the VST3 directory intact. If Python is available, run python Tools/verify.py from the extracted folder to check all file hashes before making changes. Build tools are only needed to recompile.')
h('02   Choose the host')
para('Standalone. Launch Roland JD-800.exe. Use the JUCE audio settings to select an output device and enable the desired MIDI input. Start at 48 kHz and 256 frames. Reduce your monitor level before playing. The executable was built and its imports checked. Physical audio and MIDI were unavailable in the test environment.')
para('VST3. Copy the full Roland JD-800.vst3 directory into a scan location, or run JD-800 Setup.exe beside it. The copy utility targets %LOCALAPPDATA%/Programs/Common/VST3 and refuses to replace an existing bundle. Keep one version per scan path. Rescan instruments and select the stereo output. In FL Studio, use Plugin Manager to scan the installed location. FL Studio 25 compatibility remains unverified.')
h('03   Load the international factory sounds')
para('Use Import to open jd800.zip containing the matching IC25, IC26 and IC1 wave images and the IC31 program ROM. Each wave image is 1 MiB and checked by SHA-256. The 64 factory patches are read from IC31 and accepted only as the verified factory bank. Picking any one extracted ROM file uses the rest of its folder. Confirm Millennium at A-11 and Doo Pipes at A-88. Load only data you are entitled to use.')
para('Automatic discovery looks beside the executable, or inside the VST3 bundle under Contents/Resources. Put jd800.zip there before creating an instance. An imported archive is also kept under %APPDATA%/Independent Instruments/JD-800. An Internal.syx beside the archive replaces the factory bank. Projects keep their saved bank. Slots still holding a preset of the retired 0.5.5 library recall as factory patches.')
h('04   Remove or update')
para('Close the host. Back up your presets, patches and private resources. Move the installed bundle aside before updating. Remove that bundle and any portable copies to uninstall. The setup utility has no automatic uninstaller. It was not run on a personal system.')
page('Editor','Front panel and readable view')
panel('Readable.png')
h('Find the control')
para('Drag the bottom corner to resize between 816 x 364 and 1632 x 728. The photograph retains its original proportions. Click the LCD or Presets to open the bank. The upper numbered row selects the bank and the lower row selects the slot. Use the value arrows for adjacent slots.')
para('Readable view displays the selected patch, Tone, parameter group and numeric controls. Use the section menus for LFO, waveform, pitch envelope, filter, amplifier and effects. The same parameters are exposed to a VST3 host. Photographic legends alone do not guarantee a working hotspot.')
h('Layer and Active')
para('Layer toggles sounding Tones. Active chooses editing targets. In Active, select one Tone or Shift-click to add others. The focused target stays lit and additional selected targets blink. Drag a shared fader to apply the setting to the selection. The four Palette sliders address the last selected Tone parameter independently for A through D.')
para('Ctrl-click a Tone button to copy the current Tone into that destination. Alt-click initializes the destination. Shift-click a Tone selector to toggle its layer. Drag the bender horizontally for pitch and vertically for modulation. The lower Mod Wheel slider is also automatable.')
page('Library','Design and save a patch')
h('Create a playable starting point')
para('Back up your current bank. Open Presets, choose Load INIT and play A4. The neutral template starts with one Tone active and four initialized records. With the internal ROM it uses Syn Sine. Without the ROM it uses a generated sine. Double-click Master tune to return to zero cents. The range is -100 to +100 cents in one-cent steps.')
h('Build a two-layer pad')
para('Choose a sustained source for Tone A. Set the amplifier attack to a medium time and increase its final release time. Set the filter to low-pass and lower cutoff. Increase filter envelope depth gradually. Copy A into B, enable both layers and detune B slightly. For a slower movement, start with a triangle LFO and low filter modulation.')
para('Use the Palette to balance the two Tone levels. Choose a light chorus, then set the effect balance while listening to the attack. Verify the velocity response at low and high playing strengths. Hold Compare and play a new note to hear the stored patch. Release Compare to return to the edit.')
h('Bank operations')
table([['Action','Result'],['Select a row','Choose a destination without replacing the sounding patch.'],['Read','Load the selected patch.'],['Write','Copy the sounding patch into the selected bank slot.'],['Rename','Change the selected slot name. Use up to 16 ASCII characters.'],['Save as new preset','Save a named SYX to the personal library and recall it.'],['Restore factory slot','Restore the slot from the bank present at startup.'],['Ctrl / Shift + Presets','Toggle a favorite / jump to the next favorite.']],[142,373],9.5,25)
para('Personal patches live in the JD-800/Presets folder under the JUCE user application data directory. Export a complete bank to preserve all slots. A SYX file alone cannot store a user WAV or ROM.')
page('Sound engine','From waveform to output')
h('Signal flow')
table([['Stage','Implemented behavior'],['Source','Zone, root, key bounds, playback direction and loop correction.'],['Pitch','Coarse and fine tune, tracking, random, glide, envelope and LFO.'],['TVF','High-pass, band-pass or low-pass, resonance and modulation.'],['TVA','Level, bias, velocity, pressure, LFO and amplifier envelope.'],['Mix','Pan, patch level, EQ, effects, output filtering and protection.']],[90,425],10)
h('A patch contains four independent Tones')
para('Each enabled Tone consumes one voice per played key when its source and range are available. The default pool holds 24 Tone voices. Four layers can therefore consume the pool with six notes. Allocation prefers idle slots, then released voices and older voices. The 48-voice option is an extension. The exact hardware stealing priority remains unverified.')
para('The internal loader decodes 108 names and 669 zones. The EP adapter reads compressed samples and applies chip interpolation. Large transpositions use a band-limited alternate path. A 12 ms smooth transition covers outgoing programs. User samples can receive local seam smoothing. One-shot data bypasses that seam treatment.')
h('Time and modulation')
para('Each Tone has separate pitch, filter and amplifier stages. Pitch moves from its initial level through the attack target toward neutral and a release target. Filter and amplifier envelopes use four time segments with a sustain stage. Velocity and key tracking affect time and depth. Two LFOs offer triangle, saw, square, stepped random and continuous random, with rate, delay, fade, offset and triggering.')
para('Control updates occur at 16-sample intervals with interpolation. The EP and TVF code is adapted from related hardware research. Envelope timing, level, resonance, pressure, modulation depths and extreme pitch behavior are models. Bias models a seven-key fade at -10. Pitch Random values 1 to 19 now give estimated sub-cent offsets per strike.')
page('Effects','Single mode and MIDI')
h('Two ordered effect groups')
para('EQ precedes Group A. Group A places distortion, phaser, Spectrum and enhancer in one of 24 orders. The four switches enable positions in the selected order. Spectrum has six bands and a bandwidth setting. Group B orders chorus, three-tap delay and reverb in six ways. Its first active effect takes a mono input. Later effects receive the summed returns. At 100 percent wet there is no dry signal.')
para('The chorus uses a modulated stereo delay. Delay has center, left and right taps with feedback. Reverb combines pre-delay, early return and a diffusion model. Its loop low-pass sits at the HF Damp frequency. The phaser has eight stages. Its first notch is at the Manual frequency. Depth and resonance follow the firmware curves. The EQ provides low and high shelving with a parametric mid band. Other parts are approximations. See QA/Effects.csv for modeled values.')
h('MIDI receive')
table([['Message','Behavior'],['Note On / Off','Keys 0 to 127, velocity and overlapping note handling.'],['Bend','14-bit wheel. Center 8192. INIT uses two semitones each way.'],['CC1 / pressure','Modulation and channel pressure per Tone assignment.'],['CC7 / CC11','Channel volume and expression.'],['CC10','Equal-power stereo pan.'],['CC64','Hold pedal. Values 64 and higher sustain eligible Tones.'],['CC120 / 121 / 123','All Sound Off / Reset Controllers / All Notes Off.'],['Program Change','Zero-based 0 to 63. A-11 is 0 and A-88 is 63.'],['SysEx','JD-800 temporary and patch memory. See page 08.']],[133,382],9.5,25)
para('Single mode accepts all sixteen MIDI channels. Enable Solo for monophonic playing. Legato can reuse held Tones. Portamento time and mode control pitch transitions. MIDI bend and panel bend combine within the allowed range. The host must forward MIDI and SysEx for live transfer.')
page('Performance','Multi mode and Special Part')
h('Use the host parameter list')
para('Enable Multi mode. Five regular Parts default to channels 1 to 5. Special defaults to channel 10. Channel zero disables a Part. Assign distinct channels because the first matching Part receives an event. Select a program from 0 to 63, then adjust level, pan, lower and upper key limits, output route and send amount.')
table([['Route','Destination'],['0','Dry stereo mix.'],['1','Mix with shared reverb.'],['2','Mix with chorus and reverb.'],['3','Mix with delay and reverb.'],['4','Second stereo Direct bus, falling back to Mix when unavailable.']],[82,433])
para('Regular Parts apply per-patch EQ. Shared sends use fixed model settings. Enable the second stereo bus in a supporting host for Direct. Direct bypasses the shared effects. Both buses use a 5 Hz DC blocker and linked soft peak protection. The knee starts at 0.85 linear amplitude.')
h('Assign the Special keyboard')
para('Import Docs/Special.jdkeys to try two keys in a shared mute group. The XML map covers MIDI 36 to 96. A key specifies program 0 to 63, Tone 0 to 3, pan 0 to 100, group 0 to 31 and oneShot 0 or 1. Group zero leaves keys independent. A new map resets unspecified keys to the generated default.')
para('Special program is a map offset modulo 64. One-shot ignores ordinary note-off. A shared nonzero group cuts a previous voice. The model forces release after 12 seconds for a sustained one-shot. The native Special dump format is not implemented. A custom map and Multi settings are preserved in plug-in state.')
para('These controls are available as processor parameters. A dedicated standalone Multi editor, hardware Dual and Split transmission, full Part memory transfer and exact hardware voice reservation are outside the verified set.')
page('Files','Import, export and recovery')
h('Select Import or Export on the lower bar')
para('SYX. Import full 384-byte temporary patches or bank records. The reader validates Roland framing, 7-bit content, checksums, address bounds and completeness. Bad checksums and conflicting fragments are rejected. Full backups can contain recognized system and Part regions which are skipped. Use Export for the current patch or a 64-patch bank.')
para('Live transfer. Device 10 hex and model 3D hex receive DT1 and RQ1 patch messages. Temporary memory begins at 00 00 00 and bank memory at 05 00 00. Routing replies depends on the host. Standard MIDI files with compatible patch messages can also be imported. This is separate from playing the note events in Audition.mid.')
para('Model banks. Ctrl-click Export for BIN or Alt-click Export for SVZ with internal waves. Conversion is lossy. Preserve the input file. The conversion test covers names, wave IDs and corrupt data. It does not establish compatibility with every software instrument or firmware version.')
h('Use a custom WAV')
para('Select the target Tones and import a mono or stereo WAV. Stereo is summed to mono. The shared sample slot replaces any previous user sample. The loader accepts 8 to 384 kHz and up to 4,194,304 frames within the 8 MiB file limit. Root defaults to MIDI 60. A valid first forward or alternating loop is supported.')
para('Export > Render C4 creates a 24-bit stereo WAV at 48 kHz in a separate Single-mode instance. It holds MIDI 60 at velocity 100 for four seconds and records four seconds of release. Confirm the key range and source if export fails. The factory audition collection uses a different phrase.')
h('Private bank and session recovery')
para('Run python Tools/factory.py Internal.syx MyFactory to split a private bank into 64 temporary files in a new folder. State can embed the raw ROM and imported sample. Do not share such projects without permission. Save a separate SYX before destructive edits. For silence, check the Tone mask, source, key range, MIDI channel, CC7, CC11, output route and loaded bank. A saved project can override startup files.')

bank=list(csv.reader((P/'Factory-patches.tsv').read_text(encoding='utf-8-sig').splitlines(),delimiter='\t'))[1:]
for i in [0,32]:
 page('Factory index','International bank   /   '+('11 to 48' if not i else '51 to 88'))
 para('Slot numbers correspond to the WAV filenames. Tones show the active layers. Use the instrument with matching private resources to edit the original programs.')
 table([['Slot','Patch','Tones','PCM sources']]+bank[i:i+32],[41,104,58,312],8.2,17)
page('Audio review','Four reference patches')
h('Factory auditions at 48 kHz')
audio=list(csv.DictReader((D/'QA/Audio.csv').open()))
table([['Patch','Peak','RMS','Centroid','Ref. centroid','Side / mid']]+[[r['slot']+'   '+r['patch'],*[format(float(r[k]),'.1f') for k in ('peak_dBFS','RMS_dBFS')],*[format(float(r[k]),'.0f')+' Hz' for k in ('centroid_Hz','ref_centroid_Hz')],format(float(r['side_mid_dB']),'.2f')+' dB'] for r in audio if r['slot'] in ('11','13','15','51')],[130,55,55,85,98,92],9.4,26)
para('Peak and RMS are in dBFS. Reference centroids use separate SynthMania MP3 performances. Playing, recording gain, external processing and encoding can all change these measures. The 128 chapter links in Auditions.html were checked against YouTube descriptions. Their audio was not independently analyzed here.')
h('What to listen for')
para('Millennium has a similar side-to-mid ratio in these two performances. Its energy above 4 kHz reaches 16.02 percent against 26.23 percent on the recording. Crystal Rhodes falls from 2152 to 419 Hz in the A4 start and end windows.')
para('Wailing Guitar now passes through EQ before FAT DIST. The strongest A4 line is 880 Hz. Power above 4 kHz is 0.70 percent versus 1.77 percent on the recording. Hearts of Space takes 595 ms to reach 90 percent of the local A4 maximum. Its tail overlaps successive notes.')
h('Compare the two builds')
para('Open Listen-ABX.html for eight blind comparisons. A plays version 0.5.2 and B plays 0.5.3. X is one of these at random. Levels differ, so volume can provide a cue. Use QA/Comparison.csv for the full bank. The median centroid gap was 0.603 octaves. See LongNotes for C4 held for 16 seconds, followed by 8 seconds of release. 2-way Slide reaches 90 percent of peak block RMS after 11.7 seconds.')
page('Comparison','JD-800 and JD-990')
h('Related architecture, separate targets')
para('Both instruments construct sounds from four Tones with PCM playback, filters, amplifiers, envelopes and modulation. The 1991 keyboard emphasizes sliders, a Tone Palette and immediate editing. The 1993 rack provides a menu-driven workflow and additional paired structures. The keyboard is the target of this project.')
table([['Area','JD-800','JD-990'],['PCM','108 internal waves','195 internal waves and expansion'],['Performance','Five Parts plus Special','Eight Parts including rhythm'],['Structure','Parallel Tones','Additional sync and ring modulation'],['Filtering','Per-Tone HPF, BPF or LPF','Related filter, different structures'],['Effects','Single groups and Multi sends','Rack Performance routing'],['Control','Keyboard and sliders','Rack display and MIDI']],[90,199,226],10,29)
h('Why the distinction matters')
para('The service diagrams identify related EP and TVF chips. That supports investigating the JADE code for individual low-level operations. It does not establish equal control rates, envelope coefficients or effects. Neither the JD-990 firmware nor its additional oscillator structures run in this instrument.')
para('JDTools converted 64 JD-800 patches to JD-990 and back. The 256 wave IDs, coarse/fine pairs and tracking fields survived. Across 24,576 bytes, 545 changed. Conversion is lossy. Preserve the original bank. See JD800-vs-JD990.md and QA/JD990-roundtrip.csv.')
h('Open comparison work')
para('Controlled captures of the same individual raw tones, velocity sweeps, filter impulses, isolated effects and identical MIDI phrases on both machines would allow stronger conclusions. Existing musical demonstrations do not isolate these variables.')
page('QA','Validation record')
table([['Check','Observed result'],['Release build','Windows x64 EXE and VST3. Built from staged source.'],['Steinberg','47 passed, 0 failed. Stereo float processing.'],['pluginval','Strictness 10 passed, including editor and automation.'],['Audition repeat','64 of 64 WAV files matched SHA-256 in a second process.'],['Tone and bank','108 waves, 669 zones, 16 masks and 960 bank trials.'],['A4 on ROM INIT','440.008 Hz at 44.1, 48, 88.2 and 96 kHz.'],['Bend and CC1','493.885 / 392.002 Hz. CC1 spread 7.543 Hz, reset 0.039 Hz.'],['File and state','SYX, WAV, converted bank, favorites, Multi and Special tested.'],['Buffer sweep','64, 128, 256, 512 and 1024 frames at each of four rates.']],[135,380],9.5,26)
h('Headroom and stability')
para('The 20-minute offline performance had zero full-scale samples. Peak was 0.600629, RMS 0.0294358 and mean 0.00000073. CPU time was 128.453 seconds and peak working set was 78.66 MiB. These figures measure offline rendering only.')
para('Across 64 factory WAVs, maximum absolute channel mean was 0.00002425. The hottest sample measured -8.175 dBFS. The scan rejected non-finite values. It cannot exclude every audible artifact or intersample peak.')
h('Acceptance remains open')
para('Missing tests include clean Windows installation without build tools, the setup and removal workflow, real devices, sustained real-time operation and project recall inside FL Studio 25, REAPER, Cubase and Ableton Live. GUI snapshots and automated editor tests do not certify every lamp and switch. The hardware sound, factory behavior and Cloud interface remain partial reconstructions.')
page('Engineering','Build and repeat the tests')
h('Build locally')
para('The package contains the C++ project and bundled dependencies. Use Windows x64, CMake 3.22 or later, Visual Studio 2022 with the C++ workload and a Windows SDK. From a short extraction path run Build.ps1. It configures the bundled JUCE source, generates the panel asset target and builds both products, JDSetup and the two test hosts.')
para('The equivalent CMake presets are windows-x64 and release in Source/JD800. Use an empty build directory and keep JD800_PCM_ARCHIVE empty for the shareable configuration. The private verification archive is supplied at runtime. The executable and bundle appear under Build-x64/JD800_artefacts/Release.')
h('Evidence map')
table([['Location','Contents'],['QA/CleanBuild.txt','Clean generation and build logs.'],['QA/Runtime.txt','Direct Windows imports of all three binaries.'],['QA/Validation.txt','Panel and engine checks, conversion warnings and stress.'],['QA/FactoryHost.txt','Private resource discovery, MIDI, sustain and rendering.'],['QA/NoROM.txt','Discovery and playback without private resources.'],['QA/Reproduction.txt','File comparison from a second render.'],['QA/Audio.csv','All factory WAV measurements and reference metrics.'],['QA/Factory-trials.csv','Velocity and duration trials by key and slot.'],['QA/Results.md','Measurement notes, open work and limitations.']],[156,359],9.4,25)
para('Tools/qa.py requires the private archive, bank and two external validators. Tools/stress.py runs the extended workload. Tools/analyze.py needs NumPy and SoundFile. The README gives command examples. Keep private test directories and embedded session resources out of shared archives.')
page('Sources','Research and licenses')
h('Technical references')
para('Select a title below to open its primary reference. Dependencies.md includes the repository URLs, revisions where available, integration decisions, service diagrams and additional video references.')
for label,url in [('JD-800 owner manual','https://cdn.roland.com/assets/media/pdf/JD-800_OM.pdf'),('Roland hardware specifications','https://support.roland.com/hc/en-us/articles/201938439-JD-800-Technical-Specifications'),('JD-800 service notes','https://www.synfo.nl/servicemanuals/Roland/JD-800_SERVICE_NOTES.pdf'),('JD-990 service notes','https://www.synfo.nl/servicemanuals/Roland/JD-990_SERVICE_NOTES.pdf'),('JD-990 owner manual','https://cdn.roland.com/assets/media/pdf/JD-990_OM.pdf'),('Roland Cloud software manual','https://static.roland.com/assets/media/pdf/JD-800_Software_Synthesizer_eng01_W.pdf'),('JADE / The Usual Suspects','https://theusualsuspects.io/downloads/jade'),('SynthMania / JD-800 performances','https://www.synthmania.com/jd-800.htm'),('YouTube / SynthMania factory programs','https://www.youtube.com/watch?v=yiSmi-84aCg'),('YouTube / Andy Whitmore factory programs','https://www.youtube.com/watch?v=NTVrHbFEpKg')]:
 txt(40,y,label,10.5,grey,True);txt(447,y,'OPEN LINK   >',9,accent,True);c.linkURL(url,(40,y-4,540,y+11));y-=21
y-=12
h('Source components')
para('JUCE 9.0.5 supplies the framework, audio I/O, plug-in wrappers, UI, state and DSP under the AGPLv3 option. The VST3 SDK includes an MIT notice. Gearmulator provides GPLv3 EP and TVF sources adapted for the JD-800. JDTools 0.20 provides BSD-3-Clause converters and table data. Its miniz 10.2.0 dependency is MIT licensed.')
para('License texts are in Licenses and in the corresponding source trees. Preserve notices and source obligations when sharing. The project uses supplied panel artwork. No ownership of Roland names, recordings or trademarks is asserted. Check rights separately for redistribution of the artwork, performances and user data.')
para('No matching LUMUS emulation source was verified. MAME is a research reference only. No JD-990 firmware, original wave images or factory dump accompanies this manual.')
assert y>36,y
c.save()

