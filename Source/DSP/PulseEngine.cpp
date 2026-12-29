#include "PulseEngine.h"

namespace lp
{
void PulseEngine::prepare (double r) noexcept
{
    rateHz = r;
    osc.prepare (r);
    env.prepare (r);
    declickL.prepare (r);
    declickR.prepare (r);
    coeffTau = -1.0;
    reset();
}

void PulseEngine::reset() noexcept
{
    osc.reset();
    env.reset();
    declickL.reset();
    declickR.reset();
    velocity = 1.0;
    lastShape = -1;
    snapSmoother = true;
}

void PulseEngine::trigger (const PulseSettings& s, double velocity01) noexcept
{
    velocity = std::clamp (velocity01, 0.0, 1.0);
    env.trigger();
    if (s.phaseReset)
    {
        osc.setPhase (0.0);
        snapSmoother = true;
    }
    declickL.markDiscontinuity();
    declickR.markDiscontinuity();
}

void PulseEngine::lockPhase (double target) noexcept
{
    double error = target - osc.getPhase();
    error -= std::round (error);
    if (std::abs (error) < 1.0e-6)
        return;
    if (std::abs (error) > 0.02) // jump (loop, locate): hide it, otherwise the correction is inaudible
    {
        snapSmoother = true;
        declickL.markDiscontinuity();
        declickR.markDiscontinuity();
        osc.setPhase (target);
    }
    else
    {
        osc.advance (error * rateHz);
    }
}

PulseEngine::Frame PulseEngine::next (const PulseSettings& s) noexcept
{
    env.next (s.env);

    Frame f;
    f.rate = s.rate.compute (env.isActive(), env.getRate(), s.env.rateEnd, env.getBlend());
    const double velocityScale = env.isActive() ? 1.0 - s.velocitySensitivity * (1.0 - velocity) : 1.0;
    f.depth = std::clamp (s.depth * env.getDepth() * velocityScale, 0.0, 1.0);

    if (s.shape != lastShape)
    {
        snapSmoother = true;
        declickL.markDiscontinuity();
        declickR.markDiscontinuity();
        lastShape = s.shape;
    }

    const double wl = osc.valueAt (s.shape, s.phase, s.custom);
    const double wr = s.stereoDepth > 0.0 ? lerp (wl, osc.valueAt (s.shape, s.phase + s.stereoPhase, s.custom), s.stereoDepth) : wl;

    // Two one-pole stages band-limit the edges: 1 ms for shapes with jumps, 0.1 ms otherwise,
    // plus the user-controlled smoothing, which scales with the period.
    const double tau = (waveformHasEdges (s.shape) ? 0.001 : 0.0001) + s.smoothing * 0.12 / f.rate;
    if (std::abs (tau - coeffTau) > 0.01 * tau)
    {
        coeffTau = tau;
        coeff = onePoleCoeff (tau, rateHz);
    }
    if (snapSmoother)
    {
        sL1 = sL2 = wl;
        sR1 = sR2 = wr;
        snapSmoother = false;
    }
    sL1 += coeff * (wl - sL1); sL2 += coeff * (sL1 - sL2);
    sR1 += coeff * (wr - sR1); sR2 += coeff * (sR1 - sR2);

    f.waveL = sL2;
    f.waveR = sR2;
    f.gainL = std::clamp (declickL.process (1.0 - f.depth * (1.0 - sL2)), 0.0, 1.0);
    f.gainR = std::clamp (declickR.process (1.0 - f.depth * (1.0 - sR2)), 0.0, 1.0);

    osc.advance (f.rate);
    return f;
}
} // namespace lp
