#pragma once
#include "../Utilities/MathUtils.h"

namespace lp
{
/** Detects note attacks by comparing a fast level envelope with a slow one, in decibels.

    The fast envelope releases over 70 ms, i.e. several cycles of the lowest audible notes, so the
    ripple of a sustained bass waveform stays around 2 dB and cannot look like an attack. */
class TransientDetector
{
public:
    struct Settings { double thresholdDb = -45.0, sensitivity = 0.6, minInterval = 0.12, attack = 0.002, hysteresisDb = 4.0; };

    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        fastRelease = onePoleCoeff (0.070, sr);
        slowUp = onePoleCoeff (0.060, sr / kControlInterval);
        slowDown = onePoleCoeff (0.015, sr / kControlInterval);
        reset();
    }
    void reset() noexcept { fast = 0.0; slowDb = kFloor; sinceTrigger = 1.0e9; armed = true; gate = false; }

    void process (double absInput) noexcept { fast += (absInput > fast ? fastAttack : fastRelease) * (absInput - fast); }

    /** Control rate. Returns true when a new attack starts. */
    bool update (const Settings& s) noexcept
    {
        fastAttack = onePoleCoeff (s.attack, sr);
        fast = flushDenormal (fast);
        const double fastDb = gainToDb (fast, kFloor);
        const double rise = fastDb - slowDb;
        const double needed = lerp (12.0, 2.0, s.sensitivity);
        sinceTrigger += kControlInterval / sr;

        bool hit = false;
        if (armed && fastDb > s.thresholdDb && rise > needed && sinceTrigger >= s.minInterval)
        {
            hit = true;
            armed = false;
            sinceTrigger = 0.0;
        }
        else if (! armed && rise < std::max (0.5, needed - s.hysteresisDb))
        {
            armed = true;
        }
        if (hit) gate = true;
        if (fastDb < s.thresholdDb - s.hysteresisDb) gate = false;

        slowDb += (rise > 0.0 ? slowUp : slowDown) * rise;
        return hit;
    }
    bool isGateOpen() const noexcept { return gate; }

private:
    static constexpr double kFloor = -90.0;
    double sr = 48000.0, fast = 0.0, slowDb = kFloor, sinceTrigger = 1.0e9;
    double fastAttack = 0.01, fastRelease = 0.0002, slowUp = 0.01, slowDown = 0.003;
    bool armed = true, gate = false;
};
} // namespace lp
