#pragma once
#include <atomic>

namespace g4
{
    // A publisher may reclaim retired objects only when idle() is true, after it has
    // replaced its live pointer under its writer lock. Live pointer stores/loads and
    // these counters are sequentially consistent. A reader enters before loading live,
    // exits after its last dereference, and never allocates, locks or destroys objects.
    class AudioReaders
    {
    public:
        class Scope
        {
        public:
            explicit Scope (AudioReaders& o) noexcept : owner (o) { owner.readers.fetch_add (1); }
            ~Scope() noexcept { owner.readers.fetch_sub (1); }
            Scope (const Scope&) = delete;
            Scope& operator= (const Scope&) = delete;
        private:
            AudioReaders& owner;
        };

        [[nodiscard]] Scope enter() noexcept { return Scope (*this); }
        bool idle() const noexcept { return readers.load() == 0; }

    private:
        static_assert (std::atomic<unsigned>::is_always_lock_free, "Audio readers must be lock-free");
        std::atomic<unsigned> readers { 0 };
    };
}
