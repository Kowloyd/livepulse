#include "ControlEngine.h"

namespace lp
{
ControlEngine::ControlEngine()
{
    for (int i = 0; i < NumParams; ++i)
    {
        const auto u = size_t (i);
        host[u] = paramDef (i).toNorm (paramDef (i).def);
        pendingEdit[u].store (-1.0f);
        for (auto& p : pushed[u]) p.store (-1.0f);
        refresh (i);
    }
}

void ControlEngine::prepare (double sr, bool isMidiFx) noexcept
{
    sampleRate = sr;
    midiFx = isMidiFx;
    tickRate = sr / kControlInterval;
    pulse.prepare (midiFx ? tickRate : sr);
    for (size_t i = 0; i < lfos.size(); ++i) lfos[i].prepare (tickRate, 0xA11CE + i * 7919);
    for (auto& e : envs) e.prepare (tickRate);
    follower.prepare (sr);
    detector.prepare (sr);
    matrix.prepare (tickRate);
    clock.prepare (sr);
    smoothCoeff = onePoleCoeff (0.012, tickRate);
    publishInterval = std::max (1, int (std::lround (tickRate / 1000.0)));
    telemetry.pointsPerSecond.store (float (tickRate / publishInterval));
    reset();
}

void ControlEngine::reset() noexcept
{
    pulse.reset();
    for (auto& l : lfos) l.reset();
    for (auto& e : envs) e.reset();
    follower.reset();
    detector.reset();
    matrix.reset();
    notes.clear();
    clock.reset();
    audioGate = false;
    snap = true;
}

// Parameters ----------------------------------------------------------------------
void ControlEngine::refresh (int p) noexcept
{
    const auto i = size_t (p);
    const auto& d = paramDef (p);
    float v = d.fromNorm ((overlayOn[i] ? overlay[i] : host[i]) + addOffset[i]);
    if (mulOffset[i] != 0.0f)
        v = std::clamp (v * std::exp2 (4.0f * mulOffset[i]), d.min, d.max); // full travel = x1/4 .. x4
    effective[i] = v;
}

void ControlEngine::setHostNorm (int p, float norm) noexcept
{
    const auto i = size_t (p);
    if (norm == host[i])
        return;
    host[i] = norm;
    if (overlayOn[i])
    {
        // Our own report coming back must not cancel a controller that has moved on meanwhile.
        bool ownEcho = false;
        for (const auto& v : pushed[i])
            ownEcho = ownEcho || std::abs (v.load (std::memory_order_relaxed) - norm) < 1.0e-6f;
        if (! ownEcho || std::abs (overlay[i] - norm) < 1.0e-6f)
            overlayOn[i] = false;
    }
    refresh (p);
}

bool ControlEngine::takeMidiEdit (int p, float& norm) noexcept
{
    norm = pendingEdit[size_t (p)].exchange (-1.0f, std::memory_order_acq_rel);
    return norm >= 0.0f;
}

void ControlEngine::willPushToHost (int p, float norm) noexcept
{
    const auto i = size_t (p);
    pushed[i][pushedPos[i]].store (norm, std::memory_order_relaxed);
    pushedPos[i] = std::uint8_t ((pushedPos[i] + 1) % kPushHistory);
}

float ControlEngine::getCurrentNorm (int p) const noexcept
{
    const auto i = size_t (p);
    return overlayOn[i] ? overlay[i] : host[i];
}

void ControlEngine::midiSet (int p, float norm) noexcept
{
    const auto i = size_t (p);
    overlay[i] = std::clamp (norm, 0.0f, 1.0f);
    overlayOn[i] = true;
    refresh (p);
    pendingEdit[i].store (overlay[i], std::memory_order_release);
}

void ControlEngine::midiOffset (int p, MapMode mode, float amount) noexcept
{
    const auto i = size_t (p);
    addOffset[i] = mode == MapMode::Add ? amount : 0.0f;
    mulOffset[i] = mode == MapMode::Multiply ? amount : 0.0f;
    refresh (p);
}

void ControlEngine::midiOffsetCleared (int p) noexcept { midiOffset (p, MapMode::Set, 0.0f); }

// Events --------------------------------------------------------------------------
void ControlEngine::beginBlock (const Transport& t) noexcept
{
    transport = t;
    mappings.syncFromMaster (*this);
    if (snap) // events may arrive before the first tick
        updatePulseSettings (transport.hasBpm ? transport.bpm : 120.0);
}

bool ControlEngine::handleMidi (const std::uint8_t* d, int size, bool generatedByUs) noexcept
{
    if (size < 1)
        return false;
    const int status = d[0] & 0xF0, channel = (d[0] & 0x0F) + 1;

    if (d[0] == 0xF8) { clock.tick(); return false; }
    if (d[0] >= 0xF0 || size < 3)
        return false;

    const int d1 = d[1] & 127, d2 = d[2] & 127;
    if (status == 0x90 && d2 > 0) noteOn (channel, d1, d2);
    else if (status == 0x80 || status == 0x90) noteOff (channel, d1);
    else if (status == 0xB0)
    {
        if (d1 == 120 || d1 == 123)
        {
            const int before = notes.size();
            notes.removeChannel (channel);
            if (before != notes.size()) afterNotesRemoved (true);
            return false;
        }
        if (learn.handleCc (channel, d1, generatedByUs))
            return true;
        if (generatedByUs) // never let our own output steer our own parameters
            return false;
        ccValues[size_t (d1)] = float (d2) / 127.0f;
        return mappings.handleCc (channel, d1, d2, *this);
    }
    return false;
}

void ControlEngine::triggerPulse (double velocity) noexcept
{
    pulse.trigger (settings, velocity);
    telemetry.triggerCount.fetch_add (1, std::memory_order_relaxed);
}

void ControlEngine::updateEnvelopeGates (bool noteEvent, bool audioEvent) noexcept
{
    const bool noteHeld = notes.size() > 0;
    for (int i = 0; i < 2; ++i)
    {
        const int source = choice (Env1Trig + i * kEnvStride);
        const bool listensNote = source != EnvTrig::Audio || midiFx; // the MIDI FX has no audio: treat as Note
        const bool listensAudio = source != EnvTrig::Note && ! midiFx;
        auto& e = envs[size_t (i)];
        if ((noteEvent && listensNote) || (audioEvent && listensAudio))
            e.gateOn (envSettings (i));
        else if (! (listensNote && noteHeld) && ! (listensAudio && audioGate))
            e.gateOff();
    }
}

void ControlEngine::noteOn (int channel, int note, int velocity) noexcept
{
    const bool first = notes.size() == 0;
    notes.noteOn ({ std::uint8_t (channel), std::uint8_t (note) });
    lastChannel = channel;
    velocity01 = velocity / 127.0;
    note01 = note / 127.0;
    updateEnvelopeGates (true, false);

    const int trig = choice (TrigMode), voice = choice (VoiceMode);
    const bool notesTrigger = trig == Trig::MidiNote || (trig == Trig::Input && midiFx);
    const bool allowed = voice == Voice::Legato ? first
                       : voice == Voice::Poly   ? ! midiFx // the MIDI FX runs its own voices
                                                : (first || choice (NoteTrig) == NoteTr::Every);
    if (allowed || voice == Voice::Poly)
        for (int i = 0; i < 2; ++i)
            if (isOn (Lfo1Retrig + i * kLfoStride)) lfos[size_t (i)].retrigger();
    if (notesTrigger && allowed)
        triggerPulse (velocity01);
}

void ControlEngine::noteOff (int channel, int note) noexcept
{
    const NoteTracker::Key k { std::uint8_t (channel), std::uint8_t (note) };
    const bool wasLast = notes.size() > 0 && notes.last() == k;
    if (notes.remove (k))
        afterNotesRemoved (wasLast);
}

void ControlEngine::afterNotesRemoved (bool lastWasRemoved) noexcept
{
    updateEnvelopeGates (false, false);
    const int trig = choice (TrigMode);
    if (! isOn (NoteOffRelease) || ! (trig == Trig::MidiNote || (trig == Trig::Input && midiFx)))
        return;
    if (notes.size() == 0 || (choice (VoiceMode) == Voice::Mono && lastWasRemoved))
        pulse.release();
}

void ControlEngine::audioTrigger() noexcept
{
    audioGate = true;
    updateEnvelopeGates (false, true);
    for (int i = 0; i < 2; ++i)
        if (isOn (Lfo1Retrig + i * kLfoStride)) lfos[size_t (i)].retrigger();
    if (choice (TrigMode) == Trig::Input && (isOn (DetRetrig) || ! pulse.isActive()))
        triggerPulse (1.0);
}

// Control rate --------------------------------------------------------------------
EnvelopeGenerator::Settings ControlEngine::envSettings (int index) const noexcept
{
    const int o = index * kEnvStride;
    return { value (Env1Attack + o) * 0.001, value (Env1Decay + o) * 0.001, value (Env1Sustain + o) * 0.01,
             value (Env1Release + o) * 0.001, value (Env1Curve + o) * 0.01, isOn (Env1Retrig + o) };
}

void ControlEngine::updatePulseSettings (double bpm) noexcept
{
    auto& s = settings;
    s.env.rateStart = value (RateStart);
    s.env.rateEnd = value (RateEnd);
    s.env.depthStart = value (DepthStart) * 0.01;
    s.env.depthEnd = value (DepthEnd) * 0.01;
    s.env.attack = value (Attack) * 0.001;
    s.env.decay = value (Decay) * 0.001;
    s.env.release = value (Release) * 0.001;
    s.env.curve = value (Curve) * 0.01;
    s.env.endMode = choice (EndMode);

    const bool synced = isOn (Sync);
    const double beats = divisionBeats (choice (Division));
    const double base = synced ? std::clamp (bpm / (60.0 * beats), DynamicRateController::minHz, DynamicRateController::maxHz) : double (value (Rate));
    const double c = snap ? 1.0 : smoothCoeff;
    rateLog += c * (std::log (base) - rateLog);
    depthSmoothed += c * (value (Depth) * 0.01 - depthSmoothed);
    phaseSmoothed += c * (value (Phase) / 360.0 - phaseSmoothed);
    stereoDepthSmoothed += c * (value (StereoDepth) * 0.01 - stereoDepthSmoothed);
    stereoPhaseSmoothed += c * (value (StereoPhase) / 360.0 - stereoPhaseSmoothed);
    snap = false;

    s.rate.base = std::exp (rateLog);
    s.rate.envelopeMode = choice (RateEnvMode);
    s.rate.modMode = choice (RateModMode);
    s.rate.modAmount = matrix.get (Dst::PulseRate);
    s.rate.modConnected = matrix.isConnected (Dst::PulseRate);
    s.rate.extend = value (RateBoost);
    s.depth = std::clamp (depthSmoothed + matrix.get (Dst::PulseDepth), 0.0, 1.0);
    s.phase = phaseSmoothed;
    s.stereoDepth = midiFx ? 1.0 : stereoDepthSmoothed; // the MIDI FX reads the shifted wave directly
    s.stereoPhase = stereoPhaseSmoothed;
    s.velocitySensitivity = value (VelSens) * 0.01;
    s.smoothing = value (Smoothing) * 0.01;
    s.shape = choice (Shape);
    s.phaseReset = isOn (PhaseReset);
    for (int i = 0; i < kNumCustomSteps; ++i) s.custom[size_t (i)] = value (Custom1 + i) * 0.01f;

    const bool freeMode = choice (TrigMode) == Trig::Free;
    pulse.setIdleDepth (freeMode ? 1.0 : 0.0);
    if (synced && freeMode && transport.playing && transport.hasPpq && ! pulse.isActive() && ! s.rate.modConnected && s.rate.extend <= 0.0)
        pulse.lockPhase (wrap01 (transport.ppq / beats));
}

void ControlEngine::tick() noexcept
{
    const double dt = 1.0 / tickRate;
    const double bpm = transport.hasBpm ? transport.bpm : clock.isValid() ? clock.getBpm() : 120.0;

    if (! midiFx)
    {
        follower.update ({ value (FolSens) * 0.01, value (FolAttack) * 0.001, value (FolRelease) * 0.001,
                           value (FolThresh), value (FolGain) * 0.01, value (FolCurve) * 0.01 });
        if (detector.update ({ value (DetThresh), value (DetSens) * 0.01, value (DetInterval) * 0.001, value (DetAttack) * 0.001, value (DetHyst) }))
        {
            audioTrigger();
        }
        else if (audioGate && ! detector.isGateOpen())
        {
            audioGate = false;
            updateEnvelopeGates (false, false);
        }
    }
    // The matrix sources come first so that a trigger in this tick already uses fresh settings.
    randPhase += value (RandRate) * dt;
    if (randPhase >= 1.0)
    {
        randPhase = wrap01 (randPhase);
        randTarget = hash01 (++randCount, 0xD1CE);
    }
    randValue += onePoleCoeff (0.005, tickRate) * (randTarget - randValue);

    for (int i = 0; i < 2; ++i)
    {
        const int o = i * kLfoStride;
        const int rateDest = i == 0 ? Dst::Lfo1Rate : Dst::Lfo2Rate, depthDest = i == 0 ? Dst::Lfo1Depth : Dst::Lfo2Depth;
        double hz = value (Lfo1Rate + o);
        if (isOn (Lfo1Sync + o))
        {
            const double beats = divisionBeats (choice (Lfo1Div + o));
            hz = bpm / (60.0 * beats);
            if (transport.playing && transport.hasPpq && ! isOn (Lfo1Retrig + o) && ! matrix.isConnected (rateDest))
                lfos[size_t (i)].lockPosition (transport.ppq / beats);
        }
        hz *= std::exp2 (4.0 * matrix.get (rateDest));
        lfos[size_t (i)].next (choice (Lfo1Wave + o), hz, std::clamp (value (Lfo1Depth + o) * 0.01 + matrix.get (depthDest), 0.0, 1.0),
                               value (Lfo1Phase + o) / 360.0, value (Lfo1Offset + o) * 0.01, settings.custom);
        envs[size_t (i)].next (envSettings (i));
    }

    ModulationMatrix::Sources src;
    const auto uni = [&src] (int s, double v) { src.unipolar[size_t (s)] = v; src.bipolar[size_t (s)] = 2.0 * v - 1.0; };
    for (int i = 0; i < 2; ++i)
    {
        src.bipolar[size_t (Src::Lfo1 + i)] = lfos[size_t (i)].getBipolar();
        src.unipolar[size_t (Src::Lfo1 + i)] = lfos[size_t (i)].getUnipolar();
        uni (Src::Env1 + i, envs[size_t (i)].getLevel());
    }
    uni (Src::Follower, follower.getValue());
    uni (Src::Velocity, velocity01);
    uni (Src::NoteNumber, note01);
    uni (Src::Random, randValue);
    src.cc = ccValues.data();

    std::array<ModulationMatrix::Slot, kNumMatrixSlots> slots;
    for (int i = 0; i < kNumMatrixSlots; ++i)
    {
        const int o = i * kMatrixStride;
        slots[size_t (i)] = { choice (Mtx1Src + o), choice (Mtx1Dst + o), value (Mtx1Amt + o) * 0.01, choice (Mtx1Pol + o) == 1, choice (Mtx1CC + o) };
    }
    matrix.process (slots, src);

    updatePulseSettings (bpm);

    if (manualTrigger.exchange (0, std::memory_order_relaxed) > 0)
    {
        for (int i = 0; i < 2; ++i)
            if (isOn (Lfo1Retrig + i * kLfoStride)) lfos[size_t (i)].retrigger();
        triggerPulse (1.0);
    }

    clock.advance (kControlInterval);
    if (transport.playing)
        transport.ppq += kControlInterval * bpm / (60.0 * sampleRate);
}

void ControlEngine::publish (const PulseEngine::Frame& f) noexcept
{
    if (++publishCounter < publishInterval)
        return;
    publishCounter = 0;
    telemetry.pushPoint (f.gainL, f.gainR, f.rate, f.depth);
    telemetry.rate.store (float (f.rate), std::memory_order_relaxed);
    telemetry.depth.store (float (f.depth), std::memory_order_relaxed);
    telemetry.follower.store (float (follower.getValue()), std::memory_order_relaxed);
    for (int i = 0; i < kNumMatrixSlots; ++i)
        telemetry.matrixValues[size_t (i)].store (float (matrix.getSlotValue (i)), std::memory_order_relaxed);
}
} // namespace lp
