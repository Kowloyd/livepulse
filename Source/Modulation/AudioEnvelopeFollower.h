#pragma once
#include "../Utilities/MathUtils.h"

namespace lp
{
/** Turns the input level into a 0..1 modulation signal. */
class AudioEnvelopeFollower
{
public:
    struct Settings { double sensitivity = 0.5, attack = 0.01, release = 0.15, thresholdDb = -60.0, gain = 1.0, curve = 0.5; };

    void prepare (double sampleRate) noexcept { sr = sampleRate; env = value = 0.0; }
    void reset() noexcept { env = value = 0.0; }

    void update (const Settings& s) noexcept
    {
        attack = onePoleCoeff (s.attack, sr);
        release = onePoleCoeff (s.release, sr);
        preGain = dbToGain (24.0 * s.sensitivity - 12.0); // 50 % = unity
        env = flushDenormal (env);
        const double db = gainToDb (env * preGain);
        const double norm = s.thresholdDb < -0.01 ? std::clamp ((db - s.thresholdDb) / -s.thresholdDb, 0.0, 1.0) : (db >= 0.0 ? 1.0 : 0.0);
        value = std::clamp (s.gain * std::pow (norm, std::exp2 (4.0 * (0.5 - s.curve))), 0.0, 1.0);
    }
    void process (double absInput) noexcept { env += (absInput > env ? attack : release) * (absInput - env); }
    double getValue() const noexcept { return value; }

private:
    double sr = 48000.0, attack = 0.1, release = 0.001, preGain = 1.0, env = 0.0, value = 0.0;
};
} // namespace lp
