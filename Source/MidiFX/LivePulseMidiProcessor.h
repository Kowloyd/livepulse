#pragma once
#include "../Core/LivePulseProcessorBase.h"
#include "MidiFxDsp.h"

namespace lp
{
struct MidiDspHolder { MidiFxDsp dsp; }; // constructed before the base class that refers to it

class LivePulseMidiProcessor final : private MidiDspHolder, public LivePulseProcessorBase
{
public:
    LivePulseMidiProcessor();
    const juce::String getName() const override { return "LIVE PULSE MIDI FX"; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    void reset() override { dsp.reset(); }
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

private:
    static BusesProperties busesForHost();
    struct BufferSink final : MidiSink
    {
        juce::MidiBuffer buffer;
        void emit (int offset, const std::uint8_t* d, int size) noexcept override { buffer.addEvent (d, size, offset); }
    };
    BufferSink sink;
};
} // namespace lp
