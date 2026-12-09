#pragma once

#include <functional>
#include <winrt/HaloDesktop.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Navigation.h>
#include <winrt/Windows.Foundation.h>

namespace HaloDesktop::Services
{
    enum class Page
    {
        Home,
        Search,
        Library,
        History,
        Catalog,
        Detail,
        // A person's films and series, opened from a title or from Search.
        Person,
        Sources,
        Downloads,
        Addons,
        Settings,
        Login,
        Player,
    };

    class NavigationService final
    {
    public:
        using RouteChangedHandler = std::function<void(Page)>;

        NavigationService() = default;
        ~NavigationService();

        NavigationService(NavigationService const&) = delete;
        NavigationService& operator=(NavigationService const&) = delete;
        NavigationService(NavigationService&&) = delete;
        NavigationService& operator=(NavigationService&&) = delete;

        void AttachShellFrame(winrt::Microsoft::UI::Xaml::Controls::Frame const& frame);
        void AttachOverlayFrame(winrt::Microsoft::UI::Xaml::Controls::Frame const& frame);
        // The sheet layer draws over the shell without replacing it, so the page
        // the sheet was opened from keeps rendering, and its scroll position, behind.
        void AttachSheetFrame(winrt::Microsoft::UI::Xaml::Controls::Frame const& frame);
        void Detach() noexcept;

        // How the shell's page change is drawn. Default is the page's own
        // theme transition; None leaves the motion to the pages, for an
        // arrival that animates itself (Home's search box flying into Search).
        enum class PageTransition
        {
            Default,
            None,
        };

        bool GoTo(
            Page page,
            winrt::Windows::Foundation::IInspectable const& parameter = nullptr,
            PageTransition transition = PageTransition::Default);
        bool GoBack();
        bool ShowOverlay(
            Page page,
            winrt::Windows::Foundation::IInspectable const& parameter = nullptr);
        bool CloseOverlay();
        bool ShowSheet(
            Page page,
            winrt::Windows::Foundation::IInspectable const& parameter = nullptr);
        bool CloseSheet();

        [[nodiscard]] bool CanGoBack() const noexcept;
        [[nodiscard]] Page CurrentPage() const noexcept;
        [[nodiscard]] Page CurrentOverlayPage() const noexcept;
        // The section a title page, a person page or a See all page was reached
        // from: the newest page behind the current one on the shell's back stack
        // that is none of these,
        // or Home when there is none. The reference keeps the rail on the root of
        // its screen stack, which is that section.
        [[nodiscard]] Page SectionBehindCurrentPage() const;
        [[nodiscard]] bool IsOverlayOpen() const noexcept;
        [[nodiscard]] bool IsSheetOpen() const noexcept;
        void SetRouteChangedHandler(RouteChangedHandler handler);

    private:
        void OnNavigated(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::Navigation::NavigationEventArgs const& args);

        winrt::Microsoft::UI::Xaml::Controls::Frame m_shellFrame{ nullptr };
        winrt::Microsoft::UI::Xaml::Controls::Frame m_overlayFrame{ nullptr };
        winrt::Microsoft::UI::Xaml::Controls::Frame m_sheetFrame{ nullptr };
        winrt::Microsoft::UI::Xaml::Controls::Frame::Navigated_revoker m_shellNavigatedRevoker{};
        RouteChangedHandler m_routeChangedHandler;
        Page m_currentPage{ Page::Home };
        Page m_currentOverlayPage{ Page::Login };
        bool m_overlayOpen{};
        bool m_sheetOpen{};
    };

    // Resuming a continue-watching entry lands on the title's own page with the
    // source sheet over it, so closing the sheet leaves the viewer somewhere they
    // can act rather than back where they started. Free rather than a member: the
    // service routes pages, and this is one particular model's route.
    void OpenContinueItem(
        NavigationService& navigation,
        winrt::HaloDesktop::ContinueItem const& item);
}
