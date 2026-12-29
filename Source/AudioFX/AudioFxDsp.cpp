#include "AudioFxDsp.h"

namespace lp
{
void AudioFxDsp::prepare (double sr) noexcept
{
    ctl.prepare (sr, false);
    stereo.prepare (sr);
    tone.prepare (sr);
    for (auto* r : { &inGain, &outGain, &mix }) r->prepare (sr, 0.010);
    bypass.prepare (sr, 0.005);
    reset();
}

void AudioFxDsp::reset() noexcept
{
    ctl.reset();
    stereo.reset();
    tone.reset();
    for (auto* r : { &inGain, &outGain, &mix, &bypass }) r->requestSnap();
    counter = 0;
}

void AudioFxDsp::controlTick() noexcept
{
    ctl.tick();

    StereoEngine::Settings st;
    st.width = std::clamp (ctl.value (Width) * 0.01 + 2.0 * ctl.mod (Dst::Width), 0.0, 2.0);
    st.pan = std::clamp (ctl.value (Pan) * 0.01 + ctl.mod (Dst::Pan), -1.0, 1.0);
    st.balance = ctl.value (Balance) * 0.01;
    st.midDb = ctl.value (MidGain);
    st.sideDb = ctl.value (SideGain);
    st.mono = ctl.isOn (Mono);
    st.guard = ctl.isOn (MonoGuard);
    stereo.update (st);

    ToneEngine::Settings t;
    t.lowCutOn = ctl.isOn (LowCutOn);
    t.lowCutFreq = ctl.value (LowCutFreq);
    t.lowCutSlope = ctl.choice (LowCutSlope);
    t.highCutOn = ctl.isOn (HighCutOn);
    t.highCutFreq = ctl.value (HighCutFreq);
    t.highCutSlope = ctl.choice (HighCutSlope);
    t.mode = ctl.choice (FiltMode);
    t.freq = std::clamp (ctl.value (FiltFreq) * std::exp2 (5.0 * ctl.mod (Dst::FilterFreq)), 20.0, 20000.0);
    t.resonance = std::clamp (ctl.value (FiltRes) * 0.01 + ctl.mod (Dst::FilterRes), 0.0, 1.0);
    tone.update (t);

    inGain.setTarget (dbToGain (ctl.value (InputGain)));
    outGain.setTarget (dbToGain (std::clamp (ctl.value (OutputGain) + 24.0 * ctl.mod (Dst::Output), -60.0, 12.0)));
    mix.setTarget (ctl.value (Mix) * 0.01);
    bypass.setTarget (ctl.isOn (Bypass) ? 1.0 : 0.0);

    auto& tm = ctl.telemetry;
    ctl.publish (frame);
    Telemetry::raise (tm.peakL, float (peakL));
    Telemetry::raise (tm.peakR, float (peakR));
    Telemetry::raise (tm.peakHold, float (std::max (peakL, peakR)));
    peakL = peakR = 0.0;
    tm.correlation.store (float (stereo.getCorrelation()), std::memory_order_relaxed);
    tm.appliedWidth.store (float (stereo.getAppliedWidth()), std::memory_order_relaxed);
    tm.pan.store (float (st.pan), std::memory_order_relaxed);
}

template <typename Sample>
void AudioFxDsp::render (const Sample* const* in, int numIn, Sample* const* out, int numOut, int start, int num) noexcept
{
    for (int i = start; i < start + num; ++i)
    {
        if (counter == 0)
            controlTick();
        counter = (counter + 1) % kControlInterval;

        double rawL = double (in[0][i]), rawR = numIn > 1 ? double (in[1][i]) : rawL;
        if (! std::isfinite (rawL)) rawL = 0.0;
        if (! std::isfinite (rawR)) rawR = 0.0;

        const double g = inGain.next();
        const double dryL = rawL * g, dryR = rawR * g;
        ctl.handleAudioInput (std::max (std::abs (dryL), std::abs (dryR)));

        frame = ctl.nextPulse();
        double l = dryL * frame.gainL, r = dryR * frame.gainR;
        stereo.process (l, r);
        tone.process (l, r);

        const double m = mix.next(), o = outGain.next(), b = bypass.next();
        l = o * lerp (dryL, l, m);
        r = o * lerp (dryR, r, m);
        if (! std::isfinite (l) || ! std::isfinite (r)) // e.g. absurd input levels: recover instead of latching
        {
            tone.reset();
            stereo.reset();
            l = r = 0.0;
        }
        l = lerp (l, rawL, b);
        r = lerp (r, rawR, b);
        peakL = std::max (peakL, std::abs (l));
        peakR = std::max (peakR, std::abs (r));

        if (numOut > 1)
        {
            out[0][i] = Sample (l);
            out[1][i] = Sample (r);
        }
        else
        {
            out[0][i] = Sample (0.5 * (l + r));
        }
    }
}

template void AudioFxDsp::render<float> (const float* const*, int, float* const*, int, int, int) noexcept;
template void AudioFxDsp::render<double> (const double* const*, int, double* const*, int, int, int) noexcept;
} // namespace lp
