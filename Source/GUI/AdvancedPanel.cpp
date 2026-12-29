#include "AdvancedPanel.h"

namespace lp
{
// Matrix --------------------------------------------------------------------------
MatrixPanel::MatrixPanel (LivePulseProcessorBase& p) : proc (p)
{
    for (int i = 0; i < kNumMatrixSlots; ++i)
    {
        auto& r = rows[size_t (i)];
        const int o = i * kMatrixStride;
        r.source = std::make_unique<Choice> (p, Mtx1Src + o, false);
        r.dest = std::make_unique<Choice> (p, Mtx1Dst + o, false);
        r.polarity = std::make_unique<Choice> (p, Mtx1Pol + o, false);
        r.amount.setSliderStyle (juce::Slider::LinearHorizontal);
        r.amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
        r.amount.setTitle (paramDef (Mtx1Amt + o).name);
        r.cc.setSliderStyle (juce::Slider::LinearBar);
        r.cc.setTitle (paramDef (Mtx1CC + o).name);
        r.cc.setTooltip (paramDef (Mtx1CC + o).tip);
        r.cc.setColour (juce::Slider::trackColourId, Theme::panelEdge);
        r.amountAttachment = std::make_unique<juce::SliderParameterAttachment> (*p.parameter (Mtx1Amt + o), r.amount);
        r.ccAttachment = std::make_unique<juce::SliderParameterAttachment> (*p.parameter (Mtx1CC + o), r.cc);
        r.cc.textFromValueFunction = [] (double v) { return "CC " + juce::String (juce::roundToInt (v)); };
        r.cc.updateText();
        for (auto* c : std::initializer_list<juce::Component*> { r.source.get(), r.dest.get(), r.polarity.get(), &r.amount, &r.cc })
            addAndMakeVisible (*c);
    }
}

juce::Rectangle<int> MatrixPanel::rowBounds (int i) const
{
    const int w = getWidth() / 2, h = 40;
    return { (i / 4) * w, 14 + (i % 4) * h, w - 16, h - 8 };
}

void MatrixPanel::resized()
{
    for (int i = 0; i < kNumMatrixSlots; ++i)
    {
        auto& r = rows[size_t (i)];
        auto b = rowBounds (i).withTrimmedLeft (18);
        r.meter = b.removeFromBottom (4);
        b = b.removeFromTop (22);
        r.source->setBounds (b.removeFromLeft (112)); b.removeFromLeft (4);
        r.cc.setBounds (b.removeFromLeft (46));       b.removeFromLeft (4);
        r.amount.setBounds (b.removeFromLeft (126));  b.removeFromLeft (4);
        r.polarity->setBounds (b.removeFromLeft (82)); b.removeFromLeft (4);
        r.dest->setBounds (b);
    }
}

void MatrixPanel::paint (juce::Graphics& g)
{
    g.setFont (Theme::font (11.0f));
    for (int i = 0; i < 2; ++i)
    {
        g.setColour (Theme::textDim);
        const int x = i * (getWidth() / 2) + 18;
        g.drawText ("Source", x, -2, 80, 14, juce::Justification::centredLeft);
        g.drawText ("Amount", x + 166, -2, 80, 14, juce::Justification::centredLeft);
        g.drawText ("Destination", x + 382, -2, 100, 14, juce::Justification::centredLeft);
    }
    for (int i = 0; i < kNumMatrixSlots; ++i)
    {
        g.setColour (Theme::metal);
        g.drawText (juce::String (i + 1), rowBounds (i).removeFromTop (22).removeFromLeft (14), juce::Justification::centredLeft);
        const auto m = rows[size_t (i)].meter.toFloat();
        g.setColour (Theme::well);
        g.fillRect (m);
        const float v = juce::jlimit (-1.0f, 1.0f, proc.engine.telemetry.matrixValues[size_t (i)].load());
        g.setColour (Theme::rate);
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (m.getCentreX() + juce::jmin (0.0f, v) * m.getWidth() * 0.5f, m.getY(),
                                                                m.getCentreX() + juce::jmax (0.0f, v) * m.getWidth() * 0.5f, m.getBottom()));
    }
}

void MatrixPanel::refresh()
{
    for (int i = 0; i < kNumMatrixSlots; ++i)
    {
        auto& r = rows[size_t (i)];
        r.cc.setVisible (juce::roundToInt (paramDef (Mtx1Src).fromNorm (proc.parameter (Mtx1Src + i * kMatrixStride)->getValue())) == Src::MidiCC);
        repaint (r.meter);
    }
}

// Mapping table -------------------------------------------------------------------
class MappingPanel::RowComponent final : public juce::Component
{
public:
    explicit RowComponent (LivePulseProcessorBase& p) : proc (p)
    {
        name.setFont (Theme::font (12.5f, true));
        live.setFont (Theme::font (12.0f));
        live.setJustificationType (juce::Justification::centred);
        channel.addItem ("Any ch.", 1);
        for (int i = 1; i <= 16; ++i) channel.addItem ("Ch. " + juce::String (i), i + 1);
        type.addItemList ({ "7-bit", "14-bit", "Rel. 2's", "Rel. offset", "Rel. sign" }, 1);
        mode.addItemList ({ "Override", "Additive", "Multiply" }, 1);
        mode.setTooltip ("Override moves the parameter. Additive / Multiply shift it around its set value; the middle position changes nothing.");
        cc.setRange (0, 127, 1);
        min.setRange (0, 1, 0);
        max.setRange (0, 1, 0);
        curve.setRange (-1, 1, 0);
        curve.setDoubleClickReturnValue (true, 0.0);
        cc.setTitle ("CC number"); min.setTitle ("Minimum"); max.setTitle ("Maximum"); curve.setTitle ("Curve");
        cc.textFromValueFunction = [] (double v) { return "CC " + juce::String (juce::roundToInt (v)); };
        for (auto* s : { &min, &max })
            s->textFromValueFunction = [this] (double v) { return map.isUsed() ? formatValue (paramDef (map.param), paramDef (map.param).fromNorm (float (v))) : juce::String(); };
        curve.textFromValueFunction = [] (double v) { return std::abs (v) < 0.01 ? juce::String ("Linear") : "Curve " + juce::String (v, 2); };
        for (auto* s : { &cc, &min, &max, &curve })
        {
            s->setSliderStyle (juce::Slider::LinearBar);
            s->setColour (juce::Slider::trackColourId, Theme::panelEdge);
            s->onValueChange = [this] { commit(); };
        }
        for (auto* c : { &channel, &type, &mode }) c->onChange = [this] { commit(); };
        for (auto* b : { &active, &invert, &pickup }) b->onClick = [this] { commit(); };
        clear.onClick = [this] { proc.engine.mappings.clearParam (map.param); };
        for (auto* c : std::initializer_list<juce::Component*> { &active, &name, &cc, &channel, &type, &mode, &min, &max, &curve, &invert, &pickup, &live, &clear })
            addAndMakeVisible (*c);
    }
    void show (int newSlot, const MidiMapping& m)
    {
        slot = newSlot;
        map = m;
        const juce::ScopedValueSetter<bool> guard (updating, true);
        name.setText (paramDef (m.param).name, juce::dontSendNotification);
        cc.setValue (m.cc);
        channel.setSelectedId (m.channel + 1);
        type.setSelectedId (int (m.type) + 1);
        mode.setSelectedId (int (m.mode) + 1);
        min.setValue (m.min);
        max.setValue (m.max);
        curve.setValue (m.curve);
        for (auto* s : { &cc, &min, &max, &curve }) s->updateText();
        active.setToggleState (m.active, juce::dontSendNotification);
        invert.setToggleState (m.invert, juce::dontSendNotification);
        pickup.setToggleState (m.pickup, juce::dontSendNotification);
    }
    void parentHierarchyChanged() override { if (getParentComponent() != nullptr) sendLookAndFeelChange(); }
    void refresh() { live.setText (juce::String (juce::roundToInt (proc.engine.mappings.getIncoming (slot) * 127.0f)), juce::dontSendNotification); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (2, 2);
        const auto next = [&r] (int w) { auto x = r.removeFromLeft (w); r.removeFromLeft (4); return x; };
        active.setBounds (next (30)); name.setBounds (next (112)); cc.setBounds (next (56)); channel.setBounds (next (76)); type.setBounds (next (86));
        mode.setBounds (next (86)); min.setBounds (next (86)); max.setBounds (next (86)); curve.setBounds (next (86));
        invert.setBounds (next (72)); pickup.setBounds (next (78)); live.setBounds (next (36)); clear.setBounds (next (52));
    }

private:
    void commit()
    {
        if (updating || ! map.isUsed())
            return;
        map.cc = int (cc.getValue());
        map.channel = channel.getSelectedId() - 1;
        map.type = CcType (type.getSelectedId() - 1);
        map.mode = MapMode (mode.getSelectedId() - 1);
        map.min = float (min.getValue());
        map.max = float (max.getValue());
        map.curve = float (curve.getValue());
        map.active = active.getToggleState();
        map.invert = invert.getToggleState();
        map.pickup = pickup.getToggleState();
        proc.engine.mappings.assign (map);
    }
    LivePulseProcessorBase& proc;
    MidiMapping map;
    int slot = 0;
    bool updating = false;
    juce::ToggleButton active, invert { "Invert" }, pickup { "Pickup" };
    juce::Label name, live;
    juce::Slider cc, min, max, curve;
    juce::ComboBox channel, type, mode;
    juce::TextButton clear { "Clear" };
};

MappingPanel::MappingPanel (LivePulseProcessorBase& p) : proc (p)
{
    for (int i = 0; i < NumParams; ++i)
        if (paramDef (i).isContinuous() && p.parameter (i) != nullptr)
            learnTarget.addItem (paramDef (i).name, i + 1);
    learnTarget.setSelectedId (Rate + 1);
    learnTarget.setTitle ("Parameter to learn");
    learn.onClick = [this]
    {
        auto& l = proc.engine.learn;
        if (l.getLearningParam() >= 0) l.cancel(); else l.start (learnTarget.getSelectedId() - 1);
    };
    clearAll.onClick = [this] { proc.engine.mappings.clearAll(); };
    store.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Save the MIDI map", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("My controller.lpmap"), "*.lpmap");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c)
        {
            if (c.getResult() != juce::File() && ! c.getResult().withFileExtension ("lpmap").replaceWithText (proc.stateManager.mapProfileToJson()))
                status.setText ("The file could not be written.", juce::dontSendNotification);
        });
    };
    load.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load a MIDI map", juce::File(), "*.lpmap");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
        {
            if (c.getResult().existsAsFile() && ! proc.stateManager.applyMapProfile (c.getResult().loadFileAsString()))
                status.setText ("This is not a LIVE PULSE MIDI map.", juce::dontSendNotification);
        });
    };
    status.setFont (Theme::font (12.0f));
    status.setColour (juce::Label::textColourId, Theme::warn);
    list.setRowHeight (28);
    list.setTitle ("MIDI assignments");
    for (auto* c : std::initializer_list<juce::Component*> { &learnTarget, &learn, &clearAll, &load, &store, &status, &list })
        addAndMakeVisible (*c);
    rebuild();
}

void MappingPanel::rebuild()
{
    shown = proc.engine.mappings.getTable();
    slots.clear();
    for (int i = 0; i < kMaxMappings; ++i)
        if (shown[size_t (i)].isUsed()) slots.push_back (i);
    list.updateContent();
}

juce::Component* MappingPanel::refreshComponentForRow (int row, bool, juce::Component* existing)
{
    if (! juce::isPositiveAndBelow (row, int (slots.size())))
    {
        delete existing;
        return nullptr;
    }
    auto* r = dynamic_cast<RowComponent*> (existing);
    if (r == nullptr) r = new RowComponent (proc);
    const int slot = slots[size_t (row)];
    r->show (slot, shown[size_t (slot)]);
    return r;
}

void MappingPanel::refresh()
{
    if (proc.engine.mappings.getTable() != shown)
        rebuild();
    for (int i = 0; i < int (slots.size()); ++i)
        if (auto* r = dynamic_cast<RowComponent*> (list.getComponentForRowNumber (i))) r->refresh();
    const bool learning = proc.engine.learn.getLearningParam() >= 0;
    learn.setButtonText (learning ? "Cancel" : "Learn");
    learn.setToggleState (learning, juce::dontSendNotification);
}

void MappingPanel::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (24);
    const auto next = [&top] (int w) { auto x = top.removeFromLeft (w); top.removeFromLeft (6); return x; };
    learnTarget.setBounds (next (170));
    learn.setBounds (next (70));
    store.setBounds (next (90));
    load.setBounds (next (90));
    clearAll.setBounds (next (74));
    status.setBounds (top);
    r.removeFromTop (6);
    list.setBounds (r);
}

// Pages ---------------------------------------------------------------------------
AdvancedPanel::AdvancedPanel (LivePulseProcessorBase& p)
{
    const auto grid = [&p] (std::vector<int> v) { return std::make_unique<ParamGrid> (p, v); };
    addPage ("PULSE", grid ({ DepthStart, DepthEnd, Curve, Phase, Smoothing, RateBoost, EndMode, RateEnvMode, RateModMode, PhaseReset,
                              Custom1, Custom1 + 1, Custom1 + 2, Custom1 + 3, Custom1 + 4, Custom1 + 5, Custom1 + 6, Custom1 + 7 }));
    addPage ("MATRIX", std::make_unique<MatrixPanel> (p));
    if (p.isMidiFx())
    {
        addPage ("NOTES", grid ({ VoiceMode, NoteTrig, NoteOffRelease, VelSens, VelScale, VelOffset, BendScale, NoteFiltOn, NoteLo, NoteHi, ChanRoute, PolyOut, RandRate }));
        addPage ("MIDI OUT", grid ({ CcNum, CcChan, CcMin, CcMax, CcPolarity, CcRate, NeutralOn, Neutral, XfOn, XfIn, XfOut, XfMin, XfMax, LevelCcOn, LevelCcNum }));
    }
    else
    {
        addPage ("TRIGGER", grid ({ DetThresh, DetSens, DetInterval, DetAttack, DetHyst, DetRetrig, VoiceMode, NoteTrig, NoteOffRelease, VelSens, RandRate }));
        addPage ("FOLLOWER / MID-SIDE", grid ({ FolSens, FolAttack, FolRelease, FolThresh, FolGain, FolCurve, MidGain, SideGain, MonoGuard }));
    }
    addPage ("MIDI MAP", std::make_unique<MappingPanel> (p));
    showPage (0);
}

void AdvancedPanel::addPage (const juce::String& title, std::unique_ptr<juce::Component> c)
{
    const int index = int (pages.size());
    auto tab = std::make_unique<juce::TextButton> (title);
    tab->onClick = [this, index] { showPage (index); };
    addAndMakeVisible (*tab);
    addChildComponent (*c);
    pages.push_back ({ std::move (tab), std::move (c) });
}

void AdvancedPanel::showPage (int i)
{
    current = i;
    for (int k = 0; k < int (pages.size()); ++k)
    {
        pages[size_t (k)].tab->setToggleState (k == i, juce::dontSendNotification);
        pages[size_t (k)].content->setVisible (k == i);
    }
}

void AdvancedPanel::refresh()
{
    if (auto* l = dynamic_cast<LiveComponent*> (pages[size_t (current)].content.get())) l->refresh();
}

void AdvancedPanel::paint (juce::Graphics& g) { drawPanel (g, getLocalBounds(), {}); }

void AdvancedPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto tabs = r.removeFromTop (24);
    for (auto& p : pages)
    {
        p.tab->setBounds (tabs.removeFromLeft (p.tab->getButtonText().length() > 12 ? 150 : 96));
        tabs.removeFromLeft (4);
    }
    r.removeFromTop (8);
    for (auto& p : pages) p.content->setBounds (r);
}
} // namespace lp
