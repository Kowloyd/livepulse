#pragma once
#include <numbers>

namespace lp
{
/** Orthonormal Mid/Side transform: energy-preserving and its own inverse. */
struct MidSideProcessor
{
    static constexpr double k = std::numbers::sqrt2 * 0.5;
    static void encode (double l, double r, double& m, double& s) noexcept { m = (l + r) * k; s = (l - r) * k; }
    static void decode (double m, double s, double& l, double& r) noexcept { l = (m + s) * k; r = (m - s) * k; }
};
} // namespace lp
