#pragma once
#include "Controls.h"

namespace lp
{
/** Scrolling pulse waveform, rate trail and the shape of the programmed envelope. */
class PulseVisualizer final : public juce::Component, public LiveComponent
{
public:
    explicit PulseVisualizer (LivePulseProcessorBase&);
    void paint (juce::Graphics&) override;
    void refresh() override;

private:
    void drawEnvelopePreview (juce::Graphics&, juce::Rectangle<float>) const;
    LivePulseProcessorBase& proc;
    std::uint32_t lastTrigger = 0;
    float flash = 0.0f;
};

class StereoVisualizer final : public juce::Component, public LiveComponent
{
public:
    explicit StereoVisualizer (LivePulseProcessorBase&);
    void paint (juce::Graphics&) override;
    void refresh() override { repaint(); }

private:
    LivePulseProcessorBase& proc;
};

/** Output meter with peak hold (click to reset); shows the outgoing CC value in the MIDI FX. */
class OutputMeter final : public juce::Component, public LiveComponent, public juce::SettableTooltipClient
{
public:
    explicit OutputMeter (LivePulseProcessorBase&);
    void paint (juce::Graphics&) override;
    void refresh() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    LivePulseProcessorBase& proc;
    float l = -60.0f, r = -60.0f;
};
} // namespace lp
