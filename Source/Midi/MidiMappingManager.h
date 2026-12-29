#pragma once
#include <atomic>
#include "MidiMapping.h"

namespace lp
{
/** Owns the assignment table and translates incoming CCs to parameter movements.

    Threading: the message thread edits a master copy; the audio thread adopts it at the start of a
    block with a try-lock, so it never waits. */
class MidiMappingManager
{
public:
    /** Receives the result on the audio thread. */
    struct Target
    {
        virtual ~Target() = default;
        virtual float getCurrentNorm (int param) const noexcept = 0;
        virtual void midiSet (int param, float norm) noexcept = 0;
        virtual void midiOffset (int param, MapMode mode, float amount) noexcept = 0; // amount: -0.5..0.5
        virtual void midiOffsetCleared (int param) noexcept = 0;
    };

    // Message thread --------------------------------------------------------------
    MappingTable getTable() const;
    void setTable (const MappingTable& t);
    /** Adds the assignment or replaces the existing one of the same parameter. Returns the slot or -1. */
    int assign (const MidiMapping& m);
    void clearParam (int param);
    void clearAll() { setTable ({}); }
    MidiMapping findForParam (int param) const;
    float getIncoming (int slot) const noexcept { return incoming[size_t (slot)].load (std::memory_order_relaxed); }

    // Audio thread ----------------------------------------------------------------
    void syncFromMaster (Target& target) noexcept;
    /** Returns true if the controller is assigned to something. */
    bool handleCc (int channel, int cc, int value, Target& target) noexcept;

private:
    struct Runtime { int msb = 0, lsb = 0, msbSinceLsb = 99; bool engaged = false; float lastPos = -1.0f, lastSet = -1.0f; };
    void applyPosition (size_t slot, float pos, Target& target) noexcept;

    void lock() const noexcept { while (flag.test_and_set (std::memory_order_acquire)) {} }
    bool tryLock() const noexcept { return ! flag.test_and_set (std::memory_order_acquire); }
    void unlock() const noexcept { flag.clear (std::memory_order_release); }

    mutable std::atomic_flag flag = ATOMIC_FLAG_INIT;
    MappingTable master {};
    std::atomic<std::uint32_t> version { 0 };

    MappingTable live {};
    std::uint32_t liveVersion = 0;
    std::array<Runtime, kMaxMappings> runtime {};
    std::array<std::atomic<float>, kMaxMappings> incoming {};
};
} // namespace lp
