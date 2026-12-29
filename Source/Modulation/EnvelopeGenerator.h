#pragma once
#include "../Utilities/MathUtils.h"

namespace lp
{
/** ADSR with a shared curve control. */
class EnvelopeGenerator
{
public:
    struct Settings { double attack = 0.01, decay = 0.4, sustain = 0.5, release = 0.4, curve = 0.65; bool retrigger = true; };

    void prepare (double rateHz) noexcept { dt = 1.0 / rateHz; reset(); }
    void reset() noexcept { stage = Stage::Idle; level = from = time = 0.0; gate = false; }

    void gateOn (const Settings& s) noexcept
    {
        if (gate && ! s.retrigger)
            return;
        gate = true;
        start (Stage::Attack);
    }
    void gateOff() noexcept
    {
        if (! gate)
            return;
        gate = false;
        start (Stage::Release);
    }
    double next (const Settings& s) noexcept
    {
        if (stage == Stage::Attack && ! segment (s.attack, 1.0, s.curve))   start (Stage::Decay);
        if (stage == Stage::Decay && ! segment (s.decay, s.sustain, s.curve)) stage = Stage::Sustain;
        if (stage == Stage::Sustain) level += (s.sustain - level) * std::min (1.0, dt / 0.005);
        if (stage == Stage::Release && ! segment (s.release, 0.0, s.curve)) stage = Stage::Idle;
        return level;
    }
    double getLevel() const noexcept { return level; }
    bool isGateOpen() const noexcept { return gate; }

private:
    enum class Stage { Idle, Attack, Decay, Sustain, Release };
    void start (Stage s) noexcept { stage = s; from = level; time = 0.0; }
    /** Returns false once the segment has finished. */
    bool segment (double length, double target, double curve) noexcept
    {
        if (time >= length) { level = target; return false; }
        time += dt;
        level = lerp (from, target, shapeProgress (time / length, curve));
        return true;
    }
    Stage stage = Stage::Idle;
    double dt = 1.0 / 3000.0, level = 0.0, from = 0.0, time = 0.0;
    bool gate = false;
};
} // namespace lp
