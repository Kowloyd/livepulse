// Tests of the JUCE layer: state, presets, automation, editors, and the finished VST3 bundles loaded through a real host.
#include "../Source/AudioFX/LivePulseAudioProcessor.h"
#include "../Source/GUI/LivePulseEditor.h"
#include "../Source/MidiFX/LivePulseMidiProcessor.h"
#include "TestFramework.h"

using namespace lp;

namespace
{
juce::File outputDir; // set with --screenshots <dir>

void setValue (LivePulseProcessorBase& p, int i, float v) { p.parameter (i)->setValueNotifyingHost (paramDef (i).toNorm (v)); }
float getValue (LivePulseProcessorBase& p, int i) { return paramDef (i).fromNorm (p.parameter (i)->getValue()); }

/** Runs n blocks; the first one carries the given MIDI. Returns everything the plugin sent. */
juce::MidiBuffer run (juce::AudioProcessor& p, juce::AudioBuffer<float>& audio, const juce::MidiBuffer& midi, int blocks = 1)
{
    juce::MidiBuffer all;
    for (int i = 0; i < blocks; ++i)
    {
        juce::MidiBuffer m;
        if (i == 0) m = midi;
        p.processBlock (audio, m);
        all.addEvents (m, 0, -1, i * audio.getNumSamples());
    }
    return all;
}

void fillSine (juce::AudioBuffer<float>& b, double hz)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (c, i, float (0.5 * std::sin (juce::MathConstants<double>::twoPi * hz * i / 48000.0)));
}
} // namespace

TEST ("15 State: every parameter and MIDI assignment survives a save / restore")
{
    const auto check = [] (LivePulseProcessorBase& a, LivePulseProcessorBase& b)
    {
        juce::Random r (7);
        for (int i = 0; i < NumParams; ++i)
            if (auto* p = a.parameter (i)) p->setValueNotifyingHost (paramDef (i).toNorm (paramDef (i).fromNorm (r.nextFloat())));
        MidiMapping m;
        m.param = Rate; m.cc = 17; m.channel = 5; m.type = CcType::Absolute14; m.mode = MapMode::Add; m.invert = true; m.pickup = true; m.min = 0.2f; m.max = 0.8f; m.curve = -0.5f;
        a.engine.mappings.assign (m);

        juce::MemoryBlock data;
        a.getStateInformation (data);
        b.setStateInformation (data.getData(), int (data.getSize()));
        for (int i = 0; i < NumParams; ++i)
            if (auto* p = a.parameter (i)) CHECK_NEAR (p->getValue(), b.parameter (i)->getValue(), 2.0e-5);
        CHECK (b.engine.mappings.findForParam (Rate) == m);
        b.setStateInformation ("garbage", 7);
        CHECK (b.engine.mappings.findForParam (Rate) == m);
    };
    LivePulseAudioProcessor a1, a2;
    check (a1, a2);
    LivePulseMidiProcessor m1, m2;
    check (m1, m2);
}

TEST ("15b Factory presets: all present, every entry is a real parameter with a valid value")
{
    LivePulseAudioProcessor a;
    LivePulseMidiProcessor m;
    juce::StringArray names;
    for (auto* p : std::initializer_list<LivePulseProcessorBase*> { &a, &m })
    {
        const auto& list = p->presets.getPresets();
        for (int i = 0; i < int (list.size()); ++i)
        {
            if (! list[size_t (i)].isFactory()) continue;
            names.addIfNotAlreadyThere (list[size_t (i)].name);
            CHECK (p->presets.load (i));
            CHECK (! p->presets.isModified());
            if (list[size_t (i)].data["params"].hasProperty ("rate_end")) // the envelope must land on the base rate
                CHECK_NEAR (getValue (*p, Rate), getValue (*p, RateEnd), 0.01);
            for (const auto& prop : list[size_t (i)].data["params"].getDynamicObject()->getProperties())
            {
                const int index = findParam (prop.name.toString().toRawUTF8());
                CHECK (index >= 0);
                if (index < 0) { std::printf ("      unknown: %s\n", prop.name.toString().toRawUTF8()); continue; }
                const auto& d = paramDef (index);
                if (d.scale == Scale::Choice)
                    CHECK (juce::StringArray (d.choices, d.numChoices).contains (prop.value.toString()));
                else if (d.scale != Scale::Toggle)
                {
                    CHECK (float (prop.value) >= d.min && float (prop.value) <= d.max);
                    if (p->parameter (index) != nullptr) CHECK_NEAR (getValue (*p, index), float (prop.value), 0.001 * (d.max - d.min));
                }
            }
        }
    }
    CHECK (names.size() == 15);
    a.presets.load (a.presets.indexOf ("LIVE NOW", true));
    CHECK_NEAR (getValue (a, RateStart), 35.0, 0.01);
    CHECK_NEAR (getValue (a, Rate), 3.1, 0.01);
    CHECK_NEAR (getValue (a, Decay), 1300, 0.5);
}

TEST ("15c User presets: save, save as, rename, favourite, export, import, delete")
{
    const auto root = juce::File::createTempFile ("lp_presets");
    LivePulseAudioProcessor p;
    PresetManager pm (p.apvts, p.stateManager, kAudio, root);
    setValue (p, Rate, 12.0f);
    CHECK (pm.isModified());
    CHECK (pm.save().failed()); // factory preset is current
    CHECK (pm.saveAs ("My / Sound", "Mine").wasOk());
    CHECK (! pm.isModified());
    CHECK (pm.saveAs ("My / Sound", "Mine").failed());
    setValue (p, Rate, 20.0f);
    CHECK (pm.save().wasOk());
    pm.load (0);
    pm.load (pm.indexOf ("My / Sound", false));
    CHECK_NEAR (getValue (p, Rate), 20.0, 0.01);
    pm.toggleFavourite (pm.getPresets()[size_t (pm.indexOf ("My / Sound", false))]);
    CHECK (pm.rename (pm.indexOf ("My / Sound", false), "Renamed").wasOk());
    CHECK (pm.isFavourite (pm.getPresets()[size_t (pm.indexOf ("Renamed", false))]));
    const auto file = root.getChildFile ("export.lppreset");
    CHECK (pm.exportFile (pm.indexOf ("Renamed", false), file).wasOk());
    CHECK (pm.importFile (file).wasOk());
    CHECK (pm.indexOf ("Renamed 2", false) >= 0);
    CHECK (pm.exportFile (0, file).wasOk() && pm.importFile (file).wasOk()); // factory presets can be exported too
    file.replaceWithText ("{ \"format\": \"something else\" }");
    CHECK (pm.importFile (file).failed());
    CHECK (pm.getCategories().contains ("Mine"));
    CHECK (pm.remove (pm.indexOf ("Renamed 2", false)).wasOk());
    CHECK (pm.indexOf ("Renamed 2", false) < 0);
    CHECK (pm.remove (0).failed());
    CHECK (p.stateManager.applyMapProfile (p.stateManager.mapProfileToJson()) && ! p.stateManager.applyMapProfile ("[1,2"));
    root.deleteRecursively();
}

TEST ("16 Host automation: IDs, text, MIDI Learn moves the host parameter")
{
    LivePulseAudioProcessor p;
    CHECK (p.parameter (Rate)->paramID == "rate");
    CHECK (p.parameter (Rate)->getText (paramDef (Rate).toNorm (3.1f), 32) == "3.10 Hz");
    CHECK_NEAR (paramDef (Decay).fromNorm (p.parameter (Decay)->getValueForText ("1.3 s")), 1300, 1);
    CHECK_NEAR (paramDef (Pan).fromNorm (p.parameter (Pan)->getValueForText ("30 L")), -30, 0.01);

    p.prepareToPlay (48000, 512);
    juce::AudioBuffer<float> b (2, 512);
    p.engine.learn.start (Rate);
    juce::MidiBuffer m;
    m.addEvent (juce::MidiMessage::controllerEvent (1, 20, 10), 0);
    run (p, b, m);
    for (int i = 0; i < 6; ++i) p.serviceMessageThread();
    CHECK (p.engine.mappings.findForParam (Rate).cc == 20);
    m.clear();
    m.addEvent (juce::MidiMessage::controllerEvent (1, 20, 127), 100);
    run (p, b, m);
    p.serviceMessageThread();
    CHECK_NEAR (getValue (p, Rate), 100.0, 0.01); // the knob on screen and the automation lane follow
    setValue (p, Rate, 7.0f);
    run (p, b, {});
    CHECK_NEAR (p.engine.value (Rate), 7.0, 0.01);
}

TEST ("Audio buses: mono, stereo, mono to stereo, stereo to mono, double precision")
{
    for (int in : { 1, 2 })
        for (int out : { 1, 2 })
        {
            LivePulseAudioProcessor p;
            juce::AudioProcessor::BusesLayout l;
            l.inputBuses.add (juce::AudioChannelSet::canonicalChannelSet (in));
            l.outputBuses.add (juce::AudioChannelSet::canonicalChannelSet (out));
            CHECK (p.setBusesLayout (l));
            p.prepareToPlay (48000, 512);
            juce::AudioBuffer<float> b (juce::jmax (in, out), 512);
            fillSine (b, 440);
            run (p, b, {});
            for (int c = 0; c < out; ++c) CHECK (b.getRMSLevel (c, 0, 512) > 0.05f);
        }
    LivePulseAudioProcessor p;
    p.setProcessingPrecision (juce::AudioProcessor::doublePrecision);
    p.prepareToPlay (48000, 64);
    juce::AudioBuffer<double> d (2, 64);
    juce::MidiBuffer m;
    p.processBlock (d, m);
    juce::AudioProcessor::BusesLayout surround;
    surround.inputBuses.add (juce::AudioChannelSet::create5point1());
    surround.outputBuses.add (juce::AudioChannelSet::create5point1());
    CHECK (! p.checkBusesLayoutSupported (surround));
}

TEST ("Editors: both open, resize, show every page, and close cleanly")
{
    LivePulseAudioProcessor a;
    LivePulseMidiProcessor m;
    MidiMapping map;
    for (auto [param, cc] : { std::pair { Rate, 20 }, { Depth, 21 }, { FiltFreq, 74 } }) { map.param = param; map.cc = cc; a.engine.mappings.assign (map); m.engine.mappings.assign (map); }
    for (auto* p : std::initializer_list<LivePulseProcessorBase*> { &a, &m })
    {
        p->prepareToPlay (48000, 480);
        juce::AudioBuffer<float> b (2, 480);
        juce::MidiBuffer notes;
        notes.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
        for (int i = 0; i < 90; ++i) { fillSine (b, 200); run (*p, b, i == 10 ? notes : juce::MidiBuffer()); }

        for (int page = -1; page < 6; ++page)
        {
            p->advancedOpen = page >= 0;
            std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditor());
            juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
            const std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
            {
                if (auto* adv = dynamic_cast<AdvancedPanel*> (&c); adv != nullptr && page < 5 && page >= 0) { adv->showPage (page); adv->refresh(); }
                if (auto* br = dynamic_cast<PresetBrowser*> (&c); br != nullptr && page == 5) br->open (false);
                for (auto* child : c.getChildren()) visit (*child);
            };
            visit (*e);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
            CHECK (e->getWidth() == LivePulseEditor::kWidth);
            const auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f);
            CHECK (image.isValid());
            if (outputDir != juce::File())
            {
                auto file = outputDir.getChildFile ((p->isMidiFx() ? "midi_" : "audio_") + juce::String (page + 1) + ".png");
                file.deleteFile();
                juce::FileOutputStream out (file);
                juce::PNGImageFormat().writeImageToStream (image, out);
            }
            e->setSize (800, 800);
            e->setSize (1600, 1600);
            CHECK (p->editorSize.x == 1600);
            p->editorSize = {};
        }
        p->editorSize = {};
    }
}

TEST ("Finished VST3 bundles load in a host, process, and restore their state")
{
    juce::VST3PluginFormat format;
    for (const char* name : { "LIVE PULSE AUDIO FX.vst3", "LIVE PULSE MIDI FX.vst3" })
    {
        const bool midi = juce::String (name).contains ("MIDI");
        juce::Array<juce::File> found;
        juce::File (LIVEPULSE_ARTEFACTS).findChildFiles (found, juce::File::findFilesAndDirectories, true, name);
        CHECK (! found.isEmpty());
        if (found.isEmpty()) continue;
        // On Windows the binary inside the bundle has the same name: take the outer folder.
        std::sort (found.begin(), found.end(), [] (const juce::File& a, const juce::File& c) { return a.getFullPathName().length() < c.getFullPathName().length(); });
        juce::OwnedArray<juce::PluginDescription> types;
        format.findAllTypesForFile (types, found[0].getFullPathName());
        CHECK (types.size() == 1);
        if (types.isEmpty()) continue;
        std::printf ("      %s: category \"%s\", instrument flag %d\n", types[0]->name.toRawUTF8(), types[0]->category.toRawUTF8(), int (types[0]->isInstrument));
        juce::String error;
        auto plugin = format.createInstanceFromDescription (*types[0], 48000, 512, error);
        CHECK (plugin != nullptr);
        if (plugin == nullptr) { std::printf ("      %s\n", error.toRawUTF8()); continue; }
        CHECK (plugin->acceptsMidi());
        CHECK (plugin->producesMidi() == midi);
        plugin->prepareToPlay (48000, 512);
        juce::AudioBuffer<float> b (juce::jmax (2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), 512);
        fillSine (b, 440);
        juce::MidiBuffer notes;
        notes.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 10);
        const auto out = run (*plugin, b, notes, 40);
        if (midi)
        {
            int cc = 0, ons = 0;
            for (const auto m : out) { cc += m.getMessage().isController() ? 1 : 0; ons += m.getMessage().isNoteOn() ? 1 : 0; }
            CHECK (cc > 20 && ons == 1);
        }
        else
            CHECK (b.getMagnitude (0, 512) < 2.0f);

        juce::MemoryBlock s1, s2;
        for (auto* param : plugin->getParameters())
            if (param->getName (32) == "Rate") param->setValueNotifyingHost (0.9f);
        run (*plugin, b, {}, 2);
        plugin->getStateInformation (s1);
        for (auto* param : plugin->getParameters())
            if (param->getName (32) == "Rate") param->setValueNotifyingHost (0.1f);
        run (*plugin, b, {}, 2);
        plugin->setStateInformation (s1.getData(), int (s1.getSize()));
        run (*plugin, b, {}, 2);
        for (auto* param : plugin->getParameters())
            if (param->getName (32) == "Rate") CHECK_NEAR (param->getValue(), 0.9, 1e-4);
        plugin->releaseResources();
    }
}

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && juce::String (argv[1]) == "--screenshots")
        outputDir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
    return runAllTests();
}
