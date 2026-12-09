#pragma once

#include "AddonsPage.g.h"
#include "Services/AddonRowPolicy.h"

#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Navigation.h>
#include <winrt/Windows.Foundation.h>

namespace winrt::HaloDesktop::implementation
{
    struct AddonsPage : AddonsPageT<AddonsPage>
    {
        AddonsPage();
        [[nodiscard]] winrt::HaloDesktop::AddonsViewModel ViewModel() const;
        // `add` opens the page with the caret in the box that adds an addon.
        void OnNavigatedTo(Microsoft::UI::Xaml::Navigation::NavigationEventArgs const& args);
        void OnLoaded(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnUnloaded(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAddAddonClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAddonUrlKeyDown(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);
        void OnRetryClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnDeleteAddonClick(winrt::Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnInstallForEveryoneClick(winrt::Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAddonDragStarting(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Controls::DragItemsStartingEventArgs const& args);
        void OnAddonDragCompleted(Microsoft::UI::Xaml::Controls::ListViewBase const& sender, Microsoft::UI::Xaml::Controls::DragItemsCompletedEventArgs const& args);
        void OnAddonRowContextRequested(Microsoft::UI::Xaml::UIElement const& sender, Microsoft::UI::Xaml::Input::ContextRequestedEventArgs const& args);

    private:
        void FocusAddFieldWhenLaidOut();
        winrt::fire_and_forget ShowDeleteAddonDialog(winrt::hstring id);
        winrt::fire_and_forget ShowInstallForEveryoneDialog(winrt::hstring id);
        [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::ContentDialog MakeConfirmation(
            ::HaloDesktop::Services::ConfirmationCopy const& copy);

        winrt::HaloDesktop::AddonsViewModel m_viewModel{ nullptr };
        // Set by OnNavigatedTo, acted on once the page is laid out.
        bool m_focusAddField{};
        bool m_loaded{};
    };
}

namespace winrt::HaloDesktop::factory_implementation
{
    struct AddonsPage : AddonsPageT<AddonsPage, implementation::AddonsPage>
    {
    };
}
