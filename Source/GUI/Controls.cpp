#include "Controls.h"

namespace lp
{
void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    const auto f = r.toFloat().reduced (0.5f);
    g.setGradientFill ({ Theme::panel.brighter (0.04f), 0, f.getY(), Theme::panel, 0, f.getBottom(), false });
    g.fillRoundedRectangle (f, 5.0f);
    g.setColour (Theme::panelEdge);
    g.drawRoundedRectangle (f, 5.0f, 1.0f);
    g.setColour (Theme::metal);
    g.setFont (Theme::font (12.0f, true).withExtraKerningFactor (0.12f));
    g.drawText (title, r.reduced (10, 6).removeFromTop (14), juce::Justification::centredLeft);
}

// Knob ----------------------------------------------------------------------------
Knob::Knob (LivePulseProcessorBase& p, int index, juce::String text, juce::Colour accent) : proc (p), param (index), caption (std::move (text))
{
    const auto& d = paramDef (index);
    if (caption.isEmpty()) caption = d.name;
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setTitle (d.name);
    slider.setMouseDragSensitivity (200);
    juce::String tip (d.tip);
    if (d.isContinuous()) tip << (tip.isEmpty() ? "" : "\n") << "Right-click: MIDI Learn. Double-click: default.";
    slider.setTooltip (tip);
    slider.setWantsKeyboardFocus (true);
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::SliderParameterAttachment> (*proc.parameter (index), slider);
    slider.setDoubleClickReturnValue (true, d.def);
    slider.textFromValueFunction = [&d] (double v) { return formatValue (d, float (v)); };
    slider.valueFromTextFunction = [&d] (const juce::String& t) { return double (parseValue (d, t)); };
    slider.updateText();
    if (d.isContinuous())
        slider.onMenu = [this] { showLearnMenu (proc, param, *this); };
}

void Knob::showLearnMenu (LivePulseProcessorBase& proc, int param, juce::Component& target)
{
    auto& e = proc.engine;
    const auto m = e.mappings.findForParam (param);
    juce::PopupMenu menu;
    menu.addSectionHeader (paramDef (param).name);
    if (e.learn.getLearningParam() == param) menu.addItem ("Cancel MIDI Learn", [&e] { e.learn.cancel(); });
    else                                     menu.addItem ("MIDI Learn", [&e, param] { e.learn.start (param); });
    if (m.isUsed())
    {
        const auto change = [&e, param] (auto fn) { return [&e, param, fn] { auto x = e.mappings.findForParam (param); if (x.isUsed()) { fn (x); e.mappings.assign (x); } }; };
        menu.addItem ("Clear CC " + juce::String (m.cc), [&e, param] { e.mappings.clearParam (param); });
        menu.addSeparator();
        menu.addItem ("Invert", true, m.invert, change ([] (MidiMapping& x) { x.invert = ! x.invert; }));
        menu.addItem ("Pickup", true, m.pickup, change ([] (MidiMapping& x) { x.pickup = ! x.pickup; }));
        menu.addItem ("Use current value as minimum", change ([&proc, param] (MidiMapping& x) { x.min = proc.parameter (param)->getValue(); }));
        menu.addItem ("Use current value as maximum", change ([&proc, param] (MidiMapping& x) { x.max = proc.parameter (param)->getValue(); }));
        menu.addItem ("Reset range", change ([] (MidiMapping& x) { x.min = 0.0f; x.max = 1.0f; x.curve = 0.0f; }));
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (15);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (90, getWidth()), 16);
    slider.setBounds (r);
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (learning ? Theme::warn : Theme::textDim);
    g.setFont (Theme::font (11.5f));
    g.drawFittedText (learning ? juce::String ("MOVE A KNOB") : caption, getLocalBounds().removeFromTop (14), juce::Justification::centred, 1, 0.75f);
    if (badge.isNotEmpty())
    {
        g.setColour (Theme::rate);
        g.setFont (Theme::font (9.5f, true));
        g.drawText (badge, getLocalBounds().withTrimmedTop (14).removeFromTop (11), juce::Justification::topRight);
    }
}

void Knob::refresh()
{
    const auto m = proc.engine.mappings.findForParam (param);
    const juce::String newBadge = m.isUsed() ? "CC" + juce::String (m.cc) : juce::String();
    const bool nowLearning = proc.engine.learn.getLearningParam() == param;
    if (newBadge != badge || nowLearning != learning)
    {
        badge = newBadge;
        learning = nowLearning;
        repaint();
    }
}

// Choice / Switch -----------------------------------------------------------------
Choice::Choice (LivePulseProcessorBase& p, int index, bool showCaption, juce::String text)
{
    const auto& d = paramDef (index);
    if (showCaption) caption = text.isEmpty() ? juce::String (d.name) : text;
    box.addItemList (juce::StringArray (d.choices, d.numChoices), 1);
    box.setTitle (d.name);
    box.setTooltip (d.tip);
    addAndMakeVisible (box);
    attachment = std::make_unique<juce::ComboBoxParameterAttachment> (*p.parameter (index), box);
}
void Choice::resized()
{
    auto r = getLocalBounds();
    if (caption.isNotEmpty()) r.removeFromTop (15);
    box.setBounds (r.removeFromTop (juce::jmin (22, r.getHeight())));
}
void Choice::paint (juce::Graphics& g)
{
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (11.5f));
    if (caption.isNotEmpty())
        g.drawFittedText (caption, getLocalBounds().removeFromTop (14), juce::Justification::centredLeft, 1, 0.75f);
}

Switch::Switch (LivePulseProcessorBase& p, int index, juce::String text)
{
    const auto& d = paramDef (index);
    button.setButtonText (text.isEmpty() ? juce::String (d.name) : text);
    button.setTitle (d.name);
    button.setTooltip (d.tip);
    addAndMakeVisible (button);
    attachment = std::make_unique<juce::ButtonParameterAttachment> (*p.parameter (index), button);
}

// Groups --------------------------------------------------------------------------
juce::Component* ControlGroup::add (int index, juce::String caption, juce::Colour accent)
{
    if (proc.parameter (index) == nullptr)
        return nullptr;
    const auto& d = paramDef (index);
    std::unique_ptr<juce::Component> c;
    if (d.scale == Scale::Toggle)      c = std::make_unique<Switch> (proc, index, caption);
    else if (d.scale == Scale::Choice) c = std::make_unique<Choice> (proc, index, true, caption);
    else
    {
        auto k = std::make_unique<Knob> (proc, index, caption, accent);
        live.push_back (k.get());
        c = std::move (k);
    }
    addAndMakeVisible (*c);
    controls.push_back (std::move (c));
    return controls.back().get();
}

void ParamGrid::resized()
{
    constexpr int rowHeight = 86, gap = 8;
    int x = 0, y = 0;
    for (auto& c : controls)
    {
        const bool isKnob = dynamic_cast<Knob*> (c.get()) != nullptr;
        const int w = isKnob ? cell - 14 : cell + 26;
        if (x + w > getWidth()) { x = 0; y += rowHeight + 4; }
        if (isKnob)                                                     c->setBounds (x, y, w, rowHeight);
        else if (dynamic_cast<Choice*> (c.get()) != nullptr)            c->setBounds (x, y + 14, w, 40);
        else                                                            c->setBounds (x, y + 28, w, 24);
        x += w + gap;
    }
}
} // namespace lp
