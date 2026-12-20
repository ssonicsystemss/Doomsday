#pragma once
// =====================================================================
//  4GE v1.0 - source SINE (spec V2 6.1: subs and tonal layers). Phase accumulator, START PHASE set at the hit.
// =====================================================================
#include <cmath>

namespace g4::dsp
{
    struct SineSource
    {
        double ph = 0.0;
        void reset (float phase01) { ph = phase01; }
        float next (double hz, double fs)
        {
            const double p = ph; ph += hz / fs; ph -= std::floor (ph);
            return (float) std::sin (6.283185307179586 * p);
        }
    };
}
