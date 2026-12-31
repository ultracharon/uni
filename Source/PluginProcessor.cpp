#include "PluginProcessor.h"
#include "PluginEditor.h"


UniAudioProcessor::UniAudioProcessor()
    : AudioProcessor (BusesProperties())
{
    currentValues.fill (64);
    currentValues[16] = 0x62;
    currentValues[17] = 0x18;

    loadPersistentState();
}

UniAudioProcessor::~UniAudioProcessor()
{
    cancelDumpAll();
    closeMidiOutput();
}

void UniAudioProcessor::prepareToPlay (double, int) {}
void UniAudioProcessor::releaseResources() {}

void UniAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    bypassed = false;
    buffer.clear();

    for (const auto meta : midi)
    {
        const auto& msg = meta.getMessage();
        if (!msg.isSysEx()) continue;

        const uint8_t* d = msg.getSysExData();
        const int      sz = msg.getSysExDataSize();

        if (sz == 22 && d[0] == 0x41 && d[1] == 0x30)
        {
            for (int i = 0; i < 16; ++i)
                currentValues[i] = d[4 + i] & 0x7F;
            currentValues[16] = d[20] & 0x7F;
            currentValues[17] = d[21] & 0x7F;
            sendChangeMessage();
        }
    }
}

void UniAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    bypassed = true;
    AudioProcessor::processBlockBypassed (buffer, midi);
}

void UniAudioProcessor::setParamValue (int idx, int value)
{
    if (idx < 0 || idx >= JUNO106_PARAM_COUNT) return;
    value = juce::jlimit (JUNO106_PARAMS[idx].minVal, JUNO106_PARAMS[idx].maxVal, value);
    currentValues[idx] = value;
    sendDirectSysEx (JUNO106_PARAMS[idx].id, value);
}

int UniAudioProcessor::getParamValue (int idx) const
{
    if (idx < 0 || idx >= JUNO106_PARAM_COUNT) return 0;
    return currentValues[idx];
}

void UniAudioProcessor::sendTestSysEx (uint8_t paramId, int value)
{
    sendDirectSysEx (paramId, value);
}

void UniAudioProcessor::sendDirectSysEx (uint8_t paramId, int value)
{
    if (bypassed.load()) return;
    juce::ScopedLock sl (midiOutLock);
    if (midiOut != nullptr)
        midiOut->sendMessageNow (makeSysEx (paramId, value));
}

juce::MidiMessage UniAudioProcessor::makeSysEx (uint8_t paramId, int value) const
{
    const auto bytes = makeJuno106SysEx (paramId, value, midiChannel);
    return juce::MidiMessage (bytes.data(), 7);
}

void UniAudioProcessor::sendProgramChange (int number)
{
    juce::ScopedLock sl (midiOutLock);
    if (midiOut != nullptr)
        midiOut->sendMessageNow (juce::MidiMessage::programChange (midiChannel + 1, number & 0x7F));
}

void UniAudioProcessor::openMidiOutput (const juce::String& deviceIdentifier)
{
    juce::String outputName;
    {
        juce::ScopedLock sl (midiOutLock);
        midiOut.reset();
        midiOutputId = deviceIdentifier;
        for (const auto& info : juce::MidiOutput::getAvailableDevices())
        {
            if (info.identifier == deviceIdentifier)
            {
                midiOut    = juce::MidiOutput::openDevice (info.identifier);
                outputName = info.name;
                break;
            }
        }
    }

    midiIn.reset();
    for (const auto& info : juce::MidiInput::getAvailableDevices())
    {
        if (info.name == outputName)
        {
            midiIn = juce::MidiInput::openDevice (info.identifier, this);
            if (midiIn != nullptr)
                midiIn->start();
            break;
        }
    }

    savePersistentState();
}

void UniAudioProcessor::closeMidiOutput()
{
    if (midiIn != nullptr) { midiIn->stop(); midiIn.reset(); }
    juce::ScopedLock sl (midiOutLock);
    midiOut.reset();
}

juce::AudioProcessorEditor* UniAudioProcessor::createEditor()
{
    return new UniAudioProcessorEditor (*this);
}

void UniAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement state ("UniState");
    state.setAttribute ("midiChannel",  midiChannel);
    state.setAttribute ("midiOutputId", midiOutputId);
    state.setAttribute ("currentPatch", currentPatchNumber);
    for (int i = 0; i < JUNO106_PARAM_COUNT; ++i)
        state.setAttribute ("p" + juce::String (i), currentValues[i]);
    copyXmlToBinary (state, destData);
}

void UniAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        midiChannel        = xml->getIntAttribute    ("midiChannel",  0);
        midiOutputId       = xml->getStringAttribute ("midiOutputId", {});
        currentPatchNumber = xml->getIntAttribute    ("currentPatch", -1);
        for (int i = 0; i < JUNO106_PARAM_COUNT; ++i)
            currentValues[i] = xml->getIntAttribute ("p" + juce::String (i), 64);
        if (midiOutputId.isNotEmpty())
            openMidiOutput (midiOutputId);

        savePersistentState();
        sendChangeMessage();
    }
}

void UniAudioProcessor::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& msg)
{
    // Program Change: sent by the 106 on patch recall and on manual mode.
    // Skip during dump to avoid our own looped-back PCs updating the display.
    if (msg.isProgramChange())
    {
        const int patchNum = msg.getProgramChangeNumber();
        juce::MessageManager::callAsync ([this, patchNum]
        {
            if (!dumpActive)
            {
                currentPatchNumber = patchNum;
                sendChangeMessage();
            }
        });
        return;
    }

    if (!msg.isSysEx()) return;

    const uint8_t* d  = msg.getSysExData();
    const int      sz = msg.getSysExDataSize();

    // IPR: Roland(41) IPR-type(32) channel(0n) paramId value
    if (sz == 5 && d[0] == 0x41 && d[1] == 0x32)
    {
        const int paramId = d[3] & 0x7F;
        const int value   = d[4] & 0x7F;

        for (int i = 0; i < JUNO106_PARAM_COUNT; ++i)
        {
            if (JUNO106_PARAMS[i].id == paramId)
            {
                juce::MessageManager::callAsync ([this, i, value]
                {
                    currentValues[i] = value;
                    sendChangeMessage();
                });
                break;
            }
        }
        return;
    }

    // Manual mode: Roland(41) type(31) channel(0n) [optional: patch(pp) + 16 params + sw1 + sw2]
    // The 0x31 message may carry a full parameter snapshot (sz==22, same layout as APR)
    // or may be a bare notification (sz==3). Handle both.
    if (d[0] == 0x41 && d[1] == 0x31)
    {
        if (sz == 22)
        {
            PatchData pd;
            for (int i = 0; i < 16; ++i)
                pd.values[i] = d[4 + i] & 0x7F;
            pd.values[16] = d[20] & 0x7F;
            pd.values[17] = d[21] & 0x7F;

            juce::MessageManager::callAsync ([this, pd]
            {
                currentPatchNumber = -1;
                currentValues      = pd.values;
                savePersistentState();
                sendChangeMessage();
            });
        }
        else
        {
            juce::MessageManager::callAsync ([this]
            {
                currentPatchNumber = -1;
                sendChangeMessage();
            });
        }
        return;
    }

    // Short patch-change notification: Roland(41) type(30) channel(0n) patch(pp)
    // Sent on patch change without full parameter data (sz=4).
    if (sz == 4 && d[0] == 0x41 && d[1] == 0x30)
    {
        const int patchNum = d[3] & 0x7F;
        juce::MessageManager::callAsync ([this, patchNum]
        {
            if (!dumpActive)
            {
                currentPatchNumber = patchNum;
                sendChangeMessage();
            }
        });
        return;
    }

    // APR: Roland(41) APR-type(30) channel(0n) patch(pp) [16 sliders] sw1 sw2
    if (sz == 22 && d[0] == 0x41 && d[1] == 0x30)
    {
        const int patchNum = d[3] & 0x7F;

        PatchData pd;
        for (int i = 0; i < 16; ++i)
            pd.values[i] = d[4 + i] & 0x7F;
        pd.values[16] = d[20] & 0x7F;
        pd.values[17] = d[21] & 0x7F;

        juce::MessageManager::callAsync ([this, patchNum, pd]
        {
            if (dumpActive && patchNum < dumpTotal)
                dumpCollected[patchNum] = pd;

            currentPatchNumber = patchNum;
            currentValues = pd.values;
            savePersistentState();
            sendChangeMessage();
        });
    }
}

void UniAudioProcessor::savePersistentState() const
{
    juce::XmlElement state ("UniState");
    state.setAttribute ("midiChannel",    midiChannel);
    state.setAttribute ("midiOutputId",   midiOutputId);
    state.setAttribute ("currentPatch",   currentPatchNumber);
    for (int i = 0; i < JUNO106_PARAM_COUNT; ++i)
        state.setAttribute ("p" + juce::String (i), currentValues[i]);

    const auto file = persistentStateFile();
    file.getParentDirectory().createDirectory();
    state.writeTo (file);
}

void UniAudioProcessor::loadPersistentState()
{
    const auto file = persistentStateFile();
    if (!file.existsAsFile()) return;

    if (auto xml = juce::XmlDocument::parse (file))
    {
        midiChannel        = xml->getIntAttribute    ("midiChannel",  midiChannel);
        midiOutputId       = xml->getStringAttribute ("midiOutputId", {});
        currentPatchNumber = xml->getIntAttribute    ("currentPatch", -1);
        for (int i = 0; i < JUNO106_PARAM_COUNT; ++i)
            currentValues[i] = xml->getIntAttribute ("p" + juce::String (i), currentValues[i]);
        if (midiOutputId.isNotEmpty())
            openMidiOutput (midiOutputId);
    }
}

// --- Librarian ---

UniAudioProcessor::PatchData UniAudioProcessor::getCurrentPatch() const
{
    PatchData p;
    p.values = currentValues;
    return p;
}

void UniAudioProcessor::loadPatch (const PatchData& patch)
{
    currentValues = patch.values;

    // Build APR and push to hardware: F0 41 30 ch 00 [16 sliders] sw1 sw2 F7
    uint8_t buf[24];
    buf[0] = 0xF0;
    buf[1] = 0x41;
    buf[2] = 0x30;
    buf[3] = static_cast<uint8_t> (midiChannel & 0x0F);
    buf[4] = 0x00;
    for (int i = 0; i < 16; ++i)
        buf[5 + i] = static_cast<uint8_t> (patch.values[i] & 0x7F);
    buf[21] = static_cast<uint8_t> (patch.values[16] & 0x7F);
    buf[22] = static_cast<uint8_t> (patch.values[17] & 0x7F);
    buf[23] = 0xF7;

    {
        juce::ScopedLock sl (midiOutLock);
        if (midiOut != nullptr)
            midiOut->sendMessageNow (juce::MidiMessage (buf, 24));
    }

    savePersistentState();
    sendChangeMessage();
}

juce::MemoryBlock UniAudioProcessor::patchToSyx (const PatchData& p, int ch, int slot)
{
    juce::MemoryBlock block (24);
    auto* b = static_cast<uint8_t*> (block.getData());
    b[0] = 0xF0;
    b[1] = 0x41;
    b[2] = 0x30;
    b[3] = static_cast<uint8_t> (ch   & 0x0F);
    b[4] = static_cast<uint8_t> (slot & 0x7F);
    for (int i = 0; i < 16; ++i)
        b[5 + i] = static_cast<uint8_t> (p.values[i] & 0x7F);
    b[21] = static_cast<uint8_t> (p.values[16] & 0x7F);
    b[22] = static_cast<uint8_t> (p.values[17] & 0x7F);
    b[23] = 0xF7;
    return block;
}

std::optional<UniAudioProcessor::PatchData> UniAudioProcessor::syxToPatch (const void* data, int size)
{
    if (size < 24) return std::nullopt;
    const auto* b = static_cast<const uint8_t*> (data);
    if (b[0] != 0xF0 || b[1] != 0x41 || b[2] != 0x30 || b[23] != 0xF7)
        return std::nullopt;
    PatchData p;
    for (int i = 0; i < 16; ++i)
        p.values[i] = b[5 + i] & 0x7F;
    p.values[16] = b[21] & 0x7F;
    p.values[17] = b[22] & 0x7F;
    return p;
}

void UniAudioProcessor::startDumpAll (int numPatches)
{
    dumpCollected.assign (numPatches, PatchData{});
    dumpCurrent = 0;
    dumpTotal   = numPatches;
    dumpActive  = true;

    // Send PC 0 immediately, then the timer handles 1..N-1
    sendProgramChange (0);
    if (onDumpProgress) onDumpProgress (0, dumpTotal);
    startTimer (200);
}

void UniAudioProcessor::cancelDumpAll()
{
    dumpActive = false;
    stopTimer();
}

void UniAudioProcessor::timerCallback()
{
    if (!dumpActive) { stopTimer(); return; }

    dumpCurrent++;

    if (dumpCurrent >= dumpTotal)
    {
        // All PCs have been sent; wait this final 200 ms for the last APR,
        // then deliver results on the next tick.
        dumpActive = false;
        stopTimer();
        if (onDumpComplete) onDumpComplete (dumpCollected);
        return;
    }

    sendProgramChange (dumpCurrent);
    if (onDumpProgress) onDumpProgress (dumpCurrent, dumpTotal);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new UniAudioProcessor();
}
