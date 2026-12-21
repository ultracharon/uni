#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class UniAudioProcessorEditor : public juce::AudioProcessorEditor,
                                 public juce::ChangeListener
{
public:
    explicit UniAudioProcessorEditor (UniAudioProcessor&);
    ~UniAudioProcessorEditor() override;

    void paint  (juce::Graphics&) override;
    void resized() override;

private:
    UniAudioProcessor& proc;

    std::array<juce::Slider, JUNO106_CONTINUOUS_COUNT> sliders;
    std::array<juce::Label,  JUNO106_CONTINUOUS_COUNT> labels;

    juce::ComboBox   midiOutputBox;
    juce::Label      midiOutputLabel;
    juce::ComboBox   midiChannelBox;
    juce::Label      midiChannelLabel;
    juce::Label      titleLabel;
    juce::TextButton testButton;

    void populateMidiOutputBox();
    void refreshFromProcessorState();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshFromProcessorState(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UniAudioProcessorEditor)
};
