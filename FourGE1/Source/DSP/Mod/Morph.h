#pragma once
// =====================================================================
//  4GE v1.0 - MORPH between two VERSIONS (spec V2 14.6, FourGE/VERSIONS.md). Pure DSP: a Bank of the stored versions' parameter
//  values (normalised) is built on the message thread (Presets/Versions.h) and only read here. apply() writes the blend into the
//  frame: knobs = linear in their normalised range, switches / lists jump at 50 %, a lane that exists in one version only keeps
//  that version's settings and fades by its VOLUME (the other side = silent). Parameters marked Skip (the morph's own, the local
//  BPM) stay as the frame has them.
// =====================================================================
#include "../../Core/Params.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>
#include <array>

namespace g4::dsp::mod
{
    struct MorphBank
    {
        static constexpr int numVersions = 8;
        enum Mode : uint8_t { Float = 0, Snap, Skip };
        std::array<bool, numVersions> has {};
        std::array<std::vector<float>, numVersions> n;     // normalised values of every parameter (P::count) per stored version
        std::vector<juce::NormalisableRange<float>> range;  // per parameter
        std::vector<uint8_t> mode;                          // per parameter
        std::vector<int8_t> slotOf;                         // the lane slot of a parameter (-1 = global)
        std::array<int, lane::numSlots> kindN {}, levelN {};  // per slot: the KIND and VOLUME parameter indices

        // the blend of versions a and b at t (0 = a, 1 = b) into f; false = a version is missing (f unchanged)
        bool apply (int a, int b, float t, Frame& f) const
        {
            if (a < 0 || b < 0 || a >= numVersions || b >= numVersions || ! has[(size_t) a] || ! has[(size_t) b]) return false;
            const auto& A = n[(size_t) a]; const auto& B = n[(size_t) b];
            std::array<int8_t, lane::numSlots> side {};       // 0 = both / none, 1 = only in a, 2 = only in b
            for (int k = 0; k < lane::numSlots; ++k)
            {
                const bool pa = range[(size_t) kindN[(size_t) k]].convertFrom0to1 (A[(size_t) kindN[(size_t) k]]) > 0.5f;
                const bool pb = range[(size_t) kindN[(size_t) k]].convertFrom0to1 (B[(size_t) kindN[(size_t) k]]) > 0.5f;
                side[(size_t) k] = (int8_t) (pa == pb ? 0 : pa ? 1 : 2);
            }
            for (int i = 0; i < P::count; ++i)
            {
                const auto m = mode[(size_t) i];
                if (m == Skip) continue;
                float x = A[(size_t) i], y = B[(size_t) i];
                if (const int s = slotOf[(size_t) i]; s >= 0 && side[(size_t) s] != 0)
                {
                    const bool lvl = i == levelN[(size_t) s];
                    if (side[(size_t) s] == 1) y = lvl ? 0.f : x;
                    else                       x = lvl ? 0.f : y;
                }
                f[i] = range[(size_t) i].convertFrom0to1 (m == Snap ? (t < 0.5f ? x : y) : x + (y - x) * t);
            }
            return true;
        }
    };
}
