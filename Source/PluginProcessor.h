#pragma once
#include <JuceHeader.h>
#include "Juno106Params.h"
#include <array>
#include <atomic>

class UniAudioProcessor : public juce::AudioProcessor,
                          public juce::ChangeBroadcaster
{
public:
    UniAudioProcessor();
    ~UniAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override              { return true; }

    bool   isMidiEffect()         const noexcept override { return true; }
    const  juce::String getName() const override           { return JucePlugin_Name; }
    bool   acceptsMidi()          const override           { return true; }
    bool   producesMidi()         const override           { return true; }
    double getTailLengthSeconds() const override           { return 0.0; }

    int  getNumPrograms()                             override { return 1; }
    int  getCurrentProgram()                          override { return 0; }
    void setCurrentProgram (int)                      override {}
    const juce::String getProgramName (int)           override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void setParamValue (int paramIndex, int value);
    int  getParamValue (int paramIndex) const;

    void openMidiOutput (const juce::String& deviceIdentifier);
    void closeMidiOutput();
    void sendTestSysEx (uint8_t paramId, int value);

    int          midiChannel  { 0 };
    juce::String midiOutputId;

private:
    std::unique_ptr<juce::MidiOutput> midiOut;
    juce::CriticalSection             midiOutLock;
    std::array<int, JUNO106_PARAM_COUNT> currentValues;

    juce::MidiMessage makeSysEx (uint8_t paramId, int value) const;
    void sendDirectSysEx (uint8_t paramId, int value);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UniAudioProcessor)
};
