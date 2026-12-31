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
    juce::ComboBox   groupBox;    // A / B
    juce::ComboBox   bankBox;     // 1–8
    juce::ComboBox   patchNumBox; // 1–8

    // Switch panel — section headers
    juce::Label dcoSectionLabel;
    juce::Label vcfSectionLabel;

    // Switch 1 (0x10) — DCO range (mutually exclusive), waveforms, chorus
    juce::TextButton dco16Button;
    juce::TextButton dco8Button;
    juce::TextButton dco4Button;
    juce::TextButton dcoPulseButton;
    juce::TextButton dcoSawButton;
    juce::TextButton chorusIButton;
    juce::TextButton chorusIIButton;

    // Switch 2 (0x11) — PWM src, VCF pol, VCA mode, HPF
    juce::TextButton pwmSrcButton;
    juce::TextButton vcfPolButton;
    juce::TextButton vcaModeButton;
    juce::Label      hpfLabel;
    juce::ComboBox   hpfBox;

    // Librarian — row 2
    juce::TextButton loadButton;
    juce::TextButton saveButton;
    juce::TextButton dumpButton;
    juce::Label      statusLabel;
    juce::File       dumpFolder;
    std::unique_ptr<juce::FileChooser> fileChooser;
    bool showingTransientStatus { false };

    void populateMidiOutputBox();
    void refreshFromProcessorState();
    void setTransientStatus (const juce::String& text);
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshFromProcessorState(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UniAudioProcessorEditor)
};
