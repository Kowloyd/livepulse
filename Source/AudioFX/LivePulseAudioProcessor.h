#pragma once
#include "../Core/LivePulseProcessorBase.h"
#include "AudioFxDsp.h"

namespace lp
{
struct AudioDspHolder { AudioFxDsp dsp; }; // constructed before the base class that refers to it

class LivePulseAudioProcessor final : private AudioDspHolder, public LivePulseProcessorBase
{
public:
    LivePulseAudioProcessor();
    const juce::String getName() const override { return "LIVE PULSE AUDIO FX"; }
    bool producesMidi() const override { return false; }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    bool supportsDoublePrecisionProcessing() const override { return true; }
    void prepareToPlay (double sampleRate, int) override { dsp.prepare (sampleRate); }
    void releaseResources() override {}
    void reset() override { dsp.reset(); }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { process (b, m); }
    void processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer& m) override { process (b, m); }

private:
    template <typename Sample> void process (juce::AudioBuffer<Sample>&, juce::MidiBuffer&);
};
} // namespace lp
