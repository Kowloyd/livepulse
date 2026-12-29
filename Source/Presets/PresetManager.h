#pragma once
#include "../State/PluginStateManager.h"

namespace lp
{
struct Preset
{
    juce::String name, category, description;
    juce::var data;
    juce::File file; // empty for factory presets
    bool isFactory() const { return file == juce::File(); }
};

/** Factory bank + user presets on disk + favourites. Message thread only. */
class PresetManager
{
public:
    PresetManager (juce::AudioProcessorValueTreeState&, PluginStateManager&, Target target, juce::File root = defaultRoot());

    static juce::File defaultRoot();

    void rescan();
    const std::vector<Preset>& getPresets() const noexcept { return presets; }
    juce::StringArray getCategories() const;
    int indexOf (const juce::String& name, bool factory) const;

    bool load (int index);
    void step (int delta);
    int getCurrentIndex() const { return indexOf (currentName, currentIsFactory); }
    const juce::String& getCurrentName() const noexcept { return currentName; }
    bool isCurrentFactory() const noexcept { return currentIsFactory; }
    bool isModified() const;
    /** Used when the host restores a session. */
    void setCurrent (const juce::String& name, bool factory, bool matchesSettings);

    juce::Result save();                                                       // overwrite the current user preset
    juce::Result saveAs (const juce::String& name, const juce::String& category, bool overwrite = false);
    juce::Result rename (int index, const juce::String& newName);
    juce::Result remove (int index);
    juce::Result importFile (const juce::File&);
    juce::Result exportFile (int index, const juce::File&) const;

    bool isFavourite (const Preset&) const;
    void toggleFavourite (const Preset&);

    bool includeMidiMap = false; // store the MIDI assignments in saved presets

private:
    juce::Result write (const juce::File&, const juce::String& name, const juce::String& category, const juce::String& description);
    static juce::Result validate (const juce::var&);
    static juce::String key (const Preset& p) { return (p.isFactory() ? "F:" : "U:") + p.name; }
    juce::File fileFor (const juce::String& name) const;
    std::vector<float> snapshot() const;
    void saveFavourites() const;

    juce::AudioProcessorValueTreeState& apvts;
    PluginStateManager& state;
    Target target;
    juce::File root;
    std::vector<Preset> presets;
    juce::StringArray favourites;
    juce::String currentName { "LIVE NOW" };
    bool currentIsFactory = true;
    std::vector<float> reference;
};
} // namespace lp
