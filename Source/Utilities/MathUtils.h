#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace lp
{
inline constexpr double kPi = std::numbers::pi;
inline constexpr double kTwoPi = 2.0 * kPi;

/** Number of samples between two control-rate updates (independent of the host buffer size). */
inline constexpr int kControlInterval = 16;

template <typename T> constexpr T lerp (T a, T b, T t) noexcept { return a + (b - a) * t; }

inline double dbToGain (double db) noexcept { return std::pow (10.0, db * 0.05); }
inline double gainToDb (double g, double floorDb = -100.0) noexcept
{
    return g > 1.0e-10 ? std::max (floorDb, 20.0 * std::log10 (g)) : floorDb;
}

/** Interpolates between two positive values in the logarithmic domain. */
inline double logLerp (double a, double b, double t) noexcept { return a * std::pow (b / a, t); }

/** Shapes a 0..1 progress value. curve01 = 0.5 is linear, > 0.5 is fast-then-slow, < 0.5 slow-then-fast. */
inline double shapeProgress (double p, double curve01) noexcept
{
    p = std::clamp (p, 0.0, 1.0);
    const double k = (curve01 - 0.5) * 10.0;
    if (std::abs (k) < 1.0e-3)
        return p;
    return (1.0 - std::exp (-k * p)) / (1.0 - std::exp (-k));
}

/** One-pole coefficient (amount of new signal per step) for a time constant. */
inline double onePoleCoeff (double tauSeconds, double rateHz) noexcept
{
    return tauSeconds <= 0.0 ? 1.0 : 1.0 - std::exp (-1.0 / (tauSeconds * rateHz));
}

inline double flushDenormal (double x) noexcept { return std::abs (x) < 1.0e-20 ? 0.0 : x; }

inline double wrap01 (double x) noexcept { return x - std::floor (x); }

/** Deterministic 0..1 random value for an integer step: lets shifted phases read the same sequence. */
inline double hash01 (std::int64_t n, std::uint64_t seed) noexcept
{
    auto z = static_cast<std::uint64_t> (n) * 0x9E3779B97F4A7C15ull + seed;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return static_cast<double> (z >> 11) * (1.0 / 9007199254740992.0);
}
} // namespace lp
