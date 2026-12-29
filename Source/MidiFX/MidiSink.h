#pragma once
#include <cstdint>

namespace lp
{
struct MidiSink
{
    virtual ~MidiSink() = default;
    /** Offsets never decrease within a block. */
    virtual void emit (int offset, const std::uint8_t* data, int size) noexcept = 0;
    void emit3 (int offset, int a, int b, int c) noexcept
    {
        const std::uint8_t d[3] { std::uint8_t (a), std::uint8_t (b), std::uint8_t (c) };
        emit (offset, d, 3);
    }
};
} // namespace lp
