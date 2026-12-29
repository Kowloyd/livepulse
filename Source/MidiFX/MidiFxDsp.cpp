#include "MidiFxDsp.h"

namespace lp
{
void MidiFxDsp::prepare (double sr) noexcept
{
    ctl.prepare (sr, true);
    generator.prepare (sr / kControlInterval);
    reset();
}

void MidiFxDsp::reset() noexcept
{
    // The note routes survive a reset on purpose: hosts call it while notes are still held.
    ctl.reset();
    generator.reset();
    position = untilTick = 0;
}

void MidiFxDsp::advanceTo (int sample, MidiSink& out) noexcept
{
    while (position + untilTick < sample)
    {
        position += untilTick;
        untilTick = kControlInterval;
        ctl.tick();
        generator.tick (ctl, ctl.isOn (Bypass), position, out);
    }
    untilTick -= sample - position;
    position = sample;
}

void MidiFxDsp::handleEvent (int offset, const std::uint8_t* d, int size, MidiSink& out) noexcept
{
    const bool bypassed = ctl.isOn (Bypass);
    const bool isCc = size == 3 && (d[0] & 0xF0) == 0xB0;
    const bool ours = isCc && ! bypassed && MidiModulationGenerator::generates (ctl, d[1]);
    const bool consumed = ctl.handleMidi (d, size, ours) && isCc;

    events.process (ctl, bypassed, consumed, ours, offset, d, size, out);

    if (size != 3 || bypassed)
        return;
    const int status = d[0] & 0xF0, channel = (d[0] & 0x0F) + 1;
    if (status == 0x90 && d[2] > 0)
        generator.noteOn (ctl, channel, d[1], events.outputChannel (channel, d[1]), d[2]);
    else if (status == 0x80 || status == 0x90)
        generator.noteOff (ctl, channel, d[1]);
    else if (isCc && (d[1] == 120 || d[1] == 123))
        generator.allNotesOff (channel);
}
} // namespace lp
