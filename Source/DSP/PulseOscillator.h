#pragma once
#include "../Parameters/ParameterDefs.h"
#include "../Utilities/MathUtils.h"

namespace lp
{
using CustomShape = std::array<float, kNumCustomSteps>; // 0..1

/** Unipolar waveform (0..1). `position` counts cycles; every shape starts at its loudest point
    (except Saw Up and Custom), so a trigger at phase 0 never swallows the note attack. */
double waveformValue (int shape, std::int64_t cycle, double frac, const CustomShape& custom, std::uint64_t seed) noexcept;

inline bool waveformHasEdges (int shape) noexcept
{
    return shape == Wave::Square || shape == Wave::SawUp || shape == Wave::SawDown || shape == Wave::SampleHold;
}

/** Phase accumulator: the phase stays continuous whatever happens to the rate. */
class PulseOscillator
{
public:
    void prepare (double rateHz) noexcept { inverseRate = 1.0 / rateHz; reset(); }
    void reset() noexcept { cycle = 0; frac = 0.0; }
    void setSeed (std::uint64_t s) noexcept { seed = s; }
    void setPhase (double phase01) noexcept { ++cycle; frac = wrap01 (phase01); }
    /** Absolute position in cycles, e.g. derived from the song position. */
    void setPosition (double cycles) noexcept { const double w = std::floor (cycles); cycle = static_cast<std::int64_t> (w); frac = cycles - w; }
    double getPhase() const noexcept { return frac; }

    double valueAt (int shape, double offsetCycles, const CustomShape& custom) const noexcept
    {
        const double p = frac + offsetCycles, whole = std::floor (p);
        return waveformValue (shape, cycle + static_cast<std::int64_t> (whole), p - whole, custom, seed);
    }
    void advance (double hz) noexcept
    {
        frac += hz * inverseRate;
        const double whole = std::floor (frac);
        cycle += static_cast<std::int64_t> (whole);
        frac -= whole;
    }

private:
    double inverseRate = 1.0 / 48000.0, frac = 0.0;
    std::int64_t cycle = 0;
    std::uint64_t seed = 0x5EED;
};
} // namespace lp
