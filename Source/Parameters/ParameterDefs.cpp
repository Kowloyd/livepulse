#include "ParameterDefs.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace lp
{
namespace
{
constexpr const char* kWaves[] { "Sine", "Triangle", "Square", "Soft Square", "Saw Up", "Saw Down", "Random", "Sample & Hold", "Custom" };
constexpr const char* kDivs[]  { "4 Bars", "2 Bars", "1/1", "1/2D", "1/2", "1/2T", "1/4D", "1/4", "1/4T", "1/8D", "1/8", "1/8T", "1/16D", "1/16", "1/16T", "1/32", "1/64" };
constexpr double kDivBeats[]   { 16.0, 8.0, 4.0, 3.0, 2.0, 4.0 / 3.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
constexpr const char* kEnd[]     { "Stop", "Maintain", "Repeat" };
constexpr const char* kCombine[] { "Additive", "Multiplicative", "Override" };
constexpr const char* kTrig[]    { "Input", "Free Running", "MIDI Note" };
constexpr const char* kVoice[]   { "Mono", "Poly", "Legato", "Global" };
constexpr const char* kNoteTr[]  { "Every Note", "First Note" };
constexpr const char* kEnvTr[]   { "Note", "Audio", "Note + Audio" };
constexpr const char* kSlope[]   { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct" };
constexpr const char* kFMode[]   { "Off", "Low Pass", "High Pass", "Band Pass" };
constexpr const char* kPol[]     { "Bipolar", "Unipolar" };
constexpr const char* kCcPol[]   { "Down from Max", "Up from Min", "Around Centre" };
constexpr const char* kPolyOut[] { "Poly Aftertouch", "CC per Channel" };
constexpr const char* kSrc[]     { "None", "LFO 1", "LFO 2", "Envelope 1", "Envelope 2", "Audio Follower", "Velocity", "Note Number", "MIDI CC", "Random" };
constexpr const char* kDst[]     { "None", "Pulse Rate", "Pulse Depth", "Stereo Width", "Pan", "Filter Frequency", "Filter Resonance", "Output Level", "LFO 1 Rate", "LFO 2 Rate", "LFO 1 Depth", "LFO 2 Depth" };
constexpr const char* kChanOut[] { "Same", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16" };

static_assert (std::size (kWaves) == Wave::Count && std::size (kSrc) == Src::Count && std::size (kDst) == Dst::Count);
static_assert (std::size (kDivs) == kNumDivisions && std::size (kDivBeats) == kNumDivisions);

constexpr ParamDef num (int i, const char* id, const char* name, float lo, float hi, float def, Scale s, const char* unit,
                        std::uint8_t t = kBoth, const char* tip = "")
{
    return { i, id, name, lo, hi, def, s, unit, nullptr, 0, t, tip };
}
constexpr ParamDef tog (int i, const char* id, const char* name, bool def, std::uint8_t t = kBoth, const char* tip = "")
{
    return { i, id, name, 0.0f, 1.0f, def ? 1.0f : 0.0f, Scale::Toggle, "", nullptr, 0, t, tip };
}
template <std::size_t N>
constexpr ParamDef cho (int i, const char* id, const char* name, const char* const (&list)[N], int def,
                        std::uint8_t t = kBoth, const char* tip = "")
{
    return { i, id, name, 0.0f, float (N - 1), float (def), Scale::Choice, "", list, int (N), t, tip };
}
constexpr ParamDef cc (int i, const char* id, const char* name, int def, std::uint8_t t = kMidi, const char* tip = "")
{
    return num (i, id, name, 0.0f, 127.0f, float (def), Scale::Integer, "", t, tip);
}

#define LP_LFO(n, r, w) \
    num (Lfo##n##Rate, "lfo" #n "_rate", "LFO " #n " Rate", 0.05f, 100.0f, r, Scale::Log, "Hz"), \
    num (Lfo##n##Depth, "lfo" #n "_depth", "LFO " #n " Depth", 0, 100, 100, Scale::Linear, "%"), \
    num (Lfo##n##Phase, "lfo" #n "_phase", "LFO " #n " Phase", 0, 360, 0, Scale::Linear, "deg"), \
    cho (Lfo##n##Wave, "lfo" #n "_wave", "LFO " #n " Waveform", kWaves, w), \
    num (Lfo##n##Offset, "lfo" #n "_offset", "LFO " #n " Offset", -100, 100, 0, Scale::Linear, "%"), \
    tog (Lfo##n##Sync, "lfo" #n "_sync", "LFO " #n " Sync", false), \
    cho (Lfo##n##Div, "lfo" #n "_division", "LFO " #n " Division", kDivs, 7), \
    tog (Lfo##n##Retrig, "lfo" #n "_retrig", "LFO " #n " Retrigger", false, kBoth, "On: phase restarts on every trigger. Off: free running.")

#define LP_ENV(n) \
    num (Env##n##Attack, "env" #n "_attack", "Env " #n " Attack", 0, 5000, 10, Scale::Cubic, "ms"), \
    num (Env##n##Decay, "env" #n "_decay", "Env " #n " Decay", 0, 10000, 400, Scale::Cubic, "ms"), \
    num (Env##n##Sustain, "env" #n "_sustain", "Env " #n " Sustain", 0, 100, 50, Scale::Linear, "%"), \
    num (Env##n##Release, "env" #n "_release", "Env " #n " Release", 0, 10000, 400, Scale::Cubic, "ms"), \
    num (Env##n##Curve, "env" #n "_curve", "Env " #n " Curve", 0, 100, 65, Scale::Linear, "%"), \
    tog (Env##n##Retrig, "env" #n "_retrig", "Env " #n " Retrigger", true, kBoth, "Off: a new trigger during an open gate does not restart the envelope."), \
    cho (Env##n##Trig, "env" #n "_trigger", "Env " #n " Trigger", kEnvTr, 2)

#define LP_MTX(n) \
    cho (Mtx1Src + (n - 1) * kMatrixStride, "mtx" #n "_source", "Matrix " #n " Source", kSrc, 0), \
    cho (Mtx1Dst + (n - 1) * kMatrixStride, "mtx" #n "_dest", "Matrix " #n " Destination", kDst, 0), \
    num (Mtx1Amt + (n - 1) * kMatrixStride, "mtx" #n "_amount", "Matrix " #n " Amount", -100, 100, 0, Scale::Linear, "%"), \
    cho (Mtx1Pol + (n - 1) * kMatrixStride, "mtx" #n "_polarity", "Matrix " #n " Polarity", kPol, 0), \
    cc  (Mtx1CC + (n - 1) * kMatrixStride, "mtx" #n "_cc", "Matrix " #n " CC", 1, kBoth, "CC number used when the source is MIDI CC")

#define LP_CUST(n, d) \
    num (Custom1 + n - 1, "custom_" #n, "Custom Step " #n, 0, 100, d, Scale::Linear, "%", kBoth, "Custom waveform point " #n " of 8")

constexpr ParamDef kDefs[] {
    tog (Bypass, "bypass", "Bypass", false),

    num (Rate, "rate", "Rate", 0.05f, 100, 3.1f, Scale::Log, "Hz", kBoth, "Base rate: the pulse always returns here"),
    num (Depth, "depth", "Depth", 0, 100, 100, Scale::Linear, "%", kBoth, "Overall pulse depth (scales the depth envelope)"),
    num (RateStart, "rate_start", "Rate Start", 0.05f, 100, 35, Scale::Log, "Hz", kBoth, "Rate at the moment of the trigger"),
    num (RateEnd, "rate_end", "Rate End", 0.05f, 100, 3.1f, Scale::Log, "Hz", kBoth, "Rate at the end of the decay"),
    num (DepthStart, "depth_start", "Depth Start", 0, 100, 85, Scale::Linear, "%", kBoth, "Depth at the moment of the trigger"),
    num (DepthEnd, "depth_end", "Depth End", 0, 100, 0, Scale::Linear, "%", kBoth, "Depth at the end of the decay"),
    num (Attack, "attack", "Attack", 0, 5000, 0, Scale::Cubic, "ms", kBoth, "Fade-in of the pulse depth after a trigger"),
    num (Decay, "decay", "Decay", 0, 10000, 1300, Scale::Cubic, "ms", kBoth, "Deceleration time from Rate Start to Rate End"),
    num (Release, "release", "Release", 0, 10000, 300, Scale::Cubic, "ms", kBoth, "Return to the resting state after the decay or a Note Off"),
    num (Curve, "curve", "Curve", 0, 100, 60, Scale::Linear, "%", kBoth, "50% = even, above = fast start, below = slow start"),
    num (Phase, "phase", "Phase", 0, 360, 0, Scale::Linear, "deg", kBoth, "Starting position in the waveform (0 = loudest point of the sine)"),
    cho (Shape, "shape", "Pulse Shape", kWaves, 0),
    tog (Sync, "sync", "Sync", false, kBoth, "Base rate follows the host tempo"),
    cho (Division, "division", "BPM Division", kDivs, 10),
    num (Smoothing, "smoothing", "Smoothing", 0, 100, 0, Scale::Linear, "%", kBoth, "Rounds the corners of the waveform"),
    num (RateBoost, "rate_boost", "Rate Extend", 0, 100, 0, Scale::Linear, "Hz", kBoth, "Added to the final rate; raises the ceiling to 200 Hz"),
    cho (EndMode, "end_mode", "After Decay", kEnd, 0, kBoth, "Stop, keep pulsing at Depth End, or repeat the envelope"),
    cho (RateEnvMode, "rate_env_mode", "Rate Envelope Mode", kCombine, 1, kBoth, "How the rate envelope combines with RATE"),
    cho (RateModMode, "rate_mod_mode", "Rate Mod Mode", kCombine, 1, kBoth, "How the modulation matrix combines with RATE"),
    tog (PhaseReset, "phase_reset", "Phase Reset", true, kBoth, "Restart the waveform at PHASE on every trigger"),
    num (VelSens, "vel_sens", "Velocity Sens", 0, 100, 0, Scale::Linear, "%", kBoth, "How much velocity scales the depth"),
    cho (TrigMode, "trig_mode", "Trigger", kTrig, 0, kBoth, "Input = audio transient (Audio FX) or Note On (MIDI FX)"),
    cho (VoiceMode, "voice_mode", "Voice Mode", kVoice, 3),
    cho (NoteTrig, "note_trig", "Note Trigger", kNoteTr, 0),
    tog (NoteOffRelease, "noteoff_release", "Note Off Release", true, kBoth, "Note Off starts the release"),
    LP_CUST (1, 100), LP_CUST (2, 60), LP_CUST (3, 25), LP_CUST (4, 5), LP_CUST (5, 70), LP_CUST (6, 35), LP_CUST (7, 10), LP_CUST (8, 40),

    num (Width, "width", "Width", 0, 200, 100, Scale::Linear, "%", kAudio),
    num (Pan, "pan", "Pan", -100, 100, 0, Scale::Linear, ""),
    num (Balance, "balance", "Balance", -100, 100, 0, Scale::Linear, "", kAudio),
    num (StereoDepth, "stereo_depth", "Stereo Depth", 0, 100, 0, Scale::Linear, "%", kBoth, "Audio FX: left/right pulse offset amount. MIDI FX: pan movement amount"),
    num (StereoPhase, "stereo_phase", "Stereo Phase", 0, 360, 180, Scale::Linear, "deg", kBoth, "Pulse phase of the right channel (or of the pan movement)"),
    tog (Mono, "mono", "Mono", false, kAudio),
    num (MidGain, "mid_gain", "Mid Gain", -24, 12, 0, Scale::Linear, "dB", kAudio),
    num (SideGain, "side_gain", "Side Gain", -24, 12, 0, Scale::Linear, "dB", kAudio),
    tog (MonoGuard, "mono_guard", "Mono Guard", true, kAudio, "Limits widening when the side signal would dominate the mid"),

    LP_LFO (1, 1.0f, 0), LP_LFO (2, 0.25f, 1),
    LP_ENV (1), LP_ENV (2),

    num (FolSens, "fol_sens", "Follower Sens", 0, 100, 50, Scale::Linear, "%", kAudio),
    num (FolAttack, "fol_attack", "Follower Attack", 0.1f, 500, 10, Scale::Log, "ms", kAudio),
    num (FolRelease, "fol_release", "Follower Release", 1, 5000, 150, Scale::Log, "ms", kAudio),
    num (FolThresh, "fol_threshold", "Follower Threshold", -80, 0, -60, Scale::Linear, "dB", kAudio),
    num (FolGain, "fol_gain", "Follower Gain", 0, 200, 100, Scale::Linear, "%", kAudio),
    num (FolCurve, "fol_curve", "Follower Curve", 0, 100, 50, Scale::Linear, "%", kAudio),

    num (DetThresh, "det_threshold", "Trigger Threshold", -80, 0, -45, Scale::Linear, "dB", kAudio),
    num (DetSens, "det_sens", "Trigger Sens", 0, 100, 60, Scale::Linear, "%", kAudio),
    num (DetInterval, "det_interval", "Min Interval", 10, 2000, 120, Scale::Log, "ms", kAudio),
    num (DetAttack, "det_attack", "Attack Detect", 0.1f, 50, 2, Scale::Log, "ms", kAudio, "How quickly level must rise to count as an attack"),
    num (DetHyst, "det_hyst", "Hysteresis", 0, 24, 4, Scale::Linear, "dB", kAudio),
    tog (DetRetrig, "det_retrig", "Audio Retrigger", true, kAudio, "Off: ignore transients until the envelope has finished"),
    num (RandRate, "rand_rate", "Random Rate", 0.05f, 50, 2, Scale::Log, "Hz"),

    LP_MTX (1), LP_MTX (2), LP_MTX (3), LP_MTX (4), LP_MTX (5), LP_MTX (6), LP_MTX (7), LP_MTX (8),

    tog (LowCutOn, "lowcut_on", "Low Cut On", false, kAudio),
    num (LowCutFreq, "lowcut_freq", "Low Cut", 20, 2000, 80, Scale::Log, "Hz", kAudio),
    cho (LowCutSlope, "lowcut_slope", "Low Cut Slope", kSlope, 1, kAudio),
    tog (HighCutOn, "highcut_on", "High Cut On", false, kAudio),
    num (HighCutFreq, "highcut_freq", "High Cut", 1000, 20000, 16000, Scale::Log, "Hz", kAudio),
    cho (HighCutSlope, "highcut_slope", "High Cut Slope", kSlope, 1, kAudio),
    cho (FiltMode, "filter_mode", "Filter Mode", kFMode, 0, kAudio),
    num (FiltFreq, "filter_freq", "Frequency", 20, 20000, 2000, Scale::Log, "Hz"),
    num (FiltRes, "filter_res", "Resonance", 0, 100, 10, Scale::Linear, "%"),
    num (InputGain, "input_gain", "Input", -24, 24, 0, Scale::Linear, "dB", kAudio),
    num (OutputGain, "output_gain", "Output", -24, 12, 0, Scale::Linear, "dB"),
    num (Mix, "mix", "Mix", 0, 100, 100, Scale::Linear, "%", kAudio),

    tog (MidiRun, "midi_run", "Pulse CC On", true, kMidi, "Off: stop the modulation and send the neutral value"),
    cc  (CcNum, "cc_number", "Pulse CC", 1),
    cho (CcChan, "cc_channel", "CC Channel", kChanOut, 0, kMidi, "Same = channel of the last note"),
    cc  (CcMin, "cc_min", "CC Min", 0),
    cc  (CcMax, "cc_max", "CC Max", 127),
    cho (CcPolarity, "cc_polarity", "CC Direction", kCcPol, 1, kMidi),
    num (CcRate, "cc_rate", "CC Max Rate", 10, 1000, 250, Scale::Log, "msg/s", kMidi, "Limit per output lane"),
    tog (NeutralOn, "neutral_on", "Send Neutral", true, kMidi, "Send the neutral value when the pulse is at rest"),
    cc  (Neutral, "neutral_value", "Neutral Value", 0),
    cho (PolyOut, "poly_out", "Poly Output", kPolyOut, 0, kMidi),
    tog (PanCcOn, "pan_cc_on", "Pan CC On", false, kMidi),
    cc  (PanCcNum, "pan_cc", "Pan CC", 10),
    tog (FreqCcOn, "freq_cc_on", "Frequency CC On", false, kMidi),
    cc  (FreqCcNum, "freq_cc", "Frequency CC", 74),
    tog (ResCcOn, "res_cc_on", "Resonance CC On", false, kMidi),
    cc  (ResCcNum, "res_cc", "Resonance CC", 71),
    tog (LevelCcOn, "level_cc_on", "Level CC On", false, kMidi),
    cc  (LevelCcNum, "level_cc", "Level CC", 7),
    num (VelScale, "vel_scale", "Velocity Scale", 0, 200, 100, Scale::Linear, "%", kMidi),
    num (VelOffset, "vel_offset", "Velocity Offset", -64, 64, 0, Scale::Integer, "", kMidi),
    tog (NoteFiltOn, "note_filter_on", "Note Filter", false, kMidi, "Only notes inside the range pass through"),
    cc  (NoteLo, "note_lo", "Lowest Note", 0),
    cc  (NoteHi, "note_hi", "Highest Note", 127),
    num (BendScale, "bend_scale", "Pitch Bend Scale", -200, 200, 100, Scale::Linear, "%", kMidi),
    cho (ChanRoute, "channel_route", "Channel Route", kChanOut, 0, kMidi),
    tog (XfOn, "xf_on", "CC Transform", false, kMidi),
    cc  (XfIn, "xf_in", "Transform CC In", 1),
    cc  (XfOut, "xf_out", "Transform CC Out", 11),
    cc  (XfMin, "xf_min", "Transform Min", 0),
    cc  (XfMax, "xf_max", "Transform Max", 127),
};

constexpr bool tableIsOrdered()
{
    for (int i = 0; i < NumParams; ++i)
        if (kDefs[i].index != i)
            return false;
    return true;
}
static_assert (std::size (kDefs) == NumParams);
static_assert (tableIsOrdered(), "ParameterDefs table must follow the order of enum P");
static_assert (Lfo2Rate - Lfo1Rate == kLfoStride && Env2Attack - Env1Attack == kEnvStride);
} // namespace

const ParamDef& paramDef (int index) noexcept { return kDefs[std::clamp (index, 0, int (NumParams) - 1)]; }

int findParam (std::string_view id) noexcept
{
    for (const auto& d : kDefs)
        if (id == d.id)
            return d.index;
    return -1;
}

double divisionBeats (int index) noexcept { return kDivBeats[std::clamp (index, 0, kNumDivisions - 1)]; }

float ParamDef::toNorm (float v) const noexcept
{
    v = std::clamp (v, min, max);
    switch (scale)
    {
        case Scale::Log:     return float (std::log (double (v) / min) / std::log (double (max) / min));
        case Scale::Cubic:   return float (std::cbrt ((double (v) - min) / (double (max) - min)));
        case Scale::Toggle:  return v >= 0.5f ? 1.0f : 0.0f;
        case Scale::Choice:
        case Scale::Integer: v = std::round (v); [[fallthrough]];
        case Scale::Linear:  break;
    }
    return (v - min) / (max - min);
}

float ParamDef::fromNorm (float n) const noexcept
{
    n = std::isfinite (n) ? std::clamp (n, 0.0f, 1.0f) : 0.0f;
    switch (scale)
    {
        case Scale::Log:     return std::clamp (float (min * std::pow (double (max) / min, double (n))), min, max);
        case Scale::Cubic:   return min + (max - min) * n * n * n;
        case Scale::Toggle:  return n >= 0.5f ? 1.0f : 0.0f;
        case Scale::Choice:
        case Scale::Integer: return std::round (min + (max - min) * n);
        case Scale::Linear:  break;
    }
    return min + (max - min) * n;
}
} // namespace lp
