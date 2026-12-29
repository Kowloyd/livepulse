#pragma once
#include <array>
#include <cstdint>

namespace lp
{
/** Remembers held notes in playing order. No allocation. */
class NoteTracker
{
public:
    struct Key { std::uint8_t channel = 0, note = 0; bool operator== (const Key&) const = default; };

    void clear() noexcept { count = 0; }
    int size() const noexcept { return count; }
    Key last() const noexcept { return count > 0 ? keys[size_t (count - 1)] : Key {}; }

    void noteOn (Key k) noexcept
    {
        remove (k);
        if (count == int (keys.size())) remove (keys[0]);
        keys[size_t (count++)] = k;
    }
    /** Returns true if the note was held. */
    bool remove (Key k) noexcept
    {
        for (int i = 0; i < count; ++i)
            if (keys[size_t (i)] == k)
            {
                for (int j = i + 1; j < count; ++j) keys[size_t (j - 1)] = keys[size_t (j)];
                --count;
                return true;
            }
        return false;
    }
    void removeChannel (int channel) noexcept
    {
        int n = 0;
        for (int i = 0; i < count; ++i)
            if (keys[size_t (i)].channel != channel) keys[size_t (n++)] = keys[size_t (i)];
        count = n;
    }

private:
    std::array<Key, 256> keys {};
    int count = 0;
};
} // namespace lp
