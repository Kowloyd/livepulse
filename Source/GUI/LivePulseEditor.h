#pragma once
#include "AdvancedPanel.h"
#include "PresetBrowser.h"
#include "Visualizers.h"

namespace lp
{
/** One editor for both plugins. The layout is fixed (1120 units wide) and scaled as a whole. */
class LivePulseEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LivePulseEditor (LivePulseProcessorBase&);
    ~LivePulseEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (Theme::background); }
    void resized() override;

    static constexpr int kWidth = 1120, kHeight = 640, kAdvancedHeight = 232;

private:
    class Content;
    void timerCallback() override;
    void setAdvancedOpen (bool);
    void applyLimits();

    LivePulseLookAndFeel lookAndFeel;
    LivePulseProcessorBase& proc;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltips { this, 700 };
    bool advanced = false;
    int frame = 0;
};
} // namespace lp
