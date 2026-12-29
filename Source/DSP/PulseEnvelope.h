#pragma once
#include "../Parameters/ParameterDefs.h"
#include "../Utilities/MathUtils.h"

namespace lp
{
struct PulseEnvelopeSettings
{
    double rateStart = 35.0, rateEnd = 3.1;   // Hz
    double depthStart = 0.85, depthEnd = 0.0; // 0..1
    double attack = 0.0, decay = 1.3, release = 0.3; // seconds
    double curve = 0.6;
    int endMode = End::Stop;
};

/** The "LIVE NOW" gesture: after a trigger the rate glides from RATE START to RATE END while
    the depth moves from DEPTH START to DEPTH END. */
class PulseEnvelope
{
public:
    enum class Stage { Idle, Attack, Decay, Hold, Release };

    void prepare (double rateHz) noexcept { dt = 1.0 / rateHz; reset(); }
    void reset() noexcept { stage = Stage::Idle; depth = idle = 0.0; blend = 0.0; time = 0.0; }

    /** Depth while no envelope runs: 1 in free-running mode, 0 in the triggered modes. */
    void setIdleDepth (double d) noexcept { idle = d; }

    void trigger() noexcept { attackFrom = depth; time = 0.0; stage = Stage::Attack; }
    void release() noexcept { if (isActive() && stage != Stage::Release) beginRelease(); }

    void next (const PulseEnvelopeSettings& s) noexcept;

    bool isActive() const noexcept { return stage != Stage::Idle; }
    Stage getStage() const noexcept { return stage; }
    double getRate() const noexcept { return rate; }
    double getDepth() const noexcept { return depth; }
    /** 1 while the envelope owns the rate, gliding to 0 during release (used by Override mode). */
    double getBlend() const noexcept { return blend; }

private:
    void beginRelease() noexcept
    {
        releaseDepth = depth; releaseRate = rate; releaseBlend = blend; time = 0.0; stage = Stage::Release;
    }

    double dt = 1.0 / 48000.0, time = 0.0;
    double depth = 0.0, rate = 1.0, blend = 0.0, idle = 0.0;
    double attackFrom = 0.0, releaseDepth = 0.0, releaseRate = 1.0, releaseBlend = 0.0;
    Stage stage = Stage::Idle;
};
} // namespace lp
