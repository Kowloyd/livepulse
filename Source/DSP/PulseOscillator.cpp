#include "PulseOscillator.h"

namespace lp
{
double waveformValue (int shape, std::int64_t cycle, double p, const CustomShape& custom, std::uint64_t seed) noexcept
{
    switch (shape)
    {
        case Wave::Sine:       return 0.5 + 0.5 * std::cos (kTwoPi * p);
        case Wave::Triangle:   return std::abs (1.0 - 2.0 * p);
        case Wave::Square:     return p < 0.5 ? 1.0 : 0.0;
        case Wave::SoftSquare: return 0.5 + 0.5 * std::tanh (3.5 * std::sin (kTwoPi * p + 0.5 * kPi)) / std::tanh (3.5);
        case Wave::SawUp:      return p;
        case Wave::SawDown:    return 1.0 - p;
        case Wave::Random:
        {
            const double s = p * p * (3.0 - 2.0 * p);
            return lerp (hash01 (cycle, seed), hash01 (cycle + 1, seed), s);
        }
        case Wave::SampleHold: return hash01 (cycle, seed);
        case Wave::Custom:
        {
            const double x = p * kNumCustomSteps;
            const int i = std::min (int (x), kNumCustomSteps - 1);
            const double t = x - i, s = t * t * (3.0 - 2.0 * t);
            return lerp (double (custom[size_t (i)]), double (custom[size_t ((i + 1) % kNumCustomSteps)]), s);
        }
        default: break;
    }
    return 1.0;
}
} // namespace lp
