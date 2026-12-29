#include "MidiEventProcessor.h"

namespace lp
{
void MidiEventProcessor::process (const ControlEngine& c, bool bypassed, bool ccConsumed, bool ccIsOurs, int offset,
                                  const std::uint8_t* d, int size, MidiSink& out) noexcept
{
    if (size < 1)
        return;
    if (d[0] < 0x80 || d[0] >= 0xF0) // SysEx, clock and transport are never touched
    {
        out.emit (offset, d, size);
        return;
    }
    const int status = d[0] & 0xF0, inCh = d[0] & 0x0F;
    const int routed = bypassed ? 0 : c.choice (ChanRoute);
    const int outCh = routed == 0 ? inCh : routed - 1;

    if (size < 3) // program change, channel pressure
    {
        std::uint8_t copy[2] { std::uint8_t (status | outCh), size > 1 ? d[1] : std::uint8_t (0) };
        out.emit (offset, copy, size);
        return;
    }
    const int d1 = d[1] & 127, d2 = d[2] & 127;
    auto& route = routes[size_t (inCh)][size_t (d1)];

    if (status == 0x90 && d2 > 0)
    {
        if (route != 0 && route != outCh + 1) // same key struck again after the routing changed
            out.emit3 (offset, 0x80 | (route - 1), d1, 0);
        if (! bypassed && c.isOn (NoteFiltOn))
        {
            const int lo = std::min (c.choice (NoteLo), c.choice (NoteHi)), hi = std::max (c.choice (NoteLo), c.choice (NoteHi));
            if (d1 < lo || d1 > hi)
            {
                if (route == outCh + 1) out.emit3 (offset, 0x80 | outCh, d1, 0);
                route = 0;
                return;
            }
        }
        int vel = d2;
        if (! bypassed)
            vel = std::clamp (int (std::lround (d2 * c.value (VelScale) * 0.01 + c.value (VelOffset))), 1, 127);
        route = std::uint8_t (outCh + 1);
        out.emit3 (offset, 0x90 | outCh, d1, vel);
        return;
    }
    if (status == 0x80 || status == 0x90)
    {
        // A Note Off without a known Note On (e.g. loaded mid-note) is passed on; a filtered one is not.
        if (route != 0)
            out.emit3 (offset, 0x80 | (route - 1), d1, status == 0x80 ? d2 : 0);
        else if (bypassed || ! c.isOn (NoteFiltOn))
            out.emit3 (offset, 0x80 | outCh, d1, status == 0x80 ? d2 : 0);
        route = 0;
        return;
    }
    if (status == 0xA0) // polyphonic aftertouch follows its note
    {
        if (route != 0) out.emit3 (offset, 0xA0 | (route - 1), d1, d2);
        return;
    }
    if (status == 0xE0)
    {
        int bend = ((d2 << 7) | d1) - 8192;
        if (! bypassed)
            bend = std::clamp (int (std::lround (bend * c.value (BendScale) * 0.01)), -8192, 8191);
        bend += 8192;
        out.emit3 (offset, 0xE0 | outCh, bend & 127, bend >> 7);
        return;
    }
    // Controllers
    if (d1 == 120 || d1 == 123)
    {
        // Release every sounding note on the channel it was sent to, then pass the message on.
        for (int n = 0; n < 128; ++n)
            if (auto& r = routes[size_t (inCh)][size_t (n)]; r != 0)
            {
                out.emit3 (offset, 0x80 | (r - 1), n, 0);
                r = 0;
            }
        out.emit3 (offset, 0xB0 | outCh, d1, d2);
        return;
    }
    if (bypassed) { out.emit (offset, d, size); return; }
    if (ccConsumed || ccIsOurs)
        return;
    if (c.isOn (XfOn) && d1 == c.choice (XfIn))
    {
        const double v = lerp (double (c.value (XfMin)), double (c.value (XfMax)), d2 / 127.0);
        out.emit3 (offset, 0xB0 | outCh, c.choice (XfOut), int (std::lround (v)));
        return;
    }
    out.emit3 (offset, 0xB0 | outCh, d1, d2);
}
} // namespace lp
