#pragma once
#include "../Presets/PresetManager.h"

namespace lp
{
/** JUCE-side code shared by both plugins: parameters, state, presets, MIDI Learn completion. */
class LivePulseProcessorBase : public juce::AudioProcessor, private juce::Timer
{
public:
    LivePulseProcessorBase (const BusesProperties&, ControlEngine&, Target);
    ~LivePulseProcessorBase() override;

    juce::AudioProcessorValueTreeState apvts;
    ControlEngine& engine;
    const Target target;
    PluginStateManager stateManager;
    PresetManager presets;
    juce::Point<int> editorSize; // remembered with the session; 0 = default
    bool advancedOpen = false;

    bool isMidiFx() const noexcept { return target == kMidi; }
    juce::RangedAudioParameter* parameter (int index) const { return apvts.getParameter (paramDef (index).id); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return true; }

    // Hosts see one program; the plugin has its own browser.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presets.getCurrentName(); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return parameter (Bypass); }

    /** Message thread, about 30 Hz: finishes MIDI Learn and reports controller moves to the host. */
    void serviceMessageThread();

protected:
    /** Audio thread, once per block: copies parameter values and transport. */
    Transport syncFromHost() noexcept;

private:
    void timerCallback() override { serviceMessageThread(); }
    std::array<juce::RangedAudioParameter*, NumParams> params {};
    std::array<int, NumParams> gestureTicks {};
};
} // namespace lp
