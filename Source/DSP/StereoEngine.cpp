#include "StereoEngine.h"
#include "MidSideProcessor.h"

namespace lp
{
void StereoEngine::prepare (double sr) noexcept
{
    for (auto* r : { &midGain, &sideGain, &ll, &rr, &crossRL, &crossLR })
        r->prepare (sr, 0.010);
    energyCoeff = onePoleCoeff (0.100, sr);
    reset();
}

void StereoEngine::reset() noexcept { energyM = energyS = xx = yy = xy = 0.0; snap(); }

void StereoEngine::snap() noexcept
{
    for (auto* r : { &midGain, &sideGain, &ll, &rr, &crossRL, &crossLR })
        r->requestSnap();
}

void StereoEngine::update (const Settings& s) noexcept
{
    const double midUser = dbToGain (s.midDb), sideUser = dbToGain (s.sideDb);
    double w = s.mono ? 0.0 : std::clamp (s.width, 0.0, 2.0);

    // Mono Guard: widening beyond 100 % may not push the side energy above the mid energy.
    if (s.guard && w > 1.0)
    {
        const double es = energyS * sideUser * sideUser, em = energyM * midUser * midUser;
        if (es > 1.0e-12)
            w = std::clamp (std::sqrt (em / es), 1.0, w);
    }
    appliedWidth = w;

    // Equal-energy compensation: widening redistributes level instead of adding it.
    const double comp = w > 1.0 ? 1.0 / std::sqrt (0.5 * (1.0 + w * w)) : 1.0;
    midGain.setTarget (midUser * comp);
    sideGain.setTarget (sideUser * w * comp);

    // Pan moves the opposite channel's content across; balance only attenuates.
    const double p = std::clamp (s.pan, -1.0, 1.0), b = std::clamp (s.balance, -1.0, 1.0);
    const double balL = b > 0.0 ? 1.0 - b : 1.0, balR = b < 0.0 ? 1.0 + b : 1.0;
    const double a = std::abs (p) * 0.5 * kPi;
    const double keepL = p > 0.0 ? std::cos (a) : 1.0, keepR = p < 0.0 ? std::cos (a) : 1.0;
    ll.setTarget (balL * keepL);
    rr.setTarget (balR * keepR);
    crossLR.setTarget (p > 0.0 ? balR * std::sin (a) : 0.0); // left input -> right output
    crossRL.setTarget (p < 0.0 ? balL * std::sin (a) : 0.0); // right input -> left output

    energyM = flushDenormal (energyM);
    energyS = flushDenormal (energyS);
    xx = flushDenormal (xx);
    yy = flushDenormal (yy);
    xy = flushDenormal (xy);
}

void StereoEngine::process (double& l, double& r) noexcept
{
    double m, s;
    MidSideProcessor::encode (l, r, m, s);
    energyM += energyCoeff * (m * m - energyM);
    energyS += energyCoeff * (s * s - energyS);

    double wl, wr;
    MidSideProcessor::decode (m * midGain.next(), s * sideGain.next(), wl, wr);

    l = wl * ll.next() + wr * crossRL.next();
    r = wr * rr.next() + wl * crossLR.next();

    xx += energyCoeff * (l * l - xx);
    yy += energyCoeff * (r * r - yy);
    xy += energyCoeff * (l * r - xy);
}

double StereoEngine::getCorrelation() const noexcept
{
    const double d = std::sqrt (xx * yy);
    return d > 1.0e-10 ? std::clamp (xy / d, -1.0, 1.0) : 1.0;
}
} // namespace lp
