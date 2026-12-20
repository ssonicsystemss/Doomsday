#pragma once
// =====================================================================
//  4GE v1.0 - FACTORY KICKS (stage 4 part 2): the accepted sounds of the old 4GE rebuilt as LANES (each with its own chain) +
//  KICK PROCESSING. Fitted by Tools/lane_fit.py to one D1 hit of the old factory preset (REBUILD_V1.md "Brzmienia już zaakceptowane").
//  Every lane of a factory kick is also offered alone as a factory LANE PRESET (ADD LANE menu).
// =====================================================================
#include "LanePresets.h"

namespace g4::factory
{
    struct Entry { const char* name; const char* from; const char* text; };
    inline const std::vector<Entry>& entries()
    {
        static const std::vector<Entry> e {
#include "FactoryKicksData.inc"
        };
        return e;
    }
    inline const std::vector<lanepresets::Kick>& kicks()
    {
        static const std::vector<lanepresets::Kick> k = [] { std::vector<lanepresets::Kick> v; for (auto& e : entries()) v.push_back (lanepresets::parse (e.name, e.text)); return v; }();
        return k;
    }
}
