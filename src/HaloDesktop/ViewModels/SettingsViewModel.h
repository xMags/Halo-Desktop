#pragma once

#include "SettingsViewModel.g.h"
#include "Services/AppServices.h"
#include "Services/BuildInfoReader.h"
#include "Services/ServiceInterfaces.h"
#include "Services/ThemeService.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <winrt/Microsoft.UI.Xaml.Data.h>

namespace winrt::HaloDesktop::implementation
{
    struct SettingsViewModel : SettingsViewModelT<SettingsViewModel>
    {
        explicit SettingsViewModel(::HaloDesktop::Services::AppServices const& services);
        ~SettingsViewModel();
        [[nodiscard]] winrt::hstring UserName() const;
        [[nodiscard]] winrt::hstring DisplayName() const;
        [[nodiscard]] winrt::hstring SignedInLine() const;
        [[nodiscard]] winrt::hstring AccountRoleLine() const;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility SignedInAccountVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility DeviceAccountVisibility() const noexcept;
        [[nodiscard]] winrt::hstring VersionLine() const;
        [[nodiscard]] winrt::hstring ServerStatusLine() const;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility ServerCheckingVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility ServerConnectedVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility ServerUnavailableVisibility() const noexcept;
        [[nodiscard]] winrt::hstring AccountNoticeText() const;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility AccountNoticeVisibility() const noexcept;
        // Shown when the account's synced settings could not be read.
        [[nodiscard]] winrt::hstring SettingsNoticeText() const;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility SettingsNoticeVisibility() const noexcept;
        [[nodiscard]] double SubtitleSize() const noexcept;
        void SubtitleSize(double value);
        [[nodiscard]] winrt::hstring SubtitleSizeLabel() const;
        [[nodiscard]] winrt::hstring PreviewText() const;
        [[nodiscard]] double PreviewFontSize() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Media::FontFamily PreviewFontFamily() const;
        [[nodiscard]] std::int32_t FontIndex() const noexcept;
        [[nodiscard]] std::int32_t OutlineIndex() const noexcept;
        [[nodiscard]] bool IsDefaultFont() const noexcept;
        [[nodiscard]] bool IsSystemFont() const noexcept;
        [[nodiscard]] bool IsSerifFont() const noexcept;
        [[nodiscard]] bool IsMonoFont() const noexcept;
        [[nodiscard]] bool IsNoOutline() const noexcept;
        [[nodiscard]] bool IsThinOutline() const noexcept;
        [[nodiscard]] bool IsNormalOutline() const noexcept;
        [[nodiscard]] bool IsThickOutline() const noexcept;
        [[nodiscard]] std::int32_t AudioLanguageIndex() const noexcept;
        void AudioLanguageIndex(std::int32_t value);
        [[nodiscard]] std::int32_t SubtitleLanguageIndex() const noexcept;
        void SubtitleLanguageIndex(std::int32_t value);
        [[nodiscard]] Microsoft::UI::Xaml::Visibility PreviewOutlineVisibility() const noexcept;
        [[nodiscard]] double PreviewOutlineOffset() const noexcept;
        [[nodiscard]] double PreviewOutlineNegativeOffset() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility PreviewShadowVisibility() const noexcept;
        [[nodiscard]] double PreviewShadowOffset() const noexcept;
        [[nodiscard]] bool AutoplayNext() const noexcept;
        void AutoplayNext(bool value);
        [[nodiscard]] bool SubtitleShadow() const noexcept;
        void SubtitleShadow(bool value);
        [[nodiscard]] bool SubtitleTrackStyling() const noexcept;
        void SubtitleTrackStyling(bool value);
        [[nodiscard]] bool ResumePlayback() const noexcept;
        void ResumePlayback(bool value);
        [[nodiscard]] bool HardwareDecoding() const noexcept;
        void HardwareDecoding(bool value);
        [[nodiscard]] bool DiscordPresence() const noexcept;
        void DiscordPresence(bool value);
        // The window's translucent (acrylic) ground on this PC; applied at once.
        [[nodiscard]] bool TranslucentWindow() const noexcept;
        void TranslucentWindow(bool value);
        // Windows can draw it here; the switch is unavailable otherwise.
        [[nodiscard]] bool TranslucentWindowSupported() const noexcept;
        void Refresh();
        void ProbeHealth();
        void CancelHealthProbe();
        [[nodiscard]] bool IsLightTheme() const noexcept;
        [[nodiscard]] bool IsDarkTheme() const noexcept;
        [[nodiscard]] bool IsSystemTheme() const noexcept;
        void SetTheme(std::int32_t index);
        void SetFont(std::int32_t index);
        void SetOutline(std::int32_t index);
        void SignOut();
        void SignInToSync();
        winrt::event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
        void PropertyChanged(winrt::event_token const& token) noexcept;

        // The signed-in account's picture fingerprint, empty without one.
        [[nodiscard]] winrt::hstring AccountPictureVersion() const;
        [[nodiscard]] winrt::hstring AccountUserId() const;

    private:
        enum class HealthState
        {
            Checking,
            Connected,
            Unavailable,
        };

        winrt::Windows::Foundation::IAsyncAction LoadAsync();
        winrt::Windows::Foundation::IAsyncAction ProbeHealthAsync(std::uint64_t version);
        winrt::Windows::Foundation::IAsyncAction ReadBuildInfoAsync();
        winrt::Windows::Foundation::IAsyncAction RunSignOutAsync();
        void RaiseAccountIdentity();
        void RaisePreviewMetrics();
        void Raise(wchar_t const* propertyName);
        void ReadSyncedSettings();
        void SubscribeToServiceChanges();
        void OnProfileChanged();

        std::shared_ptr<::HaloDesktop::Services::ISessionService> m_session;
        std::shared_ptr<::HaloDesktop::Services::NavigationService> m_navigation;
        std::shared_ptr<::HaloDesktop::Services::ThemeService> m_theme;
        std::shared_ptr<::HaloDesktop::Shell::WindowBackdropService> m_windowBackdrop;
        std::shared_ptr<::HaloDesktop::Services::SettingsSyncService> m_settings;
        std::shared_ptr<::HaloDesktop::Services::PlaybackPreferences> m_playbackPreferences;
        std::shared_ptr<::HaloDesktop::Services::DiscordPresenceService> m_discordPresenceService;
        std::shared_ptr<::HaloDesktop::Playback::IPlaybackEngine> m_playback;
        winrt::hstring m_userName;
        winrt::hstring m_accountNoticeText;
        winrt::hstring m_settingsNoticeText;
        winrt::hstring m_serverStatusLine{ L"CHECKING…" };
        std::optional<::HaloDesktop::Services::BuildInfo> m_buildInfo;
        double m_subtitleSize{ 100.0 };
        std::int32_t m_fontIndex{};
        std::int32_t m_outlineIndex{ 1 };
        std::int32_t m_audioLanguageIndex{ 2 };
        std::int32_t m_subtitleLanguageIndex{};
        bool m_accountNoticeVisible{};
        bool m_settingsNoticeVisible{};
        bool m_buildInfoRequested{};
        bool m_autoplayNext{ true };
        bool m_subtitleShadow{ true };
        bool m_subtitleTrackStyling{ true };
        bool m_resumePlayback{ true };
        bool m_hardwareDecoding{};
        bool m_discordPresence{ true };
        HealthState m_healthState{ HealthState::Checking };
        std::uint64_t m_loadVersion{};
        std::uint64_t m_healthRequestVersion{};
        std::uint64_t m_settingsRevertedToken{};
        ::HaloDesktop::Services::IdentityChangedToken m_profileChangedToken{};
        winrt::event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}
