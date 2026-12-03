#pragma once

#include <memory>

namespace HaloDesktop::Services
{
    class DevicePreferencesStore;

    // Device-local playback choices that must be available before synced
    // settings finish loading.
    class PlaybackPreferences final
    {
    public:
        explicit PlaybackPreferences(std::shared_ptr<DevicePreferencesStore> store);

        [[nodiscard]] bool ResumeEnabled() const noexcept;
        void ResumeEnabled(bool value);
        [[nodiscard]] bool HardwareDecodingEnabled() const noexcept;
        void HardwareDecodingEnabled(bool value);
        [[nodiscard]] bool DiscordPresenceEnabled() const noexcept;
        void DiscordPresenceEnabled(bool value);
        // The player fills the window with the picture rather than fitting it.
        [[nodiscard]] bool FillPicture() const noexcept;
        void FillPicture(bool value);
        // What one network stream showed of the line while it played: its best
        // averaged reading and whether it stalled to buffer. Feeds the line speed
        // the sources sheet ranks for. Never throws: a reading that cannot be
        // stored is dropped.
        void RecordLineSession(double peakMbps, bool stalled) noexcept;

    private:
        std::shared_ptr<DevicePreferencesStore> m_store;
    };
}
