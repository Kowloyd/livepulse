#pragma once
#include "Controls.h"

namespace lp
{
class PresetBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (LivePulseProcessorBase&);
    std::function<void()> onClose;
    void open (bool forSaving);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    int getNumRows() override { return int (shown.size()); }
    void paintListBoxItem (int, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { if (onClose) onClose(); }
    void returnKeyPressed (int row) override { loadRow (row); }
    juce::String getNameForRow (int row) override;

    void filter();
    void loadRow (int row);
    int selectedPreset() const;
    void report (const juce::Result&, const juce::String& success);
    void updateButtons();

    PresetManager& presets;
    std::vector<int> shown;
    juce::TextEditor search, name, newCategory;
    juce::ComboBox category;
    juce::ToggleButton favouritesOnly { "Favourites" }, withMap { "Save MIDI map in presets" };
    juce::ListBox list { {}, this };
    juce::TextButton save { "Save" }, saveAs { "Save As" }, rename { "Rename" }, remove { "Delete" }, import { "Import..." }, exportButton { "Export..." }, close { "Close" };
    juce::Label message;
    std::unique_ptr<juce::FileChooser> chooser;
    int confirmDelete = -1;
};
} // namespace lp
