#pragma once
// =====================================================================
//  4GE v1.0 - DISTORTION MODULE, the state side (owner spec FourGE/DISTORTION_MODULE.md). Message thread only; no DSP, no GUI.
//  * the CUSTOM WAVESHAPER curves: state child CURVES { CURVE { target = "l<n>_ds_s<s>" | "kd_s<s>", points = "x y c|...", sym } }
//    points: x 0..1 = input -1..+1, y 0..1 = output -1..+1 (curve = the bend of the segment, as the LFO shapes). SYM = only the right
//    half (x >= 0.5) is used and mirrored to the negative side. Changes go through the UndoManager (the caller starts the step).
//  * build(): CURVES -> an immutable dsp::dist::CurveSet for the audio thread (published like the LFO set)
//  * the lane slot helpers (a lane's curves go with delete / duplicate / lane presets)
//  * migrate(): a state saved before the module (the old one-knob DISTORTION d1_* / kp_d_*) -> STAGE 1 of the new module, and every
//    parameter missing in an old state gets its DEFAULT (APVTS would keep the current value otherwise)
// =====================================================================
#include "Mods.h"
#include "../DSP/Proc/Distortion.h"
#include <unordered_map>

namespace g4::curves
{
    using APVTS = juce::AudioProcessorValueTreeState;
    using dsp::mod::Point;
    inline const juce::Identifier tCurves { "CURVES" }, tCurve { "CURVE" };

    inline juce::String key (int module, int s)
    {
        return (module == dist::kickModule ? juce::String ("kd") : "l" + juce::String (module + 1) + "_ds") + "_s" + juce::String (s + 1);
    }
    // the ready curves of the editor (LOAD)
    inline const juce::StringArray& presetNames() { static const juce::StringArray a { "LINEAR", "SOFT", "HARD", "FOLD", "ASYM", "STEPS", "SPIKE", "INVERT" }; return a; }
    inline std::vector<Point> preset (int i)
    {
        switch (i)
        {
            case 1: return { { 0.f, 0.f, 0.6f }, { 0.5f, 0.5f, -0.6f }, { 1.f, 1.f, 0.f } };                        // SOFT: an S
            case 2: return { { 0.f, 0.f, 0.f }, { 0.3f, 0.f, 0.f }, { 0.7f, 1.f, 0.f }, { 1.f, 1.f, 0.f } };        // HARD: clip at 40 %
            case 3: return { { 0.f, 0.5f, 0.f }, { 0.2f, 0.f, 0.f }, { 0.4f, 1.f, 0.f }, { 0.6f, 0.f, 0.f }, { 0.8f, 1.f, 0.f }, { 1.f, 0.5f, 0.f } };   // FOLD
            case 4: return { { 0.f, 0.3f, 0.f }, { 0.35f, 0.3f, 0.4f }, { 0.5f, 0.5f, -0.5f }, { 1.f, 1.f, 0.f } };  // ASYM: the bottom flat
            case 5: return { { 0.f, 0.f, 0.f }, { 0.2f, 0.f, 0.f }, { 0.21f, 0.25f, 0.f }, { 0.4f, 0.25f, 0.f }, { 0.41f, 0.5f, 0.f }, { 0.6f, 0.5f, 0.f },
                             { 0.61f, 0.75f, 0.f }, { 0.8f, 0.75f, 0.f }, { 0.81f, 1.f, 0.f }, { 1.f, 1.f, 0.f } };          // STEPS
            case 6: return { { 0.f, 0.f, 0.f }, { 0.45f, 0.4f, 0.f }, { 0.55f, 0.95f, 0.f }, { 0.75f, 0.6f, 0.f }, { 1.f, 1.f, 0.f } };   // SPIKE
            case 7: return { { 0.f, 1.f, 0.f }, { 1.f, 0.f, 0.f } };                                                  // INVERT
            default: return { { 0.f, 0.f, 0.f }, { 1.f, 1.f, 0.f } };                                                  // LINEAR
        }
    }
    inline std::vector<Point> fromText (const juce::String& t)
    {
        std::vector<Point> p;
        for (auto& s : juce::StringArray::fromTokens (t, "|", ""))
        {
            const auto v = juce::StringArray::fromTokens (s, " ", "");
            if (v.size() >= 3) p.push_back ({ juce::jlimit (0.f, 1.f, v[0].getFloatValue()), juce::jlimit (0.f, 1.f, v[1].getFloatValue()), juce::jlimit (-1.f, 1.f, v[2].getFloatValue()) });
        }
        if (p.size() < 2) return preset (0);
        std::sort (p.begin(), p.end(), [] (auto& a, auto& b) { return a.x < b.x; });
        p.front().x = 0.f; p.back().x = 1.f;
        return p;
    }
    // the output of a drawn curve for an input -1..+1
    inline float evalPoints (const std::vector<Point>& p, bool sym, float in)
    {
        if (sym) { const float a = std::min (1.f, std::abs (in)); const float y = dsp::mod::shapeAt (p, 0.5f + 0.5f * a) * 2.f - 1.f; return in < 0.f ? -y : y; }
        return dsp::mod::shapeAt (p, (std::clamp (in, -1.f, 1.f) + 1.f) * 0.5f) * 2.f - 1.f;
    }

    inline juce::ValueTree tree (APVTS& s, juce::UndoManager* um, bool create)
    {
        auto t = s.state.getChildWithName (tCurves);
        if (! t.isValid() && create) { t = juce::ValueTree (tCurves); s.state.appendChild (t, um); }
        return t;
    }
    inline juce::ValueTree find (APVTS& s, int module, int st)
    {
        const auto k = key (module, st);
        for (auto c : tree (s, nullptr, false)) if (c.hasType (tCurve) && c["target"].toString() == k) return c;
        return {};
    }
    struct Curve { std::vector<Point> points; bool sym = false; };
    inline Curve get (APVTS& s, int module, int st)
    {
        const auto c = find (s, module, st);
        if (! c.isValid()) return { preset (1), true };                          // (no drawing yet = a soft S, symmetric)
        return { fromText (c["points"].toString()), (bool) c.getProperty ("sym", true) };
    }
    inline void set (APVTS& s, int module, int st, const Curve& cv, juce::UndoManager* um)
    {
        auto c = find (s, module, st);
        if (! c.isValid()) { c = juce::ValueTree (tCurve); c.setProperty ("target", key (module, st), nullptr); tree (s, um, true).appendChild (c, um); }
        c.setProperty ("points", mods::toText (cv.points), um);
        c.setProperty ("sym", cv.sym, um);
    }

    inline std::shared_ptr<dsp::dist::CurveSet> build (APVTS& s)
    {
        auto set = std::make_shared<dsp::dist::CurveSet>();
        for (int m = 0; m < dist::numModules; ++m)
            for (int st = 0; st < dist::numStages; ++st)
            {
                const auto cv = get (s, m, st);
                auto& t = set->tables[(size_t) (m * dist::numStages + st)];
                for (int i = 0; i <= dsp::dist::Table::size; ++i) t.y[(size_t) i] = evalPoints (cv.points, cv.sym, -1.f + 2.f * (float) i / dsp::dist::Table::size);
                set->has[(size_t) (m * dist::numStages + st)] = true;
                bool odd = true;
                for (int i = 0; i <= dsp::dist::Table::size / 2 && odd; ++i) odd = std::abs (t.y[(size_t) i] + t.y[(size_t) (dsp::dist::Table::size - i)]) < 1.0e-4f;
                set->odd[(size_t) (m * dist::numStages + st)] = odd;
            }
        return set;
    }

    // ---- lane slots (delete / duplicate / lane presets): the curves of "l<n>_ds_s*"
    inline juce::String slotPrefix (int slot) { return "l" + juce::String (slot + 1) + "_ds_"; }
    inline void removeSlot (APVTS& s, int slot, juce::UndoManager* um)
    {
        auto t = tree (s, um, false); if (! t.isValid()) return;
        for (int i = t.getNumChildren(); --i >= 0;) if (t.getChild (i)["target"].toString().startsWith (slotPrefix (slot))) t.removeChild (i, um);
    }
    inline std::vector<juce::ValueTree> ofSlot (APVTS& s, int slot)          // copies, target = "s<n>"
    {
        std::vector<juce::ValueTree> r;
        for (auto c : tree (s, nullptr, false))
            if (c["target"].toString().startsWith (slotPrefix (slot)))
            {
                auto x = c.createCopy(); x.setProperty ("target", c["target"].toString().substring (slotPrefix (slot).length()), nullptr); r.push_back (x);
            }
        return r;
    }
    inline void addToSlot (APVTS& s, int slot, const juce::ValueTree& c, juce::UndoManager* um)
    {
        if (! c.hasType (tCurve)) return;
        auto x = c.createCopy(); x.setProperty ("target", slotPrefix (slot) + c["target"].toString(), nullptr);
        tree (s, um, true).appendChild (x, um);
    }
    inline void copySlot (APVTS& s, int from, int to, juce::UndoManager* um) { for (auto& x : ofSlot (s, from)) addToSlot (s, to, x, um); }
    inline void clearAll (APVTS& s, juce::UndoManager* um) { auto t = tree (s, um, false); if (t.isValid()) t.removeAllChildren (um); }

    // ---- an old state -> the new module (works on the tree before APVTS gets it)
    inline void migrate (juce::ValueTree& st)
    {
        std::unordered_map<std::string, juce::ValueTree> byId;                    // (4000 parameters: never search the children one by one)
        for (auto c : st) if (c.hasProperty ("id")) byId[c["id"].toString().toStdString()] = c;
        auto has = [&] (const char* id) { return byId.count (id) > 0; };
        auto valueOf = [&] (const char* id, float d) -> float { const auto it = byId.find (id); return it != byId.end() ? (float) it->second.getProperty ("value", d) : d; };
        auto put = [&] (int index, float v)
        {
            auto& n = byId[def (index).id];
            if (! n.isValid()) { n = juce::ValueTree ("PARAM"); n.setProperty ("id", juce::String (def (index).id), nullptr); st.appendChild (n, nullptr); }
            n.setProperty ("value", v, nullptr);
        };
        const bool old = (int) st.getProperty ("distFormat", 0) < 2;
        if (old)
        {
            // the old types SOFT CLIP / HARD CLIP / SATURATION / WAVESHAPE / DRIVE -> SOFT CLIP / HARD CLIP / TUBE / SINE FOLD / OVERDRIVE
            static const int map[] { dist::Soft, dist::Hard, dist::Tube, dist::SineFold, dist::Overdrive };
            auto move = [&] (int module, int typeId, int driveId, int mixId, int outId)
            {
                const auto& td = def (typeId);
                if (! has (td.id)) return;                                                 // (nothing saved = nothing to move)
                put (dist::stage (module, 0, dist::SOn), 1.f);
                put (dist::stage (module, 0, dist::SType), (float) map[juce::jlimit (0, 4, (int) std::lround (valueOf (td.id, 0.f)))]);
                put (dist::stage (module, 0, dist::SDrive), valueOf (def (driveId).id, 12.f));
                put (dist::stage (module, 0, dist::SMix), valueOf (def (mixId).id, 1.f));
                put (dist::stage (module, 0, dist::SOut), valueOf (def (outId).id, 0.f));
            };
            for (int k = 0; k < lane::numSlots; ++k)
                move (k, lane::proc (k, lane::D1Type), lane::proc (k, lane::D1Drive), lane::proc (k, lane::D1Mix), lane::proc (k, lane::D1Out));
            move (dist::kickModule, P::kpDType, P::kpDDrive, P::kpDMix, P::kpDOut);
        }
        // the old one-knob SATURATION (kp_sat 0..1 = tanh gain 1..8) -> SOFT with the same drive (the same sound)
        if (! has ("ks_drive") && has ("kp_sat"))
            put (P::ksDrive, juce::jlimit (0.f, 24.f, 20.f * std::log10 (1.f + 7.f * valueOf ("kp_sat", 0.3f))));
        // every parameter the state does not have = its default
        for (int i = 0; i < P::count; ++i)
            if (! has (def (i).id)) put (i, def (i).def);
        st.setProperty ("distFormat", 2, nullptr);
    }
}
