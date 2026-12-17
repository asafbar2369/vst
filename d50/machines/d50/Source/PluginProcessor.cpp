#include "PluginProcessor.h"
#include "PrivateLibrary.h"
#include "PluginEditor.h"
#include "UserWaveLoader.h"

namespace
{
const juce::StringArray& nonPresetParams()
{
    static const juce::StringArray ids { params::id::sysexRx, params::id::sysexChannel, params::id::masterVolume,
                                         params::id::performanceMod, params::id::performanceBend, params::id::sepRxChannel };
    return ids;
}

ParamArea::Spec d50Spec()
{
    ParamArea::Spec s;
    s.size = d50::kTempSize;
    s.numSlots = d50::kNumPatches;
    s.bankBase = d50::kPatchMemoryBase;
    s.slotStride = d50::kPatchStride;
    s.minFor = [] (int) { return 0; };
    s.maxFor = [] (int o) { return (int) d50::maxValueForTempOffset (o % d50::kTempSize); };
    s.writeInit = [] (uint8_t* p) { params::writeInitD50Tone (p); };
    return s;
}

} // namespace

La50Processor::La50Processor (std::unique_ptr<dc::PcmSpace> pcm)
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "La50", params::createLayout()),
      pcmRom (std::move (pcm)), d50Area (d50Spec())
{
    for (auto& b : params::d50Bindings())
        d50Area.bind (apvts.getParameter (b.id), apvts.getRawParameterValue (b.id), b.tempOffset, ParamArea::Kind::Byte);

    using namespace params::id;
    pVolume = apvts.getRawParameterValue (masterVolume);
    pSysexRx = apvts.getRawParameterValue (sysexRx);
    pSysexCh = apvts.getRawParameterValue (sysexChannel);
    pSepRxCh = apvts.getRawParameterValue (params::id::sepRxChannel);
    mixD50 = { apvts.getRawParameterValue (d50Level), apvts.getRawParameterValue (d50Pan), apvts.getRawParameterValue (d50Transpose),
               apvts.getRawParameterValue (d50KeyLow), apvts.getRawParameterValue (d50KeyHigh) };
    clearNoteMaps();
    apvts.addParameterListener (params::id::performanceMod, this);
    apvts.addParameterListener (params::id::performanceBend, this);
    (void) PrivateLibrary::get();
    startTimerHz (20);
}

La50Processor::~La50Processor()
{
    apvts.removeParameterListener (params::id::performanceMod, this);
    apvts.removeParameterListener (params::id::performanceBend, this);
    stopTimer();
    liveWaves = nullptr;
}

void La50Processor::parameterChanged (const juce::String& id, float value)
{
    if (! std::isfinite (value)) return;
    if (id == params::id::performanceMod)
    {
        const int v = juce::jlimit (0, 127, (int) std::lround (value));
        currentMod.store (v); pendingMod.store (v);
    }
    else if (id == params::id::performanceBend)
    {
        const int v = juce::jlimit (0, 16383, (int) std::lround (value));
        currentBend.store (v); pendingBend.store (v);
    }
}

void La50Processor::setPerformanceFromUi (bool pitch, int value)
{
    const auto& id = pitch ? params::id::performanceBend : params::id::performanceMod;
    if (auto* p = apvts.getParameter (id))
    {
        p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
        // Also handle returning to an unchanged host parameter after external MIDI.
        parameterChanged (id, (float) value);
    }
}

bool La50Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.inputBuses.size() > 0 && ! layouts.getMainInputChannelSet().isDisabled())
        return false;
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void La50Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    pendingMod.store (currentMod.load());
    pendingBend.store (currentBend.load());
    const int block = juce::jmax (64, samplesPerBlock);
    d50.prepare (sampleRate, block);
    d50.resetPortamento();
    d50.setAftertouch (0);
    d50Buf.setSize (2, block, false, true, false);
    keyEvents.ensureSize (65536);
    clearNoteMaps();
    channelVolume = expression = 1.0f;
    d50Area.forceParametersToArea();
}

void La50Processor::decodeD50() noexcept
{
    uint8_t raw[d50::kTempSize];
    for (int i = 0; i < d50::kTempSize; ++i) raw[i] = d50Area.get (i);
    d50.setPatch (raw);
}

void La50Processor::routeNoteOn (int note, float velocity, int midiChannel) noexcept
{
    if (note < 0 || note > 127 || midiChannel < 1 || midiChannel > 16) return;
    const size_t slot = (size_t) ((midiChannel - 1) * 128 + note);

    routeNoteOff (note, midiChannel);
    if (note < mixD50.keyLow->load() || note > mixD50.keyHigh->load()) return;
    const int target = note + (int) std::lround (mixD50.transpose->load());
    if (target < 0 || target > 127) return;
    d50.noteOn (target, velocity, midiChannel);
    sentD50[slot] = target;
}

void La50Processor::routeNoteOff (int note, int midiChannel) noexcept
{
    if (note < 0 || note > 127 || midiChannel < 1 || midiChannel > 16) return;
    const size_t slot = (size_t) ((midiChannel - 1) * 128 + note);
    const int dPitch = sentD50[slot];
    sentD50[slot] = -1;
    if (dPitch >= 0 && ! dc::midi::hasOwner (sentD50, dPitch, midiChannel))
        d50.noteOff (dPitch, midiChannel);
}

void La50Processor::handleMidi (const juce::MidiMessage& m) noexcept
{
    if (m.isNoteOn())
        routeNoteOn (m.getNoteNumber(), m.getFloatVelocity(), m.getChannel());
    else if (m.isNoteOff())
        routeNoteOff (m.getNoteNumber(), m.getChannel());
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), val = m.getControllerValue();
        if (cc == 1) { currentMod.store (val); d50.setModWheel ((float) val / 127.0f); }
        else if (cc == 7) channelVolume = float (val) / 127.0f;
        else if (cc == 11) expression = float (val) / 127.0f;
        else if (cc == 64) { d50.setSustain (val >= 64); }
        else if (cc == 65) d50.setPortamento (val >= 64);   // Portamento SW (D-50 MIDI chart)
        else if (cc == 5)                                    // Portamento Time (D-50 MIDI chart)
        {
            d50Area.write (d50::kPatchFactors + (uint32_t) d50::patch::PortamentoTime, (val * 100 + 63) / 127);
            decodeD50();
        }
        else if (cc == 120) { d50.reset(); clearNoteMaps(); }
        else if (cc == 121)
        {
            d50.setPitchBend (0); d50.setModWheel (0);
            d50.setAftertouch (0);
            d50.setSustain (false);
            expression = 1.0f;
            d50.resetPortamento();
            currentMod.store (0); currentBend.store (8192);
        }
        else if (cc >= 123) { d50.allNotesOff(); clearNoteMaps(); } // D-50 doc *2-10: 123-127 = All Notes Off
    }
    else if (m.isPitchWheel())
    {
        const int value = m.getPitchWheelValue();
        currentBend.store (value);
        // Both endpoints reach the programmed range; centre remains exactly zero.
        const float b = float (value - 8192) / (value < 8192 ? 8192.0f : 8191.0f);
        d50.setPitchBend (b);

    }
    else if (m.isChannelPressure())
    {
        d50.setAftertouch ((float) m.getChannelPressureValue() / 127.0f);

    }
    else if (m.isProgramChange())
    {
        // 0-63: load a patch received into Patch Memory (user bank), for each instrument that has one.
        const int prog = m.getProgramChangeNumber();
        if (libraryActive.load() && prog < 128) {
            const int current = getCurrentProgram() - firstLibraryProgram;
            selectLibraryPatch (prog < 64 && current >= 64 ? prog + 64 : prog);
            decodeD50();
        }
        else if (prog < d50::kNumPatches && d50Area.isSlotValid (prog)) { d50Area.loadSlotIntoTemp (prog); selectedSlot=prog; decodeD50(); }
    }
}

bool La50Processor::handleModelSysEx (const d50::Message& msg, bool fromFile) noexcept
{
    auto& area = d50Area;
    const uint8_t device = (uint8_t) (juce::jlimit (1, 16, (int) std::lround (pSysexCh->load())) - 1);
    if (! fromFile && (msg.device != device || pSysexRx->load() < 0.5f))
        return false;
    sysexStats.lastModel = d50::kModelId;
    sysexStats.lastCommand = msg.command;
    sysexStats.lastAddress = msg.address;

    switch (msg.command)
    {
        case d50::kDT1:
        case d50::kDAT:   // handshake data has the DT1 layout; this unit cannot answer ACK
        {
            if (msg.dataLength <= 0 || !area.isAddressRange (msg.address, uint32_t(msg.dataLength))) return false;
            bool any = false;
            for (int k = 0; k < msg.dataLength; ++k)
                any = area.write (msg.address + (uint32_t) k, msg.data[k]) || any;
            return any; // D-50 Reverb Data and other areas we do not hold are ignored (D-50 doc *8-1)
        }
        default:
            return false;
    }
}

void La50Processor::handleSysEx (const uint8_t* data, int size, bool fromFile) noexcept
{
    d50::Message msg;
    const size_t len = (size_t) juce::jmax (0, size);
    auto r = d50::parse (data, len, msg);
    if (r == d50::ParseResult::NotRoland || r == d50::ParseResult::WrongModel || r == d50::ParseResult::UnsupportedCommand)
    {
        ++sysexStats.ignored;
        return;
    }
    if (r != d50::ParseResult::Ok)
    {
        ++sysexStats.rejected;
        return;
    }
    if (handleModelSysEx (msg, fromFile)) ++sysexStats.accepted;
    else ++sysexStats.ignored;
    if (! fromFile) decodeD50();
}

void La50Processor::renderSegment (juce::AudioBuffer<float>& buffer, int start, int end) noexcept
{
    const int numOut = buffer.getNumChannels();
    // Per-engine level (dB) and pan (balance law: centre = unity on both sides)
    auto mixGains = [] (const EngineMix& m, float base, float& gl, float& gr)
    {
        const float g = base * juce::Decibels::decibelsToGain (m.level->load(), -60.0f);
        const float p = juce::jlimit (-1.0f, 1.0f, m.pan->load() / 50.0f);
        gl = g * std::min (1.0f, 1.0f - p);
        gr = g * std::min (1.0f, 1.0f + p);
    };
    float dL, dR;
    mixGains (mixD50, channelVolume * expression, dL, dR);
    int pos = start;
    while (pos < end)
    {
        const int len = std::min (end - pos, d50Buf.getNumSamples());
        d50Buf.clear (0, len);
        d50.render (d50Buf.getWritePointer (0), d50Buf.getWritePointer (1), len);
        const float* dl = d50Buf.getReadPointer (0); const float* dr = d50Buf.getReadPointer (1);
        if (numOut >= 2)
        {
            float* L = buffer.getWritePointer (0, pos);
            float* R = buffer.getWritePointer (1, pos);
            for (int i = 0; i < len; ++i)
            {
                L[i] += dL * dl[i];
                R[i] += dR * dr[i];
            }
        }
        else if (numOut == 1)
        {
            float* M = buffer.getWritePointer (0, pos);
            for (int i = 0; i < len; ++i)
                M[i] += 0.5f * (dL * dl[i] + dR * dr[i]);
        }
        pos += len;
    }
}

void La50Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (d50Buf.getNumSamples() == 0) // host forgot prepareToPlay
        return;

    keyEvents.clear();
    if (n > 0) keyboardState.processNextMidiBuffer (keyEvents, 0, n, true);

    // Pick up the current user wave set (hazard-pointer handshake with reloadUserWaves()).
    const dc::UserWaveSet* waves = nullptr;
    do
    {
        waves = liveWaves.load();
        wavesInUse.store (waves);
    } while (waves != liveWaves.load());
    d50.setUserWaves (waves);
    d50.setPcm (pcmRom.get());


    d50Area.applyParameters();
    decodeD50();
    d50.setBasicReceiveChannel (juce::jlimit (1, 16, (int) std::lround (pSysexCh->load())));
    d50.setSeparateReceiveChannel (juce::jlimit (1, 16, (int) std::lround (pSepRxCh->load())));

    // Host automation is applied before timestamped MIDI in this block.
    if (const int mod = pendingMod.exchange (-1); mod >= 0)
        handleMidi (juce::MidiMessage::controllerEvent (1, 1, mod));
    if (const int bend = pendingBend.exchange (-1); bend >= 0)
        handleMidi (juce::MidiMessage::pitchWheel (1, bend));
    // Merge preallocated keyboard events with host MIDI without copying SysEx.
    auto a = midi.begin(), b = keyEvents.begin();
    int pos = 0;
    while (a != midi.end() || b != keyEvents.end())
    {
        const bool host = b == keyEvents.end() || (a != midi.end() && (*a).samplePosition <= (*b).samplePosition);
        const auto meta = host ? *a : *b;
        if (host) ++a; else ++b;
        if (meta.numBytes < 1) continue;
        const int s = juce::jlimit (0, n, meta.samplePosition);
        if (s > pos) { renderSegment (buffer, pos, s); pos = s; }
        if (meta.data[0] == 0xf0) handleSysEx (meta.data, meta.numBytes, false);
        else if (meta.data[0] >= 0x80 && meta.data[0] < 0xf0 && meta.numBytes == juce::MidiMessage::getMessageLengthFromFirstByte (meta.data[0]))
        {
            const juce::MidiMessage m (meta.data, meta.numBytes, 0.0);
            if (host) keyboardState.processNextMidiEvent (m);
            handleMidi (m);
        }
    }
    renderSegment (buffer, pos, n);

    const float gain = juce::Decibels::decibelsToGain (pVolume->load(), -60.0f);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        float* d = buffer.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i] * gain;
            d[i] = std::isfinite (x) ? juce::jlimit (-4.0f, 4.0f, x) : 0.0f;
        }
    }

    midi.clear();
    d50Voices = d50.activeVoiceCount();
    d50UpperTones = d50.activeToneCount (true);
    d50LowerTones = d50.activeToneCount (false);
}

// ---------------------------------------------------------------------------
juce::String La50Processor::getD50Name (int offset, int length) const
{
    juce::String s;
    for (int i = 0; i < length && offset + i < d50::kTempSize; ++i)
        s += juce::String::charToString (d50::decodeChar (getD50Byte (offset + i)));
    return s.trimEnd();
}

void La50Processor::setD50Name (int offset, int length, const juce::String& text)
{
    for (int i = 0; i < length && offset + i < d50::kTempSize; ++i)
        d50Area.write ((uint32_t) (offset + i), d50::encodeChar (i < text.length() ? (char) text[i] : ' '));
}

bool La50Processor::isImportedBankSlotValid (int slot) const noexcept
{
    return (d50Area).isSlotValid (slot);
}

bool La50Processor::isImportedBankSlotComplete (int slot) const noexcept
{
    return (d50Area).isSlotComplete (slot);
}

juce::String La50Processor::getImportedBankSlotName (int slot) const
{
    if (! isImportedBankSlotValid (slot)) return {};
    juce::String name;
    const auto& area = d50Area;
    const int start = int (d50::kPatchFactors + d50::patch::Name);
    const int count = 18;
    for (int n = 0; n < count; ++n)
    {
        const uint8_t ch = area.getBank (slot, start + n);
        name += juce::String::charToString ((juce::juce_wchar) d50::decodeChar (ch));
    }
    return name.trim();
}

bool La50Processor::loadImportedBankSlot (int slot)
{
    auto& area = d50Area;
    if (! area.isSlotValid (slot)) return false;
    area.loadSlotIntoTemp (slot);
    libraryActive=false;
    selectedSlot=slot;
    area.syncParameters();
    currentPatchName = juce::String ("D-50") + " SysEx "
                     + juce::String (slot / 8 + 1) + "-" + juce::String (slot % 8 + 1);
    return true;
}

int La50Processor::importSysExData (const void* data, size_t size)
{
    // Validate the entire file before touching live memory. Never overlay a
    // partial replacement on stale bank coverage or count concurrent MIDI.
    if (!data || !size || size > 4u * 1024u * 1024u) return 0;
    const auto* bytes = static_cast<const uint8_t*>(data);
    std::array<bool,448> touched {};
    int count=0;
    bool bad=false, hasTemp=false, hasBank=false;
    auto staged=std::make_unique<ParamArea>(d50Spec());
    juce::MemoryBlock effects;
    auto accept=[&](const uint8_t* raw, size_t length) {
        if (bad || !length || length>266 || raw[0]!=0xf0 || raw[length-1]!=0xf7) { bad=true; return; }
        d50::Message msg;
        const auto result=d50::parse(raw,length,msg);
        if (result==d50::ParseResult::NotRoland || result==d50::ParseResult::WrongModel) return;
        if (result!=d50::ParseResult::Ok) { bad=true; return; }
        // A dump captured from a handshake transfer (D-50/D-550 Bulk Dump with a librarian)
        // carries its data as DAT, framed by WSD/RQD, ACK and EOD: the frames carry no data.
        if (msg.command==d50::kWSD || msg.command==d50::kRQD || msg.command==d50::kRQ1 ||
            msg.command==d50::kACK || msg.command==d50::kEOD) return;
        if ((msg.command!=d50::kDT1 && msg.command!=d50::kDAT) || msg.dataLength<=0) { bad=true; return; }
        if (msg.address>=d50::kReverbBase && msg.address+uint32_t(msg.dataLength)<=d50::kMemoryEnd) {
            // Keep user effects verbatim for file round trips. Their DSP code is not run.
            if (effects.getSize()+length>65536) { bad=true; return; }
            effects.append(raw,length);
        } else {
            if (!staged->isAddressRange(msg.address,uint32_t(msg.dataLength))) { bad=true; return; }
            hasTemp |= msg.address<d50::kTempSize;
            hasBank |= msg.address>=d50::kPatchMemoryBase;
            for (int k=0;k<msg.dataLength;++k) {
                const auto at=msg.address+uint32_t(k);
                if (at<448) touched[at]=true;
                staged->write(at,msg.data[k]);
            }
        }
        ++count;
    };
    if (size>=4 && std::memcmp(bytes,"MThd",4)==0) {
        juce::MemoryInputStream input(data,size,false);
        juce::MidiFile file;
        if (!file.readFrom(input)) { ++sysexStats.rejected; return 0; }
        juce::MidiMessageSequence events;
        for (int track=0;track<file.getNumTracks();++track) events.addSequence(*file.getTrack(track),0);
        events.sort();
        for (int i=0;i<events.getNumEvents() && !bad;++i) {
            const auto& m=events.getEventPointer(i)->message;
            if(m.isSysEx()) accept(m.getRawData(),size_t(m.getRawDataSize()));
        }
    } else {
        size_t i=0;
        while(i<size && !bad) {
            if(bytes[i]!=0xf0) { bad=true; break; }
            const auto start=i++;
            while(i<size && bytes[i]<128) ++i;
            if(i==size || bytes[i++]!=0xf7) { bad=true; break; }
            accept(bytes+start,i-start);
        }
    }
    if(bad || !count) { ++sysexStats.rejected; return 0; }
    int first=-1;
    if(hasBank) {
        libraryActive=false;
        selectedSlot=-1;
        d50Area.clearBank();
        for(int s=0;s<64;++s) if(staged->isSlotValid(s)) {
            for(int i=0;i<448;++i) if(staged->isBankByteSeen(s,i))
                d50Area.write(d50::kPatchMemoryBase+uint32_t(s*448+i),staged->getBank(s,i));
            if(first<0 && staged->isSlotComplete(s)) first=s;
        }
    }
    if(hasBank || !effects.isEmpty()) { const juce::ScopedLock lock(effectLock); effectPackets=effects; }
    if(hasTemp) {
        // Partial DT1 writes are edits. Replay only the bytes received.
        for(int i=0;i<448;++i) if(touched[size_t(i)]) d50Area.write(uint32_t(i),staged->get(i));
        libraryActive=false;
        selectedSlot=-1;
        currentPatchName=getD50PatchName();
        syncParametersFromD50Temp();
    } else if(first>=0) loadImportedBankSlot(first);
    sysexStats.accepted+=count;
    return count;
}

static juce::MemoryBlock exportArea (const ParamArea& area, uint8_t device)
{
    std::vector<uint8_t> raw ((size_t) area.size());
    area.snapshot (raw.data());
    juce::MemoryBlock mb;
    uint8_t bytes[d50::kMaxDataBytesPerMessage + 12];
    for (int off = 0; off < area.size(); off += d50::kMaxDataBytesPerMessage)
    {
        const int n = std::min (d50::kMaxDataBytesPerMessage, area.size() - off);
        const auto len = d50::buildDT1 (device, (uint32_t) off, raw.data() + off, n, bytes);
        mb.append (bytes, len);
    }
    return mb;
}

juce::MemoryBlock La50Processor::exportD50TempAsSysEx() const
{
    return exportArea (d50Area, (uint8_t) (juce::jlimit (1, 16, (int) std::lround (pSysexCh->load())) - 1));
}

// Export bank-memory addresses as native Roland DT1 packets. Never export a
// partially received patch: doing so would silently invent data for missing bytes.
static juce::MemoryBlock exportCompleteBankSlots (const ParamArea& area, uint8_t device, uint32_t base)
{
    juce::MemoryBlock mb;
    uint8_t bytes[d50::kMaxDataBytesPerMessage + 12];
    std::vector<uint8_t> raw ((size_t) area.size());
    for (int slot = 0; slot < area.numSlots(); ++slot)
    {
        if (! area.isSlotComplete (slot)) continue;
        for (int i = 0; i < area.size(); ++i) raw[(size_t) i] = area.getBank (slot, i);
        for (int off = 0; off < area.size(); off += d50::kMaxDataBytesPerMessage)
        {
            const int n = std::min (d50::kMaxDataBytesPerMessage, area.size() - off);
            const uint32_t address = base + uint32_t (slot * area.size() + off);
            const auto len = d50::buildDT1 (device, address, raw.data() + off, n, bytes);
            mb.append (bytes, len);
        }
    }
    return mb;
}

juce::MemoryBlock La50Processor::exportCompleteBanksAsSysEx() const
{
    const uint8_t dDevice = (uint8_t) (juce::jlimit (1, 16, (int) std::lround (pSysexCh->load())) - 1);
    auto mb = exportCompleteBankSlots (d50Area, dDevice, d50::kPatchMemoryBase);
    const juce::ScopedLock lock(effectLock);
    if (!effectPackets.isEmpty()) mb.append(effectPackets.getData(),effectPackets.getSize());
    return mb;
}

// ---------------------------------------------------------------------------
int La50Processor::getNumPrograms() { return firstLibraryProgram + (PrivateLibrary::get().valid ? 128 : 0); }

void La50Processor::selectLibraryPatch (int slot) noexcept
{
    const auto& library = PrivateLibrary::get();
    if (!library.valid || !juce::isPositiveAndBelow(slot, 128)) return;
    const auto& bytes = library.patches[size_t(slot)];
    for (size_t i=0; i<bytes.size(); ++i) d50Area.write(uint32_t(i),bytes[i]);
    selectedSlot=-1;
    currentProgram=firstLibraryProgram+slot;
    libraryActive=true;
}

const juce::String La50Processor::getProgramName (int index)
{
    if (index >= firstLibraryProgram && index < getNumPrograms()) {
        const int s=index-firstLibraryProgram;
        const auto& patch = PrivateLibrary::get().patches[size_t(s)];
        juce::String name;
        for(int k=0;k<18;++k) name += juce::String::charToString(d50::decodeChar(patch[d50::kPatchFactors+size_t(k)]));
        return juce::String(s<64 ? "A" : "B") + juce::String((s%64)/8+1) + juce::String(s%8+1) + "  " + name.trim();
    }
    const auto& p = params::presets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? p[(size_t) index].name : juce::String();
}

void La50Processor::setCurrentProgram (int index)
{
    if(index>=firstLibraryProgram && index<getNumPrograms()) {
        selectLibraryPatch(index-firstLibraryProgram);
        syncParametersFromD50Temp();
        currentPatchName=getProgramName(index);
        return;
    }
    const auto& list = params::presets();
    if (! juce::isPositiveAndBelow (index, (int) list.size()))
        return;
    selectedSlot=-1;
    libraryActive=false;
    currentProgram = index;
    currentPatchName = list[(size_t) index].name;
    d50Area.resetToInit();
    setD50Name (int (d50::kPatchFactors), 18, currentPatchName);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! nonPresetParams().contains (rp->getParameterID()))
                rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& [pid, value] : list[(size_t) index].values)
        if (auto* p = apvts.getParameter (pid))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    d50Area.forceParametersToArea();
}

static void saveArea (juce::XmlElement& root, const ParamArea& area, const char* tempTag, const char* bankTag)
{
    std::vector<uint8_t> raw ((size_t) area.size());
    area.snapshot (raw.data());
    root.createNewChildElement (tempTag)->setAttribute ("hex", juce::String::toHexString (raw.data(), area.size(), 0));
    auto* bank = root.createNewChildElement (bankTag);
    for (int s = 0; s < area.numSlots(); ++s)
    {
        if (! area.isSlotValid (s)) continue;
        for (int i = 0; i < area.size(); ++i) raw[(size_t) i] = area.getBank (s, i);
        auto* e = bank->createNewChildElement ("Slot");
        e->setAttribute ("index", s);
        e->setAttribute ("hex", juce::String::toHexString (raw.data(), area.size(), 0));
        if (! area.isSlotComplete (s))
        {
            // Keep coverage as a hex string of 0/1 bytes. Without this, a partially
            // received SysEx patch incorrectly becomes "complete" after state reload.
            std::vector<uint8_t> seen ((size_t) area.size());
            for (int i = 0; i < area.size(); ++i)
                seen[(size_t) i] = area.isBankByteSeen (s, i) ? 1 : 0;
            e->setAttribute ("seen", juce::String::toHexString (seen.data(), area.size(), 0));
        }
    }
}

static bool loadArea (const juce::XmlElement& root, ParamArea& area, const char* tempTag, const char* bankTag)
{
    bool haveTemp = false;
    // Remove stale user-bank slots when restoring a different DAW project. Only the
    // slots present in the incoming state are permitted to survive.
    area.clearBank();
    if (auto* d = root.getChildByName (tempTag))
    {
        juce::MemoryBlock mb;
        mb.loadFromHexString (d->getStringAttribute ("hex"));
        if ((int) mb.getSize() == area.size())
        {
            area.loadTemp (static_cast<const uint8_t*> (mb.getData()));
            haveTemp = true;
        }
    }
    if (auto* bank = root.getChildByName (bankTag))
        for (auto* e : bank->getChildIterator())
        {
            const int s = e->getIntAttribute ("index", -1);
            juce::MemoryBlock mb;
            mb.loadFromHexString (e->getStringAttribute ("hex"));
            if (! juce::isPositiveAndBelow (s, area.numSlots()) || (int) mb.getSize() != area.size())
                continue;
            if (e->hasAttribute ("seen"))
            {
                juce::MemoryBlock seen;
                seen.loadFromHexString (e->getStringAttribute ("seen"));
                if ((int) seen.getSize() != area.size()) continue; // malformed coverage
                const auto* ptr = static_cast<const uint8_t*> (seen.getData());
                bool canonical = true;
                for (int i = 0; i < area.size(); ++i)
                    if (ptr[i] > 1) { canonical = false; break; }
                if (! canonical) continue;
                area.loadSlotWithCoverage (s, static_cast<const uint8_t*> (mb.getData()), ptr);
            }
            else // previous saved-state versions stored only complete bank slots
                area.loadSlot (s, static_cast<const uint8_t*> (mb.getData()));
        }
    return haveTemp;
}

void La50Processor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement root ("La50State");
    root.setAttribute ("version", 1);
    root.setAttribute ("program", getCurrentProgram());
    root.setAttribute ("library", libraryActive.load());
    root.setAttribute ("selectedSlot", bankSlot());
    { const juce::ScopedLock lock(effectLock);
      if (!effectPackets.isEmpty()) root.setAttribute ("effects", effectPackets.toBase64Encoding()); }
    root.setAttribute ("guiRenderer", guiRenderer.load());
    root.setAttribute ("guiScale", guiScalePercent.load());
    root.setAttribute ("guiWidth", guiWidth.load());
    root.setAttribute ("guiHeight", guiHeight.load());
    root.setAttribute ("performanceMod", currentMod.load());
    root.setAttribute ("performanceBend", currentBend.load());
    root.setAttribute ("userWavesD50", getUserWaveFolder().getFullPathName());
    root.setAttribute ("patchName", currentPatchName);
    if (auto xml = apvts.copyState().createXml())
        root.addChildElement (xml.release());
    saveArea (root, d50Area, "D50Temp", "D50UserBank");
    copyXmlToBinary (root, destData);
}

void La50Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0 || sizeInBytes > 1024 * 1024)
        return;
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName ("La50State") || xml->getIntAttribute ("version") != 1)
        return;
    auto* st = xml->getChildByName (apvts.state.getType());
    if (st == nullptr)
        return;
    const auto tree = juce::ValueTree::fromXml (*st);
    if (! tree.isValid())
        return;

    const auto* temp = xml->getChildByName ("D50Temp");
    if (!temp || temp->getStringAttribute ("hex").length() != d50::kTempSize * 2 || !temp->getStringAttribute ("hex").containsOnly ("0123456789abcdefABCDEF")) return;
    juce::MemoryBlock savedEffects;
    if (xml->hasAttribute("effects")) {
        if (!savedEffects.fromBase64Encoding(xml->getStringAttribute("effects")) || savedEffects.getSize()>65536) return;
        const auto* raw=static_cast<const uint8_t*>(savedEffects.getData());
        for(size_t i=0;i<savedEffects.getSize();) {
            if(raw[i]!=0xf0) return;
            const size_t start=i++;
            while(i<savedEffects.getSize() && raw[i]<128) ++i;
            if(i==savedEffects.getSize() || raw[i++]!=0xf7) return;
            d50::Message msg;
            if(d50::parse(raw+start,i-start,msg)!=d50::ParseResult::Ok || msg.command!=d50::kDT1 ||
               msg.address<d50::kReverbBase || msg.address+uint32_t(msg.dataLength)>d50::kMemoryEnd) return;
        }
    }
    { const juce::ScopedLock lock(effectLock); effectPackets=savedEffects; }
    const bool haveD50 = loadArea (*xml, d50Area, "D50Temp", "D50UserBank");
    apvts.replaceState (tree);
    if (! haveD50) { d50Area.resetToInit(); d50Area.forceParametersToArea(); }
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, xml->getIntAttribute ("program", 0));
    libraryActive = xml->getBoolAttribute("library") && getCurrentProgram() >= firstLibraryProgram;
    const int slot=xml->getIntAttribute ("selectedSlot",-1);
    selectedSlot=juce::isPositiveAndBelow(slot,64) && d50Area.isSlotValid(slot) ? slot : -1;
    guiRenderer = juce::jlimit (0, 1, xml->getIntAttribute ("guiRenderer", 0));
    const int scale = xml->getIntAttribute ("guiScale", 100);
    guiScalePercent = (scale >= 75 && scale <= 200 && scale % 25 == 0) ? scale : 100;
    guiWidth = juce::jlimit (840, 3840, xml->getIntAttribute ("guiWidth", 1120));
    guiHeight = juce::jlimit (570, 2400, xml->getIntAttribute ("guiHeight", 760));
    currentMod = juce::jlimit (0, 127, xml->getIntAttribute ("performanceMod", 0));
    currentBend = juce::jlimit (0, 16383, xml->getIntAttribute ("performanceBend", 8192));
    pendingMod.store (currentMod.load()); pendingBend.store (currentBend.load());
    currentPatchName = xml->getStringAttribute ("patchName");
    syncParametersFromD50Temp();

    auto folderFrom = [&xml] (const char* attr)
    {
        const auto path = xml->getStringAttribute (attr);
        return path.length() > 3 && juce::CharacterFunctions::isLetter (path[0]) && path[1] == ':' && juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    };
    const auto d50Folder = folderFrom ("userWavesD50");
    const juce::ScopedLock sl (wavesLock);
    if (d50Folder != userWaveFolderD50)
    {
        userWaveFolderD50 = d50Folder;
        reloadUserWaves();
    }
}

// ---------------------------------------------------------------------------
// Patch files
static const juce::StringArray& patchFileParamIds()
{
    // The non-area parameters a patch file carries (area-bound ones travel as the raw areas).
    static const juce::StringArray ids = []
    {
        using namespace params::id;
        juce::StringArray s { d50Level, d50Pan, d50Transpose, d50KeyLow, d50KeyHigh };
        return s;
    }();
    return ids;
}

juce::File La50Processor::defaultPatchFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("IA LA D50").getChildFile ("Patches");
}

juce::Array<juce::File> La50Processor::findUserPatches() const
{
    auto files = patchFolder.isDirectory() ? patchFolder.findChildFiles (juce::File::findFiles, false, "*.la50patch")
                                           : juce::Array<juce::File>();
    files.sort();
    return files;
}

bool La50Processor::savePatchFile (const juce::File& file, const juce::String& name)
{
    juce::XmlElement root ("La50Patch");
    root.setAttribute ("version", 1);
    root.setAttribute ("name", name);
    for (auto& pid : patchFileParamIds())
        if (auto* p = apvts.getParameter (pid))
        {
            auto* e = root.createNewChildElement ("Param");
            e->setAttribute ("id", pid);
            e->setAttribute ("value", (double) p->convertFrom0to1 (p->getValue()));
        }
    std::vector<uint8_t> raw ((size_t) d50Area.size());
    d50Area.snapshot (raw.data());
    root.createNewChildElement ("D50Temp")->setAttribute ("hex", juce::String::toHexString (raw.data(), d50Area.size(), 0));
    if (! file.getParentDirectory().createDirectory())
        return false;
    if (! root.writeTo (file))
        return false;
    currentPatchName = name;
    return true;
}

bool La50Processor::loadPatchFile (const juce::File& file)
{
    if (! file.existsAsFile() || file.getSize() > 1024 * 1024)
        return false;
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("La50Patch") || xml->getIntAttribute ("version") != 1)
        return false;
    juce::MemoryBlock d50Raw;
    if (auto* d = xml->getChildByName ("D50Temp")) d50Raw.loadFromHexString (d->getStringAttribute ("hex"));
    if ((int) d50Raw.getSize() != d50Area.size())
        return false;

    d50Area.loadTemp (static_cast<const uint8_t*> (d50Raw.getData()));
    for (auto& pid : patchFileParamIds())
        if (auto* p = apvts.getParameter (pid))
        {
            float v = p->convertFrom0to1 (p->getDefaultValue());
            for (auto* e : xml->getChildWithTagNameIterator ("Param"))
                if (e->getStringAttribute ("id") == pid)
                    v = (float) e->getDoubleAttribute ("value", v);
            p->setValueNotifyingHost (p->convertTo0to1 (v));
        }
    syncParametersFromD50Temp();
    selectedSlot=-1;
    libraryActive=false;
    currentPatchName = xml->getStringAttribute ("name", file.getFileNameWithoutExtension());
    return true;
}

// ---------------------------------------------------------------------------
// User wave files
juce::String La50Processor::setUserWaveFolder (const juce::File& folder)
{
    {
        const juce::ScopedLock sl (wavesLock);
        (userWaveFolderD50) = folder;
    }
    reloadUserWaves();
    const int n = getUserWaveCount();
    juce::String s;
    s << ("D-50") << ": " << n << " user wave" << (n == 1 ? "" : "s") << " loaded";
    if (userWaveMessages.size() > 0) s << ", " << userWaveMessages.size() << " file(s) skipped";
    return s;
}

int La50Processor::getUserWaveCount () const
{
    const juce::ScopedLock sl (wavesLock);
    const auto* set = ownedWaves.get();
    return set == nullptr ? 0 : (set->countD50());
}

void La50Processor::reloadUserWaves()
{
    const juce::ScopedLock sl (wavesLock);
    auto set = std::make_unique<dc::UserWaveSet>();
    userWaveMessages.clear();
    const auto a = userwaves::loadFolder (userWaveFolderD50,  *set);
    for (auto& m : a.messages) userWaveMessages.add ("D-50 " + m);
    if (a.loaded == 0) set.reset();
    liveWaves.store (set.get());
    if (ownedWaves != nullptr)
        retiredWaves.push_back (std::move (ownedWaves));
    ownedWaves = std::move (set);
    freeRetiredWaveSets();
}

void La50Processor::freeRetiredWaveSets()
{
    const juce::ScopedLock sl (wavesLock);
    const auto* inUse = wavesInUse.load();
    retiredWaves.erase (std::remove_if (retiredWaves.begin(), retiredWaves.end(),
                                        [inUse] (const std::unique_ptr<dc::UserWaveSet>& w) { return w.get() != inUse; }),
                        retiredWaves.end());
}

juce::AudioProcessorEditor* La50Processor::createEditor()
{
    return new La50Editor (*this);
}





