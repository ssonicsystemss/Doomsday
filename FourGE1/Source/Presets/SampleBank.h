#pragma once
// =====================================================================
//  4GE v1.0 - SAMPLE BANK (file management, never the audio thread): one sample per lane slot. Decoding happens on a background
//  thread; the audio thread reads atomic pointers while holding a read scope. Retired samples are reclaimed only after audio
//  readers leave; preview workers own shared references. Saved inside the project / preset (state child SAMPLES, gzipped floats).
// =====================================================================
#include "../DSP/Sources/Sources.h"
#include "../Core/AudioReaders.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>

namespace g4::samples
{
    using Data = dsp::SampleData;
    inline constexpr double maxSeconds = 12.0;

    // decode a file -> mono (any thread but the audio thread). Empty result + error text when it fails.
    inline std::shared_ptr<Data> decode (const juce::File& f, juce::String& error)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr) { error = "not an audio file"; return {}; }
        if (! std::isfinite (r->sampleRate) || r->sampleRate <= 0.0 || r->sampleRate > 768000.0)
        { error = "unsupported sample rate"; return {}; }
        const auto n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * maxSeconds));
        if (n < 4) { error = "empty"; return {}; }
        juce::AudioBuffer<float> b ((int) std::max (1u, r->numChannels), n);
        if (! r->read (&b, 0, n, 0, true, true)) { error = "could not decode sample"; return {}; }
        auto d = std::make_shared<Data>();
        d->rate = r->sampleRate; d->name = f.getFileNameWithoutExtension(); d->x.assign ((size_t) n, 0.f);
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = 0; i < n; ++i) d->x[(size_t) i] += b.getSample (c, i) / (float) b.getNumChannels();
        return d;
    }

    // Keep the project and standalone lane-preset formats identical. Validate metadata before allocating.
    inline juce::ValueTree encodeSample (const Data& d)
    {
        juce::MemoryOutputStream mo;
        { juce::GZIPCompressorOutputStream gz (mo, 6); gz.write (d.x.data(), d.x.size() * sizeof (float)); }
        juce::ValueTree s ("S");
        s.setProperty ("name", d.name, nullptr); s.setProperty ("rate", d.rate, nullptr);
        s.setProperty ("n", (int) d.x.size(), nullptr); s.setProperty ("data", mo.getMemoryBlock().toBase64Encoding(), nullptr);
        return s;
    }

    inline std::shared_ptr<Data> decodeSample (const juce::ValueTree& s)
    {
        if (! s.hasType ("S")) return {};
        const double rate = (double) s.getProperty ("rate", 44100.0);
        const auto count = (juce::int64) s.getProperty ("n", 0);
        if (! std::isfinite (rate) || rate <= 0.0 || rate > 768000.0 || count < 4 || count > rate * maxSeconds) return {};
        const int n = (int) count;
        const auto encoded = s.getProperty ("data").toString();
        // Reject payloads larger than the maximum plausible encoded float buffer, including gzip overhead.
        if (encoded.length() > 2 * n * (int) sizeof (float) + 1024) return {};
        juce::MemoryBlock z; if (! z.fromBase64Encoding (encoded)) return {};
        juce::MemoryInputStream mi (z, false);
        juce::GZIPDecompressorInputStream gz (mi);
        auto d = std::make_shared<Data>();
        d->x.resize ((size_t) n); d->rate = rate; d->name = s.getProperty ("name").toString();
        const int bytes = n * (int) sizeof (float);
        int read = 0;
        while (read < bytes)
        {
            const int got = gz.read (reinterpret_cast<char*> (d->x.data()) + read, bytes - read);
            if (got <= 0) return {};
            read += got;
        }
        char extra;
        if (gz.read (&extra, 1) > 0) return {};
        for (float x : d->x) if (! std::isfinite (x)) return {};
        return d;
    }

    class Bank : private juce::Timer
    {
    public:
        Bank() { for (auto& p : live) p.store (nullptr); }
        ~Bank() override { stopTimer(); for (auto& p : live) p.store (nullptr); }

        // The audio thread holds this scope until it has finished reading all slot pointers.
        [[nodiscard]] auto readScope() noexcept { return readers.enter(); }
        const Data* audio (int slot) const { return live[(size_t) slot].load(); }

        void set (int slot, std::shared_ptr<Data> d)
        {
            const juce::ScopedLock sl (lock);
            ++loadEpoch[(size_t) slot]; // any replacement supersedes an unfinished import
            auto& o = owned[(size_t) slot];
            if (o != nullptr) { grave.push_back (o); startTimer (500); }
            o = std::move (d);
            live[(size_t) slot].store (o.get());
            ++serial;
        }
        void clear (int slot) { set (slot, nullptr); }
        void cancelPendingLoad (int slot) { const juce::ScopedLock sl (lock); ++loadEpoch[(size_t) slot]; }
        void cancelPendingLoads() { const juce::ScopedLock sl (lock); for (auto& e : loadEpoch) ++e; }
        void clearAll()
        {
            cancelPendingLoads();
            for (int k = 0; k < lane::numSlots; ++k) if (get (k) != nullptr) clear (k);
        }
        std::shared_ptr<const Data> get (int slot) const { const juce::ScopedLock sl (lock); return owned[(size_t) slot]; }
        std::array<std::shared_ptr<const Data>, lane::numSlots> all() const
        {
            const juce::ScopedLock sl (lock);
            std::array<std::shared_ptr<const Data>, lane::numSlots> a; for (size_t i = 0; i < a.size(); ++i) a[i] = owned[i];
            return a;
        }
        juce::String name (int slot) const { auto d = get (slot); return d != nullptr ? d->name : juce::String(); }
        int changes() const { return serial.load(); }

        // decode on a background thread, then install on the message thread; done (ok, error) on the message thread
        void loadAsync (int slot, const juce::File& f, std::function<void (bool, juce::String)> done)
        {
            uint64_t epoch;
            { const juce::ScopedLock sl (lock); epoch = ++loadEpoch[(size_t) slot]; }
            juce::WeakReference<Bank> weak (this);
            juce::Thread::launch ([weak, slot, f, done, epoch]
            {
                juce::String err;
                auto d = decode (f, err);
                juce::MessageManager::callAsync ([weak, slot, d, err, done, epoch]
                {
                    if (auto* b = weak.get())
                    {
                        {
                            const juce::ScopedLock sl (b->lock);
                            if (b->loadEpoch[(size_t) slot] != epoch) return;
                            if (d != nullptr) b->set (slot, d); // CriticalSection is recursive
                        }
                        if (done) done (d != nullptr, err);
                    }
                });
            });
        }

        // ---- the state (child SAMPLES / S: slot, name, rate, gzipped float data)
        juce::ValueTree toTree() const
        {
            juce::ValueTree t ("SAMPLES");
            for (int k = 0; k < lane::numSlots; ++k)
                if (auto d = get (k))
                {
                    auto s = encodeSample (*d);
                    s.setProperty ("slot", k, nullptr);
                    t.appendChild (s, nullptr);
                }
            return t;
        }
        void fromTree (const juce::ValueTree& t)
        {
            cancelPendingLoads();
            std::array<bool, lane::numSlots> got {};
            for (auto s : t)
            {
                const int k = (int) s.getProperty ("slot", -1);
                if (k < 0 || k >= lane::numSlots) continue;
                auto d = decodeSample (s);
                if (d == nullptr) continue;
                set (k, d); got[(size_t) k] = true;
            }
            for (int k = 0; k < lane::numSlots; ++k) if (! got[(size_t) k] && get (k) != nullptr) clear (k);
        }
    private:
        void timerCallback() override
        {
            const juce::ScopedLock sl (lock);
            if (readers.idle()) grave.clear();
            if (grave.empty()) stopTimer();
        }
        juce::CriticalSection lock;
        std::array<std::shared_ptr<Data>, lane::numSlots> owned;
        std::array<uint64_t, lane::numSlots> loadEpoch {}; // protected by lock
        std::array<std::atomic<const Data*>, lane::numSlots> live;
        AudioReaders readers;
        std::vector<std::shared_ptr<Data>> grave;
        std::atomic<int> serial { 0 };
        JUCE_DECLARE_WEAK_REFERENCEABLE (Bank)
    };
    // Replacing a whole patch via a factory preset must be undoable even if
    // the previous project used imported samples. Keep shared references,
    // not copies of the PCM buffers; report the retained size to UndoManager.
    inline void clearUndoable (Bank& bank, juce::UndoManager& um)
    {
        using Snapshot = std::array<std::shared_ptr<const Data>, lane::numSlots>;
        bank.cancelPendingLoads();
        auto old = bank.all();
        if (std::none_of (old.begin(), old.end(), [] (const auto& d) { return d != nullptr; })) return;
        struct Action : juce::UndoableAction
        {
            Bank& bank;
            Snapshot before;
            Action (Bank& b, Snapshot data) : bank (b), before (std::move (data)) {}
            bool perform() override { bank.clearAll(); return true; }
            bool undo() override
            {
                for (int k = 0; k < lane::numSlots; ++k)
                    if (bank.get (k) != before[(size_t) k])
                        bank.set (k, std::const_pointer_cast<Data> (before[(size_t) k]));
                return true;
            }
            int getSizeInUnits() override
            {
                size_t bytes = 0;
                for (const auto& d : before) if (d != nullptr) bytes += d->x.size() * sizeof (float);
                return 1 + (int) (bytes / 1024);
            }
        };
        um.perform (new Action (bank, std::move (old)));
    }

}
