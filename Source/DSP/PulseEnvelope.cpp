#include "PulseEnvelope.h"

namespace lp
{
void PulseEnvelope::next (const PulseEnvelopeSettings& s) noexcept
{
    if (stage == Stage::Attack)
    {
        rate = s.rateStart;
        blend = 1.0;
        if (time < s.attack)
        {
            depth = lerp (attackFrom, s.depthStart, time / s.attack);
            time += dt;
            return;
        }
        time -= s.attack;
        stage = Stage::Decay;
    }

    if (stage == Stage::Decay)
    {
        if (time < s.decay)
        {
            const double p = shapeProgress (time / s.decay, s.curve);
            rate = logLerp (s.rateStart, s.rateEnd, p);
            depth = lerp (s.depthStart, s.depthEnd, p);
            time += dt;
            return;
        }
        rate = s.rateEnd;
        depth = s.depthEnd;
        if (s.endMode == End::Repeat && s.attack + s.decay >= 0.02) // guards against an audio-rate loop
        {
            attackFrom = depth;
            time = 0.0;
            stage = Stage::Attack;
            return;
        }
        if (s.endMode == End::Maintain || s.endMode == End::Repeat)
            stage = Stage::Hold;
        else
            beginRelease();
    }

    if (stage == Stage::Hold)
    {
        rate = s.rateEnd;
        depth = s.depthEnd;
        if (s.endMode == End::Stop)
            beginRelease();
        return;
    }

    if (stage == Stage::Release)
    {
        if (time < s.release)
        {
            const double p = time / s.release;
            rate = logLerp (releaseRate, s.rateEnd, p);
            depth = lerp (releaseDepth, idle, p);
            blend = releaseBlend * (1.0 - p);
            time += dt;
            return;
        }
        stage = Stage::Idle;
    }

    rate = s.rateEnd;
    depth = idle;
    blend = 0.0;
}
} // namespace lp
