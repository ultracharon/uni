#include "PluginEditor.h"


static constexpr int kEditorW      = 840;
static constexpr int kHeader1H     = 40;   // row 1: title + patch selector
static constexpr int kHeader2H     = 26;   // row 2: librarian controls
static constexpr int kSliderTopY   = kHeader1H + kHeader2H; // 66
static constexpr int kEditorH      = 386;  // slider area bottom; keeps sliderH = 282
static constexpr int kLabelH       = 18;
static constexpr int kColW         = kEditorW / JUNO106_CONTINUOUS_COUNT;
static constexpr int kSwitchPanelH = 90;
static constexpr int kTotalH       = kEditorH + kSwitchPanelH; // 476
static constexpr int kSwSep        = 378;

UniAudioProcessorEditor::UniAudioProcessorEditor (UniAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    titleLabel.setText ("UNI  |  Juno-106", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (14.0f).withStyle ("Bold"));
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (titleLabel);

    // Patch selector — row 1: A/B | bank 1-8 | patch 1-8
    // id=0 (nothing selected) displays "--" via setTextWhenNothingSelected
    groupBox.addItem ("A", 1);
    groupBox.addItem ("B", 2);
    groupBox.setTextWhenNothingSelected ("--");
    for (int i = 1; i <= 8; ++i)
    {
        bankBox.addItem    (juce::String (i), i);
        patchNumBox.addItem (juce::String (i), i);
    }
    bankBox.setTextWhenNothingSelected    ("--");
    patchNumBox.setTextWhenNothingSelected ("--");

    {
        const int n = proc.currentPatchNumber;
        if (n < 0 || n > 127)
        {
            groupBox.setSelectedId    (0, juce::dontSendNotification);
            bankBox.setSelectedId     (0, juce::dontSendNotification);
            patchNumBox.setSelectedId (0, juce::dontSendNotification);
        }
        else
        {
            const int rem = n % 64;
            groupBox.setSelectedId    (n < 64 ? 1 : 2, juce::dontSendNotification);
            bankBox.setSelectedId     (rem / 8 + 1,    juce::dontSendNotification);
            patchNumBox.setSelectedId (rem % 8 + 1,    juce::dontSendNotification);
        }
    }

    auto sendPatchPC = [this]
    {
        const int gid = groupBox.getSelectedId();    // 1=A, 2=B, 0=none
        const int bid = bankBox.getSelectedId();     // 1-8, 0=none
        const int pid = patchNumBox.getSelectedId(); // 1-8, 0=none
        if (gid == 0 || bid == 0 || pid == 0) return;
        const int patchNum = (gid == 2 ? 64 : 0) + (bid - 1) * 8 + (pid - 1);
        proc.sendProgramChange (patchNum);
    };
    groupBox.onChange    = sendPatchPC;
    bankBox.onChange     = sendPatchPC;
    patchNumBox.onChange = sendPatchPC;

    addAndMakeVisible (groupBox);
    addAndMakeVisible (bankBox);
    addAndMakeVisible (patchNumBox);

    midiOutputLabel.setText ("MIDI Out:", juce::dontSendNotification);
    midiOutputLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible (midiOutputLabel);

    populateMidiOutputBox();
    midiOutputBox.onChange = [this]
    {
        const int id = midiOutputBox.getSelectedId();
        if (id <= 1) { proc.closeMidiOutput(); return; }
        const auto devices = juce::MidiOutput::getAvailableDevices();
        const int idx = id - 2;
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

    // --- Librarian buttons — row 2 ---
    static const juce::Colour kLibBtnCol { 0xff2a2a4e };

    auto setupLibBtn = [&](juce::TextButton& btn, const juce::String& text)
    {
        btn.setButtonText (text);
        btn.setColour (juce::TextButton::buttonColourId,   kLibBtnCol);
        btn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4a4a7e));
        btn.setColour (juce::TextButton::textColourOffId,  juce::Colours::lightgrey);
        btn.setColour (juce::TextButton::textColourOnId,   juce::Colours::white);
        addAndMakeVisible (btn);
    };

    setupLibBtn (loadButton, "Load");
    setupLibBtn (saveButton, "Save");
    setupLibBtn (dumpButton, "Dump All");

    loadButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Load Patch",
            juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
            "*.syx");
        fileChooser->launchAsync (
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                const auto results = fc.getResults();
                if (results.isEmpty()) return;
                const auto file = results[0];
                if (!file.existsAsFile()) return;

                juce::MemoryBlock data;
                if (!file.loadFileAsData (data)) return;

                if (auto patch = UniAudioProcessor::syxToPatch (data.getData(), (int) data.getSize()))
                {
                    proc.loadPatch (*patch);
                    setTransientStatus ("Loaded: " + file.getFileNameWithoutExtension());
                }
                else
                {
                    setTransientStatus ("Error: not a valid patch");
                }
            });
    };

    saveButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Save Patch",
            juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                .getChildFile ("Untitled.syx"),
            "*.syx");
        fileChooser->launchAsync (
            juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                const auto results = fc.getResults();
                if (results.isEmpty()) return;
                const auto file = results[0].withFileExtension (".syx");
                const auto patch = proc.getCurrentPatch();
                const auto data  = UniAudioProcessor::patchToSyx (patch, proc.midiChannel, 0);
                if (file.replaceWithData (data.getData(), data.getSize()))
                    setTransientStatus ("Saved: " + file.getFileNameWithoutExtension());
                else
                    setTransientStatus ("Error: could not write file");
            });
    };

    dumpButton.onClick = [this]
    {
        if (proc.isDumpingAll())
        {
            proc.cancelDumpAll();
            dumpButton.setButtonText ("Dump All");
            groupBox.setEnabled (true);
            bankBox.setEnabled (true);
            patchNumBox.setEnabled (true);
            setTransientStatus ("Dump cancelled");
            return;
        }

        fileChooser = std::make_unique<juce::FileChooser> (
            "Choose folder for patch dump",
            juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
        fileChooser->launchAsync (
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this] (const juce::FileChooser& fc)
            {
                const auto results = fc.getResults();
                if (results.isEmpty()) return;
                dumpFolder = results[0];
                dumpButton.setButtonText ("Cancel");
                groupBox.setEnabled (false);
                bankBox.setEnabled (false);
                patchNumBox.setEnabled (false);
                showingTransientStatus = false;
                statusLabel.setText ("Dumping 0/128...", juce::dontSendNotification);
                proc.startDumpAll (128);
            });
    };

    proc.onDumpProgress = [this] (int done, int total)
    {
        statusLabel.setText ("Dumping " + juce::String (done) + "/" + juce::String (total) + "...",
                              juce::dontSendNotification);
    };

    proc.onDumpComplete = [this] (std::vector<UniAudioProcessor::PatchData> patches)
    {
        dumpButton.setButtonText ("Dump All");
        groupBox.setEnabled (true);
        bankBox.setEnabled (true);
        patchNumBox.setEnabled (true);
        int saved = 0;
        for (int i = 0; i < (int) patches.size(); ++i)
        {
            const juce::String name = juce::String::formatted ("%03d", i);
            const auto file = dumpFolder.getChildFile (name + ".syx");
            const auto data = UniAudioProcessor::patchToSyx (patches[i], 0, i);
            if (file.replaceWithData (data.getData(), data.getSize()))
                ++saved;
        }
        setTransientStatus ("Dump complete: " + juce::String (saved) + " patches");
    };

    statusLabel.setFont (juce::FontOptions (10.5f));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff9090c0));
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (statusLabel);

    // --- Sliders ---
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

    // --- Switch panel ---
    static const juce::Colour kSectionCol { 0xff8888cc };
    static const juce::Colour kBtnOff     { 0xff252538 };
    static const juce::Colour kBtnOn      { 0xff6060b8 };

    auto setupSectionLabel = [&](juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
        l.setColour (juce::Label::textColourId, kSectionCol);
        addAndMakeVisible (l);
    };

    auto setupBtn = [&](juce::TextButton& btn, const juce::String& text, bool on)
    {
        btn.setButtonText (text);
        btn.setClickingTogglesState (true);
        btn.setToggleState (on, juce::dontSendNotification);
        btn.setColour (juce::TextButton::buttonColourId,   kBtnOff);
        btn.setColour (juce::TextButton::buttonOnColourId, kBtnOn);
        btn.setColour (juce::TextButton::textColourOffId,  juce::Colours::grey);
        btn.setColour (juce::TextButton::textColourOnId,   juce::Colours::white);
        addAndMakeVisible (btn);
    };

    setupSectionLabel (dcoSectionLabel, "DCO");
    setupSectionLabel (vcfSectionLabel, "VCF / VCA / FX");

    const int sw1Init = proc.getParamValue (16);

    setupBtn (dco16Button, "16'", sw1Get16 (sw1Init) != 0);
    dco16Button.onClick = [this]
    {
        if (dco16Button.getToggleState())
        {
            dco8Button.setToggleState (false, juce::dontSendNotification);
            dco4Button.setToggleState (false, juce::dontSendNotification);
        }
        int v = sw1Set16 (proc.getParamValue (16), dco16Button.getToggleState() ? 1 : 0);
        proc.setParamValue (16, sw1Set8 (sw1Set4 (v, 0), 0));
    };

    setupBtn (dco8Button, "8'", sw1Get8 (sw1Init) != 0);
    dco8Button.onClick = [this]
    {
        if (dco8Button.getToggleState())
        {
            dco16Button.setToggleState (false, juce::dontSendNotification);
            dco4Button.setToggleState  (false, juce::dontSendNotification);
        }
        int v = sw1Set8 (proc.getParamValue (16), dco8Button.getToggleState() ? 1 : 0);
        proc.setParamValue (16, sw1Set16 (sw1Set4 (v, 0), 0));
    };

    setupBtn (dco4Button, "4'", sw1Get4 (sw1Init) != 0);
    dco4Button.onClick = [this]
    {
        if (dco4Button.getToggleState())
        {
            dco16Button.setToggleState (false, juce::dontSendNotification);
            dco8Button.setToggleState  (false, juce::dontSendNotification);
        }
        int v = sw1Set4 (proc.getParamValue (16), dco4Button.getToggleState() ? 1 : 0);
        proc.setParamValue (16, sw1Set16 (sw1Set8 (v, 0), 0));
    };

    setupBtn (dcoPulseButton, "Pulse", sw1GetPulse (sw1Init) != 0);
    dcoPulseButton.onClick = [this]
    {
        proc.setParamValue (16, sw1SetPulse (proc.getParamValue (16), dcoPulseButton.getToggleState() ? 1 : 0));
    };

    setupBtn (dcoSawButton, "Saw", sw1GetSaw (sw1Init) != 0);
    dcoSawButton.onClick = [this]
    {
        proc.setParamValue (16, sw1SetSaw (proc.getParamValue (16), dcoSawButton.getToggleState() ? 1 : 0));
    };

    setupBtn (chorusIButton, "Chorus I", sw1GetChorusI (sw1Init) != 0);
    chorusIButton.onClick = [this]
    {
        if (chorusIButton.getToggleState())
            chorusIIButton.setToggleState (false, juce::dontSendNotification);
        int v = chorusIButton.getToggleState() ? sw1SetChorusI (proc.getParamValue (16))
                                               : sw1SetChorusOff (proc.getParamValue (16));
        proc.setParamValue (16, v);
    };

    setupBtn (chorusIIButton, "Chorus II", sw1GetChorusII (sw1Init) != 0);
    chorusIIButton.onClick = [this]
    {
        if (chorusIIButton.getToggleState())
            chorusIButton.setToggleState (false, juce::dontSendNotification);
        int v = chorusIIButton.getToggleState() ? sw1SetChorusII (proc.getParamValue (16))
                                                : sw1SetChorusOff (proc.getParamValue (16));
        proc.setParamValue (16, v);
    };

    const int sw2Init = proc.getParamValue (17);

    setupBtn (pwmSrcButton, "PWM Man", sw2GetPwmSrc (sw2Init) != 0);
    pwmSrcButton.onClick = [this]
    {
        proc.setParamValue (17, sw2SetPwmSrc (proc.getParamValue (17), pwmSrcButton.getToggleState() ? 1 : 0));
    };

    setupBtn (vcfPolButton, "VCF Inv", sw2GetVcfPol (sw2Init) != 0);
    vcfPolButton.onClick = [this]
    {
        proc.setParamValue (17, sw2SetVcfPol (proc.getParamValue (17), vcfPolButton.getToggleState() ? 1 : 0));
    };

    setupBtn (vcaModeButton, "VCA Gate", sw2GetVcaMode (sw2Init) != 0);
    vcaModeButton.onClick = [this]
    {
        proc.setParamValue (17, sw2SetVcaMode (proc.getParamValue (17), vcaModeButton.getToggleState() ? 1 : 0));
    };

    hpfLabel.setText ("HPF", juce::dontSendNotification);
    hpfLabel.setFont (juce::FontOptions (9.5f));
    hpfLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    hpfLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (hpfLabel);

    hpfBox.addItem ("Off", 1);
    hpfBox.addItem ("1",   2);
    hpfBox.addItem ("2",   3);
    hpfBox.addItem ("3",   4);
    hpfBox.setSelectedId (sw2GetHpf (sw2Init) + 1, juce::dontSendNotification);
    hpfBox.onChange = [this]
    {
        proc.setParamValue (17, sw2SetHpf (proc.getParamValue (17), hpfBox.getSelectedId() - 1));
    };
    addAndMakeVisible (hpfBox);

    proc.addChangeListener (this);
    setSize (kEditorW, kTotalH);
}

UniAudioProcessorEditor::~UniAudioProcessorEditor()
{
    proc.removeChangeListener (this);
    proc.cancelDumpAll();
    proc.onDumpProgress = nullptr;
    proc.onDumpComplete = nullptr;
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

void UniAudioProcessorEditor::setTransientStatus (const juce::String& text)
{
    showingTransientStatus = true;
    statusLabel.setText (text, juce::dontSendNotification);

    juce::Component::SafePointer<UniAudioProcessorEditor> safe (this);
    juce::Timer::callAfterDelay (3000, [safe]
    {
        if (safe != nullptr)
        {
            safe->showingTransientStatus = false;
            safe->statusLabel.setText ({}, juce::dontSendNotification);
        }
    });
}

void UniAudioProcessorEditor::refreshFromProcessorState()
{
    midiChannelBox.setSelectedId (proc.midiChannel + 1, juce::dontSendNotification);
    populateMidiOutputBox();

    // Update three-part patch selector
    const int n = proc.currentPatchNumber;
    if (n < 0 || n > 127)
    {
        groupBox.setSelectedId    (0, juce::dontSendNotification);
        bankBox.setSelectedId     (0, juce::dontSendNotification);
        patchNumBox.setSelectedId (0, juce::dontSendNotification);
    }
    else
    {
        const int rem = n % 64;
        groupBox.setSelectedId    (n < 64 ? 1 : 2, juce::dontSendNotification);
        bankBox.setSelectedId     (rem / 8 + 1,    juce::dontSendNotification);
        patchNumBox.setSelectedId (rem % 8 + 1,    juce::dontSendNotification);
    }

    for (int i = 0; i < JUNO106_CONTINUOUS_COUNT; ++i)
        sliders[i].setValue (proc.getParamValue (i), juce::dontSendNotification);

    const int sw1 = proc.getParamValue (16);
    dco16Button.setToggleState    (sw1Get16      (sw1) != 0, juce::dontSendNotification);
    dco8Button.setToggleState     (sw1Get8       (sw1) != 0, juce::dontSendNotification);
    dco4Button.setToggleState     (sw1Get4       (sw1) != 0, juce::dontSendNotification);
    dcoPulseButton.setToggleState (sw1GetPulse   (sw1) != 0, juce::dontSendNotification);
    dcoSawButton.setToggleState   (sw1GetSaw     (sw1) != 0, juce::dontSendNotification);
    chorusIButton.setToggleState  (sw1GetChorusI  (sw1) != 0, juce::dontSendNotification);
    chorusIIButton.setToggleState (sw1GetChorusII (sw1) != 0, juce::dontSendNotification);

    const int sw2 = proc.getParamValue (17);
    pwmSrcButton.setToggleState   (sw2GetPwmSrc  (sw2) != 0, juce::dontSendNotification);
    vcfPolButton.setToggleState   (sw2GetVcfPol  (sw2) != 0, juce::dontSendNotification);
    vcaModeButton.setToggleState  (sw2GetVcaMode (sw2) != 0, juce::dontSendNotification);
    hpfBox.setSelectedId          (sw2GetHpf     (sw2) + 1,  juce::dontSendNotification);
}

void UniAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1a1a2e));

    // Subtle separator between row 1 and row 2 of header
    g.setColour (juce::Colour (0xff252540));
    g.drawHorizontalLine (kHeader1H, 0.0f, (float) kEditorW);

    // Vertical group separators across slider area
    g.setColour (juce::Colour (0xff2a2a4e));
    for (int col : { 2, 5, 10, 11, 15 })
        g.drawVerticalLine (col * kColW, kSliderTopY, kEditorH);

    // Separator between sliders and switch panel
    g.setColour (juce::Colour (0xff3a3a5e));
    g.drawHorizontalLine (kEditorH, 0.0f, (float) kEditorW);
    g.drawVerticalLine (kSwSep, kEditorH + 4, kTotalH - 4);
}

void UniAudioProcessorEditor::resized()
{
    const int sliderH = kEditorH - kSliderTopY - kLabelH - 20;

    // --- Row 1: title | A/B | bank | patch ---
    titleLabel.setBounds  ( 10, 11, 150, 18);
    groupBox.setBounds     (165, 10,  76, 20);
    bankBox.setBounds      (244, 10,  70, 20);
    patchNumBox.setBounds  (317, 10,  70, 20);

    // --- Row 2: MIDI settings + librarian controls ---
    midiOutputLabel.setBounds  ( 10, 43,  55, 20);
    midiOutputBox.setBounds    ( 68, 42, 165, 20);
    midiChannelLabel.setBounds (238, 44,  24, 16);
    midiChannelBox.setBounds   (265, 42,  50, 20);
    loadButton.setBounds       (326, 43,  50, 20);
    saveButton.setBounds       (380, 43,  50, 20);
    dumpButton.setBounds       (434, 43,  72, 20);
    statusLabel.setBounds      (515, 45, 320, 16);

    // --- Sliders ---
    for (int i = 0; i < JUNO106_CONTINUOUS_COUNT; ++i)
    {
        const int x = i * kColW;
        labels[i].setBounds  (x, kSliderTopY,           kColW, kLabelH);
        sliders[i].setBounds (x, kSliderTopY + kLabelH, kColW, sliderH);
    }

    // --- Switch panel ---
    const int sy = kEditorH + 8;
    const int ly = sy + 18;
    const int cy = sy + 34;
    const int ch = 22;

    dcoSectionLabel.setBounds ( 10, sy,  50, 14);
    vcfSectionLabel.setBounds (424, sy, 130, 14);

    dco16Button.setBounds     ( 10, cy,  40, ch);
    dco8Button.setBounds      ( 54, cy,  36, ch);
    dco4Button.setBounds      ( 94, cy,  36, ch);
    dcoPulseButton.setBounds  (142, cy,  50, ch);
    dcoSawButton.setBounds    (196, cy,  44, ch);
    chorusIButton.setBounds   (252, cy,  66, ch);
    chorusIIButton.setBounds  (322, cy,  72, ch);

    pwmSrcButton.setBounds    (424, cy,  78, ch);
    vcfPolButton.setBounds    (506, cy,  66, ch);
    vcaModeButton.setBounds   (576, cy,  76, ch);
    hpfLabel.setBounds        (662, ly,  60, 14);
    hpfBox.setBounds          (662, cy, 100, ch);
}
