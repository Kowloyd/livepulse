#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace lp
{
namespace Theme
{
const juce::Colour background { 0xff17191b }, panel { 0xff202326 }, panelEdge { 0xff34383c }, well { 0xff121415 },
                   text { 0xffd9dcde }, textDim { 0xff8d9499 }, metal { 0xffa9b0b5 }, pulse { 0xffff7a45 }, rate { 0xff62c4c3 }, warn { 0xffffc857 };
inline juce::Font font (float height, bool bold = false) { return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain)); }
} // namespace Theme

class LivePulseLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LivePulseLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return Theme::font (juce::jmin (13.0f, float (h) * 0.6f)); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return Theme::font (12.5f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};
} // namespace lp
