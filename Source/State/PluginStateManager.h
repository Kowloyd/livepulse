#pragma once
#include "../Core/ControlEngine.h"
#include "../Parameters/ParameterLayout.h"

namespace lp
{
/** Versioned, human-readable JSON used by the host state, preset files and MIDI map files.

    Values are stored in real units (Hz, ms, dB) and choices by name, so files stay valid if a list
    is extended. Unknown entries are ignored; missing ones take their default. */
class PluginStateManager
{
public:
    static constexpr int kVersion = 1;

    PluginStateManager (juce::AudioProcessorValueTreeState& s, ControlEngine& e) : apvts (s), engine (e) {}

    juce::var parametersToVar() const;
    /** includeBypass is true for host state only: a preset never switches the plugin off. */
    void applyParameters (const juce::var& object, bool includeBypass);

    juce::var mappingsToVar() const;
    /** Returns false and changes nothing if the data is not a mapping list. */
    bool applyMappings (const juce::var& list);

    juce::String mapProfileToJson() const;
    bool applyMapProfile (const juce::String& json);

private:
    juce::AudioProcessorValueTreeState& apvts;
    ControlEngine& engine;
};
} // namespace lp
