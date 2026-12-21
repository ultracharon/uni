#include "PluginProcessor.h"
#include "PluginEditor.h"

UniAudioProcessor::UniAudioProcessor()
    : AudioProcessor (BusesProperties())
{
    currentValues.fill (64);
}

UniAudioProcessor::~UniAudioProcessor()
{
    closeMidiOutput();
}

void UniAudioProcessor::prepareToPlay (double, int) {}
void UniAudioProcessor::releaseResources() {}

void UniAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    buffer.clear();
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
    juce::ScopedLock sl (midiOutLock);
    if (midiOut != nullptr)
        midiOut->sendMessageNow (makeSysEx (paramId, value));
}

juce::MidiMessage UniAudioProcessor::makeSysEx (uint8_t paramId, int value) const
{
    const uint8_t data[] = {
        0xF0,
        0x41,
        0x32,
        static_cast<uint8_t> (midiChannel & 0x0F),
        paramId,
        static_cast<uint8_t> (value & 0x7F),
        0xF7
    };
    return juce::MidiMessage (data, 7);
}

void UniAudioProcessor::openMidiOutput (const juce::String& deviceIdentifier)
{
    juce::ScopedLock sl (midiOutLock);
    midiOut.reset();
    midiOutputId = deviceIdentifier;
    for (const auto& info : juce::MidiOutput::getAvailableDevices())
    {
        if (info.identifier == deviceIdentifier)
        {
            midiOut = juce::MidiOutput::openDevice (info.identifier);
            break;
        }
    }
}

void UniAudioProcessor::closeMidiOutput()
{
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
    for (int i = 0; i < JUNO106_PARAM_COUNT; ++i)
        state.setAttribute ("p" + juce::String (i), currentValues[i]);
    copyXmlToBinary (state, destData);
}

void UniAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        midiChannel  = xml->getIntAttribute    ("midiChannel",  0);
        midiOutputId = xml->getStringAttribute ("midiOutputId", {});
        for (int i = 0; i < JUNO106_PARAM_COUNT; ++i)
            currentValues[i] = xml->getIntAttribute ("p" + juce::String (i), 64);
        if (midiOutputId.isNotEmpty())
            openMidiOutput (midiOutputId);

        sendChangeMessage(); // tell the editor to refresh its UI
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new UniAudioProcessor();
}
