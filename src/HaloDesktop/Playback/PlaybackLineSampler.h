#pragma once

#include <chrono>
#include <cstddef>
#include <deque>
#include <optional>

namespace HaloDesktop::Playback
{
    // Measures the line while a network stream plays, from what mpv reports (the
    // reference's `lineSampler.ts`). The engine feeds it mpv's `cache-speed`
    // (bytes per second), whether the cache is idle (`demuxer-cache-idle`),
    // stalls (`paused-for-cache`), seeks and the start of playback, and calls
    // Tick once a second. No timers or I/O here; UI thread only, like the engine.
    //
    // Only seconds in which the cache was actually filling count: once the cache
    // holds what it wants, the download pauses and the speed says nothing about
    // the line. The reading is the best average over a few consecutive filling
    // seconds, so a single burst is not taken for the line's speed.
    class PlaybackLineSampler final
    {
    public:
        using Clock = std::chrono::steady_clock;

        // One-second samples averaged into one reading.
        static constexpr std::size_t SampleWindow = 5;
        // A stall this soon after a seek is the seek's own refill, not a slow line.
        static constexpr std::chrono::milliseconds SeekStallGrace{ 3000 };

        struct Session final
        {
            // The best averaged reading in megabits per second; 0 when none was taken.
            double PeakMbps{};
            // Playback stopped to buffer after it had started, and not because of a seek.
            bool Stalled{};
        };

        // mpv's `cache-speed`; anything but a positive finite number counts as 0.
        void CacheSpeed(double bytesPerSecond) noexcept;
        // mpv's `demuxer-cache-idle`; an idle cache breaks the run of samples.
        void CacheIdleChanged(bool idle) noexcept;
        // The first frame has played (mpv's playback restart).
        void PlaybackStarted() noexcept;
        void Seeked(Clock::time_point now) noexcept;
        // mpv's `paused-for-cache`.
        void PausedForCache(bool paused, Clock::time_point now) noexcept;
        // One second has passed: takes a sample when the cache is filling.
        void Tick();
        [[nodiscard]] Session Result() const noexcept;

    private:
        double m_speedBytesPerSecond{};
        // Until mpv says otherwise there is no filling cache to measure.
        bool m_cacheIdle{ true };
        bool m_started{};
        std::optional<Clock::time_point> m_lastSeek;
        std::deque<double> m_window;
        double m_peakMbps{};
        bool m_stalled{};
    };
}
