#include "LivePulseMidiProcessor.h"

namespace lp
{
/*  An AU MIDI effect ('aumi') must not have audio buses. VST3 has no MIDI effect type, and several hosts
    refuse a plugin without any audio bus, so the VST3 build offers a silent stereo output. */
juce::AudioProcessor::BusesProperties LivePulseMidiProcessor::busesForHost()
{
    const auto w = juce::PluginHostType::getPluginLoadedAs();
    if (w == wrapperType_AudioUnit || w == wrapperType_AudioUnitv3)
        return {};
    return BusesProperties().withOutput ("Output (silent)", juce::AudioChannelSet::stereo(), true);
}

LivePulseMidiProcessor::LivePulseMidiProcessor() : LivePulseProcessorBase (busesForHost(), dsp.control(), kMidi) {}

bool LivePulseMidiProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return l.getMainInputChannelSet().isDisabled()
        && (out.isDisabled() || out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void LivePulseMidiProcessor::prepareToPlay (double sampleRate, int)
{
    dsp.prepare (sampleRate);
    sink.buffer.ensureSize (1 << 17);
}

void LivePulseMidiProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals;
    const int n = audio.getNumSamples();
    audio.clear();
    sink.buffer.clear();
    dsp.beginBlock (syncFromHost());
    int at = 0;
    for (const auto m : midi)
    {
        at = juce::jlimit (at, juce::jmax (0, n), m.samplePosition);
        dsp.advanceTo (at, sink);
        dsp.handleEvent (at, m.data, m.numBytes, sink);
    }
    dsp.advanceTo (juce::jmax (at, n), sink);
    // Copy instead of swap: our buffer keeps its large pre-allocated storage.
    midi.clear();
    midi.addEvents (sink.buffer, 0, -1, 0);
}
} // namespace lp
