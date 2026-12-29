#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "ParameterDefs.h"

namespace lp
{
/** Builds the host-visible parameters of one plugin from the shared table. */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout (Target target);
juce::String formatValue (const ParamDef& d, float value);
float parseValue (const ParamDef& d, const juce::String& text);
} // namespace lp
