#include "pch.h"
#include "ViewModels/SettingsViewModel.h"
#include "Services/DiscordPresence.h"
#include "Playback/IPlaybackEngine.h"
#if __has_include("SettingsViewModel.g.cpp")
#include "SettingsViewModel.g.cpp"
#endif

#include "Services/AccountLabelPolicy.h"
#include "Services/BuildInfoPolicy.h"
#include "Services/NavigationService.h"
#include "Services/PlaybackPreferences.h"
#include "Services/SettingsSyncService.h"
#include "Shell/WindowBackdropService.h"
#include "ViewModels/ObservableHelper.h"
#include "ViewModels/SubtitlePreviewMetrics.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <sstream>
#include <string>
#include <utility>
#include <winrt/Windows.Foundation.h>

namespace
{
    auto const Visible = winrt::Microsoft::UI::Xaml::Visibility::Visible;
    auto const Collapsed = winrt::Microsoft::UI::Xaml::Visibility::Collapsed;

    winrt::Microsoft::UI::Xaml::Visibility VisibleWhen(bool condition) noexcept
    {
        return condition ? Visible : Collapsed;
    }
}

namespace winrt::HaloDesktop::implementation
{
    SettingsViewModel::SettingsViewModel(::HaloDesktop::Services::AppServices const& services)
        : m_session(services.Session),
          m_navigation(services.Navigation),
          m_theme(services.Theme),
          m_windowBackdrop(services.WindowBackdrop),
          m_settings(services.SettingsSync),
          m_playbackPreferences(services.PlaybackPreferences),
          m_discordPresenceService(services.DiscordPresence),
          m_playback(services.Playback)
    {
        if (!m_playbackPreferences || !m_discordPresenceService || !m_playback)
        {
            throw std::invalid_argument{ "SettingsViewModel requires local integration preferences." };
        }
        m_resumePlayback=m_playbackPreferences->ResumeEnabled();
        m_hardwareDecoding=m_playbackPreferences->HardwareDecodingEnabled();
        m_discordPresence=m_playbackPreferences->DiscordPresenceEnabled();
        Refresh();
    }
    SettingsViewModel::~SettingsViewModel()
    {
        if (m_settingsRevertedToken != 0) m_settings->RemoveRevertedHandler(m_settingsRevertedToken);
        if (m_profileChangedToken != 0) m_session->RemoveProfileChangedHandler(m_profileChangedToken);
    }
    winrt::hstring SettingsViewModel::UserName() const { return m_userName; }
    winrt::hstring SettingsViewModel::DisplayName() const
    {
        if (m_session->Mode() == ::HaloDesktop::Services::SessionMode::Device)
        {
            return winrt::hstring{ ::HaloDesktop::Services::DeviceAccountName };
        }
        return winrt::hstring{ ::HaloDesktop::Services::AccountDisplayName(std::wstring_view{ m_userName }) };
    }
    winrt::hstring SettingsViewModel::SignedInLine() const { return m_userName; }
    Microsoft::UI::Xaml::Visibility SettingsViewModel::SignedInAccountVisibility() const noexcept
    {
        return VisibleWhen(m_session->Mode() != ::HaloDesktop::Services::SessionMode::Device);
    }
    Microsoft::UI::Xaml::Visibility SettingsViewModel::DeviceAccountVisibility() const noexcept
    {
        return VisibleWhen(m_session->Mode() == ::HaloDesktop::Services::SessionMode::Device);
    }
    void SettingsViewModel::SignInToSync()
    {
        // The sign-in screen opens over Halo without an account; "Back to
        // Halo" there closes it with nothing changed.
        if (m_session->Mode() != ::HaloDesktop::Services::SessionMode::Device) return;
        m_navigation->ShowOverlay(::HaloDesktop::Services::Page::Login);
    }
    winrt::hstring SettingsViewModel::AccountRoleLine() const
    {
        if (m_session->Mode() == ::HaloDesktop::Services::SessionMode::Device)
        {
            return winrt::hstring{ ::HaloDesktop::Services::DeviceAccountLabel };
        }
        // The same caption the shell's account button shows.
        auto const plan = m_session->Plan();
        return winrt::hstring{ ::HaloDesktop::Services::AccountLabel(::HaloDesktop::Services::AccountLabelInput{
            .IsAdmin = m_session->IsAdmin(),
            .Plan = plan ? std::wstring_view{ *plan } : std::wstring_view{},
        }) };
    }
    winrt::hstring SettingsViewModel::VersionLine() const
    {
        ::HaloDesktop::Services::BuildInfoLineInput input;
        input.Loaded = m_buildInfo.has_value();
        if (m_buildInfo)
        {
            input.App = m_buildInfo->App;
            input.Mpv = m_buildInfo->Mpv;
        }
        return winrt::hstring{ ::HaloDesktop::Services::BuildInfoLine(input) };
    }
    winrt::hstring SettingsViewModel::AccountPictureVersion() const
    {
        return m_session->IsSignedIn() ? m_session->AvatarVersion().value_or(winrt::hstring{}) : winrt::hstring{};
    }
    winrt::hstring SettingsViewModel::AccountUserId() const { return m_session->UserId(); }
    winrt::hstring SettingsViewModel::ServerStatusLine() const { return m_serverStatusLine; }
    Microsoft::UI::Xaml::Visibility SettingsViewModel::ServerCheckingVisibility() const noexcept { return VisibleWhen(m_healthState == HealthState::Checking); }
    Microsoft::UI::Xaml::Visibility SettingsViewModel::ServerConnectedVisibility() const noexcept { return VisibleWhen(m_healthState == HealthState::Connected); }
    Microsoft::UI::Xaml::Visibility SettingsViewModel::ServerUnavailableVisibility() const noexcept { return VisibleWhen(m_healthState == HealthState::Unavailable); }
    winrt::hstring SettingsViewModel::AccountNoticeText() const { return m_accountNoticeText; }
    Microsoft::UI::Xaml::Visibility SettingsViewModel::AccountNoticeVisibility() const noexcept { return VisibleWhen(m_accountNoticeVisible); }
    winrt::hstring SettingsViewModel::SettingsNoticeText() const { return m_settingsNoticeText; }
    Microsoft::UI::Xaml::Visibility SettingsViewModel::SettingsNoticeVisibility() const noexcept { return VisibleWhen(m_settingsNoticeVisible); }
    double SettingsViewModel::SubtitleSize() const noexcept { return m_subtitleSize; }
    void SettingsViewModel::SubtitleSize(double value)
    {
        auto const next = std::clamp(value, 50.0, 200.0);
        if (std::abs(next - m_subtitleSize) < 0.01) return;
        m_subtitleSize = next;
        m_settings->SubtitleScalePercent(static_cast<std::int32_t>(std::lround(next)));
        Raise(L"SubtitleSize");
        Raise(L"SubtitleSizeLabel");
        Raise(L"PreviewFontSize");
        RaisePreviewMetrics();
    }
    winrt::hstring SettingsViewModel::SubtitleSizeLabel() const
    {
        std::wostringstream label;
        label << static_cast<std::int32_t>(std::lround(m_subtitleSize)) << L"%";
        return winrt::hstring(label.str());
    }
    winrt::hstring SettingsViewModel::PreviewText() const { return L"Subtitle preview text"; }
    double SettingsViewModel::PreviewFontSize() const noexcept { return ::HaloDesktop::ViewModels::SubtitlePreviewFontSize(m_subtitleSize); }
    Microsoft::UI::Xaml::Media::FontFamily SettingsViewModel::PreviewFontFamily() const
    {
        if (m_fontIndex == 2) return Microsoft::UI::Xaml::Media::FontFamily{ L"Georgia" };
        if (m_fontIndex == 3) return Microsoft::UI::Xaml::Media::FontFamily{ L"ms-appx:///Assets/Fonts/JetBrainsMono-Regular.ttf#JetBrains Mono" };
        // Default hands the face to the engine, which lands on a system sans. The preview
        // shows that face rather than pretending it knows what a styled track will pick.
        return Microsoft::UI::Xaml::Media::FontFamily{ L"Segoe UI Variable Text" };
    }
    std::int32_t SettingsViewModel::FontIndex() const noexcept { return m_fontIndex; }
    std::int32_t SettingsViewModel::OutlineIndex() const noexcept { return m_outlineIndex; }
    bool SettingsViewModel::IsDefaultFont() const noexcept { return m_fontIndex == 0; }
    bool SettingsViewModel::IsSystemFont() const noexcept { return m_fontIndex == 1; }
    bool SettingsViewModel::IsSerifFont() const noexcept { return m_fontIndex == 2; }
    bool SettingsViewModel::IsMonoFont() const noexcept { return m_fontIndex == 3; }
    bool SettingsViewModel::IsNoOutline() const noexcept { return m_outlineIndex == 0; }
    bool SettingsViewModel::IsThinOutline() const noexcept { return m_outlineIndex == 1; }
    bool SettingsViewModel::IsNormalOutline() const noexcept { return m_outlineIndex == 2; }
    bool SettingsViewModel::IsThickOutline() const noexcept { return m_outlineIndex == 3; }
    std::int32_t SettingsViewModel::AudioLanguageIndex() const noexcept { return m_audioLanguageIndex; }
    void SettingsViewModel::AudioLanguageIndex(std::int32_t value)
    {
        if (value < 0 || value > 4 || value == m_audioLanguageIndex) return;
        m_audioLanguageIndex = value;
        static constexpr wchar_t const* values[] = { L"eng", L"jpn", L"ger", L"spa", nullptr };
        m_settings->PreferredAudioLanguage(values[value] ? std::optional<winrt::hstring>{ values[value] } : std::nullopt);
        Raise(L"AudioLanguageIndex");
    }
    std::int32_t SettingsViewModel::SubtitleLanguageIndex() const noexcept { return m_subtitleLanguageIndex; }
    void SettingsViewModel::SubtitleLanguageIndex(std::int32_t value)
    {
        if (value < 0 || value > 4 || value == m_subtitleLanguageIndex) return;
        m_subtitleLanguageIndex = value;
        static constexpr wchar_t const* values[] = { nullptr, L"eng", L"jpn", L"ger", L"spa" };
        m_settings->PreferredSubtitleLanguage(values[value] ? std::optional<winrt::hstring>{ values[value] } : std::nullopt);
        Raise(L"SubtitleLanguageIndex");
    }
    Microsoft::UI::Xaml::Visibility SettingsViewModel::PreviewOutlineVisibility() const noexcept { return VisibleWhen(m_outlineIndex > 0); }
    double SettingsViewModel::PreviewOutlineOffset() const noexcept
    {
        // Border width follows the caption size the way libass scales its outline with
        // the font, so the preview keeps telling the truth as the size slider moves.
        return ::HaloDesktop::ViewModels::SubtitlePreviewOutlineOffset(
            static_cast<std::size_t>(std::clamp(m_outlineIndex, 0, 3)), m_subtitleSize);
    }
    double SettingsViewModel::PreviewOutlineNegativeOffset() const noexcept { return -PreviewOutlineOffset(); }
    Microsoft::UI::Xaml::Visibility SettingsViewModel::PreviewShadowVisibility() const noexcept { return VisibleWhen(m_subtitleShadow); }
    double SettingsViewModel::PreviewShadowOffset() const noexcept { return ::HaloDesktop::ViewModels::SubtitlePreviewShadowOffset(m_subtitleSize); }
    bool SettingsViewModel::AutoplayNext() const noexcept { return m_autoplayNext; }
    void SettingsViewModel::AutoplayNext(bool value) { if (m_autoplayNext != value) { m_autoplayNext = value; m_settings->AutoplayNextEpisode(value); Raise(L"AutoplayNext"); } }
    bool SettingsViewModel::SubtitleShadow() const noexcept { return m_subtitleShadow; }
    void SettingsViewModel::SubtitleShadow(bool value) { if (m_subtitleShadow != value) { m_subtitleShadow = value; m_settings->SubtitleShadow(value); Raise(L"SubtitleShadow"); Raise(L"PreviewShadowVisibility"); } }
    bool SettingsViewModel::SubtitleTrackStyling() const noexcept { return m_subtitleTrackStyling; }
    void SettingsViewModel::SubtitleTrackStyling(bool value) { if (m_subtitleTrackStyling != value) { m_subtitleTrackStyling = value; m_settings->SubtitleTrackStyling(value); Raise(L"SubtitleTrackStyling"); } }
    bool SettingsViewModel::ResumePlayback() const noexcept { return m_resumePlayback; }
    // These setters run from two-way toggle bindings, where an exception would
    // end the app. A preference file that cannot be read or written is left as
    // it was and the change is simply not saved.
    void SettingsViewModel::ResumePlayback(bool value) { if (m_resumePlayback != value) { m_resumePlayback = value; try { m_playbackPreferences->ResumeEnabled(value); } catch (...) {} Raise(L"ResumePlayback"); } }
    bool SettingsViewModel::HardwareDecoding() const noexcept { return m_hardwareDecoding; }
    void SettingsViewModel::HardwareDecoding(bool value) { if (m_hardwareDecoding != value) { m_hardwareDecoding = value; try { m_playbackPreferences->HardwareDecodingEnabled(value); } catch (...) {} Raise(L"HardwareDecoding"); } }
    bool SettingsViewModel::DiscordPresence() const noexcept { return m_discordPresence; }
    void SettingsViewModel::DiscordPresence(bool value)
    {
        if (m_discordPresence == value) return;
        m_discordPresence = value;
        try
        {
            m_playbackPreferences->DiscordPresenceEnabled(value);
        }
        catch (...)
        {
        }
        m_discordPresenceService->SetEnabled(value);
        if (value) m_discordPresenceService->Update(m_playback->State());
        Raise(L"DiscordPresence");
    }
    bool SettingsViewModel::TranslucentWindow() const noexcept
    {
        return m_windowBackdrop && m_windowBackdrop->Enabled();
    }
    void SettingsViewModel::TranslucentWindow(bool value)
    {
        if (!m_windowBackdrop || m_windowBackdrop->Enabled() == value) return;
        m_windowBackdrop->SetEnabled(value);
        Raise(L"TranslucentWindow");
    }
    bool SettingsViewModel::TranslucentWindowSupported() const noexcept
    {
        return m_windowBackdrop && ::HaloDesktop::Shell::WindowBackdropService::IsSupported();
    }
    void SettingsViewModel::Refresh()
    {
        m_accountNoticeVisible = false;
        m_accountNoticeText.clear();
        m_discordPresence = m_playbackPreferences->DiscordPresenceEnabled();
        m_discordPresenceService->SetEnabled(m_discordPresence);
        m_userName = m_session->UserName();
        RaiseAccountIdentity();
        Raise(L"DiscordPresence");
        Raise(L"AccountNoticeText");
        Raise(L"AccountNoticeVisibility");
        if (!m_buildInfoRequested)
        {
            m_buildInfoRequested = true;
            static_cast<void>(ReadBuildInfoAsync());
        }
        static_cast<void>(LoadAsync());
        ProbeHealth();
    }
    void SettingsViewModel::ProbeHealth()
    {
        auto const version = ++m_healthRequestVersion;
        // No server is asked without an account; the section shows none.
        if (m_session->Mode() == ::HaloDesktop::Services::SessionMode::Device)
        {
            return;
        }
        if (m_healthState != HealthState::Connected)
        {
            m_healthState = HealthState::Checking;
            m_serverStatusLine = L"CHECKING…";
            Raise(L"ServerStatusLine");
            Raise(L"ServerCheckingVisibility");
            Raise(L"ServerConnectedVisibility");
            Raise(L"ServerUnavailableVisibility");
        }
        static_cast<void>(ProbeHealthAsync(version));
    }
    void SettingsViewModel::CancelHealthProbe()
    {
        ++m_healthRequestVersion;
    }

    bool SettingsViewModel::IsLightTheme() const noexcept
    {
        return m_theme->Preference() == ::HaloDesktop::Services::ThemePreference::Light;
    }
    bool SettingsViewModel::IsDarkTheme() const noexcept
    {
        return m_theme->Preference() == ::HaloDesktop::Services::ThemePreference::Dark;
    }
    bool SettingsViewModel::IsSystemTheme() const noexcept
    {
        return m_theme->Preference() == ::HaloDesktop::Services::ThemePreference::System;
    }
    void SettingsViewModel::SetTheme(std::int32_t index)
    {
        using ::HaloDesktop::Services::ThemePreference;
        if (index < 0 || index > 2) return;
        m_theme->SetPreference(static_cast<ThemePreference>(index));
        Raise(L"IsLightTheme");
        Raise(L"IsDarkTheme");
        Raise(L"IsSystemTheme");
    }
    void SettingsViewModel::SetFont(std::int32_t index)
    {
        if (index < 0 || index > 3 || index == m_fontIndex) return;
        m_fontIndex = index;
        m_settings->SubtitleFontFamily(winrt::hstring{
            ::HaloDesktop::ViewModels::kSubtitleFontFamilies[static_cast<std::size_t>(index)] });
        Raise(L"FontIndex");
        Raise(L"IsDefaultFont");
        Raise(L"IsSystemFont");
        Raise(L"IsSerifFont");
        Raise(L"IsMonoFont");
        Raise(L"PreviewFontFamily");
    }
    void SettingsViewModel::SetOutline(std::int32_t index)
    {
        if (index < 0 || index > 3 || index == m_outlineIndex) return;
        m_outlineIndex = index;
        m_settings->SubtitleOutline(winrt::hstring{
            ::HaloDesktop::ViewModels::kSubtitleOutlines[static_cast<std::size_t>(index)] });
        Raise(L"OutlineIndex");
        Raise(L"IsNoOutline");
        Raise(L"IsThinOutline");
        Raise(L"IsNormalOutline");
        Raise(L"IsThickOutline");
        Raise(L"PreviewOutlineVisibility");
        RaisePreviewMetrics();
    }
    void SettingsViewModel::SignOut()
    {
        CancelHealthProbe();
        static_cast<void>(RunSignOutAsync());
    }
    winrt::Windows::Foundation::IAsyncAction SettingsViewModel::RunSignOutAsync()
    {
        auto lifetime = get_strong();
        auto const uiContext = winrt::apartment_context{};
        bool failed{};
        try
        {
            co_await m_session->SignOutAsync();
        }
        catch (...)
        {
            failed = true;
        }
        co_await uiContext;
        if (failed)
        {
            m_accountNoticeText = L"Halo could not remove the saved session. You are still signed in. Try again.";
            m_accountNoticeVisible = true;
            Raise(L"AccountNoticeText");
            Raise(L"AccountNoticeVisibility");
            co_return;
        }
        m_userName.clear();
        RaiseAccountIdentity();
    }
    winrt::event_token SettingsViewModel::PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler) { return m_propertyChanged.add(handler); }
    void SettingsViewModel::PropertyChanged(winrt::event_token const& token) noexcept { m_propertyChanged.remove(token); }

    void SettingsViewModel::RaiseAccountIdentity()
    {
        Raise(L"UserName");
        Raise(L"DisplayName");
        Raise(L"SignedInLine");
        Raise(L"AccountRoleLine");
        Raise(L"SignedInAccountVisibility");
        Raise(L"DeviceAccountVisibility");
        // Not a bound property: the page redraws the picture when it hears it.
        Raise(L"AccountPicture");
    }

    void SettingsViewModel::RaisePreviewMetrics()
    {
        Raise(L"PreviewOutlineOffset");
        Raise(L"PreviewOutlineNegativeOffset");
        Raise(L"PreviewShadowOffset");
    }

    winrt::Windows::Foundation::IAsyncAction SettingsViewModel::ProbeHealthAsync(std::uint64_t version)
    {
        auto lifetime = get_strong();
        auto const uiContext = winrt::apartment_context{};
        auto const latency = co_await m_session->ProbeHealthAsync();
        co_await uiContext;
        if (version != m_healthRequestVersion)
        {
            co_return;
        }
        if (latency)
        {
            m_healthState = HealthState::Connected;
            m_serverStatusLine = L"CONNECTED · " + winrt::to_hstring(latency->count()) + L" MS";
        }
        else
        {
            m_healthState = HealthState::Unavailable;
            m_serverStatusLine = L"UNREACHABLE";
        }
        Raise(L"ServerStatusLine");
        Raise(L"ServerCheckingVisibility");
        Raise(L"ServerConnectedVisibility");
        Raise(L"ServerUnavailableVisibility");
    }

    winrt::Windows::Foundation::IAsyncAction SettingsViewModel::ReadBuildInfoAsync()
    {
        auto lifetime = get_strong();
        auto const uiContext = winrt::apartment_context{};
        co_await winrt::resume_background();
        auto info = ::HaloDesktop::Services::ReadBuildInfo();
        co_await uiContext;
        m_buildInfo = std::move(info);
        Raise(L"VersionLine");
    }

    winrt::Windows::Foundation::IAsyncAction SettingsViewModel::LoadAsync()
    {
        auto lifetime = get_strong();
        auto const uiContext = winrt::apartment_context{};
        auto const version = ++m_loadVersion;
        m_settingsNoticeVisible = false;
        Raise(L"SettingsNoticeVisibility");
        bool settingsFailed{};
        try
        {
            co_await m_settings->LoadAsync();
        }
        catch (...)
        {
            settingsFailed = true;
        }
        co_await uiContext;
        SubscribeToServiceChanges();
        if (version != m_loadVersion)
        {
            co_return;
        }
        if (!settingsFailed)
        {
            ReadSyncedSettings();
            co_return;
        }
        m_settingsNoticeVisible = true;
        m_settingsNoticeText = L"Synced settings could not be refreshed. Device-local choices remain available.";
        Raise(L"SettingsNoticeText");
        Raise(L"SettingsNoticeVisibility");
    }

    // Subscribed here rather than in the constructor: by the time a load has
    // resumed this object is fully built, so a weak reference to it can be had.
    // Both are removed in the destructor.
    void SettingsViewModel::SubscribeToServiceChanges()
    {
        if (m_settingsRevertedToken == 0)
        {
            // An edit made before the account's settings were read is dropped
            // when none can be had; the page then shows the stored values again.
            m_settingsRevertedToken = m_settings->AddRevertedHandler([weak = get_weak()]()
            {
                if (auto const self = weak.get()) self->ReadSyncedSettings();
            });
        }
        if (m_profileChangedToken == 0)
        {
            // The admin flag can arrive after the account was read, and decides
            // what the account line says.
            m_profileChangedToken = m_session->AddProfileChangedHandler([weak = get_weak()]()
            {
                if (auto const self = weak.get()) self->OnProfileChanged();
            });
        }
    }

    void SettingsViewModel::OnProfileChanged()
    {
        m_userName = m_session->UserName();
        RaiseAccountIdentity();
    }

    void SettingsViewModel::ReadSyncedSettings()
    {
        m_subtitleSize = m_settings->SubtitleScalePercent();
        auto const family = m_settings->SubtitleFontFamily();
        m_fontIndex = static_cast<std::int32_t>(::HaloDesktop::ViewModels::SubtitleFontIndex(family));
        auto const outline = m_settings->SubtitleOutline();
        m_outlineIndex = static_cast<std::int32_t>(::HaloDesktop::ViewModels::SubtitleOutlineIndex(outline));
        m_subtitleShadow = m_settings->SubtitleShadow();
        m_subtitleTrackStyling = m_settings->SubtitleTrackStyling();
        m_autoplayNext = m_settings->AutoplayNextEpisode();
        auto const audio = m_settings->PreferredAudioLanguage();
        m_audioLanguageIndex = !audio ? 4 : *audio == L"jpn" ? 1 : *audio == L"ger" ? 2 : *audio == L"spa" ? 3 : 0;
        auto const subtitles = m_settings->PreferredSubtitleLanguage();
        m_subtitleLanguageIndex = !subtitles ? 0 : *subtitles == L"jpn" ? 2 : *subtitles == L"ger" ? 3 : *subtitles == L"spa" ? 4 : 1;
        Raise(L"SubtitleSize");
        Raise(L"SubtitleSizeLabel");
        Raise(L"PreviewFontFamily");
        Raise(L"PreviewFontSize");
        Raise(L"FontIndex");
        Raise(L"OutlineIndex");
        Raise(L"IsDefaultFont");
        Raise(L"IsSystemFont");
        Raise(L"IsSerifFont");
        Raise(L"IsMonoFont");
        Raise(L"IsNoOutline");
        Raise(L"IsThinOutline");
        Raise(L"IsNormalOutline");
        Raise(L"IsThickOutline");
        Raise(L"PreviewOutlineVisibility");
        Raise(L"PreviewShadowVisibility");
        RaisePreviewMetrics();
        Raise(L"SubtitleShadow");
        Raise(L"SubtitleTrackStyling");
        Raise(L"AutoplayNext");
        Raise(L"AudioLanguageIndex");
        Raise(L"SubtitleLanguageIndex");
    }

    void SettingsViewModel::Raise(wchar_t const* propertyName) { ::HaloDesktop::detail::RaisePropertyChanged(m_propertyChanged, *this, propertyName); }
}
