#include "LivePulseProcessorBase.h"
#include "../GUI/LivePulseEditor.h"

namespace lp
{
LivePulseProcessorBase::LivePulseProcessorBase (const BusesProperties& buses, ControlEngine& e, Target t)
    : AudioProcessor (buses), apvts (*this, nullptr, "LIVE_PULSE", createParameterLayout (t)),
      engine (e), target (t), stateManager (apvts, e), presets (apvts, stateManager, t)
{
    for (int i = 0; i < NumParams; ++i)
        params[size_t (i)] = parameter (i);
    startTimerHz (30);
}

LivePulseProcessorBase::~LivePulseProcessorBase() { stopTimer(); }

juce::AudioProcessorEditor* LivePulseProcessorBase::createEditor() { return new LivePulseEditor (*this); }

Transport LivePulseProcessorBase::syncFromHost() noexcept
{
    for (int i = 0; i < NumParams; ++i)
        if (const auto* p = params[size_t (i)])
            engine.setHostNorm (i, p->getValue());

    Transport t;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (const auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 0.0) { t.bpm = *bpm; t.hasBpm = true; }
            if (const auto ppq = pos->getPpqPosition()) { t.ppq = *ppq; t.hasPpq = true; }
            t.playing = pos->getIsPlaying();
        }
    return t;
}

void LivePulseProcessorBase::serviceMessageThread()
{
    engine.learn.pump();
    for (int i = 0; i < NumParams; ++i)
    {
        auto* p = params[size_t (i)];
        if (p == nullptr)
            continue;
        auto& ticks = gestureTicks[size_t (i)];
        if (float norm = 0.0f; engine.takeMidiEdit (i, norm))
        {
            if (ticks == 0) p->beginChangeGesture();
            ticks = 15; // the gesture ends half a second after the last movement
            engine.willPushToHost (i, norm);
            p->setValueNotifyingHost (norm);
        }
        else if (ticks > 0 && --ticks == 0)
        {
            p->endChangeGesture();
        }
    }
}

void LivePulseProcessorBase::getStateInformation (juce::MemoryBlock& dest)
{
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    o->setProperty ("format", "LivePulseState");
    o->setProperty ("version", PluginStateManager::kVersion);
    o->setProperty ("preset", presets.getCurrentName());
    o->setProperty ("presetIsFactory", presets.isCurrentFactory());
    o->setProperty ("presetModified", presets.isModified());
    o->setProperty ("params", stateManager.parametersToVar());
    o->setProperty ("midiMap", stateManager.mappingsToVar());
    o->setProperty ("editorWidth", editorSize.x);
    o->setProperty ("advancedOpen", advancedOpen);
    const auto text = juce::JSON::toString (v, true);
    dest.replaceAll (text.toRawUTF8(), text.getNumBytesAsUTF8());
}

void LivePulseProcessorBase::setStateInformation (const void* data, int size)
{
    const auto v = juce::JSON::fromString (juce::String::fromUTF8 (static_cast<const char*> (data), size));
    if (v.getProperty ("format", "").toString() != "LivePulseState")
        return;
    stateManager.applyParameters (v["params"], true);
    stateManager.applyMappings (v["midiMap"]);
    presets.setCurrent (v.getProperty ("preset", "LIVE NOW"), v.getProperty ("presetIsFactory", true), ! bool (v.getProperty ("presetModified", true)));
    editorSize.x = juce::jlimit (0, 4000, int (v.getProperty ("editorWidth", 0)));
    advancedOpen = v.getProperty ("advancedOpen", false);
}
} // namespace lp
