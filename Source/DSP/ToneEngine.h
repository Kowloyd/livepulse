#pragma once
#include "FilterEngine.h"

namespace lp
{
/** LOW CUT -> HIGH CUT -> variable FREQUENCY filter. */
class ToneEngine
{
public:
    struct Settings
    {
        bool lowCutOn = false, highCutOn = false;
        double lowCutFreq = 80.0, highCutFreq = 16000.0, freq = 2000.0, resonance = 0.1;
        int lowCutSlope = 1, highCutSlope = 1, mode = 0;
    };
    void prepare (double sr) noexcept { lowCut.prepare (sr); highCut.prepare (sr); variable.prepare (sr); }
    void reset() noexcept { lowCut.reset(); highCut.reset(); variable.reset(); }
    void update (const Settings& s) noexcept
    {
        lowCut.update (s.lowCutOn, s.lowCutFreq, s.lowCutSlope);
        highCut.update (s.highCutOn, s.highCutFreq, s.highCutSlope);
        variable.update (s.mode, s.freq, s.resonance);
    }
    void process (double& l, double& r) noexcept
    {
        lowCut.process (l, r);
        highCut.process (l, r);
        variable.process (l, r);
    }

private:
    CutFilter lowCut { true }, highCut { false };
    VariableFilter variable;
};
} // namespace lp
