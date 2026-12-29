#pragma once
#include "MidiEventProcessor.h"
#include "MidiModulationGenerator.h"

namespace lp
{
/** Complete MIDI FX signal path. The caller feeds events in time order:
    beginBlock, then (advanceTo, handleEvent)..., then advanceTo (blockSize). */
class MidiFxDsp
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    ControlEngine& control() noexcept { return ctl; }

    void beginBlock (const Transport& t) noexcept { ctl.beginBlock (t); position = 0; }
    void advanceTo (int sample, MidiSink& out) noexcept;
    void handleEvent (int offset, const std::uint8_t* data, int size, MidiSink& out) noexcept;

private:
    ControlEngine ctl;
    MidiEventProcessor events;
    MidiModulationGenerator generator;
    int position = 0, untilTick = 0;
};
} // namespace lp
