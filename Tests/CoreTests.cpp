// Tests of the framework-independent core. Numbers in the names refer to section 15 of the specification.
#include <chrono>
#include <cstdlib>
#include <map>
#include <memory>
#include <new>
#include <random>

#include "../Source/AudioFX/AudioFxDsp.h"
#include "../Source/MidiFX/MidiFxDsp.h"
#include "TestFramework.h"

using namespace lp;

// Counts heap allocations while armed, to prove that the audio callbacks never allocate.
static bool countAllocations = false;
static int allocations = 0;
void* operator new (std::size_t n)
{
    if (countAllocations) ++allocations;
    if (void* p = std::malloc (n)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
void set (ControlEngine& c, int p, float v) { c.setHostNorm (p, paramDef (p).toNorm (v)); }

struct Event { int time; std::vector<std::uint8_t> data; };

struct AudioRig
{
    AudioFxDsp dsp;
    double sr;
    std::vector<float> l, r;
    Transport transport;
    explicit AudioRig (double sampleRate = 48000.0) : sr (sampleRate) { dsp.prepare (sr); }
    ControlEngine& c() { return dsp.control(); }

    void run (std::vector<float> inL, std::vector<float> inR, int block = 256, const std::vector<Event>& ev = {})
    {
        l = std::move (inL);
        r = std::move (inR);
        const int n = int (l.size());
        size_t e = 0;
        for (int pos = 0; pos < n; pos += block)
        {
            const int len = std::min (block, n - pos);
            dsp.beginBlock (transport);
            int done = 0;
            const float* in[2] { l.data() + pos, r.data() + pos };
            float* out[2] { l.data() + pos, r.data() + pos };
            for (; e < ev.size() && ev[e].time < pos + len; ++e)
            {
                dsp.render (in, 2, out, 2, done, ev[e].time - pos - done);
                done = ev[e].time - pos;
                dsp.handleMidi (ev[e].data.data(), int (ev[e].data.size()));
            }
            dsp.render (in, 2, out, 2, done, len - done);
        }
    }
};

struct Recorder : MidiSink
{
    struct Msg { int time, a, b, c; };
    std::vector<Msg> msgs;
    int base = 0, lastTime = 0;
    bool ordered = true;
    void emit (int offset, const std::uint8_t* d, int size) noexcept override
    {
        const int t = base + offset;
        ordered = ordered && t >= lastTime;
        lastTime = t;
        msgs.push_back ({ t, d[0], size > 1 ? d[1] : 0, size > 2 ? d[2] : 0 });
    }
    int count (int status, int d1 = -1) const
    {
        int n = 0;
        for (auto& m : msgs) n += (m.a & 0xF0) == status && (d1 < 0 || m.b == d1) ? 1 : 0;
        return n;
    }
};

struct MidiRig
{
    MidiFxDsp dsp;
    Recorder rec;
    Transport transport;
    int now = 0;
    MidiRig() { dsp.prepare (48000.0); }
    ControlEngine& c() { return dsp.control(); }
    void run (int samples, const std::vector<Event>& ev = {}, int block = 256)
    {
        const int end = now + samples;
        size_t e = 0;
        while (now < end)
        {
            const int len = std::min (block, end - now);
            rec.base = now;
            dsp.beginBlock (transport);
            for (; e < ev.size() && ev[e].time < now + len; ++e)
            {
                dsp.advanceTo (ev[e].time - now, rec);
                dsp.handleEvent (ev[e].time - now, ev[e].data.data(), int (ev[e].data.size()), rec);
            }
            dsp.advanceTo (len, rec);
            now += len;
        }
    }
};

std::vector<float> constant (int n, float v = 0.5f) { return std::vector<float> (size_t (n), v); }
std::vector<float> sine (int n, double hz, double sr, double amp = 0.5)
{
    std::vector<float> v (static_cast<size_t> (n));
    for (int i = 0; i < n; ++i) v[size_t (i)] = float (amp * std::sin (kTwoPi * hz * i / sr));
    return v;
}
double rms (const std::vector<float>& v, int from, int to)
{
    double s = 0.0;
    for (int i = from; i < to; ++i) s += double (v[size_t (i)]) * v[size_t (i)];
    return std::sqrt (s / (to - from));
}
std::vector<std::uint8_t> on (int ch, int n, int v = 100) { return { std::uint8_t (0x90 | (ch - 1)), std::uint8_t (n), std::uint8_t (v) }; }
std::vector<std::uint8_t> off (int ch, int n) { return { std::uint8_t (0x80 | (ch - 1)), std::uint8_t (n), 0 }; }
std::vector<std::uint8_t> cc (int ch, int n, int v) { return { std::uint8_t (0xB0 | (ch - 1)), std::uint8_t (n), std::uint8_t (v) }; }
PulseSettings liveNow()
{
    PulseSettings s;
    s.env = { 35.0, 3.1, 0.85, 0.0, 0.0, 1.3, 0.3, 0.6, End::Stop };
    s.rate.base = 3.1;
    return s;
}
/** Largest second difference: steps in a slowly moving signal stand out clearly. */
double roughness (const std::vector<float>& v, int from, int to)
{
    double m = 0.0;
    for (int i = from + 2; i < to; ++i)
        m = std::max (m, std::abs (double (v[size_t (i)]) - 2.0 * v[size_t (i - 1)] + v[size_t (i - 2)]));
    return m;
}
} // namespace

TEST ("Parameter table: value <-> normalised round trip, unique IDs")
{
    for (int i = 0; i < NumParams; ++i)
    {
        const auto& d = paramDef (i);
        CHECK (findParam (d.id) == i);
        CHECK (d.def >= d.min && d.def <= d.max);
        for (float n : { 0.0f, 0.25f, 0.5f, 1.0f })
        {
            const float v = d.fromNorm (n);
            CHECK_NEAR (d.fromNorm (d.toNorm (v)), v, 1.0e-4 * (d.max - d.min));
        }
    }
}

TEST ("01 Pulse rate accuracy, 0.05 to 200 Hz, all sample rates")
{
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
        for (double hz : { 0.5, 3.1, 35.0, 100.0 })
        {
            PulseEngine e;
            e.prepare (sr);
            e.setIdleDepth (1.0);
            auto s = liveNow();
            s.rate.base = hz;
            const double seconds = std::max (2.0, 6.0 / hz);
            double prev = 1.0, first = -1.0, last = 0.0;
            int crossings = 0;
            for (int i = 0; i < int (seconds * sr); ++i)
            {
                const double g = e.next (s).gainL;
                if (prev < 0.5 && g >= 0.5)
                {
                    last = i - (g - 0.5) / (g - prev);
                    if (first < 0.0) first = last; else ++crossings;
                }
                prev = g;
            }
            CHECK_NEAR (crossings * sr / (last - first), hz, hz * 1.0e-3);
        }
    DynamicRateController r;
    r.base = 100.0;
    CHECK_NEAR (r.compute (false, 1, 1, 0), 100.0, 1.0e-9);
    r.extend = 100.0;
    CHECK_NEAR (r.compute (false, 1, 1, 0), 200.0, 1.0e-9);
    r.base = 0.05; r.extend = 0.0;
    CHECK_NEAR (r.compute (false, 1, 1, 0), 0.05, 1.0e-9);
}

TEST ("02 Pulse depth accuracy")
{
    for (double depth : { 0.0, 0.25, 0.6, 1.0 })
    {
        PulseEngine e;
        e.prepare (48000.0);
        e.setIdleDepth (1.0);
        auto s = liveNow();
        s.rate.base = 5.0;
        s.depth = depth;
        double lo = 2.0, hi = 0.0;
        for (int i = 0; i < 48000; ++i) { const double g = e.next (s).gainL; lo = std::min (lo, g); hi = std::max (hi, g); }
        CHECK_NEAR (hi - lo, depth, 0.005);
    }
}

TEST ("03 Rate envelope transitions: continuous, all combination modes return to BASE RATE")
{
    for (int mode : { Combine::Additive, Combine::Multiplicative, Combine::Override })
    {
        PulseEngine e;
        e.prepare (48000.0);
        auto s = liveNow();
        s.rate.envelopeMode = mode;
        s.rate.base = 6.0; // differs from RATE END on purpose
        e.trigger (s, 1.0);
        double prev = e.next (s).rate, worst = 0.0;
        for (int i = 0; i < 48000 * 2; ++i)
        {
            const double r = e.next (s).rate;
            worst = std::max (worst, std::abs (r - prev));
            prev = r;
        }
        CHECK (worst < 0.05);
        CHECK_NEAR (prev, 6.0, 1.0e-6);
    }
}

TEST ("04 Dynamic deceleration: 35 Hz -> 3.1 Hz in 1.3 s, strictly falling")
{
    PulseEngine e;
    e.prepare (48000.0);
    const auto s = liveNow();
    e.trigger (s, 1.0);
    CHECK_NEAR (e.next (s).rate, 35.0, 0.01);
    double prev = 36.0;
    bool falling = true;
    for (int i = 1; i < int (1.3 * 48000); ++i) { const double r = e.next (s).rate; falling = falling && r <= prev + 1.0e-9; prev = r; }
    CHECK (falling);
    CHECK_NEAR (prev, 3.1, 0.01);
}

TEST ("05 Dynamic depth reduction, and Stop / Maintain / Repeat")
{
    auto s = liveNow();
    PulseEngine e;
    e.prepare (48000.0);
    e.trigger (s, 1.0);
    CHECK_NEAR (e.next (s).depth, 0.85, 1.0e-3);
    for (int i = 0; i < 48000 * 2; ++i) e.next (s);
    CHECK_NEAR (e.next (s).depth, 0.0, 1.0e-9);
    CHECK (! e.isActive());

    s.env.depthEnd = 0.4;
    s.env.endMode = End::Maintain;
    e.trigger (s, 1.0);
    for (int i = 0; i < 48000 * 5; ++i) e.next (s);
    CHECK_NEAR (e.next (s).depth, 0.4, 1.0e-6);
    e.release();
    for (int i = 0; i < 48000; ++i) e.next (s);
    CHECK (! e.isActive());

    s.env.endMode = End::Repeat;
    e.trigger (s, 1.0);
    int restarts = 0;
    double prev = 0.0;
    for (int i = 0; i < int (48000 * 5.3); ++i) { const double r = e.next (s).rate; if (r > prev + 10.0) ++restarts; prev = r; }
    CHECK (restarts == 5); // the first start plus four repeats
}

TEST ("REFERENCE: LIVE NOW amplitude curve against the analytic target")
{
    // Independent re-computation of the intended curve from the documented numbers.
    AudioRig rig;
    rig.run (constant (48000 / 2, 0.0f), constant (48000 / 2, 0.0f));
    const int n = 48000 * 2;
    rig.run (constant (n), constant (n));
    int start = 0; // the detector needs a moment: align to the trigger
    while (start < n && rig.l[size_t (start)] > 0.4995f) ++start;
    CHECK (start < 48000 / 100 + 200);

    const double k = 1.0; // CURVE 60 %
    double best = 1.0e9;
    for (int shift = std::max (0, start - 480); shift <= start; ++shift)
    {
        double phase = 0.0, err = 0.0;
        const int len = int (1.3 * 48000);
        for (int i = 0; i < len; ++i)
        {
            const double p = (1.0 - std::exp (-k * i / double (len))) / (1.0 - std::exp (-k));
            const double hz = 35.0 * std::pow (3.1 / 35.0, p), depth = 0.85 * (1.0 - p);
            const double target = 0.5 * (1.0 - depth * (0.5 - 0.5 * std::cos (kTwoPi * phase)));
            const double d = rig.l[size_t (shift + i)] - target;
            err += d * d;
            phase += hz / 48000.0;
        }
        best = std::min (best, std::sqrt (err / len) / 0.5);
    }
    std::printf ("      RMS deviation from the reference curve: %.3f %% of full level\n", 100.0 * best);
    CHECK (best < 0.015);
}

TEST ("06 LFO waveforms: range, symmetry, landmarks")
{
    CustomShape c { 1, .6f, .25f, .05f, .7f, .35f, .1f, .4f };
    for (int w = 0; w < Wave::Count; ++w)
        for (int i = 0; i < 5000; ++i)
        {
            const double v = waveformValue (w, i / 100, (i % 100) / 100.0, c, 1);
            CHECK (v >= 0.0 && v <= 1.0);
        }
    CHECK_NEAR (waveformValue (Wave::Sine, 0, 0.25, c, 1), 0.5, 1e-9);
    CHECK_NEAR (waveformValue (Wave::Triangle, 0, 0.25, c, 1), 0.5, 1e-9);
    CHECK_NEAR (waveformValue (Wave::SawUp, 0, 0.75, c, 1), 0.75, 1e-9);
    CHECK_NEAR (waveformValue (Wave::SawDown, 0, 0.75, c, 1), 0.25, 1e-9);
    CHECK (waveformValue (Wave::Square, 0, 0.49, c, 1) == 1.0 && waveformValue (Wave::Square, 0, 0.51, c, 1) == 0.0);
    CHECK_NEAR (waveformValue (Wave::Custom, 0, 0.5, c, 1), 0.7, 1e-6);
    CHECK (waveformValue (Wave::SampleHold, 3, 0.1, c, 1) == waveformValue (Wave::SampleHold, 3, 0.9, c, 1));
    CHECK_NEAR (waveformValue (Wave::Random, 3, 0.999999, c, 1), waveformValue (Wave::Random, 4, 0.0, c, 1), 1e-4);

    LFO lfo;
    lfo.prepare (3000.0, 1);
    double lo = 9, hi = -9;
    for (int i = 0; i < 3000; ++i) { lfo.next (Wave::Sine, 2.0, 0.5, 0.0, 0.25, c); lo = std::min (lo, lfo.getBipolar()); hi = std::max (hi, lfo.getBipolar()); }
    CHECK_NEAR (lo, -0.25, 0.01);
    CHECK_NEAR (hi, 0.75, 0.01);
}

TEST ("07 MIDI Learn detection: 7-bit, 14-bit, cancel, own output refused")
{
    AudioRig rig;
    auto& c = rig.c();
    c.learn.start (Rate);
    rig.run (constant (256), constant (256), 256, { { 10, cc (3, 21, 64) } });
    int assigned = -1;
    for (int i = 0; i < 10 && assigned < 0; ++i) assigned = c.learn.pump();
    CHECK (assigned == Rate);
    auto m = c.mappings.findForParam (Rate);
    CHECK (m.cc == 21 && m.channel == 3 && m.type == CcType::Absolute7);

    c.learn.start (Depth);
    rig.run (constant (256), constant (256), 256, { { 10, cc (1, 5, 64) }, { 11, cc (1, 37, 3) } });
    CHECK (c.learn.pump() == Depth);
    m = c.mappings.findForParam (Depth);
    CHECK (m.cc == 5 && m.type == CcType::Absolute14);

    c.learn.start (Pan);
    c.learn.cancel();
    rig.run (constant (256), constant (256), 256, { { 10, cc (1, 40, 64) } });
    for (int i = 0; i < 10; ++i) CHECK (c.learn.pump() == -1);
    CHECK (! c.mappings.findForParam (Pan).isUsed());

    MidiRig midi; // generates CC 1 by default
    midi.c().learn.start (Rate);
    midi.run (512, { { 10, cc (1, 1, 64) } });
    for (int i = 0; i < 10; ++i) CHECK (midi.c().learn.pump() == -1);
    CHECK (midi.c().learn.getConflictingCc() == 1);
}

TEST ("08 MIDI CC mapping: range, invert, curve, channel, pickup, relative, 14-bit, modes")
{
    AudioRig rig;
    auto& c = rig.c();
    const auto send = [&] (std::vector<Event> ev) { rig.run (constant (64), constant (64), 64, ev); };

    MidiMapping m;
    m.param = Rate; m.cc = 20; m.channel = 2;
    m.min = paramDef (Rate).toNorm (1.0f); m.max = paramDef (Rate).toNorm (50.0f);
    c.mappings.assign (m);
    send ({ { 0, cc (1, 20, 127) } });
    CHECK_NEAR (c.value (Rate), 3.1, 1e-3); // other channel
    send ({ { 0, cc (2, 20, 127) } });
    CHECK_NEAR (c.value (Rate), 50.0, 0.01);
    send ({ { 0, cc (2, 20, 0) } });
    CHECK_NEAR (c.value (Rate), 1.0, 0.01);
    m.invert = true;
    c.mappings.assign (m);
    send ({ { 0, cc (2, 20, 0) } });
    CHECK_NEAR (c.value (Rate), 50.0, 0.01);

    m = {}; m.param = Mix; m.cc = 21; m.pickup = true; // MIX is at 100 %
    c.mappings.assign (m);
    send ({ { 0, cc (1, 21, 10) }, { 1, cc (1, 21, 60) } });
    CHECK_NEAR (c.value (Mix), 100.0, 0.01);
    send ({ { 0, cc (1, 21, 127) }, { 1, cc (1, 21, 100) } });
    CHECK_NEAR (c.value (Mix), 100.0 * 100 / 127, 0.01);

    m = {}; m.param = Width; m.cc = 22; m.type = CcType::RelativeTwos;
    c.mappings.assign (m);
    send ({ { 0, cc (1, 22, 2) } });
    CHECK_NEAR (c.value (Width), 102.0, 0.01);
    send ({ { 0, cc (1, 22, 127) } });
    CHECK_NEAR (c.value (Width), 101.0, 0.01);
    CHECK (decodeRelative (CcType::RelativeOffset, 60) == -4 && decodeRelative (CcType::RelativeSign, 65) == -1);

    m = {}; m.param = Pan; m.cc = 10; m.type = CcType::Absolute14;
    c.mappings.assign (m);
    send ({ { 0, cc (1, 10, 100) }, { 1, cc (1, 42, 77) } });
    CHECK_NEAR (c.value (Pan), -100.0 + 200.0 * (100 * 128 + 77) / 16383.0, 0.01);

    m = {}; m.param = FiltFreq; m.cc = 23; m.mode = MapMode::Multiply;
    c.mappings.assign (m);
    send ({ { 0, cc (1, 23, 127) } });
    CHECK_NEAR (c.value (FiltFreq), 8000.0, 1.0);
    c.mappings.clearParam (FiltFreq);
    send ({});
    CHECK_NEAR (c.value (FiltFreq), 2000.0, 0.5);

    MidiMapping curve;
    curve.curve = 1.0f;
    CHECK (curve.shape (0.25f) > 0.6f);
    CHECK_NEAR (curve.shape (1.0f), 1.0, 1e-6);
}

TEST ("08b RATE knob stays responsive while the rate envelope runs")
{
    AudioRig rig;
    auto& c = rig.c();
    MidiMapping m;
    m.param = Rate; m.cc = 20;
    c.mappings.assign (m);
    c.requestManualTrigger();
    rig.run (constant (4800), constant (4800));
    const float before = c.telemetry.rate.load();
    rig.run (constant (4800), constant (4800), 256, { { 0, cc (1, 20, 90) } });
    CHECK (c.telemetry.rate.load() > before * 1.5f);
}

TEST ("09 MIDI output generation: CC number, range, rate limit, neutral value, ordering")
{
    MidiRig rig;
    auto& c = rig.c();
    set (c, TrigMode, Trig::Free);
    set (c, Rate, 5.0f);
    set (c, CcNum, 74);
    set (c, CcMin, 20);
    set (c, CcMax, 100);
    set (c, CcRate, 100.0f);
    rig.run (48000);
    int lo = 999, hi = -1, prevTime = -100000, minGap = 1 << 30;
    for (auto& e : rig.rec.msgs)
    {
        CHECK (e.a == 0xB0 && e.b == 74);
        lo = std::min (lo, e.c);
        hi = std::max (hi, e.c);
        minGap = std::min (minGap, e.time - prevTime);
        prevTime = e.time;
    }
    CHECK (lo <= 22 && lo >= 20 && hi >= 98 && hi <= 100);
    CHECK (rig.rec.msgs.size() <= 101 && rig.rec.msgs.size() > 80);
    CHECK (minGap >= 480);
    CHECK (rig.rec.ordered);

    set (c, MidiRun, 0.0f);
    rig.rec.msgs.clear();
    rig.run (4800);
    CHECK (rig.rec.msgs.size() == 1 && rig.rec.msgs[0].c == 0); // exactly one neutral message

    set (c, MidiRun, 1.0f);
    rig.run (4800);
    rig.rec.msgs.clear();
    set (c, CcNum, 11); // changing the destination leaves the old one at neutral
    rig.run (4800);
    CHECK (rig.rec.msgs.front().b == 74 && rig.rec.msgs.front().c == 0);
}

TEST ("09b Secondary lanes, CC transform, bend scaling, no feedback of own CC")
{
    MidiRig rig;
    auto& c = rig.c();
    set (c, MidiRun, 0.0f);
    set (c, FreqCcOn, 1.0f);
    set (c, Mtx1Src, Src::Lfo1);
    set (c, Mtx1Dst, Dst::FilterFreq);
    set (c, Mtx1Amt, 50.0f);
    set (c, XfOn, 1.0f);
    set (c, XfMin, 127.0f);
    set (c, XfMax, 0.0f);
    set (c, BendScale, -100.0f);
    rig.run (48000, { { 100, cc (1, 1, 127) }, { 200, cc (1, 74, 5) }, { 300, { 0xE0, 0, 96 } }, { 400, { 0xF8 } }, { 500, { 0xC0, 9 } } });
    CHECK (rig.rec.count (0xB0, 74) > 20);
    CHECK (rig.rec.count (0xB0, 11) == 1 && rig.rec.count (0xB0, 1) == 0);
    for (auto& e : rig.rec.msgs)
    {
        if ((e.a & 0xF0) == 0xE0) CHECK (((e.c << 7) | e.b) == 8192 - 4096);
        if (e.b == 11) CHECK (e.c == 0);
        if (e.time == 200) CHECK (e.b != 74 || e.c != 5);
    }
    CHECK (rig.rec.count (0xC0) == 1 && rig.rec.count (0xF0) == 1);
}

TEST ("10 + 18 Note On/Off preservation, no stuck notes under random parameter changes")
{
    MidiRig rig;
    auto& c = rig.c();
    std::mt19937 rng (42);
    std::map<int, int> held; // input side
    std::vector<int> down;
    for (int step = 0; step < 4000; ++step)
    {
        const int ch = 1 + int (rng() % 4), n = 36 + int (rng() % 48);
        std::vector<Event> ev;
        if (rng() % 2 && down.size() < 30) { ev.push_back ({ rig.now, on (ch, n, 1 + int (rng() % 127)) }); down.push_back (ch * 128 + n); }
        else if (! down.empty())
        {
            const size_t i = rng() % down.size();
            ev.push_back ({ rig.now, off (down[i] / 128, down[i] % 128) });
            down.erase (down.begin() + long (i));
        }
        switch (rng() % 9)
        {
            case 0: set (c, ChanRoute, float (rng() % 17)); break;
            case 1: set (c, NoteFiltOn, float (rng() % 2)); break;
            case 2: set (c, NoteLo, float (rng() % 70)); break;
            case 3: set (c, Bypass, float (rng() % 2)); break;
            case 4: set (c, VoiceMode, float (rng() % 4)); break;
            case 5: set (c, PolyOut, float (rng() % 2)); break;
            case 6: if (rng() % 20 == 0) rig.dsp.reset(); break;
            default: break;
        }
        rig.run (97, ev);
    }
    std::vector<Event> ev;
    for (int d : down) ev.push_back ({ rig.now, off (d / 128, d % 128) });
    rig.run (4800, ev);
    std::map<int, int> sounding;
    for (auto& e : rig.rec.msgs)
    {
        const int key = (e.a & 15) * 128 + e.b;
        if ((e.a & 0xF0) == 0x90) { CHECK (e.c > 0); sounding[key] = 1; }
        if ((e.a & 0xF0) == 0x80) sounding[key] = 0;
    }
    int stuck = 0;
    for (auto& [k, v] : sounding) stuck += v;
    CHECK (stuck == 0);
    CHECK (rig.rec.ordered);
}

TEST ("10b Velocity transform and plain pass-through")
{
    MidiRig rig;
    set (rig.c(), MidiRun, 0.0f);
    set (rig.c(), VelScale, 50.0f);
    set (rig.c(), VelOffset, 10.0f);
    rig.run (1000, { { 5, on (7, 60, 100) }, { 500, off (7, 60) } });
    CHECK (rig.rec.msgs.size() == 2);
    CHECK (rig.rec.msgs[0].time == 5 && rig.rec.msgs[0].a == 0x96 && rig.rec.msgs[0].c == 60);
    CHECK (rig.rec.msgs[1].time == 500 && rig.rec.msgs[1].a == 0x86);
}

TEST ("11 Polyphonic handling: independent pulses, correct note and channel, bounded traffic")
{
    MidiRig rig;
    auto& c = rig.c();
    set (c, VoiceMode, Voice::Poly);
    rig.run (48000 * 2, { { 0, on (1, 60) }, { 12000, on (2, 67) }, { 30000, off (1, 60) }, { 90000, off (2, 67) } });
    CHECK (rig.rec.count (0xA0, 60) > 20 && rig.rec.count (0xA0, 67) > 20);
    int firstOf67 = -1, lastOf60 = 0, wrong = 0;
    for (auto& e : rig.rec.msgs)
    {
        if ((e.a & 0xF0) != 0xA0) continue;
        if (e.b == 67 && firstOf67 < 0) firstOf67 = e.time;
        if (e.b == 60) lastOf60 = e.time;
        wrong += (e.b == 60 && e.a != 0xA0) || (e.b == 67 && e.a != 0xA1) ? 1 : 0;
    }
    CHECK (wrong == 0);
    CHECK (firstOf67 >= 12000 && firstOf67 < 12400);
    CHECK (lastOf60 < 30000 + int (0.35 * 48000)); // released with its own note
    CHECK (rig.rec.count (0xA0) <= 520);
    CHECK (rig.rec.count (0xB0) == 0);

    MidiRig many; // more notes than voices
    set (many.c(), VoiceMode, Voice::Poly);
    std::vector<Event> ev;
    for (int i = 0; i < 40; ++i) ev.push_back ({ i * 10, on (1, 30 + i) });
    many.run (48000, ev);
    CHECK (many.rec.count (0x90) == 40);
    CHECK (many.rec.count (0xA0) <= 280);

    set (many.c(), PolyOut, PolyO::ChannelCC);
    many.rec.msgs.clear();
    many.run (48000, { { many.now, on (3, 100) }, { many.now, on (4, 101) } });
    int ch3 = 0, ch4 = 0;
    for (auto& e : many.rec.msgs) { ch3 += e.a == 0xB2; ch4 += e.a == 0xB3; }
    CHECK (ch3 > 20 && ch4 > 20);
}

TEST ("11b Voice modes: Legato, First Note, Mono, velocity sensitivity")
{
    const auto triggers = [] (int voice, int noteTrig)
    {
        MidiRig rig;
        set (rig.c(), VoiceMode, float (voice));
        set (rig.c(), NoteTrig, float (noteTrig));
        rig.run (40000, { { 0, on (1, 60) }, { 5000, on (1, 62) }, { 9000, off (1, 60) }, { 9100, off (1, 62) }, { 20000, on (1, 64) }, { 30000, off (1, 64) } });
        return int (rig.c().telemetry.triggerCount.load());
    };
    CHECK (triggers (Voice::Global, NoteTr::Every) == 3);
    CHECK (triggers (Voice::Mono, NoteTr::Every) == 3);
    CHECK (triggers (Voice::Global, NoteTr::First) == 2);
    CHECK (triggers (Voice::Legato, NoteTr::Every) == 2);

    MidiRig rig;
    set (rig.c(), VelSens, 100.0f);
    rig.run (600, { { 0, on (1, 60, 32) } });
    CHECK_NEAR (rig.c().telemetry.depth.load(), 0.85 * 32 / 127, 0.02);
}

TEST ("12 Stereo width accuracy, pan and balance")
{
    const auto measure = [] (float width, float pan, float balance)
    {
        AudioRig rig;
        set (rig.c(), Depth, 0.0f);
        set (rig.c(), Width, width);
        set (rig.c(), Pan, pan);
        set (rig.c(), Balance, balance);
        set (rig.c(), MonoGuard, 0.0f);
        const int n = 24000;
        rig.run (sine (n, 500, 48000), sine (n, 800, 48000));
        std::vector<float> m (static_cast<size_t> (n)), s (static_cast<size_t> (n));
        for (size_t i = 0; i < m.size(); ++i) { m[i] = 0.5f * (rig.l[i] + rig.r[i]); s[i] = 0.5f * (rig.l[i] - rig.r[i]); }
        return std::array<double, 4> { rms (m, 12000, n), rms (s, 12000, n), rms (rig.l, 12000, n), rms (rig.r, 12000, n) };
    };
    const double full = 0.5 / std::numbers::sqrt2;
    for (float w : { 0.0f, 50.0f, 100.0f, 150.0f, 200.0f })
    {
        const auto v = measure (w, 0, 0);
        CHECK_NEAR (v[1] / v[0], w / 100.0, 0.01);
        CHECK (std::hypot (v[2], v[3]) <= std::hypot (full, full) * 1.01); // widening never adds level
    }
    auto v = measure (100, 0, 50);
    CHECK_NEAR (v[2], full * 0.5, 0.003);
    CHECK_NEAR (v[3], full, 0.003);
    v = measure (100, 100, 0);
    CHECK_NEAR (v[2], 0.0, 1e-4);
    CHECK_NEAR (v[3], std::hypot (full, full), 0.005); // the left channel has moved right, nothing is lost
}

TEST ("13 Mono compatibility: mono switch, Mono Guard, correlation meter")
{
    AudioRig rig;
    set (rig.c(), Depth, 0.0f);
    set (rig.c(), Mono, 1.0f);
    rig.run (sine (9600, 500, 48000), sine (9600, 800, 48000));
    double diff = 0.0;
    for (size_t i = 0; i < rig.l.size(); ++i) diff = std::max (diff, std::abs (double (rig.l[i]) - rig.r[i]));
    CHECK (diff < 1e-6);

    const auto sideOverMid = [] (float guard)
    {
        AudioRig g;
        set (g.c(), Depth, 0.0f);
        set (g.c(), Width, 200.0f);
        set (g.c(), MonoGuard, guard);
        g.run (sine (48000, 500, 48000), sine (48000, 800, 48000));
        return std::pair { double (g.c().telemetry.appliedWidth.load()), double (g.c().telemetry.correlation.load()) };
    };
    CHECK_NEAR (sideOverMid (0.0f).first, 2.0, 1e-6);
    CHECK_NEAR (sideOverMid (1.0f).first, 1.0, 0.05);
    CHECK (sideOverMid (0.0f).second < -0.4 && sideOverMid (1.0f).second > -0.1);
}

TEST ("14 Filter response: slopes, corner frequency, resonance, band-pass, 5 octaves at 44.1 and 192 kHz")
{
    const auto gainAt = [] (double sr, double hz, const std::function<void (ControlEngine&)>& setup)
    {
        AudioRig rig (sr);
        set (rig.c(), Depth, 0.0f);
        setup (rig.c());
        const int n = int (sr * 0.5);
        rig.run (sine (n, hz, sr, 0.25), sine (n, hz, sr, 0.25));
        return gainToDb (rms (rig.l, n / 2, n) / (0.25 / std::numbers::sqrt2), -200);
    };
    for (double sr : { 44100.0, 192000.0 })
        for (int slope = 0; slope < 4; ++slope)
        {
            const auto low = [slope] (ControlEngine& c) { set (c, LowCutOn, 1); set (c, LowCutFreq, 1000); set (c, LowCutSlope, float (slope)); };
            const auto high = [slope] (ControlEngine& c) { set (c, HighCutOn, 1); set (c, HighCutFreq, 1000); set (c, HighCutSlope, float (slope)); };
            CHECK_NEAR (gainAt (sr, 1000, low), -3.01, 0.1);
            CHECK_NEAR (gainAt (sr, 1000, high), -3.01, 0.1);
            CHECK_NEAR (gainAt (sr, 125, low) - gainAt (sr, 250, low), -6.02 * (slope + 1), 0.4);
            CHECK_NEAR (gainAt (sr, 4000, low), 0.0, 0.4);
        }
    const auto filt = [] (int mode, float res) { return [=] (ControlEngine& c) { set (c, FiltMode, float (mode)); set (c, FiltFreq, 1000); set (c, FiltRes, res); }; };
    CHECK_NEAR (gainAt (48000, 1000, filt (FMode::LowPass, 0)), -3.01, 0.1);
    CHECK_NEAR (gainAt (48000, 1000, filt (FMode::LowPass, 100)), gainToDb (0.70710678 * 20), 0.2);
    CHECK_NEAR (gainAt (48000, 1000, filt (FMode::BandPass, 50)), 0.0, 0.1);
    CHECK (gainAt (48000, 100, filt (FMode::HighPass, 0)) < -35.0);
}

TEST ("16 Automation, MIDI and host agree: last movement wins, own echo ignored")
{
    AudioRig rig;
    auto& c = rig.c();
    MidiMapping m;
    m.param = Depth; m.cc = 30;
    c.mappings.assign (m);
    rig.run (constant (64), constant (64), 64, { { 0, cc (1, 30, 127) }, { 1, cc (1, 30, 64) } });
    float v = 0;
    CHECK (c.takeMidiEdit (Depth, v));
    CHECK_NEAR (v, 64 / 127.0, 1e-6);
    CHECK (! c.takeMidiEdit (Depth, v = 0));
    c.willPushToHost (Depth, 64 / 127.0f);
    rig.run (constant (64), constant (64), 64, { { 0, cc (1, 30, 32) } }); // the controller moves on ...
    c.setHostNorm (Depth, 64 / 127.0f);                                    // ... before the echo arrives
    CHECK_NEAR (c.value (Depth), 100 * 32 / 127.0, 0.01);
    c.setHostNorm (Depth, 0.9f); // real automation
    CHECK_NEAR (c.value (Depth), 90.0, 0.01);
}

TEST ("17 Sample-rate changes and buffer-size independence")
{
    const auto render = [] (double sr, int block)
    {
        AudioRig rig (sr);
        auto& c = rig.c();
        set (c, FiltMode, FMode::LowPass);
        set (c, Mtx1Src, Src::Lfo1); set (c, Mtx1Dst, Dst::FilterFreq); set (c, Mtx1Amt, 40);
        set (c, StereoDepth, 70);
        rig.run (sine (int (sr), 220, sr), sine (int (sr), 330, sr), block);
        return std::pair { rig.l, rig.r };
    };
    const auto a = render (48000, 512);
    for (int block : { 1, 7, 32, 64, 2048 })
    {
        const auto b = render (48000, block);
        double d = 0.0;
        for (size_t i = 0; i < a.first.size(); ++i) d = std::max ({ d, std::abs (double (a.first[i]) - b.first[i]), std::abs (double (a.second[i]) - b.second[i]) });
        CHECK (d == 0.0);
    }
    for (double sr : { 44100.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        const auto b = render (sr, 256);
        CHECK_NEAR (rms (b.first, 0, int (b.first.size())), rms (a.first, 0, int (a.first.size())), 0.004);
    }
}

TEST ("19 No clicks: every continuous parameter, all switches, triggers, bypass")
{
    // 50 Hz tone: its own second difference is about 2e-5, a hard 0.5 step would give 0.5.
    const auto worstAfterChange = [] (int param, float from, float to, const std::function<void (ControlEngine&)>& setup)
    {
        AudioRig rig;
        set (rig.c(), Depth, 0.0f);
        setup (rig.c());
        set (rig.c(), param, from);
        auto inL = sine (9600, 50, 48000), inR = sine (9600, 60, 48000);
        rig.run (inL, inR);
        set (rig.c(), param, to);
        rig.run (inL, inR); // the phase of both tones is continuous here
        return std::max (roughness (rig.l, 2, 9600), roughness (rig.r, 2, 9600));
    };
    const auto none = [] (ControlEngine&) {};
    const auto pulsing = [] (ControlEngine& c) { set (c, TrigMode, Trig::Free); set (c, Depth, 100); };
    const auto cuts = [] (ControlEngine& c) { set (c, LowCutOn, 1); set (c, HighCutOn, 1); set (c, FiltMode, 1); };
    struct Case { int p; float a, b; std::function<void (ControlEngine&)> s; };
    double worst = 0.0;
    const char* worstName = "";
    for (const auto& k : std::vector<Case> {
             { Depth, 0, 100, pulsing }, { Rate, 1, 100, pulsing }, { Phase, 0, 180, pulsing }, { Shape, 0, 2, pulsing }, { Shape, 2, 4, pulsing },
             { Shape, 7, 1, pulsing }, { TrigMode, 1, 0, pulsing }, { StereoDepth, 0, 100, pulsing }, { Smoothing, 0, 100, pulsing },
             { Width, 100, 0, none }, { Width, 0, 200, none }, { Pan, -100, 100, none }, { Balance, -100, 100, none }, { Mono, 0, 1, none },
             { MidGain, 0, -24, none }, { SideGain, 0, 12, none }, { OutputGain, 0, -24, none }, { InputGain, 0, 12, none }, { Mix, 100, 0, pulsing },
             { Bypass, 0, 1, pulsing }, { LowCutOn, 0, 1, none }, { LowCutSlope, 0, 3, cuts }, { HighCutSlope, 3, 0, cuts }, { LowCutFreq, 20, 2000, cuts },
             { FiltMode, 0, 1, none }, { FiltMode, 1, 2, cuts }, { FiltFreq, 100, 10000, cuts }, { FiltRes, 0, 100, cuts } })
    {
        const double r = worstAfterChange (k.p, k.a, k.b, k.s);
        if (r > worst) { worst = r; worstName = paramDef (k.p).name; }
        CHECK (r < 0.012);
        if (r >= 0.012) std::printf ("      %s: %.4f\n", paramDef (k.p).name, r);
    }
    AudioRig rig;
    rig.run (sine (9600, 50, 48000), sine (9600, 60, 48000));
    rig.c().requestManualTrigger();
    rig.run (sine (9600, 50, 48000), sine (9600, 60, 48000));
    CHECK (roughness (rig.l, 2, 9600) < 0.012);
    std::printf ("      roughest transition: %s, %.5f (a hard step would be about 0.5)\n", worstName, worst);
}

TEST ("Transient detector: one trigger per note, none from sustained bass, tremolo ripple or silence")
{
    const auto count = [] (std::vector<float> x) { AudioRig rig; rig.run (x, x); return int (rig.c().telemetry.triggerCount.load()); };
    CHECK (count (constant (96000, 0.0f)) == 0);
    for (double hz : { 27.5, 41.2, 55.0, 110.0, 440.0 })
        CHECK (count (sine (48000 * 4, hz, 48000)) == 1);

    std::vector<float> notes; // eight decaying notes, 250 ms apart, with a bass fundamental
    for (int n = 0; n < 8; ++n)
        for (int i = 0; i < 12000; ++i)
            notes.push_back (float (0.6 * std::exp (-i / 4000.0) * std::sin (kTwoPi * 65.4 * i / 48000.0)));
    CHECK (count (notes) == 8);
    for (size_t i = 0; i < notes.size(); ++i) // longer notes that ring into each other
        notes[i] = float (0.6 * std::exp (-double (i % 12000) / 12000.0) * std::sin (kTwoPi * 220.0 * double (i % 12000) / 48000.0));
    CHECK (count (notes) == 8);

    auto beating = sine (48000 * 4, 220, 48000, 0.3); // two detuned strings, 3 Hz beating
    const auto second = sine (48000 * 4, 223, 48000, 0.12);
    for (size_t i = 0; i < beating.size(); ++i) beating[i] += second[i];
    CHECK (count (beating) == 1);
}

TEST ("Modulation matrix: several sources to one destination, polarity, destinations")
{
    AudioRig rig;
    auto& c = rig.c();
    const auto slot = [&] (int i, int src, int dst, float amt, int pol)
    {
        const int o = i * kMatrixStride;
        set (c, Mtx1Src + o, float (src)); set (c, Mtx1Dst + o, float (dst)); set (c, Mtx1Amt + o, amt); set (c, Mtx1Pol + o, float (pol)); set (c, Mtx1CC + o, 16);
    };
    set (c, TrigMode, Trig::Free);
    slot (0, Src::Velocity, Dst::Pan, 50, 1);
    slot (1, Src::MidiCC, Dst::Pan, 50, 1);
    slot (2, Src::Velocity, Dst::Output, -25, 1);
    slot (3, Src::MidiCC, Dst::PulseRate, 100, 0);
    rig.run (constant (9600), constant (9600), 256, { { 0, on (1, 60, 127) }, { 1, cc (1, 16, 0) } });
    CHECK_NEAR (c.mod (Dst::Pan), 0.5, 1e-3);
    CHECK_NEAR (c.mod (Dst::Output), -0.25, 1e-3);
    CHECK_NEAR (c.mod (Dst::PulseRate), -1.0, 1e-3);
    rig.run (constant (9600), constant (9600), 256, { { 0, cc (1, 16, 127) } });
    CHECK_NEAR (c.mod (Dst::Pan), 1.0, 1e-3);
    CHECK_NEAR (c.telemetry.rate.load(), 3.1 * 16, 0.05);

    for (int d = 1; d < Dst::Count; ++d) // every destination has an effect that can be observed
    {
        const auto render = [d] (float amt)
        {
            AudioRig x;
            auto& e = x.c();
            set (e, TrigMode, Trig::Free); set (e, FiltMode, 1); set (e, FiltFreq, 400); set (e, Depth, 50);
            set (e, Mtx1Src, Src::Random); set (e, Mtx1Dst, float (d)); set (e, Mtx1Amt, amt); set (e, RandRate, 10);
            set (e, Mtx1Src + 5, Src::Lfo1); set (e, Mtx1Dst + 5, Dst::Output); set (e, Mtx1Amt + 5, 20);
            set (e, Mtx1Src + 10, Src::Lfo2); set (e, Mtx1Dst + 10, Dst::Output); set (e, Mtx1Amt + 10, 20);
            x.run (sine (24000, 300, 48000), sine (24000, 410, 48000));
            return x.l;
        };
        const auto a = render (0), b = render (60);
        double diff = 0.0;
        for (size_t i = 0; i < a.size(); ++i) diff = std::max (diff, std::abs (double (a[i]) - b[i]));
        CHECK (diff > 1e-3);
    }
}

TEST ("ADSR envelopes and follower")
{
    EnvelopeGenerator e;
    e.prepare (1000.0);
    EnvelopeGenerator::Settings s { 0.1, 0.1, 0.4, 0.2, 0.5, false };
    e.gateOn (s);
    for (int i = 0; i < 50; ++i) e.next (s);
    CHECK_NEAR (e.getLevel(), 0.5, 0.02);
    e.gateOn (s); // retrigger off: ignored
    for (int i = 0; i < 50; ++i) e.next (s);
    CHECK_NEAR (e.getLevel(), 1.0, 0.02);
    for (int i = 0; i < 300; ++i) e.next (s);
    CHECK_NEAR (e.getLevel(), 0.4, 0.001);
    e.gateOff();
    for (int i = 0; i < 210; ++i) e.next (s);
    CHECK_NEAR (e.getLevel(), 0.0, 1e-9);

    AudioRig loud, quiet;
    loud.run (constant (24000, 0.8f), constant (24000, 0.8f));
    quiet.run (constant (24000, 0.01f), constant (24000, 0.01f));
    CHECK (loud.c().telemetry.follower.load() > 0.9f && quiet.c().telemetry.follower.load() < 0.45f);
}

TEST ("Tempo sync: rate, phase lock to the bar, MIDI clock fallback")
{
    AudioRig rig;
    auto& c = rig.c();
    set (c, TrigMode, Trig::Free); set (c, Sync, 1); set (c, Division, 7); // 1/4
    rig.transport = { 90.0, 0.0, true, false, false };
    rig.run (constant (9600), constant (9600));
    CHECK_NEAR (c.telemetry.rate.load(), 1.5, 1e-3);

    AudioRig locked;
    set (locked.c(), TrigMode, Trig::Free); set (locked.c(), Sync, 1); set (locked.c(), Division, 7);
    locked.transport = { 120.0, 0.0, true, true, true };
    const int block = 480; // = 0.02 quarter notes at 120 bpm
    std::vector<float> out;
    for (int b = 0; b < 400; ++b)
    {
        locked.transport.ppq = 0.02 * b + 0.25;
        locked.run (constant (block, 1.0f), constant (block, 1.0f));
        out.insert (out.end(), locked.l.begin(), locked.l.end());
    }
    const size_t beat = size_t ((8.0 - 0.25) * 24000); // sample of quarter note 8: the loudest point
    CHECK (out[beat] > 0.99f && out[beat - 12000] < 0.01f);

    MidiRig midi;
    set (midi.c(), TrigMode, Trig::Free); set (midi.c(), Sync, 1); set (midi.c(), Division, 7);
    std::vector<Event> clock;
    for (int i = 0; i < 96; ++i) clock.push_back ({ i * 800, { 0xF8 } }); // 150 bpm
    midi.run (96 * 800, clock);
    CHECK_NEAR (midi.c().telemetry.rate.load(), 2.5, 0.02);
}

TEST ("Robustness: NaN, infinity, huge levels, silence, DC, mono buses")
{
    AudioRig rig;
    set (rig.c(), FiltMode, 1); set (rig.c(), FiltRes, 100); set (rig.c(), LowCutOn, 1);
    auto x = sine (4800, 200, 48000);
    x[100] = std::nanf (""); x[200] = INFINITY; x[300] = 3.0e38f; x[301] = -3.0e38f;
    rig.run (x, x);
    bool finite = true;
    for (float v : rig.l) finite = finite && std::isfinite (v);
    CHECK (finite);
    rig.run (constant (48000 * 3, 0.0f), constant (48000 * 3, 0.0f));
    CHECK (rms (rig.l, 48000 * 2, 48000 * 3) < 1e-9);

    AudioRig dc; // modulation must not add DC to a symmetric signal
    set (dc.c(), TrigMode, Trig::Free); set (dc.c(), Rate, 7);
    dc.run (sine (48000, 440, 48000), sine (48000, 440, 48000));
    double mean = 0.0;
    for (float v : dc.l) mean += v;
    CHECK (std::abs (mean / 48000) < 1e-3);

    AudioFxDsp mono;
    mono.prepare (48000);
    mono.beginBlock ({});
    auto m = sine (480, 440, 48000);
    const float* in[1] { m.data() };
    float* o[1] { m.data() };
    mono.render (in, 1, o, 1, 0, 480);
    CHECK (rms (m, 0, 480) > 0.05);
}

TEST ("Bypass and MIX 0 % are transparent")
{
    for (int p : { Bypass, Mix })
    {
        AudioRig rig;
        set (rig.c(), p, p == Bypass ? 1.0f : 0.0f);
        set (rig.c(), Width, 200);
        const auto l = sine (4800, 440, 48000), r = sine (4800, 300, 48000);
        rig.run (l, r);
        double d = 0.0;
        for (size_t i = 0; i < l.size(); ++i) d = std::max ({ d, std::abs (double (l[i]) - rig.l[i]), std::abs (double (r[i]) - rig.r[i]) });
        CHECK (d < 1e-6);
    }
}

TEST ("20a No memory allocation in either audio callback")
{
    struct NullSink : MidiSink { int n = 0; void emit (int, const std::uint8_t*, int) noexcept override { ++n; } } sink;
    AudioFxDsp a;
    MidiFxDsp m;
    a.prepare (48000);
    m.prepare (48000);
    set (m.control(), VoiceMode, Voice::Poly);
    MidiMapping map;
    map.param = Rate; map.cc = 20;
    a.control().mappings.assign (map);
    m.control().mappings.assign (map);
    std::vector<float> x (512, 0.3f);
    const float* in[2] { x.data(), x.data() };
    float* out[2] { x.data(), x.data() };
    allocations = 0;
    countAllocations = true;
    for (int i = 0; i < 200; ++i)
    {
        const std::uint8_t note[3] { std::uint8_t (i % 2 ? 0x80 : 0x90), std::uint8_t (40 + i % 60), 90 }, knob[3] { 0xB0, 20, std::uint8_t (i % 128) };
        a.beginBlock ({});
        a.handleMidi (note, 3);
        a.handleMidi (knob, 3);
        a.render (in, 2, out, 2, 0, 512);
        m.beginBlock ({});
        m.handleEvent (0, note, 3, sink);
        m.handleEvent (0, knob, 3, sink);
        m.advanceTo (512, sink);
    }
    countAllocations = false;
    CHECK (allocations == 0);
    CHECK (sink.n > 100);
}

TEST ("20 Real-time performance")
{
    AudioRig rig;
    auto& c = rig.c();
    set (c, LowCutOn, 1); set (c, HighCutOn, 1); set (c, FiltMode, 1); set (c, LowCutSlope, 3); set (c, HighCutSlope, 3); set (c, StereoDepth, 100);
    set (c, EndMode, End::Repeat);
    for (int i = 0; i < kNumMatrixSlots; ++i) { set (c, Mtx1Src + i * 5, float (1 + i)); set (c, Mtx1Dst + i * 5, float (1 + i)); set (c, Mtx1Amt + i * 5, 20); }
    const int seconds = 20;
    auto l = sine (48000 * seconds, 220, 48000), r = sine (48000 * seconds, 330, 48000);
    const auto t0 = std::chrono::steady_clock::now();
    rig.run (std::move (l), std::move (r), 64);
    const double used = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("      Audio FX, everything on, 48 kHz, 64-sample blocks: %.2f %% of one core\n", 100.0 * used / seconds);

    MidiRig midi;
    set (midi.c(), VoiceMode, Voice::Poly); set (midi.c(), EndMode, End::Repeat); set (midi.c(), NoteOffRelease, 0);
    std::vector<Event> ev;
    for (int i = 0; i < 16; ++i) ev.push_back ({ i, on (1, 40 + i) });
    const auto t1 = std::chrono::steady_clock::now();
    midi.run (48000 * seconds, ev, 64);
    const double usedMidi = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count();
    std::printf ("      MIDI FX, 16 poly voices: %.2f %% of one core\n", 100.0 * usedMidi / seconds);
#ifdef NDEBUG
    CHECK (used / seconds < 0.10);
    CHECK (usedMidi / seconds < 0.05);
#endif
}

int main() { return runAllTests(); }
