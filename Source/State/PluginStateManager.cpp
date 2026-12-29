#include "PluginStateManager.h"

namespace lp
{
namespace
{
const juce::StringArray kTypes { "7bit", "14bit", "relative-twos", "relative-offset", "relative-sign" };
const juce::StringArray kModes { "set", "add", "multiply" };
double finite (const juce::var& v, double fallback)
{
    const double d = v.isVoid() ? fallback : double (v);
    return std::isfinite (d) ? d : fallback;
}
} // namespace

juce::var PluginStateManager::parametersToVar() const
{
    auto* o = new juce::DynamicObject();
    for (int i = 0; i < NumParams; ++i)
    {
        const auto& d = paramDef (i);
        const auto* p = apvts.getParameter (d.id);
        if (p == nullptr)
            continue;
        const float v = d.fromNorm (p->getValue());
        if (d.scale == Scale::Toggle)       o->setProperty (d.id, v >= 0.5f);
        else if (d.scale == Scale::Choice)  o->setProperty (d.id, juce::String (d.choices[juce::roundToInt (v)]));
        else if (d.scale == Scale::Integer) o->setProperty (d.id, juce::roundToInt (v));
        else                                o->setProperty (d.id, double (v));
    }
    return o;
}

void PluginStateManager::applyParameters (const juce::var& object, bool includeBypass)
{
    for (int i = 0; i < NumParams; ++i)
    {
        const auto& d = paramDef (i);
        auto* p = apvts.getParameter (d.id);
        if (p == nullptr || (i == Bypass && ! includeBypass))
            continue;
        const auto v = object.getProperty (d.id, {});
        float value = d.def;
        if (v.isString())       value = parseValue (d, v.toString());
        else if (v.isBool())    value = bool (v) ? 1.0f : 0.0f;
        else if (! v.isVoid())  value = float (finite (v, d.def));

        const float norm = d.toNorm (value);
        if (std::abs (p->getValue() - norm) > 1.0e-7f)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (norm);
            p->endChangeGesture();
        }
    }
}

juce::var PluginStateManager::mappingsToVar() const
{
    juce::Array<juce::var> list;
    for (const auto& m : engine.mappings.getTable())
    {
        if (! m.isUsed())
            continue;
        auto* o = new juce::DynamicObject();
        o->setProperty ("param", juce::String (paramDef (m.param).id));
        o->setProperty ("cc", m.cc);
        o->setProperty ("channel", m.channel);
        o->setProperty ("type", kTypes[int (m.type)]);
        o->setProperty ("mode", kModes[int (m.mode)]);
        o->setProperty ("invert", m.invert);
        o->setProperty ("pickup", m.pickup);
        o->setProperty ("active", m.active);
        o->setProperty ("min", double (m.min));
        o->setProperty ("max", double (m.max));
        o->setProperty ("curve", double (m.curve));
        list.add (o);
    }
    return list;
}

bool PluginStateManager::applyMappings (const juce::var& data)
{
    const auto* list = data.getArray();
    if (list == nullptr)
        return false;
    MappingTable table {};
    size_t n = 0;
    for (const auto& v : *list)
    {
        const int param = findParam (v.getProperty ("param", "").toString().toRawUTF8());
        if (param < 0 || ! paramDef (param).isContinuous() || n >= table.size())
            continue;
        MidiMapping m;
        m.param = param;
        m.cc = juce::jlimit (0, 127, int (v.getProperty ("cc", 0)));
        m.channel = juce::jlimit (0, 16, int (v.getProperty ("channel", 0)));
        m.type = CcType (juce::jmax (0, kTypes.indexOf (v.getProperty ("type", "7bit").toString())));
        m.mode = MapMode (juce::jmax (0, kModes.indexOf (v.getProperty ("mode", "set").toString())));
        m.invert = v.getProperty ("invert", false);
        m.pickup = v.getProperty ("pickup", false);
        m.active = v.getProperty ("active", true);
        m.min = float (juce::jlimit (0.0, 1.0, finite (v.getProperty ("min", 0.0), 0.0)));
        m.max = float (juce::jlimit (0.0, 1.0, finite (v.getProperty ("max", 1.0), 1.0)));
        m.curve = float (juce::jlimit (-1.0, 1.0, finite (v.getProperty ("curve", 0.0), 0.0)));
        table[n++] = m;
    }
    engine.mappings.setTable (table);
    return true;
}

juce::String PluginStateManager::mapProfileToJson() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "LivePulseMidiMap");
    o->setProperty ("version", kVersion);
    o->setProperty ("midiMap", mappingsToVar());
    return juce::JSON::toString (juce::var (o));
}

bool PluginStateManager::applyMapProfile (const juce::String& json)
{
    const auto v = juce::JSON::fromString (json);
    return v.getProperty ("format", "").toString() == "LivePulseMidiMap" && applyMappings (v.getProperty ("midiMap", {}));
}
} // namespace lp
