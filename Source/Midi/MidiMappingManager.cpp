#include "MidiMappingManager.h"

namespace lp
{
MappingTable MidiMappingManager::getTable() const
{
    lock();
    const auto t = master;
    unlock();
    return t;
}

void MidiMappingManager::setTable (const MappingTable& t)
{
    lock();
    master = t;
    unlock();
    version.fetch_add (1, std::memory_order_release);
}

int MidiMappingManager::assign (const MidiMapping& m)
{
    auto t = getTable();
    int slot = -1;
    for (int i = 0; i < kMaxMappings && slot < 0; ++i)
        if (t[size_t (i)].param == m.param) slot = i;
    for (int i = 0; i < kMaxMappings && slot < 0; ++i)
        if (! t[size_t (i)].isUsed()) slot = i;
    if (slot >= 0)
    {
        t[size_t (slot)] = m;
        setTable (t);
    }
    return slot;
}

void MidiMappingManager::clearParam (int param)
{
    auto t = getTable();
    for (auto& m : t)
        if (m.param == param) m = {};
    setTable (t);
}

MidiMapping MidiMappingManager::findForParam (int param) const
{
    for (const auto& m : getTable())
        if (m.param == param) return m;
    return {};
}

void MidiMappingManager::syncFromMaster (Target& target) noexcept
{
    const auto v = version.load (std::memory_order_acquire);
    if (v == liveVersion || ! tryLock())
        return;
    for (size_t i = 0; i < live.size(); ++i)
    {
        if (live[i] == master[i])
            continue;
        if (live[i].isUsed() && live[i].mode != MapMode::Set)
            target.midiOffsetCleared (live[i].param);
        runtime[i] = {};
        live[i] = master[i];
    }
    unlock();
    liveVersion = v;
}

void MidiMappingManager::applyPosition (size_t slot, float pos, Target& target) noexcept
{
    const auto& m = live[slot];
    auto& rt = runtime[slot];
    incoming[slot].store (pos, std::memory_order_relaxed);
    const float shaped = m.shape (pos);

    if (m.mode != MapMode::Set)
    {
        target.midiOffset (m.param, m.mode, shaped - 0.5f);
        return;
    }
    if (m.pickup)
    {
        const float current = target.getCurrentNorm (m.param);
        if (rt.engaged && std::abs (current - rt.lastSet) > 0.01f) // moved by the host or the mouse
            rt.engaged = false;
        if (! rt.engaged)
        {
            const bool crossed = rt.lastPos >= 0.0f && (rt.lastPos - current) * (shaped - current) <= 0.0f;
            rt.engaged = crossed || std::abs (shaped - current) < 0.02f;
            rt.lastPos = shaped;
            if (! rt.engaged)
                return;
        }
    }
    rt.lastPos = rt.lastSet = shaped;
    target.midiSet (m.param, shaped);
}

bool MidiMappingManager::handleCc (int channel, int cc, int value, Target& target) noexcept
{
    bool used = false;
    for (size_t i = 0; i < live.size(); ++i)
    {
        const auto& m = live[i];
        if (! m.isUsed() || ! m.active || (m.channel != 0 && m.channel != channel))
            continue;
        auto& rt = runtime[i];

        if (m.type == CcType::Absolute14 && m.cc < 32)
        {
            if (cc == m.cc)
            {
                used = true;
                rt.msb = value;
                // Wait for the LSB, unless this controller evidently never sends one.
                if (++rt.msbSinceLsb > 8)
                    applyPosition (i, float (value) / 127.0f, target);
            }
            else if (cc == m.cc + 32)
            {
                used = true;
                rt.lsb = value;
                rt.msbSinceLsb = 0;
                applyPosition (i, float ((rt.msb << 7) | rt.lsb) / 16383.0f, target);
            }
            continue;
        }
        if (cc != m.cc)
            continue;
        used = true;

        const int steps = decodeRelative (m.type, value);
        if (m.type == CcType::Absolute7 || m.type == CcType::Absolute14)
        {
            applyPosition (i, float (value) / 127.0f, target);
        }
        else if (steps != 0)
        {
            const float lo = std::min (m.min, m.max), hi = std::max (m.min, m.max);
            const float next = std::clamp (target.getCurrentNorm (m.param) + (m.invert ? -1.0f : 1.0f) * float (steps) * 0.005f, lo, hi);
            incoming[i].store (next, std::memory_order_relaxed);
            target.midiSet (m.param, next);
        }
    }
    return used;
}
} // namespace lp
