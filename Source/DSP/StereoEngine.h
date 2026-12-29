#pragma once
#include "../Utilities/Smoothing.h"

namespace lp
{
class StereoEngine
{
public:
    struct Settings
    {
        double width = 1.0;                  // 0..2
        double pan = 0.0, balance = 0.0;     // -1..1
        double midDb = 0.0, sideDb = 0.0;
        bool mono = false, guard = true;
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void snap() noexcept;

    /** Control rate. */
    void update (const Settings& s) noexcept;
    /** Audio rate. */
    void process (double& l, double& r) noexcept;

    /** -1 (out of phase) .. +1 (mono). Zero-lag correlation of the output. */
    double getCorrelation() const noexcept;
    /** Width actually applied after Mono Guard, 0..2. */
    double getAppliedWidth() const noexcept { return appliedWidth; }

private:
    Ramp midGain, sideGain, ll, rr, crossRL, crossLR;
    double energyM = 0.0, energyS = 0.0, xx = 0.0, yy = 0.0, xy = 0.0, energyCoeff = 0.001;
    double appliedWidth = 1.0;
};
} // namespace lp
