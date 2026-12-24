#pragma once
// =====================================================================
//  4GE v1.0 - the LFO assignments in the state (owner spec FourGE/LFO_MODULATION.md). Message thread only; no DSP, no GUI.
//  State child MODS { LFO { target = "<param id>", amount, sync, rate, div, phase (0..1), delay (ms), retrig, points } ... }
//  points = "x y curve|x y curve|..." (Lfo.h). Every change goes through the UndoManager (the caller starts the undo step).
//  Publisher: MODS -> immutable dsp::mod::ModSet; retired data lives until no audio reader can hold it.
// =====================================================================
#include "Patch.h"
#include "../Core/AudioReaders.h"
#include "../DSP/Mod/Lfo.h"
#include "Macros.h"
#include "Controls.h"
#include <juce_events/juce_events.h>
#include <atomic>
#include <memory>
#include <unordered_map>

namespace g4::mods
{
    using APVTS = juce::AudioProcessorValueTreeState;
    using dsp::mod::Point;
    inline const juce::Identifier tMods { "MODS" }, tLfo { "LFO" };

    inline int indexOf (const juce::String& id)
    {
        static const std::unordered_map<std::string, int> m = [] { std::unordered_map<std::string, int> r; for (int i = 0; i < P::count; ++i) r[def (i).id] = i; return r; }();
        const auto it = m.find (id.toStdString());
        return it == m.end() ? -1 : it->second;
    }
    // only real knobs (FLOAT parameters) take an LFO
    inline bool modulatable (int index) { return index >= 0 && index < P::count && def (index).kind == Kind::Float && index != P::tempoLocal; }

    inline juce::String toText (const std::vector<Point>& p)
    {
        juce::StringArray a;
        for (auto& q : p) a.add (juce::String (q.x, 4) + " " + juce::String (q.y, 4) + " " + juce::String (q.curve, 3));
        return a.joinIntoString ("|");
    }
    inline std::vector<Point> fromText (const juce::String& t)
    {
        std::vector<Point> p;
        for (auto& s : juce::StringArray::fromTokens (t, "|", ""))
        {
            const auto v = juce::StringArray::fromTokens (s, " ", "");
            if (v.size() >= 3) p.push_back ({ juce::jlimit (0.f, 1.f, v[0].getFloatValue()), juce::jlimit (0.f, 1.f, v[1].getFloatValue()), juce::jlimit (-1.f, 1.f, v[2].getFloatValue()) });
        }
        if (p.size() < 2) return dsp::mod::preset (dsp::mod::ShSine);
        std::sort (p.begin(), p.end(), [] (auto& a, auto& b) { return a.x < b.x; });
        p.front().x = 0.f; p.back().x = 1.f;
        return p;
    }

    inline juce::ValueTree tree (APVTS& s, juce::UndoManager* um, bool create)
    {
        auto t = s.state.getChildWithName (tMods);
        if (! t.isValid() && create) { t = juce::ValueTree (tMods); s.state.appendChild (t, um); }
        return t;
    }
    inline bool isEnv (const juce::ValueTree& t) { return t.getProperty ("kind").toString() == "env"; }
    // a new LFO (or ENV) for a knob (not in the state yet: the editor's draft until ASSIGN)
    inline juce::ValueTree makeDefault (int index, bool env = false)
    {
        juce::ValueTree t (tLfo);
        t.setProperty ("target", juce::String (def (index).id), nullptr);
        t.setProperty ("amount", 0.25f, nullptr); t.setProperty ("sync", false, nullptr); t.setProperty ("rate", 4.f, nullptr); t.setProperty ("div", 5, nullptr);
        t.setProperty ("phase", 0.f, nullptr); t.setProperty ("delay", 0.f, nullptr); t.setProperty ("retrig", true, nullptr);
        t.setProperty ("points", toText (dsp::mod::preset (dsp::mod::ShSine)), nullptr);
        if (env)
        {
            t.setProperty ("kind", "env", nullptr); t.setProperty ("amount", 0.5f, nullptr); t.setProperty ("time", 300.f, nullptr); t.setProperty ("div", 4, nullptr);
            t.setProperty ("points", toText (dsp::mod::envPreset (dsp::mod::EnvDecay)), nullptr);
        }
        return t;
    }
    inline std::vector<juce::ValueTree> forTarget (APVTS& s, int index)
    {
        std::vector<juce::ValueTree> r;
        const auto t = tree (s, nullptr, false);
        const juce::String id (def (index).id);
        for (auto c : t) if (c.hasType (tLfo) && c["target"].toString() == id) r.push_back (c);
        return r;
    }
    inline int count (APVTS& s, int index) { return index < 0 ? 0 : (int) forTarget (s, index).size(); }
    inline void add (APVTS& s, const juce::ValueTree& lfo, juce::UndoManager* um) { tree (s, um, true).appendChild (lfo, um); }
    inline void remove (APVTS& s, const juce::ValueTree& lfo, juce::UndoManager* um) { auto t = tree (s, um, false); if (t.isValid()) t.removeChild (lfo, um); }
    inline void clearAll (APVTS& s, juce::UndoManager* um) { auto t = tree (s, um, false); if (t.isValid()) t.removeAllChildren (um); }

    // lane slots: the LFOs on "l<n>_..." knobs go with the lane (delete / duplicate / lane presets)
    inline juce::String slotPrefix (int slot) { return "l" + juce::String (slot + 1) + "_"; }
    inline void removeSlot (APVTS& s, int slot, juce::UndoManager* um)
    {
        auto t = tree (s, um, false); if (! t.isValid()) return;
        for (int i = t.getNumChildren(); --i >= 0;) if (t.getChild (i)["target"].toString().startsWith (slotPrefix (slot))) t.removeChild (i, um);
    }
    inline std::vector<juce::ValueTree> ofSlot (APVTS& s, int slot)      // copies, target = the field name without "l<n>_"
    {
        std::vector<juce::ValueTree> r;
        for (auto c : tree (s, nullptr, false))
            if (c["target"].toString().startsWith (slotPrefix (slot)))
            {
                auto x = c.createCopy(); x.setProperty ("target", c["target"].toString().substring (slotPrefix (slot).length()), nullptr); r.push_back (x);
            }
        return r;
    }
    inline void addToSlot (APVTS& s, int slot, const juce::ValueTree& fieldLfo, juce::UndoManager* um)
    {
        auto x = fieldLfo.createCopy(); x.setProperty ("target", slotPrefix (slot) + fieldLfo["target"].toString(), nullptr);
        if (modulatable (indexOf (x["target"].toString()))) add (s, x, um);
    }
    inline void copySlot (APVTS& s, int from, int to, juce::UndoManager* um) { for (auto& x : ofSlot (s, from)) addToSlot (s, to, x, um); }

    // MODS -> the audio thread's set (only valid assignments)
    inline std::shared_ptr<dsp::mod::ModSet> build (APVTS& s)
    {
        auto set = std::make_shared<dsp::mod::ModSet>();
        for (auto c : tree (s, nullptr, false))
        {
            const int idx = indexOf (c["target"].toString());
            if (! c.hasType (tLfo) || ! modulatable (idx)) continue;
            auto* prm = dynamic_cast<juce::RangedAudioParameter*> (s.getParameter (def (idx).id));
            if (prm == nullptr) continue;
            dsp::mod::Lfo l;
            l.target = idx; l.range = prm->getNormalisableRange();
            l.amount = juce::jlimit (-1.f, 1.f, (float) c.getProperty ("amount", 0.25f));
            l.sync = (bool) c.getProperty ("sync", false); l.rateHz = juce::jlimit (0.01f, 100.f, (float) c.getProperty ("rate", 4.f));
            l.div = juce::jlimit (0, dsp::mod::divNames().size() - 1, (int) c.getProperty ("div", 5));
            l.phase = juce::jlimit (0.f, 1.f, (float) c.getProperty ("phase", 0.f)); l.delayMs = juce::jlimit (0.f, 2000.f, (float) c.getProperty ("delay", 0.f));
            l.retrig = (bool) c.getProperty ("retrig", true);
            l.env = isEnv (c); l.timeMs = juce::jlimit (1.f, 8000.f, (float) c.getProperty ("time", 300.f));
            l.bake (fromText (c["points"].toString()));
            set->lfos.push_back (l);
        }
        macros::appendTo (*set, s);                                       // (+ the MACRO SYSTEM, Presets/Macros.h)
        controls::appendTo (*set, s);                                     // (+ the CONTROL lanes, Presets/Controls.h)
        return set;
    }

    // Immutable audio snapshots (LFO set, curves, versions); retire only after the audio reader leaves.
    template <typename T>
    class PublisherOf : private juce::Timer
    {
    public:
        ~PublisherOf() override { stopTimer(); live.store (nullptr); }
        [[nodiscard]] auto readScope() noexcept { return readers.enter(); }
        // Audio callers must hold readScope() for the entire use of this pointer.
        // Message-thread callers may instead use shared() to keep a snapshot alive.
        const T* audio() const { return live.load(); }
        std::shared_ptr<const T> shared() const { const juce::ScopedLock sl (lock); return owned; }
        void publish (std::shared_ptr<T> s)
        {
            const juce::ScopedLock sl (lock);
            if (owned != nullptr) { grave.push_back (owned); startTimer (500); }
            owned = std::move (s);
            live.store (owned.get());
            ++version;
        }
        std::atomic<int> version { 0 };
    private:
        void timerCallback() override
        {
            const juce::ScopedLock sl (lock);
            // The writer lock serializes publication and collection; the reader count
            // proves nobody can still be dereferencing an older pointer.
            if (readers.idle()) grave.clear();
            if (grave.empty()) stopTimer();
        }
        juce::CriticalSection lock;
        std::shared_ptr<const T> owned;
        std::atomic<const T*> live { nullptr };
        AudioReaders readers;
        std::vector<std::shared_ptr<const T>> grave;
    };
    using Publisher = PublisherOf<dsp::mod::ModSet>;
}
