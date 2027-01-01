#include "Processor.h"
using namespace juce;
const char* const WsProcessor::ids[NumParams] = { "volume", "joyx", "joyy", "performance", "model", "midimode", "channel", "multiset", "tune", "transpose", "bend", "seqsync", "fxbypass", "in1level", "in1bus", "in2level", "in2bus", "missing" };

AudioProcessorValueTreeState::ParameterLayout WsProcessor::layout() {
    AudioProcessorValueTreeState::ParameterLayout l; auto id = [](int i) { return ParameterID{ ids[i], 1 }; };
    auto f = [&](int i, const char* n, float a, float b, float d) { l.add(std::make_unique<AudioParameterFloat>(id(i), n, NormalisableRange<float>(a, b), d)); };
    auto n = [&](int i, const char* t, int a, int b, int d) { l.add(std::make_unique<AudioParameterInt>(id(i), t, a, b, d)); };
    f(Volume, "Master Volume", 0, 1, 0.8f); f(JoyX, "Joystick X", -1, 1, 0); f(JoyY, "Joystick Y", -1, 1, 0);
    l.add(std::make_unique<AudioParameterInt>(id(Performance), "Performance", 0, ws::kNumBanks * ws::kPerfs - 1, 0, AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return String(ws::kBankNames[v / ws::kPerfs]) + " " + String(v % ws::kPerfs).paddedLeft('0', 2); })));
    l.add(std::make_unique<AudioParameterChoice>(id(ModelP), "Model", StringArray(ws::kModelNames, 4), 3)); l.add(std::make_unique<AudioParameterChoice>(id(MidiModeP), "MIDI Mode", StringArray{ "OMNI", "POLY", "MULTI", "MONO" }, 0));
    n(Channel, "Basic Channel", 1, 16, 1); n(Multiset, "Multiset", 0, 15, 0); f(Tune, "Master Tune", -50, 50, 0); n(Transpose, "Transpose", -24, 24, 0); n(Bend, "Bend Range", 0, 12, 2);
    l.add(std::make_unique<AudioParameterBool>(id(SeqSync), "Wave Seq MIDI Sync", false)); l.add(std::make_unique<AudioParameterBool>(id(FxBypass), "Effects Bypass", false));
    f(In1Level, "Input 1 Level (A/D)", 0, 1, 0); n(In1Bus, "Input 1 Bus (A/D)", 0, 104, 0); f(In2Level, "Input 2 Level (A/D)", 0, 1, 0); n(In2Bus, "Input 2 Bus (A/D)", 0, 104, 100);
    l.add(std::make_unique<AudioParameterChoice>(id(Missing), "Missing Waves", StringArray{ "Substitute", "Silent (strict)" }, 0));
    return l;
}
WsProcessor::WsProcessor() : AudioProcessor(BusesProperties().withInput("Analog In 1/2 (A/D)", AudioChannelSet::stereo(), false).withOutput("Main 1/2", AudioChannelSet::stereo(), true).withOutput("Aux 3/4", AudioChannelSet::stereo(), true)), params(*this, nullptr, "WS", layout()) {
    for (int i = 0; i < NumParams; ++i) values[size_t(i)] = params.getRawParameterValue(ids[i]);
    events.reserve(4096); syncGlobals(); scanAssets(); control.installDemos(); control.setSubstitutes(raw(Missing) < 0.5f); startTimerHz(30);
}
WsProcessor::~WsProcessor() { stopTimer(); stopScan(); }
void WsProcessor::stopScan() { scanStop = true; if (scanner.joinable()) scanner.join(); scanStop = scanDone = false; }
bool WsProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    if (l.getMainOutputChannelSet() != AudioChannelSet::stereo()) return false;
    for (int i = 0; i < l.inputBuses.size(); ++i) if (const auto& s = l.inputBuses.getReference(i); !s.isDisabled() && s != AudioChannelSet::stereo()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i) if (const auto& s = l.outputBuses.getReference(i); !s.isDisabled() && s != AudioChannelSet::stereo()) return false;
    return true;
}
void WsProcessor::prepareToPlay(double rate, int block) {
    synth.prepare(rate, control.calibration.vintageDac); setLatencySamples(synth.latencySamples()); for (auto& w : work) w.assign(size_t(std::max(block, 1)), 0.0f);
    lastX = raw(JoyX); lastY = raw(JoyY); synth.engine.setJoystick(lastX, lastY);
}
void WsProcessor::reset() { synth.reset(); synth.engine.setJoystick(lastX, lastY); }
ws::Globals WsProcessor::merged(ws::Globals g) const {
    g.model = ws::Model(int(raw(ModelP))); g.midiMode = ws::MidiMode(int(raw(MidiModeP))); g.basicChannel = int(raw(Channel)) - 1; g.multiset = int(raw(Multiset)); g.masterTuneCents = raw(Tune); g.transpose = int(raw(Transpose)); g.bendRange = int(raw(Bend));
    g.seqMidiSync = raw(SeqSync) > 0.5f; g.fxBypass = raw(FxBypass) > 0.5f; g.analog[0] = { raw(In1Level), int(raw(In1Bus)) }; g.analog[1] = { raw(In2Level), int(raw(In2Bus)) }; return g;
}
void WsProcessor::processBlock(AudioBuffer<float>& buf, MidiBuffer& midi) {
    ScopedNoDenormals nd; const int total = buf.getNumSamples(), cap = int(work[0].size());
    control.link.apply(synth); auto& e = synth.engine; e.setGlobals(merged(control.link.globals())); synth.setVolume(raw(Volume) * raw(Volume));
    if (const float x = raw(JoyX), y = raw(JoyY); x != lastX || y != lastY) { lastX = x; lastY = y; e.setJoystick(x, y); }
    if (const int p = int(raw(Performance)); seenPerformance.exchange(p) != p) e.selectFromHost(p / ws::kPerfs, p % ws::kPerfs);
    if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) if (const auto bpm = pos->getBpm()) e.setTempo(float(*bpm));
    events.clear();
    for (const auto m : midi) {
        if (m.numBytes <= 3 && m.numBytes > 0) { if (events.size() < events.capacity()) events.push_back({ m.samplePosition, m.data[0], m.numBytes > 1 ? m.data[1] : uint8_t(0), m.numBytes > 2 ? m.data[2] : uint8_t(0) }); }
        else if (m.data[0] == 0xF0 && sxInFifo.getFreeSpace() >= m.numBytes) { const auto w = sxInFifo.write(m.numBytes); std::copy_n(m.data, w.blockSize1, sxIn.begin() + w.startIndex1); std::copy_n(m.data + w.blockSize1, w.blockSize2, sxIn.begin() + w.startIndex2); }
    }
    midi.clear();
    if (const int n = sxOutFifo.getNumReady(); n > 0) {         // only after the user or a MIDI request asked for a dump
        std::vector<uint8_t> d(static_cast<size_t>(n)); const auto r = sxOutFifo.read(n); std::copy_n(sxOut.begin() + r.startIndex1, r.blockSize1, d.begin()); std::copy_n(sxOut.begin() + r.startIndex2, r.blockSize2, d.begin() + r.blockSize1); midi.addEvent(d.data(), n, 0);
    }
    const bool hasIn = getBusCount(true) > 0 && getBus(true, 0)->isEnabled() && getTotalNumInputChannels() >= 2, aux = getBusCount(false) > 1 && getBus(false, 1)->isEnabled() && buf.getNumChannels() >= 4;
    size_t ev = 0;
    for (int off = 0; off < total && cap > 0;) {                // hosts may exceed the announced block size
        const int n = std::min(cap, total - off); const size_t first = ev; while (ev < events.size() && (events[ev].offset < off + n || off + n >= total)) { events[ev].offset = std::max(0, events[ev].offset - off); ++ev; }
        const float* in[2] = { work[4].data(), work[5].data() }; if (hasIn) for (int c = 0; c < 2; ++c) std::copy_n(buf.getReadPointer(c, off), n, work[size_t(4 + c)].begin());
        float* out[4] = { work[0].data(), work[1].data(), work[2].data(), work[3].data() }; synth.process(out, hasIn ? in : nullptr, n, events.data() + first, int(ev - first));
        for (int c = 0; c < buf.getNumChannels(); ++c) { auto* d = buf.getWritePointer(c, off); if (c < 2 || (aux && c < 4)) std::copy_n(out[c], n, d); else std::fill_n(d, n, 0.0f); }
        off += n;
    }
    control.link.publish(synth);
}
void WsProcessor::processBlockBypassed(AudioBuffer<float>& b, MidiBuffer& m) { b.clear(); m.clear(); synth.engine.allNotesOff(true); }

void WsProcessor::syncGlobals() { std::lock_guard g(control.lock); const auto n = merged(control.globals); control.globals = n; }
void WsProcessor::timerCallback() {
    syncGlobals(); control.setSubstitutes(raw(Missing) < 0.5f); control.poll(); if (scanDone) { std::lock_guard g(scanLock); if (scanDone.exchange(false)) { scanner.join(); finishScan(scanResult, scanFolder, scanKey); } }
    if (const int n = sxInFifo.getNumReady(); n > 0) {
        const auto r = sxInFifo.read(n); sxPending.insert(sxPending.end(), sxIn.begin() + r.startIndex1, sxIn.begin() + r.startIndex1 + r.blockSize1); sxPending.insert(sxPending.end(), sxIn.begin() + r.startIndex2, sxIn.begin() + r.startIndex2 + r.blockSize2);
        for (auto b = sxPending.begin(); b != sxPending.end();) {
            const auto e = std::find(b, sxPending.end(), uint8_t(0xF7)); if (e == sxPending.end()) { sxPending.erase(sxPending.begin(), b); if (sxPending.size() > (1u << 20)) sxPending.clear(); return; }
            std::vector<uint8_t> reply; control.handleIncomingSysex({ &*b, size_t(e - b) + 1 }, reply);
            if (!reply.empty() && sxOutFifo.getFreeSpace() >= int(reply.size())) { const auto w = sxOutFifo.write(int(reply.size())); std::copy_n(reply.begin(), w.blockSize1, sxOut.begin() + w.startIndex1); std::copy_n(reply.begin() + w.blockSize1, w.blockSize2, sxOut.begin() + w.startIndex2); }
            b = e + 1;
        }
        sxPending.clear();
    }
}
void WsProcessor::pushGlobals() {
    const auto g = control.globals; const std::pair<P, float> v[] = { { ModelP, float(g.model) }, { MidiModeP, float(g.midiMode) }, { Channel, float(g.basicChannel + 1) }, { Multiset, float(g.multiset) }, { Tune, g.masterTuneCents }, { Transpose, float(g.transpose) }, { Bend, float(g.bendRange) }, { SeqSync, float(g.seqMidiSync) }, { FxBypass, float(g.fxBypass) }, { In1Level, g.analog[0].level }, { In1Bus, float(g.analog[0].bus) }, { In2Level, g.analog[1].level }, { In2Bus, float(g.analog[1].bus) } };
    for (auto& [i, x] : v) if (auto* q = params.getParameter(ids[i]); std::abs(raw(i) - x) > 1e-4f) { q->beginChangeGesture(); q->setValueNotifyingHost(q->convertTo0to1(x)); q->endChangeGesture(); }
}
void WsProcessor::choosePerformance(int b, int n) {
    const int v = b * ws::kPerfs + n; seenPerformance = v; control.selectPerformance(b, n); if (auto* p = params.getParameter(ids[Performance])) { p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(float(v))); p->endChangeGesture(); }
}

// ---------------------------------------------------------------------------------------------- assets
File WsProcessor::assetFolder() { if (const auto e = SystemStats::getEnvironmentVariable("WAVESTATION_ASSETS", {}); File::isAbsolutePath(e)) return File(e); return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("KORG WAVESTATION"); }
static std::vector<uint8_t> readAll(InputStream& s, int64 limit) { MemoryBlock m; s.readIntoMemoryBlock(m, ssize_t(limit)); auto* d = static_cast<const uint8_t*>(m.getData()); return { d, d + m.getSize() }; }
// Calls fn(name, bytes) for a file, for each entry of a zip or for each file of a folder.
template <class F> static void eachFile(const File& f, int64 limit, F&& fn) {
    auto one = [&](const File& x) { if (x.hasFileExtension("zip")) { ZipFile z(x); for (int i = 0; i < z.getNumEntries(); ++i) if (const auto* e = z.getEntry(i); e && e->uncompressedSize > 0 && e->uncompressedSize <= limit) if (std::unique_ptr<InputStream> s(z.createStreamForEntry(i)); s) fn(File::createFileWithoutCheckingPath(e->filename).getFileName(), readAll(*s, limit)); }
        else if (x.getSize() > 0 && x.getSize() <= limit) { FileInputStream s(x); if (s.openedOk()) fn(x.getFileName(), readAll(s, limit)); } };
    if (f.isDirectory()) { auto v = f.findChildFiles(File::findFiles, false); v.sort(); for (auto& x : v) one(x); } else one(f);
}
String WsProcessor::importSysexFile(const File& f, int target) {
    std::vector<ws::NamedData> v; eachFile(f, 16 << 20, [&](const String& name, std::vector<uint8_t> d) { if (std::find(d.begin(), d.end(), uint8_t(0xF0)) != d.end()) v.push_back({ name.toStdString(), std::move(d) }); }); if (v.empty()) return f.getFileName() + ": no SysEx data found\n";
    std::vector<ws::FileReport> all; if (target >= 0) for (auto& x : v) all.push_back({ x.name, control.importSysex(x.data, target) }); else all = control.importLibrary(std::move(v));   // one file or a whole folder: each bank to its own place
    String r; for (auto& [name, q] : all) {
        r << String(name) << ": "; if (q.skipped) { r << q.log.front() << "\n"; continue; }
        r << q.performances << " performances, " << q.patches << " patches, " << q.seqBlocks << " wave sequence banks" << (q.multisets ? ", multisets" : "") << (q.scales ? ", scales" : "") << (q.lastBank >= 0 ? String(" -> ") + ws::kBankNames[q.lastBank] : String()); if (q.badChecksum + q.malformed + q.ignored) r << "  [" << q.badChecksum << " checksum errors, " << q.malformed << " malformed, " << q.ignored << " not Wavestation]"; r << "\n"; for (auto& l : q.log) r << "    " << l << "\n";
    }
    return r;
}
String WsProcessor::exportSysexBank(const File& f, int b) { const auto d = control.exportBank(b); return f.replaceWithData(d.data(), d.size()) ? f.getFileName() + ": " + ws::kBankNames[b] + " written, " + String(d.size()) + " bytes\n" : f.getFileName() + ": cannot write\n"; }
String WsProcessor::loadRomFolder(const File& f) {
    std::lock_guard g(scanLock); stopScan(); scanNote.clear(); scanKey.clear(); String r; control.roms.clear(); eachFile(f, 8 << 20, [&](const String& n, std::vector<uint8_t> d) { if (n.endsWithIgnoreCase(".csv") || n.endsWithIgnoreCase(".txt") || n.endsWithIgnoreCase(".md")) return; r << control.roms.add(n.toStdString(), std::move(d)).message << "\n"; });
    if (const int n = control.importRomBanks(false)) r << (n == 1 ? String("The preset bank ROM11") : String(n) + " factory banks (ROM4-ROM11)") << " read from the firmware\n";
    if (const auto why = control.startChipEffects(); why.empty()) r << "Effects: the original programs, run by your SR firmware on a model of the effects chip\n"; else r << "Effects: approximations (" << why << ")\n";
    romPath = f.getFullPathName(); if (r.isEmpty()) r = "No ROM files found\n"; const auto map = (f.isDirectory() ? f : f.getParentDirectory()).getChildFile("wavemap.csv"); if (map.existsAsFile()) r << loadWaveMapFile(map); else if (const auto key = String(ws::scanKey(control.roms)); key.isNotEmpty()) {
        scanFolder = map.getParentDirectory(); scanKey = key; const auto old = scanFolder.getChildFile("wavemap-report.txt").loadFileAsString();
        if (old.contains(key)) scanNote = old + "This result is from an earlier analysis of the same ROMs. Delete wavemap-report.txt to repeat it.\n";
        else { scanNote = "Working out the wave directory from the ROMs...\n"; scanner = std::thread([this, roms = control.roms] { scanResult = ws::scanWaves(roms, "SR", "SR waves", &scanStop); if (!scanStop) scanDone = true; }); }
        r << scanNote;
    }
    if (!map.existsAsFile()) if (const auto o = control.loadExpansion(); o.verdict == ws::WaveScan::Verdict::Verified) {     // also while the complete set is being analysed: it takes over when it is ready
        scanNote << "EX expansion ROMs: " << control.waveSet()->loaded << " waves (" << ws::kFirstWave + 365 << " to " << ws::kInput1Wave - 1 << ") from their own directory.\n" << String(o.report()) << "\n"; r << scanNote << "The 365 basic waves are in other ROMs.\n"; return r;
    }
    if (scanKey.isEmpty() && !map.existsAsFile() && !control.roms.loaded().empty()) r << "The wave map is worked out automatically once the two SR firmware ROMs and the four SR wave ROMs are all present. \n";
    return r;
}
void WsProcessor::finishScan(const ws::WaveScan& o, const File& folder, const String& key) {
    scanNote = String(o.report()); const auto map = folder.getChildFile("wavemap.csv"); if (const auto rep = folder.getChildFile("wavemap-report.txt"); !rep.replaceWithText(scanNote + "\n" + key + "\n")) scanNote << "The report could not be saved next to the ROMs.\n";
    if (o.verdict != ws::WaveScan::Verdict::Verified) { scanNote << "Not every check passed, so the result is not used.\n"; return; }
    if (map.existsAsFile()) return;                             // never replaces a map of the user's own
    if (map.replaceWithText(String(o.csv()))) scanNote << loadWaveMapFile(map);
    else { std::vector<std::string> e; control.loadWaveMap(o.csv(), e); scanNote << control.waveSet()->loaded << " waves loaded; wavemap.csv could not be saved next to the ROMs\n"; }
}
String WsProcessor::loadWaveMapFile(const File& f) {
    std::vector<std::string> e; control.loadWaveMap(f.loadFileAsString().toStdString(), e); mapPath = f.getFullPathName(); if (control.waveSet()->loaded) wavePath.clear(); String r = f.getFileName() + ": " + String(control.waveSet()->loaded) + " waves loaded\n"; for (size_t i = 0; i < std::min<size_t>(e.size(), 20); ++i) r << "    " << e[i] << "\n"; return r;
}
String WsProcessor::loadWaveFolder(const File& f) {
    std::vector<ws::NamedWav> v; eachFile(f, 64 << 20, [&](const String& n, std::vector<uint8_t> d) { if (n.endsWithIgnoreCase(".wav")) v.push_back({ n.toStdString(), ws::parseWav(d) }); });
    std::vector<std::string> e; auto s = ws::buildFromWavs(std::move(v), e); String r; if (s->loaded) { control.setWaveSet(s); wavePath = f.getFullPathName(); r << s->loaded << " waves loaded from " << f.getFileName() << "\n"; } else r << "No numbered WAV files in " << f.getFileName() << "\n"; for (size_t i = 0; i < std::min<size_t>(e.size(), 20); ++i) r << "    " << e[i] << "\n"; return r;
}
void WsProcessor::scanAssets() {
   #if ! WS_PLUGIN_TEST
    const auto a = assetFolder(); if (!a.isDirectory()) return;
    if (const auto r = a.getChildFile("ROMS"); r.isDirectory()) loadRomFolder(r);
    if (const auto w = a.getChildFile("WAVES"); w.isDirectory() && !control.waveSet()->loaded) loadWaveFolder(w);
    if (const auto s = a.getChildFile("SYSEX"); s.isDirectory()) { importSysexFile(s); control.selectPerformance(0, 0); }
   #endif
}
String WsProcessor::status() const {
    std::lock_guard g(control.lock); String s; const auto w = control.waveSet(); s << "Model: " << ws::kModelNames[int(control.globals.model)] << "\nPCM: ";
    if (!w->loaded) s << "NOT LOADED. Supply the wave ROMs (the wave map is made automatically) or a wave set\n"; else s << w->label << ", " << w->loaded << " of " << ws::kPcmWaves << " waves\n";
    if (w->loaded < ws::kPcmWaves) s << "Missing waves: " << (control.substitutes() ? "SUBSTITUTE - computed stand-ins, not KORG's sounds. The display says SUBSTITUTE PCM when a performance uses one" : "SILENT (strict mode)") << "\n"; if (const int n = control.missingWaves()) s << "This performance needs " << n << (n == 1 ? " wave that is" : " waves that are") << " not loaded\n";
    s << "Effects: " << (control.chipEffects ? "original programs from your SR firmware, on a model of the effects chip" : "approximations; the original programs need the two SR firmware ROMs") << "\nBanks with data:"; bool any = false; for (int b = 0; b < ws::kNumBanks; ++b) if (const_cast<ws::Control&>(control).library().bank[b].present) { s << " " << ws::kBankNames[b]; any = true; } if (const_cast<ws::Control&>(control).library().bank[0].demo && !const_cast<ws::Control&>(control).library().bank[0].present) { s << " RAM1 (demonstration performances of this project, not KORG's)"; any = true; } if (!any) s << " none (import your .syx files)";
    if (scanNote.isNotEmpty()) s << "\n" << scanNote; s << "\nVoices: " << control.link.voices.load() << "\n\n" << control.roms.report(); return s;
}

// ---------------------------------------------------------------------------------------------- state
void WsProcessor::getStateInformation(MemoryBlock& out) {
    syncGlobals(); ValueTree t("KORGWAVESTATION"); t.setProperty("version", 1, nullptr); t.setProperty("width", editorWidth, nullptr); t.appendChild(params.copyState(), nullptr); const auto d = control.save(); t.setProperty("control", MemoryBlock(d.data(), d.size()), nullptr);
    t.setProperty("roms", romPath, nullptr); t.setProperty("map", mapPath, nullptr); t.setProperty("waves", wavePath, nullptr);   // paths only: the assets themselves never go into a project file
    MemoryOutputStream o(out, false); GZIPCompressorOutputStream z(o); t.writeToStream(z);
}
void WsProcessor::setStateInformation(const void* data, int size) {
    if (size <= 0) return;
    MemoryInputStream i(data, size_t(size), false); GZIPDecompressorInputStream z(i); const auto t = ValueTree::readFromStream(z); if (!t.hasType("KORGWAVESTATION")) return;
    if (const auto p = t.getChildWithName(params.state.getType()); p.isValid()) params.replaceState(p.createCopy());
    editorWidth = jlimit(1200, 4000, int(t.getProperty("width", 1500)));
    seenPerformance = int(raw(Performance));                    // the restored edit buffer wins over the parameter
    const String r = t["roms"], m = t["map"], w = t["waves"];
    if (r.isNotEmpty() && r != romPath && File::isAbsolutePath(r) && File(r).exists()) loadRomFolder(File(r));
    if (m.isNotEmpty() && m != mapPath && File::isAbsolutePath(m) && File(m).existsAsFile()) loadWaveMapFile(File(m));
    if (w.isNotEmpty() && w != wavePath && File::isAbsolutePath(w) && File(w).exists()) loadWaveFolder(File(w));
    if (const auto* b = t["control"].getBinaryData()) control.load({ static_cast<const uint8_t*>(b->getData()), b->getSize() });
    control.importRomBanks(true);                              // projects saved before the firmware was there
    control.installDemos(); control.setSubstitutes(raw(Missing) < 0.5f);
    syncGlobals();
}
#if ! WS_PLUGIN_TEST
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WsProcessor(); }
#endif
