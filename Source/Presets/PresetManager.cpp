#include "PresetManager.h"
#include <BinaryData.h>

namespace lp
{
namespace
{
constexpr auto kFormat = "LivePulsePreset";
constexpr auto kExtension = ".lppreset";
} // namespace

juce::File PresetManager::defaultRoot()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("LIVE PULSE");
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, PluginStateManager& m, Target t, juce::File r)
    : apvts (s), state (m), target (t), root (std::move (r))
{
    favourites.addLines (root.getChildFile ("favourites.txt").loadFileAsString());
    favourites.removeEmptyStrings();
    rescan();
    reference = snapshot();
}

void PresetManager::rescan()
{
    presets.clear();
    const auto bank = juce::JSON::fromString (juce::String::fromUTF8 (BinaryData::FactoryPresets_json, BinaryData::FactoryPresets_jsonSize));
    if (const auto* list = bank.getProperty ("presets", {}).getArray())
        for (const auto& p : *list)
        {
            const auto wanted = p.getProperty ("targets", "both").toString();
            if (wanted == "both" || (wanted == "midi") == (target == kMidi))
                presets.push_back ({ p["name"], p["category"], p["description"], p, {} });
        }

    auto files = root.getChildFile ("Presets").findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExtension);
    files.sort();
    for (const auto& f : files)
    {
        const auto v = juce::JSON::fromString (f.loadFileAsString());
        if (validate (v).wasOk())
            presets.push_back ({ v["name"], v.getProperty ("category", "User"), v.getProperty ("description", ""), v, f });
    }
}

juce::Result PresetManager::validate (const juce::var& v)
{
    if (v.getProperty ("format", "").toString() != kFormat || ! v.getProperty ("params", {}).isObject())
        return juce::Result::fail ("This is not a LIVE PULSE preset.");
    if (int (v.getProperty ("version", 0)) > PluginStateManager::kVersion)
        return juce::Result::fail ("This preset was made with a newer version of LIVE PULSE.");
    if (v.getProperty ("name", "").toString().trim().isEmpty())
        return juce::Result::fail ("The preset has no name.");
    return juce::Result::ok();
}

juce::StringArray PresetManager::getCategories() const
{
    juce::StringArray c;
    for (const auto& p : presets) c.addIfNotAlreadyThere (p.category);
    c.sort (true);
    return c;
}

int PresetManager::indexOf (const juce::String& name, bool factory) const
{
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].name == name && presets[i].isFactory() == factory) return int (i);
    return -1;
}

std::vector<float> PresetManager::snapshot() const
{
    std::vector<float> v;
    for (int i = 0; i < NumParams; ++i)
        if (const auto* p = apvts.getParameter (paramDef (i).id); p != nullptr && i != Bypass)
            v.push_back (p->getValue());
    return v;
}

bool PresetManager::isModified() const
{
    if (reference.empty())
        return true;
    const auto now = snapshot();
    for (size_t i = 0; i < now.size(); ++i)
        if (std::abs (now[i] - reference[i]) > 1.0e-4f) return true;
    return false;
}

void PresetManager::setCurrent (const juce::String& name, bool factory, bool matches)
{
    currentName = name;
    currentIsFactory = factory;
    if (matches) reference = snapshot(); else reference.clear();
}

bool PresetManager::load (int index)
{
    if (! juce::isPositiveAndBelow (index, int (presets.size())))
        return false;
    const auto p = presets[size_t (index)];
    state.applyParameters (p.data["params"], false);
    if (p.data.hasProperty ("midiMap")) // presets without a map leave the assignments alone
        state.applyMappings (p.data["midiMap"]);
    setCurrent (p.name, p.isFactory(), true);
    return true;
}

void PresetManager::step (int delta)
{
    const int n = int (presets.size());
    if (n == 0)
        return;
    const int i = getCurrentIndex();
    load (i < 0 ? 0 : ((i + delta) % n + n) % n);
}

juce::File PresetManager::fileFor (const juce::String& name) const
{
    return root.getChildFile ("Presets").getChildFile (juce::File::createLegalFileName (name.trim()) + kExtension);
}

juce::Result PresetManager::write (const juce::File& f, const juce::String& name, const juce::String& category, const juce::String& description)
{
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    o->setProperty ("format", kFormat);
    o->setProperty ("version", PluginStateManager::kVersion);
    o->setProperty ("name", name.trim());
    o->setProperty ("category", category.trim().isEmpty() ? juce::String ("User") : category.trim());
    o->setProperty ("description", description);
    o->setProperty ("params", state.parametersToVar());
    if (includeMidiMap)
        o->setProperty ("midiMap", state.mappingsToVar());
    if (const auto r = f.getParentDirectory().createDirectory(); r.failed())
        return r;
    return f.replaceWithText (juce::JSON::toString (v)) ? juce::Result::ok() : juce::Result::fail ("Could not write " + f.getFullPathName());
}

juce::Result PresetManager::saveAs (const juce::String& name, const juce::String& category, bool overwrite)
{
    const auto n = name.trim();
    if (n.isEmpty() || juce::File::createLegalFileName (n).isEmpty())
        return juce::Result::fail ("Please enter a name.");
    const auto f = fileFor (n);
    if (f.existsAsFile() && ! overwrite)
        return juce::Result::fail ("A preset with this name already exists.");
    if (const auto r = write (f, n, category, {}); r.failed())
        return r;
    rescan();
    setCurrent (n, false, true);
    return juce::Result::ok();
}

juce::Result PresetManager::save()
{
    const int i = getCurrentIndex();
    if (i < 0 || currentIsFactory)
        return juce::Result::fail ("Factory presets cannot be overwritten. Use Save As.");
    const auto p = presets[size_t (i)];
    if (const auto r = write (p.file, p.name, p.category, p.description); r.failed())
        return r;
    rescan();
    setCurrent (p.name, false, true);
    return juce::Result::ok();
}

juce::Result PresetManager::rename (int index, const juce::String& newName)
{
    const auto n = newName.trim();
    if (! juce::isPositiveAndBelow (index, int (presets.size())) || presets[size_t (index)].isFactory())
        return juce::Result::fail ("Factory presets cannot be renamed.");
    if (n.isEmpty())
        return juce::Result::fail ("Please enter a name.");
    const auto p = presets[size_t (index)];
    const auto f = fileFor (n);
    if (f != p.file && f.existsAsFile())
        return juce::Result::fail ("A preset with this name already exists.");
    p.data.getDynamicObject()->setProperty ("name", n);
    if (! f.replaceWithText (juce::JSON::toString (p.data)))
        return juce::Result::fail ("Could not write the preset.");
    if (f != p.file)
        p.file.deleteFile();
    if (favourites.contains ("U:" + p.name))
    {
        favourites.removeString ("U:" + p.name);
        favourites.add ("U:" + n);
        saveFavourites();
    }
    if (currentName == p.name && ! currentIsFactory)
        currentName = n;
    rescan();
    return juce::Result::ok();
}

juce::Result PresetManager::remove (int index)
{
    if (! juce::isPositiveAndBelow (index, int (presets.size())) || presets[size_t (index)].isFactory())
        return juce::Result::fail ("Factory presets cannot be deleted.");
    const auto p = presets[size_t (index)];
    if (! p.file.moveToTrash() && ! p.file.deleteFile())
        return juce::Result::fail ("Could not delete the preset.");
    favourites.removeString (key (p));
    saveFavourites();
    rescan();
    return juce::Result::ok();
}

juce::Result PresetManager::importFile (const juce::File& source)
{
    if (source.getSize() > 4 * 1024 * 1024)
        return juce::Result::fail ("The file is too large to be a preset.");
    const auto v = juce::JSON::fromString (source.loadFileAsString());
    if (const auto r = validate (v); r.failed())
        return r;
    auto name = v["name"].toString().trim();
    for (int i = 2; fileFor (name).existsAsFile(); ++i)
        name = v["name"].toString().trim() + " " + juce::String (i);
    v.getDynamicObject()->setProperty ("name", name);
    const auto f = fileFor (name);
    if (const auto r = f.getParentDirectory().createDirectory(); r.failed())
        return r;
    if (! f.replaceWithText (juce::JSON::toString (v)))
        return juce::Result::fail ("Could not write the preset.");
    rescan();
    load (indexOf (name, false));
    return juce::Result::ok();
}

juce::Result PresetManager::exportFile (int index, const juce::File& dest) const
{
    if (! juce::isPositiveAndBelow (index, int (presets.size())))
        return juce::Result::fail ("No preset selected.");
    const auto& p = presets[size_t (index)];
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    for (const auto& prop : p.data.getDynamicObject()->getProperties()) o->setProperty (prop.name, prop.value);
    o->setProperty ("format", kFormat);
    o->setProperty ("version", PluginStateManager::kVersion);
    return dest.replaceWithText (juce::JSON::toString (v)) ? juce::Result::ok() : juce::Result::fail ("Could not write " + dest.getFullPathName());
}

bool PresetManager::isFavourite (const Preset& p) const { return favourites.contains (key (p)); }

void PresetManager::toggleFavourite (const Preset& p)
{
    if (isFavourite (p)) favourites.removeString (key (p)); else favourites.add (key (p));
    saveFavourites();
}

void PresetManager::saveFavourites() const
{
    if (root.createDirectory().wasOk())
        root.getChildFile ("favourites.txt").replaceWithText (favourites.joinIntoString ("\n"));
}
} // namespace lp
