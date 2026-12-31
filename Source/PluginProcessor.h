#pragma once
#include <JuceHeader.h>
#include "Juno106Params.h"
#include <array>
#include <atomic>
#include <optional>
#include <vector>

class UniAudioProcessor : public juce::AudioProcessor,
                          public juce::ChangeBroadcaster,
                          public juce::MidiInputCallback,
                          public juce::Timer
{
public:
    UniAudioProcessor();
    ~UniAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock         (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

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
    void sendProgramChange (int number);

    // juce::MidiInputCallback
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;

    void savePersistentState() const;
    void loadPersistentState();

    int          midiChannel       { 0 };
    int          currentPatchNumber { -1 }; // set from APR pp byte; -1 = unknown
    juce::String midiOutputId;

    // --- Librarian ---
    struct PatchData { std::array<int, JUNO106_PARAM_COUNT> values {}; };

    PatchData getCurrentPatch() const;
    void      loadPatch (const PatchData& patch); // load to plugin state + push APR to hardware

    void startDumpAll (int numPatches = 128); // cycle PC 0..N-1, collect APR for each
    void cancelDumpAll();
    bool isDumpingAll() const { return dumpActive; }

    std::function<void(int done, int total)>     onDumpProgress;
    std::function<void(std::vector<PatchData>)>  onDumpComplete;

    static juce::MemoryBlock        patchToSyx (const PatchData& p, int ch, int slot);
    static std::optional<PatchData> syxToPatch (const void* data, int size);

private:
    std::unique_ptr<juce::MidiOutput> midiOut;
    std::unique_ptr<juce::MidiInput>  midiIn;
    juce::CriticalSection             midiOutLock;
    std::array<int, JUNO106_PARAM_COUNT> currentValues;
    std::atomic<bool>                 bypassed { false };

    juce::MidiMessage makeSysEx (uint8_t paramId, int value) const;
    void sendDirectSysEx (uint8_t paramId, int value);
    // Dump state — all accessed on the message thread only
    bool dumpActive  { false };
    int  dumpCurrent { 0 };
    int  dumpTotal   { 0 };
    std::vector<PatchData> dumpCollected;
    void timerCallback() override;

    static juce::File persistentStateFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Application Support/Uni/state.xml");
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UniAudioProcessor)
};
