#include "LivePulseAudioProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new lp::LivePulseAudioProcessor(); }
