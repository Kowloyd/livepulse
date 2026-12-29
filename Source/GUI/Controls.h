#pragma once
#include "../Core/LivePulseProcessorBase.h"
#include "LivePulseLookAndFeel.h"

namespace lp
{
/** Anything whose look depends on live state is refreshed by the editor's single timer. */
struct LiveComponent { virtual ~LiveComponent() = default; virtual void refresh() = 0; };

/** Rotary knob with caption, editable value, MIDI Learn menu (right click) and mapping indicator. */
class Knob final : public juce::Component, public LiveComponent
{
public:
    Knob (LivePulseProcessorBase&, int param, juce::String caption = {}, juce::Colour accent = Theme::pulse);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh() override;
    static void showLearnMenu (LivePulseProcessorBase&, int param, juce::Component& target);

private:
    struct LearnSlider final : juce::Slider
    {
        std::function<void()> onMenu;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); } else juce::Slider::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Slider::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Slider::mouseUp (e); }
    };
    LivePulseProcessorBase& proc;
    const int param;
    juce::String caption, badge;
    bool learning = false;
    LearnSlider slider;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

class Choice final : public juce::Component
{
public:
    Choice (LivePulseProcessorBase&, int param, bool showCaption = true, juce::String caption = {});
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    juce::String caption;
    juce::ComboBox box;
    std::unique_ptr<juce::ComboBoxParameterAttachment> attachment;
};

class Switch final : public juce::Component
{
public:
    Switch (LivePulseProcessorBase&, int param, juce::String caption = {});
    void resized() override { button.setBounds (getLocalBounds()); }

private:
    juce::ToggleButton button;
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

/** Creates and owns the right control for each parameter type and lays them out in rows. */
class ControlGroup : public juce::Component, public LiveComponent
{
public:
    explicit ControlGroup (LivePulseProcessorBase& p) : proc (p) {}
    /** Returns nullptr when this plugin does not have the parameter. */
    juce::Component* add (int param, juce::String caption = {}, juce::Colour accent = Theme::pulse);
    void refresh() override { for (auto* l : live) l->refresh(); }

protected:
    LivePulseProcessorBase& proc;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<LiveComponent*> live;
};

/** Simple flowing grid used on the Advanced pages. */
class ParamGrid final : public ControlGroup
{
public:
    ParamGrid (LivePulseProcessorBase& p, const std::vector<int>& params, int cellWidth = 92) : ControlGroup (p), cell (cellWidth) { for (int i : params) add (i); }
    void resized() override;

private:
    int cell;
};

void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title);
} // namespace lp
