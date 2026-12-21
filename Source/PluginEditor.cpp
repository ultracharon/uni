#include "PluginEditor.h"

static constexpr int kEditorW = 840;
static constexpr int kEditorH = 360;
static constexpr int kHeaderH = 40;
static constexpr int kLabelH  = 18;
static constexpr int kColW    = kEditorW / JUNO106_CONTINUOUS_COUNT;

UniAudioProcessorEditor::UniAudioProcessorEditor (UniAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    titleLabel.setText ("UNI  |  Juno-106 Editor", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (14.0f).withStyle ("Bold"));
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (titleLabel);

    midiOutputLabel.setText ("MIDI Out:", juce::dontSendNotification);
    midiOutputLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible (midiOutputLabel);

    populateMidiOutputBox();
    midiOutputBox.onChange = [this]
    {
        const int id = midiOutputBox.getSelectedId();
        if (id <= 1) { proc.closeMidiOutput(); return; }
        const auto devices = juce::MidiOutput::getAvailableDevices();
        const int idx = id - 2; // ID 1 = none, ID 2 = devices[0], etc.
        if (idx >= 0 && idx < devices.size())
            proc.openMidiOutput (devices[idx].identifier);
    };
    addAndMakeVisible (midiOutputBox);

    midiChannelLabel.setText ("Ch:", juce::dontSendNotification);
    midiChannelLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible (midiChannelLabel);

    for (int ch = 1; ch <= 16; ++ch)
        midiChannelBox.addItem (juce::String (ch), ch);
    midiChannelBox.setSelectedId (proc.midiChannel + 1, juce::dontSendNotification);
    midiChannelBox.onChange = [this]
    {
        proc.midiChannel = midiChannelBox.getSelectedId() - 1;
    };
    addAndMakeVisible (midiChannelBox);

    testButton.setButtonText ("TEST");
    testButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3a3a6e));
    testButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    testButton.onClick = [this] { proc.sendTestSysEx (0x05, 127); };
    addAndMakeVisible (testButton);

    for (int i = 0; i < JUNO106_CONTINUOUS_COUNT; ++i)
    {
        auto& s = sliders[i];
        s.setSliderStyle (juce::Slider::LinearVertical);
        s.setRange (0.0, 127.0, 1.0);
        s.setValue (proc.getParamValue (i), juce::dontSendNotification);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, kColW - 4, 16);
        s.setColour (juce::Slider::thumbColourId,      juce::Colour (0xffb0b8ff));
        s.setColour (juce::Slider::trackColourId,      juce::Colour (0xff4a4a7a));
        s.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff2a2a3e));
        s.onValueChange = [this, i]
        {
            proc.setParamValue (i, static_cast<int> (sliders[i].getValue()));
        };
        addAndMakeVisible (s);

        auto& l = labels[i];
        l.setText (JUNO106_PARAMS[i].name, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::FontOptions (9.5f));
        l.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
        addAndMakeVisible (l);
    }

    proc.addChangeListener (this);
    setSize (kEditorW, kEditorH);
}

UniAudioProcessorEditor::~UniAudioProcessorEditor()
{
    proc.removeChangeListener (this);
}

void UniAudioProcessorEditor::populateMidiOutputBox()
{
    midiOutputBox.clear (juce::dontSendNotification);
    midiOutputBox.addItem ("-- none --", 1);

    const auto devices = juce::MidiOutput::getAvailableDevices();
    for (int i = 0; i < devices.size(); ++i)
        midiOutputBox.addItem (devices[i].name, i + 2);

    if (proc.midiOutputId.isNotEmpty())
    {
        for (int i = 0; i < devices.size(); ++i)
        {
            if (devices[i].identifier == proc.midiOutputId)
            {
                midiOutputBox.setSelectedId (i + 2, juce::dontSendNotification);
                return;
            }
        }
    }
    midiOutputBox.setSelectedId (1, juce::dontSendNotification);
}

void UniAudioProcessorEditor::refreshFromProcessorState()
{
    // Update channel box
    midiChannelBox.setSelectedId (proc.midiChannel + 1, juce::dontSendNotification);

    // Update MIDI output box and ensure port is open
    populateMidiOutputBox();

    // Update all sliders
    for (int i = 0; i < JUNO106_CONTINUOUS_COUNT; ++i)
        sliders[i].setValue (proc.getParamValue (i), juce::dontSendNotification);
}

void UniAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1a1a2e));
    g.setColour (juce::Colour (0xff2a2a4e));
    for (int col : { 2, 5, 10, 11, 15 })
        g.drawVerticalLine (col * kColW, kHeaderH, kEditorH);
}

void UniAudioProcessorEditor::resized()
{
    const int sliderH = kEditorH - kHeaderH - kLabelH - 20;

    titleLabel.setBounds       (10,  10, 160, 20);
    midiOutputLabel.setBounds  (178, 12,  60, 18);
    midiOutputBox.setBounds    (240, 10, 200, 20);
    midiChannelLabel.setBounds (450, 12,  24, 18);
    midiChannelBox.setBounds   (476, 10,  55, 20);
    testButton.setBounds       (542,  8,  60, 24);

    for (int i = 0; i < JUNO106_CONTINUOUS_COUNT; ++i)
    {
        const int x = i * kColW;
        labels[i].setBounds  (x, kHeaderH,           kColW, kLabelH);
        sliders[i].setBounds (x, kHeaderH + kLabelH, kColW, sliderH);
    }
}
