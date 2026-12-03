#include "pch.h"
#include "Playback/PlaybackLineSampler.h"

#include <cmath>
#include <numeric>

namespace HaloDesktop::Playback
{
    void PlaybackLineSampler::CacheSpeed(double bytesPerSecond) noexcept
    {
        m_speedBytesPerSecond = std::isfinite(bytesPerSecond) && bytesPerSecond > 0.0 ? bytesPerSecond : 0.0;
    }

    void PlaybackLineSampler::CacheIdleChanged(bool idle) noexcept
    {
        m_cacheIdle = idle;
        if (idle) m_window.clear();
    }

    void PlaybackLineSampler::PlaybackStarted() noexcept
    {
        m_started = true;
    }

    void PlaybackLineSampler::Seeked(Clock::time_point now) noexcept
    {
        m_lastSeek = now;
    }

    void PlaybackLineSampler::PausedForCache(bool paused, Clock::time_point now) noexcept
    {
        if (!paused || !m_started) return;
        if (m_lastSeek && now - *m_lastSeek < SeekStallGrace) return;
        m_stalled = true;
    }

    void PlaybackLineSampler::Tick()
    {
        if (m_cacheIdle)
        {
            m_window.clear();
            return;
        }
        m_window.push_back(m_speedBytesPerSecond * 8.0 / 1'000'000.0);
        if (m_window.size() > SampleWindow) m_window.pop_front();
        if (m_window.size() < SampleWindow) return;
        auto const average = std::accumulate(m_window.begin(), m_window.end(), 0.0) / static_cast<double>(SampleWindow);
        if (average > m_peakMbps) m_peakMbps = average;
    }

    PlaybackLineSampler::Session PlaybackLineSampler::Result() const noexcept
    {
        return { m_peakMbps, m_stalled };
    }
}
