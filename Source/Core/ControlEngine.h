#pragma once
#include "../DSP/PulseEngine.h"
#include "../Midi/MidiClockTracker.h"
#include "../Midi/MidiLearnManager.h"
#include "../Midi/NoteTracker.h"
#include "../Modulation/AudioEnvelopeFollower.h"
#include "../Modulation/EnvelopeGenerator.h"
#include "../Modulation/LFO.h"
#include "../Modulation/ModulationMatrix.h"
#include "../Modulation/TransientDetector.h"
#include "Telemetry.h"

namespace lp
{
struct Transport
{
    double bpm = 120.0, ppq = 0.0;
    bool hasBpm = false, hasPpq = false, playing = false;
};

/** Everything the two plugins have in common: parameter values, MIDI Learn, triggers, modulation
    and the main pulse. AudioFxDsp turns the result into gain, MidiFxDsp into MIDI messages.

    Parameter value = host value (knob / automation) unless a learned controller has moved it later;
    the most recent movement always wins. Add/Multiply mappings are applied on top of either. */
class ControlEngine final : public MidiMappingManager::Target
{
public:
    ControlEngine();

    void prepare (double sampleRate, bool isMidiFx) noexcept;
    void reset() noexcept;

    // Parameters ------------------------------------------------------------------
    void setHostNorm (int param, float norm) noexcept;
    float value (int param) const noexcept { return effective[size_t (param)]; }
    bool isOn (int param) const noexcept { return effective[size_t (param)] >= 0.5f; }
    int choice (int param) const noexcept { return int (effective[size_t (param)] + 0.5f); }

    /** Message thread: fetches a controller movement that still has to be reported to the host. */
    bool takeMidiEdit (int param, float& norm) noexcept;
    /** Message thread: call right before writing that value to the host parameter. */
    void willPushToHost (int param, float norm) noexcept;

    MidiMappingManager mappings;
    MidiLearnManager learn { mappings };
    Telemetry telemetry;

    // Audio thread ----------------------------------------------------------------
    void beginBlock (const Transport& t) noexcept;
    /** Notes, controllers and clock. Returns true if a controller was consumed by MIDI Learn. */
    bool handleMidi (const std::uint8_t* data, int size, bool generatedByUs = false) noexcept;
    void handleAudioInput (double absLevel) noexcept { follower.process (absLevel); detector.process (absLevel); }
    /** Every kControlInterval samples. */
    void tick() noexcept;
    PulseEngine::Frame nextPulse() noexcept { return pulse.next (settings); }
    void publish (const PulseEngine::Frame& f) noexcept;

    void requestManualTrigger() noexcept { manualTrigger.fetch_add (1, std::memory_order_relaxed); }

    double mod (int dest) const noexcept { return matrix.get (dest); }
    const PulseSettings& pulseSettings() const noexcept { return settings; }
    double panMovement() const noexcept { return stereoDepthSmoothed; }
    bool isPulseActive() const noexcept { return pulse.isActive() || choice (TrigMode) == Trig::Free; }
    int lastNoteChannel() const noexcept { return lastChannel; }

    // MidiMappingManager::Target
    float getCurrentNorm (int param) const noexcept override;
    void midiSet (int param, float norm) noexcept override;
    void midiOffset (int param, MapMode mode, float amount) noexcept override;
    void midiOffsetCleared (int param) noexcept override;

private:
    void refresh (int param) noexcept;
    void triggerPulse (double velocity01) noexcept;
    void noteOn (int channel, int note, int velocity) noexcept;
    void noteOff (int channel, int note) noexcept;
    void afterNotesRemoved (bool lastWasRemoved) noexcept;
    void audioTrigger() noexcept;
    void updateEnvelopeGates (bool noteEvent, bool audioEvent) noexcept;
    EnvelopeGenerator::Settings envSettings (int index) const noexcept;
    void updatePulseSettings (double bpm) noexcept;

    template <typename T> using PerParam = std::array<T, NumParams>;
    PerParam<float> host {}, overlay {}, addOffset {}, effective {};
    PerParam<float> mulOffset {};
    PerParam<bool> overlayOn {};
    PerParam<std::atomic<float>> pendingEdit;
    static constexpr int kPushHistory = 4;
    std::array<std::array<std::atomic<float>, kPushHistory>, NumParams> pushed;
    PerParam<std::uint8_t> pushedPos {};

    double sampleRate = 48000.0, tickRate = 3000.0;
    bool midiFx = false;

    Transport transport;
    MidiClockTracker clock;
    NoteTracker notes;
    int lastChannel = 1;

    PulseEngine pulse;
    PulseSettings settings;
    std::array<LFO, 2> lfos;
    std::array<EnvelopeGenerator, 2> envs;
    AudioEnvelopeFollower follower;
    TransientDetector detector;
    ModulationMatrix matrix;
    std::array<float, 128> ccValues {};
    double velocity01 = 0.0, note01 = 0.0;
    double randPhase = 0.0, randTarget = 0.5, randValue = 0.5;
    std::int64_t randCount = 0;
    bool audioGate = false;

    double smoothCoeff = 1.0, rateLog = 0.0, depthSmoothed = 1.0, phaseSmoothed = 0.0, stereoDepthSmoothed = 0.0, stereoPhaseSmoothed = 0.5;
    bool snap = true;
    int publishCounter = 0, publishInterval = 3;
    std::atomic<int> manualTrigger { 0 };
};
} // namespace lp
