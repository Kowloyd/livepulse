#include "ParameterLayout.h"

namespace lp
{
juce::String formatValue (const ParamDef& d, float v)
{
    if (d.scale == Scale::Choice)
        return d.choices[juce::jlimit (0, d.numChoices - 1, juce::roundToInt (v))];
    if (d.scale == Scale::Toggle)
        return v >= 0.5f ? "On" : "Off";
    if (d.scale == Scale::Integer)
        return juce::String (juce::roundToInt (v));

    const juce::String unit (d.unit);
    if (unit == "Hz")
    {
        if (d.max > 1000.0f)
            return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
        return juce::String (v, v < 10.0f ? 2 : 1) + " Hz";
    }
    if (unit == "ms")
        return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (v, v < 10.0f ? 1 : 0) + " ms";
    if (unit == "dB")
        return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
    if (unit == "%")
        return juce::String (v, std::abs (v) < 10.0f && std::abs (v - std::round (v)) > 0.01f ? 1 : 0) + " %";
    if (unit == "deg")
        return juce::String (juce::roundToInt (v)) + juce::String::charToString (0x00B0);
    if (d.index == Pan || d.index == Balance)
        return std::abs (v) < 0.5f ? juce::String ("C") : juce::String (juce::roundToInt (std::abs (v))) + (v < 0 ? " L" : " R");
    return juce::String (juce::roundToInt (v)) + (unit.isEmpty() ? "" : " " + unit);
}

float parseValue (const ParamDef& d, const juce::String& text)
{
    const auto t = text.trim().toLowerCase().replaceCharacter (',', '.');
    if (d.scale == Scale::Choice)
    {
        for (int i = 0; i < d.numChoices; ++i)
            if (t == juce::String (d.choices[i]).toLowerCase()) return float (i);
        return t.getFloatValue();
    }
    if (d.scale == Scale::Toggle)
        return t == "on" || t == "true" || t.getFloatValue() >= 0.5f ? 1.0f : 0.0f;

    float v = t.getFloatValue();
    const juce::String unit (d.unit);
    if (unit == "Hz" && t.contains ("k")) v *= 1000.0f;
    if (unit == "ms" && t.endsWith ("s") && ! t.endsWith ("ms")) v *= 1000.0f;
    if ((d.index == Pan || d.index == Balance) && t.endsWithChar ('l')) v = -std::abs (v);
    return juce::jlimit (d.min, d.max, v);
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout (Target target)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < NumParams; ++i)
    {
        const auto& d = paramDef (i);
        if ((d.targets & target) == 0)
            continue;
        const juce::ParameterID id { d.id, 1 };

        if (d.scale == Scale::Toggle)
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (id, d.name, d.def >= 0.5f));
        }
        else if (d.scale == Scale::Choice)
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, d.name, juce::StringArray (d.choices, d.numChoices), juce::roundToInt (d.def)));
        }
        else if (d.scale == Scale::Integer)
        {
            layout.add (std::make_unique<juce::AudioParameterInt> (id, d.name, juce::roundToInt (d.min), juce::roundToInt (d.max), juce::roundToInt (d.def)));
        }
        else
        {
            const auto* def = &d;
            juce::NormalisableRange<float> range (d.min, d.max,
                [def] (float, float, float n) { return def->fromNorm (n); },
                [def] (float, float, float v) { return def->toNorm (v); },
                [def] (float, float, float v) { return juce::jlimit (def->min, def->max, v); });
            layout.add (std::make_unique<juce::AudioParameterFloat> (id, d.name, range, d.def,
                juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([def] (float v, int) { return formatValue (*def, v); })
                    .withValueFromStringFunction ([def] (const juce::String& t) { return parseValue (*def, t); })));
        }
    }
    return layout;
}
} // namespace lp
