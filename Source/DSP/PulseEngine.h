#pragma once
#include "../Utilities/Smoothing.h"
#include "DynamicRateController.h"
#include "PulseEnvelope.h"
#include "PulseOscillator.h"

namespace lp
{
struct PulseSettings
{
    PulseEnvelopeSettings env;
    DynamicRateController rate;
    double depth = 1.0;       // DEPTH knob plus depth modulation, 0..1
    double phase = 0.0;       // cycles
    double stereoDepth = 0.0; // 0..1
    double stereoPhase = 0.5; // cycles
    double velocitySensitivity = 0.0;
    double smoothing = 0.0;   // 0..1
    int shape = Wave::Sine;
    bool phaseReset = true;
    CustomShape custom {};
};

/** Oscillator + envelope + rate controller of one pulse. Runs per sample in the Audio FX and per
    control tick in the MIDI FX (where up to 16 of them are active in Poly mode). */
class PulseEngine
{
public:
    struct Frame
    {
        double gainL = 1.0, gainR = 1.0; // 1 - depth * (1 - wave)
        double waveL = 1.0, waveR = 1.0; // smoothed 0..1 waveform
        double depth = 0.0, rate = 0.0;
    };

    void prepare (double rateHz) noexcept;
    void reset() noexcept;
    void setSeed (std::uint64_t s) noexcept { osc.setSeed (s); }

    void trigger (const PulseSettings& s, double velocity01) noexcept;
    void release() noexcept { env.release(); }
    void setIdleDepth (double d) noexcept { env.setIdleDepth (d); }
    /** Locks the waveform to a position in the bar (tempo sync). */
    void lockPhase (double phase01) noexcept;

    Frame next (const PulseSettings& s) noexcept;
    bool isActive() const noexcept { return env.isActive(); }
    const PulseEnvelope& envelope() const noexcept { return env; }

private:
    PulseOscillator osc;
    PulseEnvelope env;
    Declicker declickL, declickR;
    double rateHz = 48000.0, velocity = 1.0;
    double sL1 = 1.0, sL2 = 1.0, sR1 = 1.0, sR2 = 1.0;
    double coeff = 1.0, coeffTau = -1.0;
    int lastShape = -1;
    bool snapSmoother = true;
};
} // namespace lp
