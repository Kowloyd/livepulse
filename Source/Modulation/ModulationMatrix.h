#pragma once
#include "../Parameters/ParameterDefs.h"
#include "../Utilities/MathUtils.h"

namespace lp
{
/** Eight free slots: any source to any destination, many-to-many. */
class ModulationMatrix
{
public:
    struct Slot { int source = 0, dest = 0; double amount = 0.0; bool unipolar = false; int cc = 1; };
    struct Sources { std::array<double, Src::Count> bipolar {}, unipolar {}; const float* cc = nullptr; /* 128 values, 0..1 */ };

    void prepare (double tickRate) noexcept { smoothing = onePoleCoeff (0.002, tickRate); reset(); }
    void reset() noexcept { sums.fill (0.0); connected.fill (false); slotValue.fill (0.0); }

    void process (const std::array<Slot, kNumMatrixSlots>& slots, const Sources& src) noexcept
    {
        std::array<double, Dst::Count> t {};
        connected.fill (false);
        for (size_t i = 0; i < slots.size(); ++i)
        {
            const auto& s = slots[i];
            slotValue[i] = 0.0;
            if (s.source == Src::None || s.dest == Dst::None)
                continue;
            double v;
            if (s.source == Src::MidiCC)
            {
                v = src.cc != nullptr ? src.cc[s.cc & 127] : 0.0;
                if (! s.unipolar) v = 2.0 * v - 1.0;
            }
            else
                v = s.unipolar ? src.unipolar[size_t (s.source)] : src.bipolar[size_t (s.source)];
            slotValue[i] = v * s.amount;
            t[size_t (s.dest)] += slotValue[i];
            connected[size_t (s.dest)] = true;
        }
        for (size_t d = 0; d < sums.size(); ++d) // 2 ms smoothing keeps stepped sources click-free
            sums[d] = flushDenormal (sums[d] + smoothing * (t[d] - sums[d]));
    }
    double get (int dest) const noexcept { return sums[size_t (dest)]; }
    bool isConnected (int dest) const noexcept { return connected[size_t (dest)]; }
    double getSlotValue (int slot) const noexcept { return slotValue[size_t (slot)]; }

private:
    std::array<double, Dst::Count> sums {};
    std::array<bool, Dst::Count> connected {};
    std::array<double, kNumMatrixSlots> slotValue {};
    double smoothing = 1.0;
};
} // namespace lp
