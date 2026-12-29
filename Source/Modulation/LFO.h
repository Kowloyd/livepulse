#pragma once
#include "../DSP/PulseOscillator.h"

namespace lp
{
/** Modulation LFO, evaluated once per control interval. */
class LFO
{
public:
    void prepare (double rateHz, std::uint64_t seed) noexcept { osc.prepare (rateHz); osc.setSeed (seed); }
    void reset() noexcept { osc.reset(); }
    void retrigger() noexcept { osc.setPhase (0.0); }
    void lockPosition (double cycles) noexcept { osc.setPosition (cycles); }

    /** depth 0..1, offset -1..1, phase in cycles. */
    void next (int shape, double hz, double depth, double phase, double offset, const CustomShape& custom) noexcept
    {
        const double w = osc.valueAt (shape, phase, custom);
        bipolar = std::clamp (offset + depth * (2.0 * w - 1.0), -1.0, 1.0);
        unipolar = std::clamp (offset + depth * w, 0.0, 1.0);
        osc.advance (std::clamp (hz, 0.05, 100.0));
    }
    double getBipolar() const noexcept { return bipolar; }
    double getUnipolar() const noexcept { return unipolar; }

private:
    PulseOscillator osc;
    double bipolar = 0.0, unipolar = 0.0;
};
} // namespace lp
