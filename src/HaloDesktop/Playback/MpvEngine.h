#pragma once

#include "Playback/IPlaybackEngine.h"
#include "Playback/PlaybackLineSampler.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <winrt/Microsoft.UI.Dispatching.h>

namespace HaloDesktop::Services
{
    class PlaybackPreferences;
}

namespace HaloDesktop::Playback
{
    class MpvClient;
    struct MpvCommandFailure;
    struct PlaybackUpdate;

    // UI-thread-only adapter that keeps libmpv behind the player engine contract.
    class MpvEngine final : public IPlaybackEngine, public std::enable_shared_from_this<MpvEngine>
    {
    public:
        explicit MpvEngine(std::shared_ptr<::HaloDesktop::Services::PlaybackPreferences> preferences);
        ~MpvEngine() override;

        MpvEngine(MpvEngine const&) = delete;
        MpvEngine& operator=(MpvEngine const&) = delete;
        MpvEngine(MpvEngine&&) = delete;
        MpvEngine& operator=(MpvEngine&&) = delete;

        void Start() override;
        void Stop() noexcept override;
        void Open(PlaybackSource source) override;
        void Replay() override;
        void AttachVideoSurface(VideoSurfaceSize size, VideoSwapChainHandler handler) override;
        void SetVideoSurfaceSize(VideoSurfaceSize size) override;
        void DetachVideoSurface() noexcept override;
        void SetPaused(bool paused) override;
        void SeekAbsolute(double seconds) override;
        void SeekRelative(double seconds) override;
        void SetVolume(double volume) override;
        void SetSpeed(double speed) override;
        void SetAudioTrack(std::int64_t id) override;
        void SetSubtitleTrack(std::optional<std::int64_t> id) override;
        void SetSubtitleDelay(double seconds) override;
        void SetAudioDelay(double seconds) override;
        void AddExternalSubtitle(
            std::wstring const& path,
            std::wstring const& identity,
            std::wstring const& displayTitle,
            std::wstring const& language) override;
        void RemoveTrack(std::int64_t id) override;
        void ApplySubtitleStyle(SubtitleStyle const& style) override;
        void SetVideoFit(VideoFitMode mode) override;
        [[nodiscard]] PlaybackState State() const override;
        [[nodiscard]] double DurationNow() const noexcept override;
        PlaybackChangedToken AddChangedHandler(PlaybackChangedHandler handler) override;
        void RemoveChangedHandler(PlaybackChangedToken token) noexcept override;

    private:
        void ApplyUpdate(PlaybackUpdate update);
        // A queued command libmpv refused, answered on the UI thread.
        void ApplyFailedCommand(MpvCommandFailure const& failure);
        // Hands the host panel the swapchain libmpv presents into, or 0 when it
        // is about to go away. Runs on the UI thread and never throws outward.
        void PublishSwapChain(std::uintptr_t address) noexcept;
        void SynchronizeAudioSession();
        void NotifyChanged();
        // Keep the newest commanded position on screen until libmpv restarts at that
        // target, so an older time-pos or restart cannot rewind a rapid scrub.
        void BeginSeek(double targetSeconds) noexcept;
        [[nodiscard]] bool AcceptPosition(double positionSeconds) noexcept;
        // The line measurement of the network file on screen: begun by Open,
        // ended (and recorded) by the next Open or Stop. A file played from disk
        // says nothing about the line and has none.
        void BeginLineSession(bool remote) noexcept;
        void FinishLineSession() noexcept;
        // Runs the one-second sample timer while there is a session and a client.
        void SyncLineTimer() noexcept;
        // Feeds the session; true when the update carried nothing but the cache
        // measurement, which changes nothing the player shows.
        [[nodiscard]] bool SampleLine(PlaybackUpdate const& update);

        std::unique_ptr<MpvClient> m_client;
        std::shared_ptr<::HaloDesktop::Services::PlaybackPreferences> m_preferences;
        PlaybackState m_state;
        std::unordered_map<PlaybackChangedToken, PlaybackChangedHandler> m_handlers;
        PlaybackChangedToken m_nextToken{};
        PlaybackSource m_source;
        VideoSurfaceSize m_surfaceSize;
        VideoSwapChainHandler m_swapChainHandler;
        std::uintptr_t m_publishedSwapChain{};
        bool m_surfaceAttached{};
        std::chrono::steady_clock::time_point m_seekIssuedAt{};
        std::optional<double> m_seekTarget;
        bool m_seekRestarted{};
        // The generations of the latest load and seek handed to the client, so a
        // failure that arrives late for an older one is ignored.
        std::uint64_t m_loadGeneration{};
        std::uint64_t m_seekGeneration{};
        bool m_running{};
        bool m_pausedForCache{};
        // This file's end has been acted on; re-armed by a new file or a seek back.
        bool m_endHandled{};
        std::uint64_t m_audioSessionSerial{};
        SubtitleStyle m_subtitleStyle;
        std::optional<PlaybackLineSampler> m_lineSampler;
        // Created by Start on the UI thread's dispatcher and dropped by Stop; its
        // tick holds only a weak reference to the engine.
        winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_lineTimer{ nullptr };
    };
} // namespace HaloDesktop::Playback
