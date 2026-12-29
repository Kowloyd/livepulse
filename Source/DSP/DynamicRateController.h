#pragma once
#include "../Parameters/ParameterDefs.h"
#include "../Utilities/MathUtils.h"

namespace lp
{
/** Defines the one and only order in which rate sources are combined:

      BASE RATE  (RATE knob = host automation = MIDI Learn, or the tempo division when SYNC is on)
        -> RATE ENVELOPE  (additive / multiplicative / override)
        -> RATE MOD       (modulation matrix: additive / multiplicative / override)
        -> RATE EXTEND    (plain Hz offset)
        -> clamp to 0.05..100 Hz (..200 Hz when RATE EXTEND is in use)

    In every envelope mode the result returns exactly to BASE RATE once the envelope has finished. */
struct DynamicRateController
{
    double base = 3.1;
    int envelopeMode = Combine::Multiplicative;
    int modMode = Combine::Multiplicative;
    double modAmount = 0.0;      // matrix sum, -1..1 for one slot at 100 %
    bool modConnected = false;
    double extend = 0.0;

    static constexpr double minHz = 0.05, maxHz = 100.0, maxExtendedHz = 200.0;

    double compute (bool envelopeActive, double envRate, double envRateEnd, double envBlend) const noexcept
    {
        double r = base;
        if (envelopeActive)
        {
            switch (envelopeMode)
            {
                case Combine::Additive:       r = base + (envRate - envRateEnd); break;
                case Combine::Multiplicative: r = base * (envRate / envRateEnd); break;
                default:                      r = logLerp (base, envRate, envBlend); break;
            }
        }
        r = std::max (r, minHz);
        if (modConnected)
        {
            switch (modMode)
            {
                case Combine::Additive:       r += 50.0 * modAmount; break;
                case Combine::Multiplicative: r *= std::exp2 (4.0 * modAmount); break;
                default:                      r = logLerp (minHz, maxHz, std::clamp (0.5 + 0.5 * modAmount, 0.0, 1.0)); break;
            }
        }
        return std::clamp (r + extend, minHz, extend > 0.0 ? maxExtendedHz : maxHz);
    }
};
} // namespace lp
