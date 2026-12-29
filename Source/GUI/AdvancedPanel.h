#pragma once
#include "Controls.h"

namespace lp
{
/** Eight modulation slots with a live activity bar each. */
class MatrixPanel final : public juce::Component, public LiveComponent
{
public:
    explicit MatrixPanel (LivePulseProcessorBase&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh() override;

private:
    struct Row
    {
        std::unique_ptr<Choice> source, dest, polarity;
        juce::Slider amount, cc;
        std::unique_ptr<juce::SliderParameterAttachment> amountAttachment, ccAttachment;
        juce::Rectangle<int> meter;
    };
    juce::Rectangle<int> rowBounds (int) const;
    LivePulseProcessorBase& proc;
    std::array<Row, kNumMatrixSlots> rows;
};

/** All controller assignments with every option of section 3.4. */
class MappingPanel final : public juce::Component, public LiveComponent, private juce::ListBoxModel
{
public:
    explicit MappingPanel (LivePulseProcessorBase&);
    void resized() override;
    void refresh() override;

private:
    class RowComponent;
    int getNumRows() override { return int (slots.size()); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow (int row, bool, juce::Component* existing) override;
    void rebuild();

    LivePulseProcessorBase& proc;
    MappingTable shown {};
    std::vector<int> slots;
    juce::ComboBox learnTarget;
    juce::TextButton learn { "Learn" }, clearAll { "Clear all" }, load { "Load map..." }, store { "Save map..." };
    juce::Label status;
    juce::ListBox list { {}, this };
    std::unique_ptr<juce::FileChooser> chooser;
};

class AdvancedPanel final : public juce::Component, public LiveComponent
{
public:
    explicit AdvancedPanel (LivePulseProcessorBase&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
    void showPage (int);

private:
    struct Page { std::unique_ptr<juce::TextButton> tab; std::unique_ptr<juce::Component> content; };
    void addPage (const juce::String& title, std::unique_ptr<juce::Component>);
    std::vector<Page> pages;
    int current = 0;
};
} // namespace lp
