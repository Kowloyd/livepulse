#include "LivePulseMidiProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new lp::LivePulseMidiProcessor(); }
