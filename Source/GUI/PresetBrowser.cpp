#include "PresetBrowser.h"

namespace lp
{
PresetBrowser::PresetBrowser (LivePulseProcessorBase& p) : presets (p.presets)
{
    setWantsKeyboardFocus (true);
    search.setTextToShowWhenEmpty ("Search", Theme::textDim);
    name.setTextToShowWhenEmpty ("Preset name", Theme::textDim);
    newCategory.setTextToShowWhenEmpty ("Category", Theme::textDim);
    search.setTitle ("Search presets");
    name.setTitle ("Preset name");
    newCategory.setTitle ("Preset category");
    category.setTitle ("Category filter");
    list.setTitle ("Presets");
    for (auto* c : std::initializer_list<juce::Component*> { &search, &name, &newCategory, &category, &favouritesOnly, &withMap, &list, &save, &saveAs, &rename, &remove, &import, &exportButton, &close, &message })
        addAndMakeVisible (*c);
    list.setRowHeight (24);
    message.setFont (Theme::font (12.0f));
    message.setColour (juce::Label::textColourId, Theme::warn);

    search.onTextChange = [this] { filter(); };
    category.onChange = [this] { filter(); };
    favouritesOnly.onClick = [this] { filter(); };
    withMap.setToggleState (presets.includeMidiMap, juce::dontSendNotification);
    withMap.onClick = [this] { presets.includeMidiMap = withMap.getToggleState(); };
    close.onClick = [this] { if (onClose) onClose(); };

    save.onClick = [this] { report (presets.save(), "Saved."); };
    saveAs.onClick = [this] { report (presets.saveAs (name.getText(), newCategory.getText()), "Saved as " + name.getText().trim() + "."); };
    rename.onClick = [this] { report (presets.rename (selectedPreset(), name.getText()), "Renamed."); };
    remove.onClick = [this]
    {
        const int i = selectedPreset();
        if (confirmDelete != i) // a second click confirms
        {
            confirmDelete = i;
            remove.setButtonText ("Really?");
            return;
        }
        report (presets.remove (i), "Moved to the trash.");
    };
    import.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Import a preset", juce::File(), "*.lppreset;*.json");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
        {
            if (c.getResult().existsAsFile()) report (presets.importFile (c.getResult()), "Imported.");
        });
    };
    exportButton.onClick = [this]
    {
        const int i = selectedPreset();
        if (i < 0) return;
        const auto preset = presets.getPresets()[size_t (i)].name;
        chooser = std::make_unique<juce::FileChooser> ("Export the preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (preset) + ".lppreset"), "*.lppreset");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, preset] (const juce::FileChooser& c)
        {
            const int now = selectedPreset();
            if (c.getResult() != juce::File() && now >= 0) report (presets.exportFile (now, c.getResult().withFileExtension ("lppreset")), "Exported.");
        });
    };
}

void PresetBrowser::open (bool forSaving)
{
    presets.rescan();
    category.clear (juce::dontSendNotification);
    category.addItem ("All categories", 1);
    category.addItemList (presets.getCategories(), 2);
    category.setSelectedId (1, juce::dontSendNotification);
    search.clear();
    message.setText ({}, juce::dontSendNotification);
    filter();
    setVisible (true);
    toFront (false);
    if (forSaving) name.grabKeyboardFocus(); else search.grabKeyboardFocus();
}

void PresetBrowser::filter()
{
    shown.clear();
    const auto text = search.getText().trim();
    const auto cat = category.getSelectedId() > 1 ? category.getText() : juce::String();
    const auto& all = presets.getPresets();
    for (size_t i = 0; i < all.size(); ++i)
    {
        const auto& p = all[i];
        if ((text.isEmpty() || p.name.containsIgnoreCase (text) || p.description.containsIgnoreCase (text) || p.category.containsIgnoreCase (text))
            && (cat.isEmpty() || p.category == cat) && (! favouritesOnly.getToggleState() || presets.isFavourite (p)))
            shown.push_back (int (i));
    }
    list.updateContent();
    const auto it = std::find (shown.begin(), shown.end(), presets.getCurrentIndex());
    if (it != shown.end()) list.selectRow (int (it - shown.begin())); else list.deselectAllRows();
    list.repaint();
    updateButtons();
}

int PresetBrowser::selectedPreset() const
{
    const int r = list.getSelectedRow();
    return juce::isPositiveAndBelow (r, int (shown.size())) ? shown[size_t (r)] : -1;
}

void PresetBrowser::updateButtons()
{
    confirmDelete = -1;
    remove.setButtonText ("Delete");
    const int i = selectedPreset();
    const bool user = i >= 0 && ! presets.getPresets()[size_t (i)].isFactory();
    save.setEnabled (! presets.isCurrentFactory() && presets.getCurrentIndex() >= 0);
    rename.setEnabled (user);
    remove.setEnabled (user);
    exportButton.setEnabled (i >= 0);
    if (i >= 0)
    {
        name.setText (presets.getPresets()[size_t (i)].name, false);
        newCategory.setText (user ? presets.getPresets()[size_t (i)].category : juce::String ("User"), false);
    }
}

void PresetBrowser::loadRow (int row)
{
    if (juce::isPositiveAndBelow (row, int (shown.size())))
    {
        presets.load (shown[size_t (row)]);
        updateButtons();
    }
}

void PresetBrowser::report (const juce::Result& r, const juce::String& success)
{
    filter();
    message.setColour (juce::Label::textColourId, r.wasOk() ? Theme::rate : Theme::warn);
    message.setText (r.wasOk() ? success : r.getErrorMessage(), juce::dontSendNotification);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (e.x < 28)
    {
        presets.toggleFavourite (presets.getPresets()[size_t (shown[size_t (row)])]);
        filter();
        return;
    }
    loadRow (row);
}

juce::String PresetBrowser::getNameForRow (int row)
{
    return juce::isPositiveAndBelow (row, int (shown.size())) ? presets.getPresets()[size_t (shown[size_t (row)])].name : juce::String();
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, int (shown.size())))
        return;
    const auto& p = presets.getPresets()[size_t (shown[size_t (row)])];
    if (selected) g.fillAll (Theme::pulse.withAlpha (0.25f));
    juce::Path star;
    star.addStar ({ 14.0f, float (h) * 0.5f }, 5, 3.0f, 7.0f);
    g.setColour (presets.isFavourite (p) ? Theme::warn : Theme::panelEdge);
    g.fillPath (star);
    g.setColour (Theme::text);
    g.setFont (Theme::font (13.0f, true));
    g.drawText (p.name, 30, 0, 210, h, juce::Justification::centredLeft);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (12.0f));
    g.drawText (p.category + (p.isFactory() ? "" : "  (user)"), 244, 0, 120, h, juce::Justification::centredLeft);
    g.drawText (p.description, 368, 0, w - 376, h, juce::Justification::centredLeft);
}

bool PresetBrowser::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey && onClose) { onClose(); return true; }
    return false;
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);
    drawPanel (g, getLocalBounds(), "PRESETS");
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (18);
    auto top = r.removeFromTop (26);
    search.setBounds (top.removeFromLeft (240));
    top.removeFromLeft (8);
    category.setBounds (top.removeFromLeft (170));
    top.removeFromLeft (12);
    favouritesOnly.setBounds (top.removeFromLeft (120));
    close.setBounds (top.removeFromRight (80));
    r.removeFromTop (8);
    auto bottom = r.removeFromBottom (28);
    r.removeFromBottom (4);
    message.setBounds (r.removeFromBottom (20));
    list.setBounds (r);
    name.setBounds (bottom.removeFromLeft (200));
    bottom.removeFromLeft (6);
    newCategory.setBounds (bottom.removeFromLeft (110));
    bottom.removeFromLeft (6);
    for (auto* b : { &saveAs, &save, &rename, &remove, &import, &exportButton })
    {
        b->setBounds (bottom.removeFromLeft (76));
        bottom.removeFromLeft (6);
    }
    bottom.removeFromLeft (8);
    withMap.setBounds (bottom);
}
} // namespace lp
