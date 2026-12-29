#include "Visualizers.h"

namespace lp
{
namespace
{
float rateToY (float hz, juce::Rectangle<float> r)
{
    const float n = std::log (juce::jlimit (0.05f, 200.0f, hz) / 0.05f) / std::log (200.0f / 0.05f);
    return r.getBottom() - n * r.getHeight();
}
} // namespace

PulseVisualizer::PulseVisualizer (LivePulseProcessorBase& p) : proc (p)
{
    setTitle ("Pulse display");
    setOpaque (false);
}

void PulseVisualizer::refresh()
{
    const auto t = proc.engine.telemetry.triggerCount.load();
    if (t != lastTrigger) { lastTrigger = t; flash = 1.0f; }
    flash *= 0.85f;
    repaint();
}

void PulseVisualizer::paint (juce::Graphics& g)
{
    const auto& t = proc.engine.telemetry;
    auto area = getLocalBounds().toFloat();
    auto head = area.removeFromTop (46.0f);
    auto preview = area.removeFromBottom (74.0f);
    area.removeFromBottom (6.0f);

    // Read-outs
    const auto readout = [&g] (juce::Rectangle<float> r, const juce::String& name, const juce::String& value, juce::Colour c)
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (11.0f));
        g.drawText (name, r.removeFromTop (13.0f), juce::Justification::centredLeft);
        g.setColour (c);
        g.setFont (Theme::font (25.0f, true));
        g.drawText (value, r, juce::Justification::centredLeft);
    };
    const float w = head.getWidth() / 3.0f;
    readout (head.removeFromLeft (w), "RATE NOW", juce::String (t.rate.load(), 2) + " Hz", Theme::rate);
    readout (head.removeFromLeft (w), "DEPTH NOW", juce::String (juce::roundToInt (t.depth.load() * 100.0f)) + " %", Theme::pulse);
    g.setColour (Theme::warn.withAlpha (juce::jlimit (0.12f, 1.0f, flash)));
    g.fillEllipse (head.getRight() - 14.0f, head.getY() + 3.0f, 10.0f, 10.0f);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (11.0f));
    g.drawText ("TRIGGER", head.withTrimmedRight (20.0f).removeFromTop (16.0f), juce::Justification::centredRight);

    // Scope: min/max per pixel column, so fast pulses do not alias on screen.
    g.setColour (Theme::well);
    g.fillRoundedRectangle (area, 4.0f);
    g.setColour (Theme::panelEdge.withAlpha (0.5f));
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine (int (area.getY() + area.getHeight() * float (i) / 4.0f), area.getX() + 2, area.getRight() - 2);

    const auto r = area.reduced (4.0f, 6.0f);
    const int columns = juce::jmax (1, int (r.getWidth()));
    const auto newest = t.writeIndex.load (std::memory_order_acquire);
    const double span = juce::jmin (double (Telemetry::kScopeSize - 64), 2.0 * t.pointsPerSecond.load());
    juce::Path wave, trail;
    for (int x = 0; x < columns; ++x)
    {
        const auto back0 = std::uint32_t (span * (columns - x) / columns), back1 = std::uint32_t (span * (columns - x - 1) / columns);
        float lo = 2.0f, hi = -1.0f, hz = 0.0f;
        for (auto b = back0 + 1; b > back1; --b)
        {
            if (b > newest) continue;
            const auto& p = t.scope[(newest - b) % Telemetry::kScopeSize];
            const float v = p.gainL.load (std::memory_order_relaxed);
            lo = juce::jmin (lo, v);
            hi = juce::jmax (hi, v);
            hz = p.rate.load (std::memory_order_relaxed);
        }
        if (hi < 0.0f) continue;
        const float px = r.getX() + float (x), yHi = r.getBottom() - hi * r.getHeight(), yLo = r.getBottom() - lo * r.getHeight();
        if (wave.isEmpty()) wave.startNewSubPath (px, yHi);
        wave.lineTo (px, yHi);
        wave.lineTo (px, yLo);
        if (trail.isEmpty()) trail.startNewSubPath (px, rateToY (hz, r)); else trail.lineTo (px, rateToY (hz, r));
    }
    g.setColour (Theme::rate.withAlpha (0.55f));
    g.strokePath (trail, juce::PathStrokeType (1.2f));
    g.setColour (Theme::pulse);
    g.strokePath (wave, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));

    drawEnvelopePreview (g, preview);
}

void PulseVisualizer::drawEnvelopePreview (juce::Graphics& g, juce::Rectangle<float> r) const
{
    const auto val = [this] (int p) { return double (paramDef (p).fromNorm (proc.parameter (p)->getValue())); };
    g.setColour (Theme::well);
    g.fillRoundedRectangle (r, 4.0f);
    auto legend = r.reduced (8.0f, 4.0f).removeFromTop (12.0f);
    g.setFont (Theme::font (10.5f));
    g.setColour (Theme::rate);
    g.drawText ("Rate envelope", legend, juce::Justification::topRight);
    g.setColour (Theme::pulse);
    g.drawText ("Depth envelope", legend.withTrimmedRight (78.0f), juce::Justification::topRight);

    PulseEnvelopeSettings s;
    s.rateStart = val (RateStart); s.rateEnd = val (RateEnd);
    s.depthStart = val (DepthStart) * 0.01; s.depthEnd = val (DepthEnd) * 0.01;
    s.attack = val (Attack) * 0.001; s.decay = val (Decay) * 0.001; s.release = val (Release) * 0.001;
    s.curve = val (Curve) * 0.01;
    s.endMode = End::Stop;
    const double total = juce::jmax (0.05, s.attack + s.decay + s.release);
    const int n = 160;
    PulseEnvelope env;
    env.prepare (n / total);
    env.trigger();
    const auto plot = r.reduced (8.0f, 8.0f).withTrimmedTop (6.0f);
    juce::Path depth, rate;
    for (int i = 0; i <= n; ++i)
    {
        env.next (s);
        const float x = plot.getX() + plot.getWidth() * float (i) / float (n);
        const float yd = plot.getBottom() - float (env.getDepth()) * plot.getHeight(), yr = rateToY (float (env.getRate()), plot);
        if (i == 0) { depth.startNewSubPath (x, yd); rate.startNewSubPath (x, yr); }
        else { depth.lineTo (x, yd); rate.lineTo (x, yr); }
    }
    g.setColour (Theme::pulse.withAlpha (0.9f));
    g.strokePath (depth, juce::PathStrokeType (1.5f));
    g.setColour (Theme::rate.withAlpha (0.9f));
    g.strokePath (rate, juce::PathStrokeType (1.5f));
    g.setColour (Theme::textDim);
    g.drawText (juce::String (total, 2) + " s", r.reduced (8.0f, 4.0f), juce::Justification::topLeft);
}

StereoVisualizer::StereoVisualizer (LivePulseProcessorBase& p) : proc (p) { setTitle ("Stereo display"); }

void StereoVisualizer::paint (juce::Graphics& g)
{
    const auto& t = proc.engine.telemetry;
    auto r = getLocalBounds().toFloat();
    g.setColour (Theme::well);
    g.fillRoundedRectangle (r, 4.0f);
    r.reduce (8.0f, 5.0f);
    const float pan = juce::jlimit (-1.0f, 1.0f, t.pan.load());

    if (proc.isMidiFx())
    {
        g.setColour (Theme::panelEdge);
        g.drawHorizontalLine (int (r.getCentreY()), r.getX(), r.getRight());
        g.drawVerticalLine (int (r.getCentreX()), r.getY() + 8, r.getBottom() - 8);
        g.setColour (Theme::pulse);
        g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ r.getCentreX() + pan * (r.getWidth() * 0.5f - 8.0f), r.getCentreY() }));
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (11.0f));
        g.drawText ("L", r, juce::Justification::centredLeft);
        g.drawText ("R", r, juce::Justification::centredRight);
        g.drawText ("Outgoing pan", r, juce::Justification::centredTop);
        return;
    }

    auto bottom = r.removeFromBottom (24.0f);
    const float width = t.appliedWidth.load();
    const auto origin = juce::Point<float> (r.getCentreX(), r.getBottom());
    const float radius = juce::jmin (r.getHeight(), r.getWidth() * 0.5f) - 2.0f;
    const auto sector = [&] (float centre, float half, juce::Colour c)
    {
        juce::Path p;
        p.addPieSegment (origin.x - radius, origin.y - radius, 2 * radius, 2 * radius, centre - half, centre + half, 0.0f);
        g.setColour (c);
        g.fillPath (p);
    };
    sector (0.0f, juce::MathConstants<float>::halfPi, Theme::panel);
    const float half = juce::jmax (0.02f, width * 0.5f * juce::MathConstants<float>::halfPi * (1.0f - 0.6f * std::abs (pan)));
    const float centre = juce::jlimit (-juce::MathConstants<float>::halfPi + half, juce::MathConstants<float>::halfPi - half, pan * juce::MathConstants<float>::halfPi * 0.7f);
    sector (centre, half, Theme::pulse.withAlpha (0.55f));
    g.setColour (Theme::text);
    g.setFont (Theme::font (12.0f, true));
    g.drawText (juce::String (juce::roundToInt (width * 100.0f)) + " %", juce::Rectangle<float> (60, 14).withCentre ({ origin.x, origin.y - 10 }), juce::Justification::centred);

    // Correlation: right = mono compatible, left = cancels in mono
    const float c = juce::jlimit (-1.0f, 1.0f, t.correlation.load());
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (10.0f));
    auto text = bottom.removeFromTop (12.0f);
    g.drawText ("-1", text, juce::Justification::centredLeft);
    g.drawText (c < -0.1f ? "MONO: CANCELLATION" : "MONO COMPATIBILITY", text, juce::Justification::centred);
    g.drawText ("+1", text, juce::Justification::centredRight);
    const auto bar = bottom.reduced (0.0f, 4.0f);
    g.setColour (Theme::panel);
    g.fillRoundedRectangle (bar, 2.0f);
    g.setColour (c < -0.1f ? Theme::warn : Theme::rate);
    const float x0 = bar.getCentreX(), x1 = x0 + c * bar.getWidth() * 0.5f;
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (x0, x1), bar.getY(), juce::jmax (x0, x1) + 1.0f, bar.getBottom()));
}

OutputMeter::OutputMeter (LivePulseProcessorBase& p) : proc (p)
{
    setTitle ("Output meter");
    setTooltip (p.isMidiFx() ? "Last pulse CC value sent" : "Output level in dBFS. Click to reset the peak.");
}

void OutputMeter::mouseDown (const juce::MouseEvent&) { proc.engine.telemetry.peakHold.store (0.0f); }

void OutputMeter::refresh()
{
    auto& t = proc.engine.telemetry;
    const auto fall = [] (float& shown, float peak) { shown = juce::jmax (shown - 1.2f, juce::Decibels::gainToDecibels (peak, -60.0f)); };
    fall (l, t.peakL.exchange (0.0f));
    fall (r, t.peakR.exchange (0.0f));
    repaint();
}

void OutputMeter::paint (juce::Graphics& g)
{
    auto a = getLocalBounds().toFloat();
    auto top = a.removeFromTop (15.0f);
    g.setFont (Theme::font (11.5f, true));
    if (proc.isMidiFx())
    {
        const int v = proc.engine.telemetry.lastCcValue.load();
        g.setColour (Theme::text);
        g.drawText (v < 0 ? juce::String ("-") : juce::String (v), top, juce::Justification::centred);
        a = a.withSizeKeepingCentre (16.0f, a.getHeight());
        g.setColour (Theme::well);
        g.fillRoundedRectangle (a, 2.0f);
        g.setColour (Theme::pulse);
        if (v > 0) g.fillRoundedRectangle (a.removeFromBottom (a.getHeight() * float (v) / 127.0f), 2.0f);
        return;
    }
    const float hold = juce::Decibels::gainToDecibels (proc.engine.telemetry.peakHold.load(), -60.0f);
    g.setColour (hold > 0.0f ? Theme::warn : Theme::textDim);
    g.drawText (hold <= -60.0f ? juce::String ("-inf") : juce::String (hold, 1), top, juce::Justification::centred);
    a = a.withSizeKeepingCentre (26.0f, a.getHeight());
    const auto bar = [&g] (juce::Rectangle<float> box, float db)
    {
        g.setColour (Theme::well);
        g.fillRoundedRectangle (box, 2.0f);
        const float n = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
        g.setColour (db > 0.0f ? Theme::warn : Theme::rate);
        g.fillRoundedRectangle (box.withTop (box.getBottom() - n * box.getHeight()), 2.0f);
        g.setColour (Theme::panelEdge);
        g.drawHorizontalLine (int (box.getBottom() - 60.0f / 66.0f * box.getHeight()), box.getX(), box.getRight()); // 0 dBFS
    };
    bar (a.removeFromLeft (12.0f), l);
    bar (a.removeFromRight (12.0f), r);
}
} // namespace lp
