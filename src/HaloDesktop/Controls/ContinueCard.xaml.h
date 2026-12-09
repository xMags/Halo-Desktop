#pragma once

#include "ContinueCard.g.h"

#include "Controls/CardHoverShadow.h"
#include "Controls/ScrollHoverGate.h"

#include <cstdint>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Web.Http.h>

namespace winrt::HaloDesktop::implementation
{
    // The in-progress twin of PosterCard: 16:9 still instead of 2:3 artwork. It
    // takes the width its slot gives it, never below the layout step's continue
    // width (Home's strip stretches its cards so whole ones fill it), and its
    // still follows that width.
    struct ContinueCard : ContinueCardT<ContinueCard>
    {
        ContinueCard();

        [[nodiscard]] winrt::hstring Title() const;
        void Title(winrt::hstring const& value);
        [[nodiscard]] winrt::hstring Meta() const;
        void Meta(winrt::hstring const& value);
        [[nodiscard]] winrt::hstring Art() const;
        void Art(winrt::hstring const& value);
        [[nodiscard]] winrt::hstring Logo() const;
        void Logo(winrt::hstring const& value);
        [[nodiscard]] winrt::hstring EpisodeTag() const;
        void EpisodeTag(winrt::hstring const& value);
        [[nodiscard]] winrt::hstring TimeLeft() const;
        void TimeLeft(winrt::hstring const& value);
        [[nodiscard]] double Progress() const noexcept;
        void Progress(double value);
        [[nodiscard]] double CardWidth() const noexcept;

        winrt::event_token Click(Microsoft::UI::Xaml::RoutedEventHandler const& handler);
        void Click(winrt::event_token const& token) noexcept;

        void OnLoaded(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnUnloaded(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSizeChanged(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::SizeChangedEventArgs const& args);
        void OnCardClick(winrt::Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnCardPointerEntered(winrt::Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
        void OnCardPointerExited(winrt::Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);

    private:
        void ApplyLayoutMetrics();
        void ApplyWidth(double width);
        void ApplyProgress();
        void SetHovered(bool hovered);
        // Loads m_logo and shows it once decoded, judged and, for a dark mark,
        // inked light (Views/CardLogoLoader). A newer request wins.
        winrt::fire_and_forget ShowLogo();
        void HideLogo();

        winrt::hstring m_title;
        winrt::hstring m_meta;
        winrt::hstring m_art;
        winrt::hstring m_logo;
        std::uint64_t m_logoRequest{};
        winrt::Windows::Web::Http::HttpClient m_logoClient{ nullptr };
        winrt::hstring m_episodeTag;
        winrt::hstring m_timeLeft;
        double m_progress{};
        double m_cardWidth{ 268.0 };
        ::HaloDesktop::Controls::CardHoverShadow m_hoverShadow;
        // Holds the hover back while the list under the card scrolls.
        ::HaloDesktop::Controls::ScrollHoverGate m_hoverGate;
        std::uint64_t m_metricsToken{};
        winrt::event<Microsoft::UI::Xaml::RoutedEventHandler> m_click;
    };
}

namespace winrt::HaloDesktop::factory_implementation
{
    struct ContinueCard : ContinueCardT<ContinueCard, implementation::ContinueCard> {};
}
