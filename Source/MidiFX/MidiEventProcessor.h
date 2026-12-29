#pragma once
#include <array>
#include "../Core/ControlEngine.h"
#include "MidiSink.h"

namespace lp
{
/** Pass-through path of the MIDI FX: velocity, note range, pitch bend, channel and CC transforms.
    Every Note Off follows the route its Note On took, so no change of settings can leave a note hanging. */
class MidiEventProcessor
{
public:
    void reset() noexcept { for (auto& ch : routes) ch.fill (0); }

    /** Transforms and forwards one event. ccConsumed: the controller belongs to MIDI Learn. */
    void process (const ControlEngine& c, bool bypassed, bool ccConsumed, bool ccIsOurs, int offset,
                  const std::uint8_t* data, int size, MidiSink& out) noexcept;

    /** Output channel (1..16) of a sounding note, 0 when it was filtered. */
    int outputChannel (int channel, int note) const noexcept { return routes[size_t (channel - 1)][size_t (note)]; }

private:
    std::array<std::array<std::uint8_t, 128>, 16> routes {};
};
} // namespace lp
