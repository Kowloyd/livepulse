#include "LivePulseAudioProcessor.h"

namespace lp
{
LivePulseAudioProcessor::LivePulseAudioProcessor()
    : LivePulseProcessorBase (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                               .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
                              dsp.control(), kAudio)
{
}

bool LivePulseAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto ok = [] (const juce::AudioChannelSet& s) { return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };
    return ok (l.getMainInputChannelSet()) && ok (l.getMainOutputChannelSet());
}

template <typename Sample>
void LivePulseAudioProcessor::process (juce::AudioBuffer<Sample>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals;
    const int numIn = juce::jmin (2, getMainBusNumInputChannels()), numOut = juce::jmin (2, getMainBusNumOutputChannels());
    const int n = buffer.getNumSamples();
    dsp.beginBlock (syncFromHost());
    if (numIn == 0 || numOut == 0)
    {
        buffer.clear();
        return;
    }
    // render() reads both inputs before it writes, so input and output may share memory.
    const Sample* in[2] { buffer.getReadPointer (0), buffer.getReadPointer (numIn - 1) };
    Sample* out[2] { buffer.getWritePointer (0), buffer.getWritePointer (numOut - 1) };

    int done = 0;
    for (const auto m : midi)
    {
        const int at = juce::jlimit (done, n, m.samplePosition);
        dsp.render (in, numIn, out, numOut, done, at - done);
        done = at;
        dsp.handleMidi (m.data, m.numBytes);
    }
    dsp.render (in, numIn, out, numOut, done, n - done);
    midi.clear();
}
} // namespace lp
