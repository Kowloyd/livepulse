#pragma once
#include "../Parameters/ParameterDefs.h"
#include "../Utilities/MathUtils.h"

namespace lp
{
enum class CcType : std::uint8_t { Absolute7, Absolute14, RelativeTwos, RelativeOffset, RelativeSign };
enum class MapMode : std::uint8_t { Set, Add, Multiply };

/** One controller assignment. Ranges are normalised (0..1) parameter values. */
struct MidiMapping
{
    int param = -1;       // -1 = free slot
    int cc = 0;           // 0..127 (MSB number for 14-bit)
    int channel = 0;      // 0 = any, 1..16
    CcType type = CcType::Absolute7;
    MapMode mode = MapMode::Set;
    bool invert = false, pickup = false, active = true;
    float min = 0.0f, max = 1.0f;
    float curve = 0.0f;   // -1..1, 0 = linear

    bool isUsed() const noexcept { return param >= 0; }

    /** Applies invert, curve and range to a 0..1 controller position. */
    float shape (float x) const noexcept
    {
        x = std::clamp (x, 0.0f, 1.0f);
        if (invert) x = 1.0f - x;
        if (std::abs (curve) > 1.0e-4f) x = std::pow (x, std::exp2 (-2.0f * curve));
        return min + (max - min) * x;
    }
    bool operator== (const MidiMapping&) const = default;
};

/** Signed number of steps sent by an endless encoder. */
inline int decodeRelative (CcType type, int v) noexcept
{
    switch (type)
    {
        case CcType::RelativeTwos:   return v < 64 ? v : v - 128;
        case CcType::RelativeOffset: return v - 64;
        case CcType::RelativeSign:   return (v & 64) != 0 ? -(v & 63) : (v & 63);
        case CcType::Absolute7:
        case CcType::Absolute14:     break;
    }
    return 0;
}
inline constexpr int kMaxMappings = 64;
using MappingTable = std::array<MidiMapping, kMaxMappings>;
} // namespace lp
