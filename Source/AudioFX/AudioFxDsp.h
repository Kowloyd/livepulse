#pragma once
#include "../Core/ControlEngine.h"
#include "../DSP/StereoEngine.h"
#include "../DSP/ToneEngine.h"

namespace lp
{
/** INPUT GAIN -> DETECTOR / FOLLOWER -> PULSE -> STEREO -> TONE -> DRY/WET -> OUTPUT.
    Independent of the host buffer size; zero latency. */
class AudioFxDsp
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    ControlEngine& control() noexcept { return ctl; }

    void beginBlock (const Transport& t) noexcept { ctl.beginBlock (t); }
    void handleMidi (const std::uint8_t* data, int size) noexcept { ctl.handleMidi (data, size); }

    /** numIn / numOut are 1 or 2; in-place processing is allowed. */
    template <typename Sample>
    void render (const Sample* const* in, int numIn, Sample* const* out, int numOut, int start, int num) noexcept;

private:
    void controlTick() noexcept;
    ControlEngine ctl;
    StereoEngine stereo;
    ToneEngine tone;
    Ramp inGain, outGain, mix, bypass;
    int counter = 0;
    double peakL = 0.0, peakR = 0.0;
    PulseEngine::Frame frame;
};
} // namespace lp
