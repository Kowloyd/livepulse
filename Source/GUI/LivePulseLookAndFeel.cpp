#include "LivePulseLookAndFeel.h"

namespace lp
{
LivePulseLookAndFeel::LivePulseLookAndFeel()
{
    setColourScheme (getDarkColourScheme());
    setColour (juce::ResizableWindow::backgroundColourId, Theme::background);
    setColour (juce::Label::textColourId, Theme::text);
    setColour (juce::Slider::textBoxTextColourId, Theme::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, Theme::pulse.withAlpha (0.5f));
    setColour (juce::Slider::rotarySliderFillColourId, Theme::pulse);
    setColour (juce::ComboBox::backgroundColourId, Theme::well);
    setColour (juce::ComboBox::textColourId, Theme::text);
    setColour (juce::ComboBox::outlineColourId, Theme::panelEdge);
    setColour (juce::ComboBox::arrowColourId, Theme::textDim);
    setColour (juce::PopupMenu::backgroundColourId, Theme::panel);
    setColour (juce::PopupMenu::textColourId, Theme::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Theme::pulse.withAlpha (0.35f));
    setColour (juce::TextButton::buttonColourId, Theme::panel.brighter (0.06f));
    setColour (juce::TextButton::buttonOnColourId, Theme::pulse.darker (0.35f));
    setColour (juce::TextButton::textColourOffId, Theme::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ToggleButton::textColourId, Theme::text);
    setColour (juce::ListBox::backgroundColourId, Theme::well);
    setColour (juce::TextEditor::backgroundColourId, Theme::well);
    setColour (juce::TextEditor::outlineColourId, Theme::panelEdge);
    setColour (juce::TextEditor::focusedOutlineColourId, Theme::pulse);
    setColour (juce::TextEditor::textColourId, Theme::text);
    setColour (juce::TooltipWindow::backgroundColourId, Theme::well);
    setColour (juce::TooltipWindow::textColourId, Theme::text);
}

void LivePulseLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float outer = size * 0.5f - 2.0f, stroke = juce::jmax (2.0f, size * 0.055f);
    const float angle = a0 + pos * (a1 - a0);
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (s.isEnabled() ? 1.0f : 0.35f);

    const auto arc = [&] (float from, float to, juce::Colour col)
    {
        juce::Path p;
        p.addCentredArc (c.x, c.y, outer, outer, 0.0f, from, to, true);
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    arc (a0, a1, Theme::well);
    const float zero = s.getMinimum() < 0.0 && s.getMaximum() > 0.0 ? float (s.valueToProportionOfLength (0.0)) : 0.0f;
    const float zeroAngle = a0 + zero * (a1 - a0);
    arc (juce::jmin (zeroAngle, angle), juce::jmax (zeroAngle, angle) + 0.001f, accent);

    const float r = outer - stroke * 1.6f;
    g.setGradientFill ({ juce::Colour (0xff50565b), c.x, c.y - r, juce::Colour (0xff24272a), c.x, c.y + r, false }); // aluminium rim
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    const float r2 = r - juce::jmax (1.0f, size * 0.025f);
    g.setGradientFill ({ juce::Colour (0xff33373b), c.x, c.y - r2, juce::Colour (0xff26292c), c.x, c.y + r2, false });
    g.fillEllipse (c.x - r2, c.y - r2, 2 * r2, 2 * r2);

    juce::Path pointer;
    const float pw = juce::jmax (2.0f, size * 0.045f);
    pointer.addRoundedRectangle (-pw * 0.5f, -r2 + 2.0f, pw, r2 * 0.45f, pw * 0.5f);
    g.setColour (s.isMouseOverOrDragging() ? juce::Colours::white : Theme::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    if (s.hasKeyboardFocus (false))
    {
        g.setColour (accent.withAlpha (0.5f));
        g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.5f);
    }
}

void LivePulseLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style == juce::Slider::LinearBar)
    {
        const auto box = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (0.5f);
        g.setColour (Theme::well);
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour (Theme::panelEdge);
        g.fillRoundedRectangle (box.withRight (juce::jmax (box.getX(), pos)), 3.0f);
        g.drawRoundedRectangle (box, 3.0f, 1.0f);
        return;
    }
    const auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (0.0f, float (h) * 0.32f);
    g.setColour (Theme::well);
    g.fillRoundedRectangle (r, 2.0f);
    const float zero = s.getMinimum() < 0.0 ? r.getX() + r.getWidth() * float (s.valueToProportionOfLength (0.0)) : r.getX();
    g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId).withAlpha (0.8f));
    g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (zero, pos), r.getY(), juce::jmax (zero, pos), r.getBottom()), 2.0f);
    g.setColour (Theme::text);
    g.fillRoundedRectangle (pos - 2.0f, r.getY() - 3.0f, 4.0f, r.getHeight() + 6.0f, 2.0f);
}

void LivePulseLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& col, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? col.brighter (0.2f) : over ? col.brighter (0.1f) : col);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (b.hasKeyboardFocus (false) ? Theme::pulse : Theme::panelEdge);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
}

void LivePulseLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const float h = juce::jmin (14.0f, r.getHeight() - 2.0f), w = h * 1.8f;
    auto sw = juce::Rectangle<float> (r.getX() + 1.0f, r.getCentreY() - h * 0.5f, w, h);
    const bool on = b.getToggleState();
    g.setColour (on ? Theme::pulse.withAlpha (0.85f) : Theme::well);
    g.fillRoundedRectangle (sw, h * 0.5f);
    g.setColour (over || b.hasKeyboardFocus (false) ? Theme::metal : Theme::panelEdge);
    g.drawRoundedRectangle (sw, h * 0.5f, 1.0f);
    g.setColour (on ? juce::Colours::white : Theme::textDim);
    g.fillEllipse (on ? sw.getRight() - h + 2.0f : sw.getX() + 2.0f, sw.getY() + 2.0f, h - 4.0f, h - 4.0f);
    g.setColour (Theme::text);
    g.setFont (Theme::font (12.0f));
    g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (w + 6.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

void LivePulseLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (Theme::well);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (b.hasKeyboardFocus (true) || b.isMouseOver (true) ? Theme::metal.withAlpha (0.6f) : Theme::panelEdge);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    juce::Path p;
    const float cx = float (w) - 9.0f, cy = float (h) * 0.5f;
    p.addTriangle (cx - 3.5f, cy - 2.0f, cx + 3.5f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (Theme::textDim);
    g.fillPath (p);
}

void LivePulseLookAndFeel::positionComboBoxText (juce::ComboBox& b, juce::Label& l)
{
    l.setBounds (4, 1, b.getWidth() - 20, b.getHeight() - 2);
    l.setFont (getComboBoxFont (b));
    l.setMinimumHorizontalScale (0.75f);
}

juce::Label* LivePulseLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (Theme::font (12.5f));
    l->setMinimumHorizontalScale (0.7f);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    return l;
}
} // namespace lp
