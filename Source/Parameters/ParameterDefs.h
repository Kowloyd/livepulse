#pragma once
#include <array>
#include <cstdint>
#include <string_view>

/*  Single source of truth for every parameter of both plugins.
    IDs are part of the saved-state contract: never rename or reuse one. */
namespace lp
{
enum class Scale : std::uint8_t { Linear, Log, Cubic, Toggle, Choice, Integer };
enum Target : std::uint8_t { kAudio = 1, kMidi = 2, kBoth = 3 };

inline constexpr int kNumMatrixSlots = 8;
inline constexpr int kNumCustomSteps = 8;
inline constexpr int kLfoStride = 8, kEnvStride = 7, kMatrixStride = 5;

enum P : int
{
    Bypass,
    Rate, Depth, RateStart, RateEnd, DepthStart, DepthEnd, Attack, Decay, Release, Curve, Phase, Shape,
    Sync, Division, Smoothing, RateBoost, EndMode, RateEnvMode, RateModMode, PhaseReset, VelSens,
    TrigMode, VoiceMode, NoteTrig, NoteOffRelease,
    Custom1, CustomLast = Custom1 + kNumCustomSteps - 1,

    Width, Pan, Balance, StereoDepth, StereoPhase, Mono, MidGain, SideGain, MonoGuard,

    Lfo1Rate, Lfo1Depth, Lfo1Phase, Lfo1Wave, Lfo1Offset, Lfo1Sync, Lfo1Div, Lfo1Retrig,
    Lfo2Rate, Lfo2Depth, Lfo2Phase, Lfo2Wave, Lfo2Offset, Lfo2Sync, Lfo2Div, Lfo2Retrig,

    Env1Attack, Env1Decay, Env1Sustain, Env1Release, Env1Curve, Env1Retrig, Env1Trig,
    Env2Attack, Env2Decay, Env2Sustain, Env2Release, Env2Curve, Env2Retrig, Env2Trig,

    FolSens, FolAttack, FolRelease, FolThresh, FolGain, FolCurve,
    DetThresh, DetSens, DetInterval, DetAttack, DetHyst, DetRetrig,
    RandRate,

    Mtx1Src, Mtx1Dst, Mtx1Amt, Mtx1Pol, Mtx1CC,
    MtxLast = Mtx1Src + kNumMatrixSlots * kMatrixStride - 1,

    LowCutOn, LowCutFreq, LowCutSlope, HighCutOn, HighCutFreq, HighCutSlope,
    FiltMode, FiltFreq, FiltRes, InputGain, OutputGain, Mix,

    MidiRun, CcNum, CcChan, CcMin, CcMax, CcPolarity, CcRate, NeutralOn, Neutral, PolyOut,
    PanCcOn, PanCcNum, FreqCcOn, FreqCcNum, ResCcOn, ResCcNum, LevelCcOn, LevelCcNum,
    VelScale, VelOffset, NoteFiltOn, NoteLo, NoteHi, BendScale, ChanRoute,
    XfOn, XfIn, XfOut, XfMin, XfMax,

    NumParams
};

struct ParamDef
{
    int index = 0;
    const char* id = "";
    const char* name = "";
    float min = 0.0f, max = 1.0f, def = 0.0f;
    Scale scale = Scale::Linear;
    const char* unit = "";
    const char* const* choices = nullptr;
    int numChoices = 0;
    std::uint8_t targets = kBoth;
    const char* tip = "";

    float toNorm (float value) const noexcept;
    float fromNorm (float norm) const noexcept;
    bool isContinuous() const noexcept { return scale == Scale::Linear || scale == Scale::Log || scale == Scale::Cubic; }
};

const ParamDef& paramDef (int index) noexcept;
/** Returns -1 when the ID is unknown. */
int findParam (std::string_view id) noexcept;

// Choice indices --------------------------------------------------------------
namespace Wave    { enum { Sine, Triangle, Square, SoftSquare, SawUp, SawDown, Random, SampleHold, Custom, Count }; }
namespace End     { enum { Stop, Maintain, Repeat }; }
namespace Combine { enum { Additive, Multiplicative, Override }; }
namespace Trig    { enum { Input, Free, MidiNote }; }
namespace Voice   { enum { Mono, Poly, Legato, Global }; }
namespace NoteTr  { enum { Every, First }; }
namespace EnvTrig { enum { Note, Audio, Both }; }
namespace FMode   { enum { Off, LowPass, HighPass, BandPass }; }
namespace CcPol   { enum { DownFromMax, UpFromMin, Centre }; }
namespace PolyO   { enum { PolyPressure, ChannelCC }; }
namespace Src     { enum { None, Lfo1, Lfo2, Env1, Env2, Follower, Velocity, NoteNumber, MidiCC, Random, Count }; }
namespace Dst     { enum { None, PulseRate, PulseDepth, Width, Pan, FilterFreq, FilterRes, Output,
                           Lfo1Rate, Lfo2Rate, Lfo1Depth, Lfo2Depth, Count }; }

inline constexpr int kNumDivisions = 17;
/** Length of a musical division in quarter notes. */
double divisionBeats (int index) noexcept;
} // namespace lp
