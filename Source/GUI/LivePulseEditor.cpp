#include "LivePulseEditor.h"

namespace lp
{
class LivePulseEditor::Content final : public ControlGroup
{
public:
    Content (LivePulseEditor& e, LivePulseProcessorBase& p)
        : ControlGroup (p), editor (e), visualizer (p), stereoView (p), meter (p), advancedPanel (p), browser (p)
    {
        const bool midi = p.isMidiFx();
        const auto teal = Theme::rate;

        // Top bar
        for (auto* b : { &previous, &presetName, &next, &saveButton, &advancedButton, &learnRate, &trigger }) addAndMakeVisible (*b);
        previous.setTitle ("Previous preset");
        next.setTitle ("Next preset");
        previous.onClick = [this] { proc.presets.step (-1); };
        next.onClick = [this] { proc.presets.step (1); };
        presetName.onClick = [this] { toggleBrowser (false); };
        saveButton.onClick = [this] { toggleBrowser (true); };
        advancedButton.onClick = [this] { editor.setAdvancedOpen (! editor.advanced); };
        browser.onClose = [this] { browser.setVisible (false); };
        bypass = add (Bypass);

        // Pulse
        rate = add (Rate, "RATE", teal);
        depth = add (Depth, "DEPTH");
        for (auto [i, name] : { std::pair { RateStart, "RATE START" }, { RateEnd, "RATE END" } }) smallKnobs.push_back (add (i, name, teal));
        for (auto [i, name] : { std::pair { Attack, "ATTACK" }, { Decay, "DECAY" }, { Release, "RELEASE" } }) smallKnobs.push_back (add (i, name));
        shape = add (Shape, "Waveform");
        trigMode = add (TrigMode, "Trigger");
        division = add (Division, "Division");
        sync = add (Sync, "SYNC");
        learnRate.setTooltip ("Click, then move a knob on your controller to control RATE. Click again to cancel. Right-click any other knob for the same function.");
        learnRate.onClick = [this]
        {
            auto& l = proc.engine.learn;
            if (l.getLearningParam() == Rate) l.cancel(); else l.start (Rate);
        };
        trigger.setTooltip ("Starts the pulse envelope by hand");
        trigger.setTriggeredOnMouseDown (true);
        trigger.onClick = [this] { proc.engine.requestManualTrigger(); };

        // Stereo
        if (! midi) stereo.push_back (add (Width, "WIDTH"));
        stereo.push_back (add (Pan, "PAN"));
        if (! midi) stereo.push_back (add (Balance, "BALANCE"));
        stereo.push_back (add (StereoDepth, midi ? "MOVEMENT" : "STEREO DEPTH", teal));
        stereo.push_back (add (StereoPhase, "PHASE", teal));
        if (midi) stereo.push_back (add (PanCcNum, "PAN CC"));
        stereoSwitch = midi ? add (PanCcOn, "SEND PAN CC") : add (Mono, "MONO");

        // Modulation
        for (int n = 0; n < 2; ++n)
        {
            const int o = n * kLfoStride;
            auto& l = lfo[size_t (n)];
            for (auto [i, name] : { std::pair { Lfo1Rate, "Rate" }, { Lfo1Depth, "Depth" }, { Lfo1Phase, "Phase" }, { Lfo1Offset, "Offset" } }) l.push_back (add (i + o, name, teal));
            for (auto [i, name] : { std::pair { Lfo1Wave, "Waveform" }, { Lfo1Div, "Division" }, { Lfo1Sync, "Sync" }, { Lfo1Retrig, "Retrigger" } }) l.push_back (add (i + o, name));
            const int q = n * kEnvStride;
            auto& e2 = env[size_t (n)];
            for (auto [i, name] : { std::pair { Env1Attack, "Attack" }, { Env1Decay, "Decay" }, { Env1Sustain, "Sustain" }, { Env1Release, "Release" }, { Env1Curve, "Curve" } }) e2.push_back (add (i + q, name));
            e2.push_back (add (Env1Trig + q, "Trigger"));
            e2.push_back (add (Env1Retrig + q, "Retrigger"));
        }

        // Tone & level: what the MIDI FX cannot do is not shown there
        if (midi)
        {
            for (auto [knob, num, on, n1, n2] : { std::tuple { FiltFreq, FreqCcNum, FreqCcOn, "FREQUENCY", "FREQ CC" }, { FiltRes, ResCcNum, ResCcOn, "RESONANCE", "RES CC" }, { OutputGain, CcNum, MidiRun, "LEVEL", "PULSE CC" } })
            {
                toneKnobs.push_back (add (knob, n1));
                toneKnobs.push_back (add (num, n2, teal));
                toneSwitches.push_back (add (on, on == MidiRun ? "Send Pulse" : on == FreqCcOn ? "Send Freq" : "Send Res"));
            }
        }
        else
        {
            for (auto [i, name] : { std::pair { LowCutFreq, "LOW CUT" }, { HighCutFreq, "HIGH CUT" }, { FiltFreq, "FREQUENCY" }, { FiltRes, "RESONANCE" }, { InputGain, "INPUT" }, { Mix, "MIX" }, { OutputGain, "OUTPUT" } })
                toneKnobs.push_back (add (i, name));
            toneSwitches = { add (LowCutOn, "Low Cut"), add (HighCutOn, "High Cut") };
            toneChoices = { add (LowCutSlope, "Low Cut slope"), add (HighCutSlope, "High Cut slope"), add (FiltMode, "Filter mode") };
        }

        for (auto* c : std::initializer_list<juce::Component*> { &visualizer, &stereoView, &meter }) addAndMakeVisible (*c);
        addChildComponent (advancedPanel);
        addChildComponent (browser);
        setWantsKeyboardFocus (true);
    }

    void refresh() override
    {
        ControlGroup::refresh();
        for (LiveComponent* l : std::initializer_list<LiveComponent*> { &visualizer, &stereoView, &meter }) l->refresh();
        if (advancedPanel.isVisible()) advancedPanel.refresh();

        const auto& learn = proc.engine.learn;
        const int p = learn.getLearningParam();
        juce::String s;
        if (p >= 0)
        {
            s = "MIDI LEARN: move a controller for " + juce::String (paramDef (p).name);
            if (const int cc = learn.getConflictingCc(); cc >= 0)
                s = "CC " + juce::String (cc) + " is generated by LIVE PULSE. Use another knob.";
        }
        else if (const auto m = proc.engine.mappings.findForParam (Rate); m.isUsed())
            s = "RATE = CC " + juce::String (m.cc) + (m.channel == 0 ? juce::String (", any channel") : ", channel " + juce::String (m.channel));
        if (s != learnStatus) { learnStatus = s; repaint (0, 0, getWidth(), 52); }
        learnRate.setToggleState (p == Rate, juce::dontSendNotification);
        learnRate.setButtonText (p == Rate ? "CANCEL" : "MIDI LEARN");
    }
    void refreshSlow()
    {
        presetName.setButtonText (proc.presets.getCurrentName() + (proc.presets.isModified() ? " *" : ""));
        advancedButton.setToggleState (editor.advanced, juce::dontSendNotification);
        advancedPanel.setVisible (editor.advanced);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::background);
        g.setGradientFill ({ juce::Colour (0xff2c3034), 0, 0, juce::Colour (0xff1e2124), 0, 52, false });
        g.fillRect (0, 0, getWidth(), 52);
        g.setColour (Theme::panelEdge);
        g.drawHorizontalLine (52, 0, float (getWidth()));

        g.setFont (Theme::font (23.0f, true).withExtraKerningFactor (0.06f));
        g.setColour (Theme::text);
        g.drawText ("LIVE", 16, 0, 60, 52, juce::Justification::centredLeft);
        g.setColour (Theme::pulse);
        g.drawText ("PULSE", 74, 0, 90, 52, juce::Justification::centredLeft);
        const auto badge = juce::Rectangle<float> (166, 17, 66, 18);
        g.setColour (Theme::metal);
        g.drawRoundedRectangle (badge, 3.0f, 1.0f);
        g.setFont (Theme::font (11.0f, true));
        g.drawText (proc.isMidiFx() ? "MIDI FX" : "AUDIO FX", badge, juce::Justification::centred);
        g.setFont (Theme::font (12.0f));
        g.setColour (proc.engine.learn.getLearningParam() >= 0 ? Theme::warn : Theme::textDim);
        g.drawFittedText (learnStatus, 652, 0, 238, 52, juce::Justification::centredLeft, 2);

        drawPanel (g, pulseArea, "PULSE");
        drawPanel (g, centreArea, {});
        drawPanel (g, stereoArea, proc.isMidiFx() ? "STEREO (PAN CC)" : "STEREO");
        for (int i = 0; i < 2; ++i)
        {
            drawPanel (g, lfoArea[i], "LFO " + juce::String (i + 1));
            drawPanel (g, envArea[i], "ENVELOPE " + juce::String (i + 1));
        }
        drawPanel (g, toneArea, "TONE & LEVEL");
    }

    void resized() override
    {
        previous.setBounds (250, 14, 26, 24);
        presetName.setBounds (280, 14, 236, 24);
        next.setBounds (520, 14, 26, 24);
        saveButton.setBounds (554, 14, 80, 24);
        advancedButton.setBounds (900, 14, 100, 24);
        bypass->setBounds (1016, 14, 96, 24);

        // Upper row
        pulseArea = { 8, 60, 372, 316 };
        centreArea = { 388, 60, 404, 316 };
        stereoArea = { 800, 60, 312, 316 };
        rate->setBounds (22, 84, 128, 128);
        learnRate.setBounds (38, 216, 96, 22);
        depth->setBounds (156, 84, 104, 118);
        shape->setBounds (272, 88, 96, 38);
        trigMode->setBounds (272, 132, 96, 38);
        division->setBounds (272, 176, 96, 38);
        sync->setBounds (272, 218, 96, 22);
        trigger.setBounds (160, 216, 96, 22);
        for (size_t i = 0; i < smallKnobs.size(); ++i) smallKnobs[i]->setBounds (16 + int (i) * 71, 262, 70, 96);
        visualizer.setBounds (centreArea.reduced (10));

        const int n = int (stereo.size());
        for (int i = 0; i < n; ++i)
        {
            const bool top = i < 3;
            stereo[size_t (i)]->setBounds (812 + (i % 3) * 98, top ? 82 : 172, 92, 86);
        }
        stereoSwitch->setBounds (n > 4 ? 1010 : 912, 202, 98, 24);
        stereoView.setBounds (812, 262, 288, 104);

        // Lower row
        for (int i = 0; i < 2; ++i)
        {
            const int y = 384 + i * 126;
            lfoArea[i] = { 8, y, 392, 120 };
            envArea[i] = { 408, y, 346, 120 };
            auto& l = lfo[size_t (i)];
            for (int k = 0; k < 4; ++k) l[size_t (k)]->setBounds (14 + k * 60, y + 26, 60, 86);
            l[4]->setBounds (264, y + 10, 126, 38);
            l[5]->setBounds (264, y + 52, 126, 38);
            l[6]->setBounds (257, y + 93, 60, 20);
            l[7]->setBounds (318, y + 93, 80, 20);
            auto& e2 = env[size_t (i)];
            for (int k = 0; k < 5; ++k) e2[size_t (k)]->setBounds (412 + k * 50, y + 30, 50, 82);
            e2[5]->setBounds (666, y + 26, 82, 38);
            e2[6]->setBounds (666, y + 76, 84, 20);
        }
        toneArea = { 762, 384, 350, 246 };
        meter.setBounds (1066, 402, 40, 218);
        if (proc.isMidiFx())
        {
            for (int i = 0; i < 3; ++i)
            {
                toneKnobs[size_t (i * 2)]->setBounds (772 + i * 98, 408, 90, 88);
                toneKnobs[size_t (i * 2 + 1)]->setBounds (772 + i * 98, 500, 90, 80);
                toneSwitches[size_t (i)]->setBounds (772 + i * 98, 590, 96, 22);
            }
        }
        else
        {
            for (int i = 0; i < 4; ++i) toneKnobs[size_t (i)]->setBounds (770 + i * 73, 408, 72, 82);
            for (int i = 0; i < 3; ++i) toneKnobs[size_t (4 + i)]->setBounds (843 + i * 73, 536, 72, 84);
            toneChoices[0]->setBounds (772, 492, 92, 38);
            toneChoices[1]->setBounds (870, 492, 92, 38);
            toneChoices[2]->setBounds (968, 492, 92, 38);
            toneSwitches[0]->setBounds (772, 552, 74, 22);
            toneSwitches[1]->setBounds (772, 582, 74, 22);
        }
        advancedPanel.setBounds (8, 638, 1104, kAdvancedHeight - 6);
        browser.setBounds (8, 60, 1104, 570);
    }

private:
    void toggleBrowser (bool saving) { if (browser.isVisible()) browser.setVisible (false); else browser.open (saving); }

    LivePulseEditor& editor;
    juce::TextButton previous { "<" }, next { ">" }, presetName, saveButton { "Save" }, advancedButton { "Advanced" }, learnRate { "MIDI LEARN" }, trigger { "TRIGGER" };
    juce::Component *bypass = nullptr, *rate = nullptr, *depth = nullptr, *shape = nullptr, *trigMode = nullptr, *division = nullptr, *sync = nullptr, *stereoSwitch = nullptr;
    std::vector<juce::Component*> smallKnobs, stereo, toneKnobs, toneSwitches, toneChoices;
    std::array<std::vector<juce::Component*>, 2> lfo, env;
    PulseVisualizer visualizer;
    StereoVisualizer stereoView;
    OutputMeter meter;
    AdvancedPanel advancedPanel;
    PresetBrowser browser;
    juce::Rectangle<int> pulseArea, centreArea, stereoArea, toneArea, lfoArea[2], envArea[2];
    juce::String learnStatus;
};

LivePulseEditor::LivePulseEditor (LivePulseProcessorBase& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lookAndFeel);
    content = std::make_unique<Content> (*this, p);
    addAndMakeVisible (*content);
    sendLookAndFeelChange(); // the text boxes were created before the content had a parent
    advanced = p.advancedOpen;
    const int w = p.editorSize.x > 0 ? p.editorSize.x : kWidth; // read first: the calls below resize the window
    setResizable (true, true);
    applyLimits();
    setSize (w, juce::roundToInt (w / getConstrainer()->getFixedAspectRatio()));
    content->refreshSlow();
    startTimerHz (30);
}

LivePulseEditor::~LivePulseEditor()
{
    stopTimer();
    content.reset();
    setLookAndFeel (nullptr);
}

void LivePulseEditor::applyLimits()
{
    const int h = kHeight + (advanced ? kAdvancedHeight : 0);
    setResizeLimits (kWidth * 7 / 10, h * 7 / 10, kWidth * 2, h * 2);
    getConstrainer()->setFixedAspectRatio (double (kWidth) / h);
}

void LivePulseEditor::setAdvancedOpen (bool open)
{
    const int w = getWidth();
    advanced = proc.advancedOpen = open;
    applyLimits();
    setSize (w, juce::roundToInt (w * double (kHeight + (open ? kAdvancedHeight : 0)) / kWidth));
    content->refreshSlow();
}

void LivePulseEditor::resized()
{
    if (content == nullptr)
        return;
    const float scale = float (getWidth()) / float (kWidth);
    content->setTransform (juce::AffineTransform::scale (scale));
    content->setBounds (0, 0, kWidth, kHeight + (advanced ? kAdvancedHeight : 0));
    proc.editorSize = { getWidth(), getHeight() };
}

void LivePulseEditor::timerCallback()
{
    content->refresh();
    if (++frame % 6 == 0)
        content->refreshSlow();
}
} // namespace lp
