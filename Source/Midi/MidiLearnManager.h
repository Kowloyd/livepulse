#pragma once
#include "MidiMappingManager.h"

namespace lp
{
/** "Click LEARN, move a knob" state machine. Detection happens on the audio thread, the assignment
    is completed by pump() on the message thread, which works with the editor open or closed. */
class MidiLearnManager
{
public:
    explicit MidiLearnManager (MidiMappingManager& m) : mappings (m) {}

    // Message thread
    void start (int param) noexcept
    {
        detected.store (0);
        conflict.store (-1);
        ticksWaiting = 0;
        learning.store (param);
    }
    void cancel() noexcept { learning.store (-1); detected.store (0); conflict.store (-1); }
    int getLearningParam() const noexcept { return learning.load (std::memory_order_relaxed); }
    /** CC that was refused because this plugin itself generates it, or -1. */
    int getConflictingCc() const noexcept { return conflict.load (std::memory_order_relaxed); }

    /** Call regularly (about 30 Hz). Returns the parameter that has just been assigned, or -1. */
    int pump()
    {
        const int param = learning.load();
        const auto d = detected.load (std::memory_order_acquire);
        if (param < 0 || d == 0)
            return -1;
        // A short delay lets the second half of a 14-bit pair arrive.
        if ((d & kIs14) == 0 && ++ticksWaiting < 4)
            return -1;

        MidiMapping m = mappings.findForParam (param); // re-learning keeps range, curve and mode
        if (! m.isUsed()) m = {};
        m.param = param;
        m.cc = int (d & 0x7F);
        m.channel = int ((d >> 8) & 0x1F);
        m.type = (d & kIs14) != 0 ? CcType::Absolute14 : CcType::Absolute7;
        mappings.assign (m);
        cancel();
        return param;
    }

    // Audio thread. Returns true when the message was consumed by the learn process.
    bool handleCc (int channel, int cc, bool generatedByUs) noexcept
    {
        if (learning.load (std::memory_order_relaxed) < 0 || cc >= 120) // 120+ are channel mode messages
            return false;
        if (generatedByUs)
        {
            conflict.store (cc, std::memory_order_relaxed);
            return false;
        }
        const auto d = detected.load (std::memory_order_relaxed);
        if (d == 0)
        {
            // Some controllers send the LSB first.
            detected.store (kValid | std::uint32_t (channel) << 8 | std::uint32_t (cc), std::memory_order_release);
        }
        else if (int ((d >> 8) & 0x1F) == channel && (d & kIs14) == 0)
        {
            const int first = int (d & 0x7F);
            if (std::abs (cc - first) == 32 && std::min (cc, first) < 32)
                detected.store (kValid | kIs14 | std::uint32_t (channel) << 8 | std::uint32_t (std::min (cc, first)), std::memory_order_release);
        }
        return true;
    }

private:
    static constexpr std::uint32_t kValid = 1u << 31, kIs14 = 1u << 30;
    MidiMappingManager& mappings;
    std::atomic<int> learning { -1 }, conflict { -1 };
    std::atomic<std::uint32_t> detected { 0 };
    int ticksWaiting = 0;
};
} // namespace lp
