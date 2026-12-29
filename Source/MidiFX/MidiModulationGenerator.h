#pragma once
#include <array>
#include "../Core/ControlEngine.h"
#include "MidiSink.h"

namespace lp
{
/** One rate-limited stream of controller values. Sends only when the 7-bit value changes. */
class CcLane
{
public:
    void reset() noexcept { cc = channel = lastValue = -1; since = 1.0e9; }
    void advance (double seconds) noexcept { since += seconds; }
    bool owns (int c) const noexcept { return lastValue >= 0 && c == cc; }

    void send (int newCc, int newChannel, int value, double minInterval, int neutral, int offset, MidiSink& out) noexcept
    {
        if (newCc != cc || newChannel != channel)
        {
            rest (neutral, offset, out);
            cc = newCc;
            channel = newChannel;
        }
        if (value == lastValue || since < minInterval)
            return;
        write (value, offset, out);
    }
    /** Leaves the old destination in a defined state (neutral < 0: just stop). */
    void rest (int neutral, int offset, MidiSink& out) noexcept
    {
        if (lastValue >= 0 && neutral >= 0 && lastValue != neutral)
            write (neutral, offset, out);
        lastValue = -1;
        since = 1.0e9;
    }
    int getLastValue() const noexcept { return lastValue; }

private:
    void write (int value, int offset, MidiSink& out) noexcept
    {
        out.emit3 (offset, 0xB0 | (channel - 1), cc, value);
        lastValue = value;
        since = 0.0;
    }
    int cc = -1, channel = -1, lastValue = -1;
    double since = 1.0e9;
};

/** Converts pulse and modulation values to controller messages, monophonic or per note. */
class MidiModulationGenerator
{
public:
    void prepare (double tickRate) noexcept;
    void reset() noexcept;

    /** Poly mode: one independent pulse per note. outChannel is where the note was sent. */
    void noteOn (const ControlEngine& c, int channel, int note, int outChannel, int velocity) noexcept;
    void noteOff (const ControlEngine& c, int channel, int note) noexcept;
    void allNotesOff (int channel) noexcept;

    void tick (ControlEngine& c, bool stopped, int offset, MidiSink& out) noexcept;

    /** True for a controller number this plugin is currently generating. */
    static bool generates (const ControlEngine& c, int cc) noexcept;
    int activeVoices() const noexcept;

private:
    struct VoiceState
    {
        PulseEngine pulse;
        bool active = false;
        int channel = 0, note = 0, outChannel = 1, lastValue = -1;
        double since = 0.0;
        std::uint32_t order = 0;
    };
    static int pulseToCc (const ControlEngine& c, double wave, double depth) noexcept;
    void tickPoly (ControlEngine& c, int offset, MidiSink& out) noexcept;
    void endVoice (const ControlEngine& c, VoiceState& v, int offset, MidiSink& out) noexcept;

    static constexpr int kVoices = 16;
    std::array<VoiceState, kVoices> voices;
    std::array<CcLane, 16> channelLanes; // Poly "CC per Channel"
    CcLane pulseLane, panLane, freqLane, resLane, levelLane;
    double dt = 1.0 / 3000.0;
    std::uint32_t orderCounter = 0;
    bool wasPoly = false;
};
} // namespace lp
