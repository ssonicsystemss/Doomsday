#pragma once
// =====================================================================
//  4GE v1.0 - LANE TIMING (spec V2 3.2 / 4.3 / 5): where a lane starts and ends on the kick's time.
//    FREE  START .. START + LENGTH (ms)
//    BPM   the grid value (1/16 .. 1 BAR on the tempo) from START: begins at SYNC START % of it ("RISE 1/4 @ 75 %" = 300 .. 400 ms at 150 BPM)
//    NOTE  START .. the NOTE OFF. FL sends the note's length only when the key is released (spec V2 5.3): until then the end is OPEN
//          (the lane holds its sustain), the note-off closes it and the RELEASE runs from there.
//    LANE  the window of another lane (chains are followed up to 4 steps; a loop falls back to FREE)
//  Pure functions of the frame + the hit's note-off time: no state, no GUI.
// =====================================================================
#include "../Core/Params.h"
#include <limits>
#include <algorithm>

namespace g4::timing
{
    inline constexpr float open = std::numeric_limits<float>::max();
    struct Window { float startMs = 0.f, endMs = 0.f; bool openEnd = false; };

    inline float gridMs (int div, float beatMs)
    {
        static const float beats[5] { 0.25f, 0.5f, 1.f, 2.f, 4.f };
        return beatMs * beats[std::clamp (div, 0, 4)];
    }
    // noteOffMs < 0 = the key is still down
    inline Window window (const Frame& f, int slot, float beatMs, float noteOffMs, int depth = 0)
    {
        using namespace lane;
        const int mode = f.idx (param (slot, Sync));
        const float start = f[param (slot, Start)];
        Window w;
        switch (mode)
        {
            case Bpm:
            {
                const float g = gridMs (f.idx (param (slot, SyncDiv)), beatMs);
                w.startMs = start + g * std::clamp (f[param (slot, SyncStart)], 0.f, 0.99f);
                w.endMs = start + g;
                break;
            }
            case Note:
                w.startMs = start;
                if (noteOffMs < 0.f) { w.endMs = open; w.openEnd = true; }
                else w.endMs = std::max (start, noteOffMs);
                break;
            case LaneSync:
            {
                const int other = f.idx (param (slot, SyncLane));
                if (depth < 4 && other != slot && other >= 0 && other < numSlots && f.idx (param (other, FKind)) != Empty)
                    return window (f, other, beatMs, noteOffMs, depth + 1);
                [[fallthrough]];
            }
            default:
                w.startMs = start; w.endMs = start + std::max (1.f, f[param (slot, Length)]);
        }
        return w;
    }
}
