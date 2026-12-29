#pragma once
#include "MathUtils.h"

namespace lp
{
/** One-pole smoothing at control rate, linear interpolation at audio rate: click-free and cheap. */
class Ramp
{
public:
    void prepare (double sampleRate, double tauSeconds) noexcept
    {
        coeff = onePoleCoeff (tauSeconds, sampleRate / kControlInterval);
        needsSnap = true;
    }
    void requestSnap() noexcept { needsSnap = true; }

    /** Call once per control interval. */
    void setTarget (double target) noexcept
    {
        if (needsSnap)
        {
            smoothed = current = target;
            increment = 0.0;
            needsSnap = false;
            return;
        }
        current = smoothed;
        smoothed += coeff * (target - smoothed);
        if (std::abs (target - smoothed) < 1.0e-7)
            smoothed = target;
        increment = (smoothed - current) / kControlInterval;
    }
    double next() noexcept { current += increment; return current; }
    double getSmoothed() const noexcept { return smoothed; }

private:
    double coeff = 1.0, smoothed = 0.0, current = 0.0, increment = 0.0;
    bool needsSnap = true;
};

/** Hides a discontinuity: the jump is captured and decays exponentially to zero. */
class Declicker
{
public:
    void prepare (double rateHz, double tauSeconds = 0.0015) noexcept
    {
        decay = std::exp (-1.0 / (tauSeconds * rateHz));
        reset();
    }
    void reset() noexcept { residual = last = 0.0; pending = false; primed = false; }
    void markDiscontinuity() noexcept { pending = primed; }
    double process (double x) noexcept
    {
        if (pending) { residual = last - x; pending = false; }
        last = x + residual;
        residual = flushDenormal (residual * decay);
        primed = true;
        return last;
    }

private:
    double decay = 0.0, residual = 0.0, last = 0.0;
    bool pending = false, primed = false;
};
} // namespace lp
