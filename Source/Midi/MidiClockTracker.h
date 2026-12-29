#pragma once
#include <cmath>

namespace lp
{
/** Tempo from incoming MIDI clock (24 ticks per quarter). Used only when the host reports no tempo. */
class MidiClockTracker
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; reset(); }
    void reset() noexcept { samples = 0.0; ticks = 0; bpm = 0.0; }
    void advance (int n) noexcept { samples += n; if (samples > sr) { ticks = 0; bpm = 0.0; samples = sr; } } // clock lost
    void tick() noexcept
    {
        if (ticks > 0 && samples > 0.0)
        {
            const double now = 60.0 * sr / (24.0 * samples);
            bpm = ticks < 3 || bpm <= 0.0 ? now : bpm + 0.1 * (now - bpm);
        }
        samples = 0.0;
        ++ticks;
    }
    bool isValid() const noexcept { return ticks > 6 && bpm > 20.0 && bpm < 400.0; }
    double getBpm() const noexcept { return bpm; }

private:
    double sr = 48000.0, samples = 0.0, bpm = 0.0;
    int ticks = 0;
};
} // namespace lp
