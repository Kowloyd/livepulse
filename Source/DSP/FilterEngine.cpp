#include "FilterEngine.h"

namespace lp
{
namespace
{
double prewarp (double freq, double sr) noexcept { return std::tan (kPi * std::clamp (freq, 5.0, 0.49 * sr) / sr); }
constexpr double kDamping12 = 1.4142135623730951, kDamping18 = 1.0, kDamping24a = 1.8477590650225735, kDamping24b = 0.7653668647301796;
} // namespace

void CutFilter::prepare (double s) noexcept
{
    sr = s;
    wet.prepare (sr, 0.010);
    freqLog.prepare (sr, 0.015);
    for (auto& d : declick) d.prepare (sr, 0.004);
    reset();
}

void CutFilter::reset() noexcept
{
    one.reset();
    for (auto& f : svf) f.reset();
    for (auto& d : declick) d.reset();
    wet.requestSnap();
    freqLog.requestSnap();
    lastFreq = -1.0;
    slope = -1;
    running = false;
}

void CutFilter::update (bool enabled, double freq, int newSlope) noexcept
{
    wet.setTarget (enabled ? 1.0 : 0.0);
    freqLog.setTarget (std::log (freq));
    const bool shouldRun = enabled || wet.getSmoothed() > 1.0e-5;
    if (shouldRun && ! running)
    {
        one.reset();
        for (auto& f : svf) f.reset();
        for (auto& d : declick) d.reset();
    }
    running = shouldRun;
    if (! running)
        return;

    const double f = std::exp (freqLog.getSmoothed());
    if (newSlope != slope || std::abs (f - lastFreq) > 1.0e-6 * f)
    {
        if (newSlope != slope && slope >= 0)
            for (auto& d : declick) d.markDiscontinuity();
        slope = newSlope;
        lastFreq = f;
        const double g = prewarp (f, sr);
        one.set (g);
        svf[0].set (g, slope == 1 ? kDamping12 : slope == 2 ? kDamping18 : kDamping24a);
        svf[1].set (g, kDamping24b);
    }
    one.flush();
    for (auto& s : svf) s.flush();
}

double CutFilter::filterOne (double x, int ch) noexcept
{
    double y = x;
    if (slope == 0 || slope == 2)
    {
        const double low = one.lowpass (y, ch);
        y = lowCut ? y - low : low;
    }
    if (slope >= 1)
    {
        const auto o = svf[0].process (y, ch);
        y = lowCut ? o.high : o.low;
    }
    if (slope == 3)
    {
        const auto o = svf[1].process (y, ch);
        y = lowCut ? o.high : o.low;
    }
    return declick[ch].process (y);
}

void CutFilter::process (double& l, double& r) noexcept
{
    const double w = wet.next();
    if (! running)
        return;
    l += w * (filterOne (l, 0) - l);
    r += w * (filterOne (r, 1) - r);
}

void VariableFilter::prepare (double s) noexcept
{
    sr = s;
    wet.prepare (sr, 0.010);
    freqLog.prepare (sr, 0.004);
    res.prepare (sr, 0.010);
    for (auto& d : declick) d.prepare (sr, 0.004);
    reset();
}

void VariableFilter::reset() noexcept
{
    svf.reset();
    for (auto& d : declick) d.reset();
    for (auto* r : { &wet, &freqLog, &res }) r->requestSnap();
    lastFreq = lastRes = -1.0;
    mode = FMode::Off;
    running = false;
}

void VariableFilter::update (int newMode, double freq, double resonance) noexcept
{
    const bool enabled = newMode != FMode::Off;
    wet.setTarget (enabled ? 1.0 : 0.0);
    freqLog.setTarget (std::log (std::max (freq, 1.0)));
    res.setTarget (std::clamp (resonance, 0.0, 1.0));
    const bool shouldRun = enabled || wet.getSmoothed() > 1.0e-5;
    if (shouldRun && ! running)
    {
        svf.reset();
        for (auto& d : declick) d.reset();
        lastFreq = -1.0;
    }
    running = shouldRun;
    if (enabled && newMode != mode)
    {
        if (mode != FMode::Off)
            for (auto& d : declick) d.markDiscontinuity();
        mode = newMode;
    }
    if (! running)
        return;

    const double f = std::exp (freqLog.getSmoothed()), q01 = res.getSmoothed();
    if (std::abs (f - lastFreq) > 1.0e-6 * f || std::abs (q01 - lastRes) > 1.0e-6)
    {
        lastFreq = f;
        lastRes = q01;
        const double q = 0.70710678 * std::pow (20.0, q01); // 0.7 .. 14
        svf.set (prewarp (f, sr), 1.0 / q);
    }
    svf.flush();
}

void VariableFilter::process (double& l, double& r) noexcept
{
    const double w = wet.next();
    if (! running)
        return;
    const auto pick = [this] (const SvfStage::Out& o) { return mode == FMode::LowPass ? o.low : mode == FMode::HighPass ? o.high : o.band; };
    l += w * (declick[0].process (pick (svf.process (l, 0))) - l);
    r += w * (declick[1].process (pick (svf.process (r, 1))) - r);
}
} // namespace lp
