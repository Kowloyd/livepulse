#include "MidiModulationGenerator.h"

namespace lp
{
namespace
{
int neutralOf (const ControlEngine& c) noexcept { return c.isOn (NeutralOn) ? c.choice (Neutral) : -1; }
int to7bit (double x01) noexcept { return std::clamp (int (std::lround (x01 * 127.0)), 0, 127); }
bool isPoly (const ControlEngine& c) noexcept { return c.choice (VoiceMode) == Voice::Poly && c.choice (TrigMode) != Trig::Free; }
} // namespace

void MidiModulationGenerator::prepare (double tickRate) noexcept
{
    dt = 1.0 / tickRate;
    for (size_t i = 0; i < voices.size(); ++i)
    {
        voices[i].pulse.prepare (tickRate);
        voices[i].pulse.setSeed (0xBEEF + i * 104729);
    }
    reset();
}

void MidiModulationGenerator::reset() noexcept
{
    for (auto& v : voices) { v.active = false; v.lastValue = -1; v.pulse.reset(); }
    for (auto& l : channelLanes) l.reset();
    for (auto* l : { &pulseLane, &panLane, &freqLane, &resLane, &levelLane }) l->reset();
}

int MidiModulationGenerator::activeVoices() const noexcept
{
    int n = 0;
    for (const auto& v : voices) n += v.active ? 1 : 0;
    return n;
}

bool MidiModulationGenerator::generates (const ControlEngine& c, int cc) noexcept
{
    if (c.isOn (MidiRun) && ! (isPoly (c) && c.choice (PolyOut) == PolyO::PolyPressure) && cc == c.choice (CcNum))
        return true;
    for (const auto& [on, num] : { std::pair { PanCcOn, PanCcNum }, { FreqCcOn, FreqCcNum }, { ResCcOn, ResCcNum }, { LevelCcOn, LevelCcNum } })
        if (c.isOn (on) && cc == c.choice (num))
            return true;
    return false;
}

int MidiModulationGenerator::pulseToCc (const ControlEngine& c, double wave, double depth) noexcept
{
    double x;
    switch (c.choice (CcPolarity))
    {
        case CcPol::DownFromMax: x = 1.0 - depth * (1.0 - wave); break;
        case CcPol::UpFromMin:   x = depth * wave; break;
        default:                 x = 0.5 + depth * (wave - 0.5); break;
    }
    return std::clamp (int (std::lround (lerp (double (c.value (CcMin)), double (c.value (CcMax)), x))), 0, 127);
}

void MidiModulationGenerator::noteOn (const ControlEngine& c, int channel, int note, int outChannel, int velocity) noexcept
{
    if (! isPoly (c) || outChannel == 0)
        return;
    VoiceState* target = nullptr;
    for (auto& v : voices)
        if (v.active && v.channel == channel && v.note == note) target = &v;
    for (auto& v : voices)
        if (target == nullptr && ! v.active) target = &v;
    if (target == nullptr) // steal the oldest
        for (auto& v : voices)
            if (target == nullptr || v.order < target->order) target = &v;

    auto& v = *target;
    if (! (v.active && v.note == note && v.channel == channel))
    {
        v.pulse.reset();
        v.lastValue = -1;
        v.since = 1.0e9;
    }
    v.active = true;
    v.channel = channel;
    v.note = note;
    v.outChannel = outChannel;
    v.order = ++orderCounter;
    v.pulse.setIdleDepth (0.0);
    v.pulse.trigger (c.pulseSettings(), velocity / 127.0);
}

void MidiModulationGenerator::noteOff (const ControlEngine& c, int channel, int note) noexcept
{
    if (! c.isOn (NoteOffRelease))
        return;
    for (auto& v : voices)
        if (v.active && v.channel == channel && v.note == note) v.pulse.release();
}

void MidiModulationGenerator::allNotesOff (int channel) noexcept
{
    for (auto& v : voices)
        if (v.active && v.channel == channel) v.pulse.release();
}

void MidiModulationGenerator::endVoice (const ControlEngine& c, VoiceState& v, int offset, MidiSink& out) noexcept
{
    const int neutral = neutralOf (c);
    if (v.lastValue >= 0 && neutral >= 0 && v.lastValue != neutral)
        out.emit3 (offset, 0xA0 | (v.outChannel - 1), v.note, neutral);
    v.active = false;
    v.lastValue = -1;
}

void MidiModulationGenerator::tickPoly (ControlEngine& c, int offset, MidiSink& out) noexcept
{
    const bool pressure = c.choice (PolyOut) == PolyO::PolyPressure;
    const int n = std::max (1, activeVoices());
    const double interval = n / double (c.value (CcRate)); // the limit covers all voices together
    std::array<const VoiceState*, 16> newest {};
    std::array<int, 16> channelValue {};

    for (auto& v : voices)
    {
        if (! v.active)
            continue;
        const auto f = v.pulse.next (c.pulseSettings());
        v.since += dt;
        const int value = pulseToCc (c, f.waveL, f.depth);
        const auto ch = size_t (v.outChannel - 1);
        if (newest[ch] == nullptr || v.order > newest[ch]->order)
        {
            newest[ch] = &v;
            channelValue[ch] = value;
        }
        if (pressure && value != v.lastValue && v.since >= interval)
        {
            out.emit3 (offset, 0xA0 | (v.outChannel - 1), v.note, value);
            v.lastValue = value;
            v.since = 0.0;
        }
    }
    for (size_t ch = 0; ch < channelLanes.size(); ++ch)
    {
        channelLanes[ch].advance (dt);
        if (! pressure && newest[ch] != nullptr && newest[ch]->pulse.isActive())
            channelLanes[ch].send (c.choice (CcNum), int (ch) + 1, channelValue[ch], 1.0 / c.value (CcRate), neutralOf (c), offset, out);
        else
            channelLanes[ch].rest (neutralOf (c), offset, out);
    }
    for (auto& v : voices)
        if (v.active && ! v.pulse.isActive()) endVoice (c, v, offset, out);
}

void MidiModulationGenerator::tick (ControlEngine& c, bool bypassed, int offset, MidiSink& out) noexcept
{
    const auto f = c.nextPulse();
    c.publish (f);

    const int chan = c.choice (CcChan) == 0 ? (c.choice (ChanRoute) == 0 ? c.lastNoteChannel() : c.choice (ChanRoute)) : c.choice (CcChan);
    const double interval = 1.0 / c.value (CcRate);
    const bool running = c.isOn (MidiRun) && ! bypassed, poly = isPoly (c);

    for (auto* l : { &pulseLane, &panLane, &freqLane, &resLane, &levelLane }) l->advance (dt);

    if (running && poly)
        tickPoly (c, offset, out);
    else if (activeVoices() > 0 || wasPoly)
    {
        for (auto& v : voices) if (v.active) endVoice (c, v, offset, out);
        for (auto& l : channelLanes) l.rest (neutralOf (c), offset, out);
    }
    wasPoly = running && poly;

    if (running && ! poly && c.isPulseActive())
        pulseLane.send (c.choice (CcNum), chan, pulseToCc (c, f.waveL, f.depth), interval, neutralOf (c), offset, out);
    else
        pulseLane.rest (neutralOf (c), offset, out);

    const auto lane = [&] (CcLane& l, int onParam, int ccParam, double value01, int neutral)
    {
        if (c.isOn (onParam) && ! bypassed)
            l.send (c.choice (ccParam), chan, to7bit (value01), interval, neutral, offset, out);
        else
            l.rest (neutral, offset, out);
    };
    const double pan = std::clamp (c.value (Pan) * 0.01 + c.mod (Dst::Pan) + c.panMovement() * f.depth * (2.0 * f.waveR - 1.0), -1.0, 1.0);
    lane (panLane, PanCcOn, PanCcNum, pan <= 0.0 ? 64.0 / 127.0 * (1.0 + pan) : (64.0 + 63.0 * pan) / 127.0, 64);
    // Frequency, resonance and level keep their last value when switched off: there is no universal neutral.
    const double freq = std::clamp (c.value (FiltFreq) * std::exp2 (5.0 * c.mod (Dst::FilterFreq)), 20.0, 20000.0);
    lane (freqLane, FreqCcOn, FreqCcNum, std::log (freq / 20.0) / std::log (1000.0), -1);
    lane (resLane, ResCcOn, ResCcNum, std::clamp (c.value (FiltRes) * 0.01 + c.mod (Dst::FilterRes), 0.0, 1.0), -1);
    lane (levelLane, LevelCcOn, LevelCcNum, std::clamp ((c.value (OutputGain) + 24.0 * c.mod (Dst::Output) + 24.0) / 36.0, 0.0, 1.0), -1);

    c.telemetry.pan.store (float (pan), std::memory_order_relaxed);
    if (const int v = pulseLane.getLastValue(); v >= 0 || ! poly)
        c.telemetry.lastCcValue.store (v, std::memory_order_relaxed);
}
} // namespace lp
