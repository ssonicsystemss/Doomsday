#pragma once
// =====================================================================
//  4GE v1.0 - SAMPLE BANK (file management, never the audio thread): one sample per lane slot. Decoding happens on a background
//  thread; the audio thread only reads an atomic pointer per slot. A replaced sample is kept alive 2 s before it is freed (the audio
//  thread or a preview may still read it). Saved inside the project / preset (state child SAMPLES, gzipped floats).
// =====================================================================
#include "../DSP/Sources/Sources.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <atomic>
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
        const auto n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * maxSeconds));
        if (n < 4) { error = "empty"; return {}; }
        juce::AudioBuffer<float> b ((int) std::max (1u, r->numChannels), n);
        r->read (&b, 0, n, 0, true, true);
        auto d = std::make_shared<Data>();
        d->rate = r->sampleRate; d->name = f.getFileNameWithoutExtension(); d->x.assign ((size_t) n, 0.f);
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = 0; i < n; ++i) d->x[(size_t) i] += b.getSample (c, i) / (float) b.getNumChannels();
        return d;
    }

    class Bank : private juce::Timer
    {
    public:
        Bank() { for (auto& p : live) p.store (nullptr); }
        ~Bank() override { stopTimer(); for (auto& p : live) p.store (nullptr); }

        // the audio thread: the slot's sample (or nullptr)
        const Data* audio (int slot) const { return live[(size_t) slot].load (std::memory_order_acquire); }

        void set (int slot, std::shared_ptr<Data> d)
        {
            const juce::ScopedLock sl (lock);
            auto& o = owned[(size_t) slot];
            if (o != nullptr) { grave.push_back ({ juce::Time::getMillisecondCounterHiRes(), o }); startTimer (500); }
            o = std::move (d);
            live[(size_t) slot].store (o.get(), std::memory_order_release);
            ++serial;
        }
        void clear (int slot) { set (slot, nullptr); }
        void clearAll() { for (int k = 0; k < lane::numSlots; ++k) if (get (k) != nullptr) clear (k); }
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
            juce::WeakReference<Bank> weak (this);
            juce::Thread::launch ([weak, slot, f, done]
            {
                juce::String err;
                auto d = decode (f, err);
                juce::MessageManager::callAsync ([weak, slot, d, err, done]
                {
                    if (auto* b = weak.get()) { if (d != nullptr) b->set (slot, d); if (done) done (d != nullptr, err); }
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
                    juce::MemoryOutputStream mo;
                    { juce::GZIPCompressorOutputStream gz (mo, 6); gz.write (d->x.data(), d->x.size() * sizeof (float)); }
                    juce::ValueTree s ("S");
                    s.setProperty ("slot", k, nullptr); s.setProperty ("name", d->name, nullptr); s.setProperty ("rate", d->rate, nullptr);
                    s.setProperty ("n", (int) d->x.size(), nullptr); s.setProperty ("data", mo.getMemoryBlock().toBase64Encoding(), nullptr);
                    t.appendChild (s, nullptr);
                }
            return t;
        }
        void fromTree (const juce::ValueTree& t)
        {
            std::array<bool, lane::numSlots> got {};
            for (auto s : t)
            {
                const int k = (int) s.getProperty ("slot", -1), n = (int) s.getProperty ("n", 0);
                if (k < 0 || k >= lane::numSlots || n < 4) continue;
                juce::MemoryBlock z; if (! z.fromBase64Encoding (s.getProperty ("data").toString())) continue;
                juce::MemoryInputStream mi (z, false);
                juce::GZIPDecompressorInputStream gz (mi);
                auto d = std::make_shared<Data>();
                d->x.assign ((size_t) n, 0.f); d->rate = (double) s.getProperty ("rate", 44100.0); d->name = s.getProperty ("name").toString();
                if (gz.read (d->x.data(), n * (int) sizeof (float)) != n * (int) sizeof (float)) continue;
                set (k, d); got[(size_t) k] = true;
            }
            for (int k = 0; k < lane::numSlots; ++k) if (! got[(size_t) k] && get (k) != nullptr) clear (k);
        }
    private:
        void timerCallback() override
        {
            const juce::ScopedLock sl (lock);
            const double now = juce::Time::getMillisecondCounterHiRes();
            grave.erase (std::remove_if (grave.begin(), grave.end(), [now] (auto& g) { return now - g.first > 2000.0; }), grave.end());
            if (grave.empty()) stopTimer();
        }
        juce::CriticalSection lock;
        std::array<std::shared_ptr<Data>, lane::numSlots> owned;
        std::array<std::atomic<const Data*>, lane::numSlots> live;
        std::vector<std::pair<double, std::shared_ptr<Data>>> grave;
        std::atomic<int> serial { 0 };
        JUCE_DECLARE_WEAK_REFERENCEABLE (Bank)
    };
}
