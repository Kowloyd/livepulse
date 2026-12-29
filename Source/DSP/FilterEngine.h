#pragma once
#include "../Parameters/ParameterDefs.h"
#include "../Utilities/Smoothing.h"

namespace lp
{
/** Topology-preserving state variable filter (stable under fast modulation), stereo. */
class SvfStage
{
public:
    struct Out { double low, band, high; };
    void reset() noexcept { for (auto& c : s) c[0] = c[1] = 0.0; }
    void set (double g, double damping) noexcept
    {
        k = damping;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    Out process (double x, int ch) noexcept
    {
        auto& z = s[ch];
        const double v3 = x - z[1], v1 = a1 * z[0] + a2 * v3, v2 = z[1] + a2 * z[0] + a3 * v3;
        z[0] = 2.0 * v1 - z[0];
        z[1] = 2.0 * v2 - z[1];
        return { v2, k * v1, x - k * v1 - v2 };
    }
    void flush() noexcept { for (auto& c : s) { c[0] = flushDenormal (c[0]); c[1] = flushDenormal (c[1]); } }

private:
    double k = 1.4142, a1 = 1.0, a2 = 0.0, a3 = 0.0, s[2][2] {};
};

class OnePoleStage
{
public:
    void reset() noexcept { s[0] = s[1] = 0.0; }
    void set (double g) noexcept { G = g / (1.0 + g); }
    double lowpass (double x, int ch) noexcept
    {
        const double v = (x - s[ch]) * G, y = v + s[ch];
        s[ch] = y + v;
        return y;
    }
    void flush() noexcept { s[0] = flushDenormal (s[0]); s[1] = flushDenormal (s[1]); }

private:
    double G = 0.0, s[2] {};
};

/** Butterworth low cut or high cut, 6 / 12 / 18 / 24 dB per octave, click-free bypass and slope change. */
class CutFilter
{
public:
    explicit CutFilter (bool isLowCut) noexcept : lowCut (isLowCut) {}
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void update (bool enabled, double freq, int slopeIndex) noexcept;
    void process (double& l, double& r) noexcept;

private:
    double filterOne (double x, int ch) noexcept;
    bool lowCut, running = false;
    double sr = 48000.0, lastFreq = -1.0;
    int slope = -1;
    Ramp wet, freqLog;
    Declicker declick[2];
    OnePoleStage one;
    SvfStage svf[2];
};

/** Modulatable low / high / band-pass filter with resonance. */
class VariableFilter
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void update (int mode, double freq, double resonance01) noexcept;
    void process (double& l, double& r) noexcept;

private:
    double sr = 48000.0, lastFreq = -1.0, lastRes = -1.0;
    int mode = 0;
    bool running = false;
    Ramp wet, freqLog, res;
    Declicker declick[2];
    SvfStage svf;
};
} // namespace lp
