#include "pch.h"
#include "Views/AddonsPage.xaml.h"
#if __has_include("AddonsPage.g.cpp")
#include "AddonsPage.g.cpp"
#endif

#include "App.xaml.h"
#include "Controls/SmoothWheelScroll.h"
#include "ViewModels/AddonsViewModel.h"
#include "Views/PageDialog.h"

#include <cstdint>
#include <vector>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.System.h>

namespace winrt::HaloDesktop::implementation
{
    AddonsPage::AddonsPage()
        : m_viewModel(winrt::make<AddonsViewModel>(App::Services()))
    {
    }

    winrt::HaloDesktop::AddonsViewModel AddonsPage::ViewModel() const { return m_viewModel; }

    void AddonsPage::OnNavigatedTo(Microsoft::UI::Xaml::Navigation::NavigationEventArgs const& args)
    {
        m_focusAddField = winrt::unbox_value_or<winrt::hstring>(args.Parameter(), L"") == L"add";
        // A page already on screen gets no Loaded: it is focused from here.
        if (m_focusAddField && m_loaded) FocusAddFieldWhenLaidOut();
    }

    void AddonsPage::OnLoaded([[maybe_unused]] winrt::Windows::Foundation::IInspectable const&, [[maybe_unused]] Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        ::HaloDesktop::Controls::AttachSmoothWheelScroll(AddonsScroller());
        m_loaded = true;
        if (m_focusAddField) FocusAddFieldWhenLaidOut();
        m_viewModel.Refresh();
    }

    void AddonsPage::OnUnloaded([[maybe_unused]] winrt::Windows::Foundation::IInspectable const&, [[maybe_unused]] Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        m_loaded = false;
    }

    // Queued behind layout, so the field's place is known, and behind the
    // navigation's own focus change, so the caret stays in the box. The field
    // is the column's first row, so the view goes back to the top for it.
    void AddonsPage::FocusAddFieldWhenLaidOut()
    {
        DispatcherQueue().TryEnqueue(
            Microsoft::UI::Dispatching::DispatcherQueuePriority::Low,
            [weak = get_weak()]()
            {
                auto const self = weak.get();
                if (!self || !self->m_focusAddField) return;
                self->m_focusAddField = false;
                try
                {
                    auto const scroller = self->AddonsScroller();
                    scroller.ScrollTo(
                        scroller.HorizontalOffset(),
                        0.0,
                        Microsoft::UI::Xaml::Controls::ScrollingScrollOptions{ Microsoft::UI::Xaml::Controls::ScrollingAnimationMode::Disabled });
                    self->AddonUrlBox().Focus(Microsoft::UI::Xaml::FocusState::Programmatic);
                }
                catch (winrt::hresult_error const&)
                {
                }
            });
    }

    void AddonsPage::OnAddAddonClick([[maybe_unused]] winrt::Windows::Foundation::IInspectable const&, [[maybe_unused]] Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        m_viewModel.AddAddon();
    }
    void AddonsPage::OnAddonUrlKeyDown([[maybe_unused]] winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args)
    {
        if (args.Key() != winrt::Windows::System::VirtualKey::Enter)
        {
            return;
        }
        args.Handled(true);
        m_viewModel.AddAddon();
    }
    void AddonsPage::OnRetryClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&) { m_viewModel.Refresh(); }
    void AddonsPage::OnDeleteAddonClick(winrt::Windows::Foundation::IInspectable const& sender, [[maybe_unused]] Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        ShowDeleteAddonDialog(winrt::unbox_value<winrt::hstring>(sender.as<Microsoft::UI::Xaml::Controls::Button>().Tag()));
    }
    void AddonsPage::OnInstallForEveryoneClick(winrt::Windows::Foundation::IInspectable const& sender, [[maybe_unused]] Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        ShowInstallForEveryoneDialog(winrt::unbox_value<winrt::hstring>(sender.as<Microsoft::UI::Xaml::Controls::Button>().Tag()));
    }
    void AddonsPage::OnAddonDragStarting([[maybe_unused]] winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Controls::DragItemsStartingEventArgs const& args)
    {
        // A shadowed copy has no order that means anything, and only one save
        // runs at a time, so such a drag never starts.
        try
        {
            std::vector<winrt::hstring> ids;
            for (auto const& item : args.Items())
            {
                if (auto const row = item.try_as<winrt::HaloDesktop::AddonRowViewModel>())
                {
                    ids.push_back(row.Id());
                }
            }
            if (!winrt::get_self<AddonsViewModel>(m_viewModel)->CanDragRows(ids))
            {
                args.Cancel(true);
            }
        }
        catch (winrt::hresult_error const&)
        {
            args.Cancel(true);
        }
    }
    void AddonsPage::OnAddonDragCompleted(Microsoft::UI::Xaml::Controls::ListViewBase const& sender, Microsoft::UI::Xaml::Controls::DragItemsCompletedEventArgs const& args)
    {
        if (args.DropResult() != winrt::Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move)
        {
            return;
        }
        // The list has already moved the row in the view model's collection;
        // the view model saves that order, or puts the rows back.
        m_viewModel.CommitReorder(sender == GlobalAddonList());
    }
    void AddonsPage::OnAddonRowContextRequested(Microsoft::UI::Xaml::UIElement const& sender, Microsoft::UI::Xaml::Input::ContextRequestedEventArgs const& args)
    {
        // The row menu is how a keyboard reaches the order: the context menu key
        // or Shift+F10 on a focused row offers Move up and Move down.
        try
        {
            auto const list = sender.as<Microsoft::UI::Xaml::Controls::ListView>();
            Microsoft::UI::Xaml::Controls::ListViewItem container{ nullptr };
            auto element = args.OriginalSource().try_as<Microsoft::UI::Xaml::DependencyObject>();
            while (element)
            {
                container = element.try_as<Microsoft::UI::Xaml::Controls::ListViewItem>();
                if (container || element == list)
                {
                    break;
                }
                element = Microsoft::UI::Xaml::Media::VisualTreeHelper::GetParent(element);
            }
            if (!container)
            {
                return;
            }
            auto const row = list.ItemFromContainer(container).try_as<winrt::HaloDesktop::AddonRowViewModel>();
            if (!row)
            {
                return;
            }
            auto const id = row.Id();
            auto const moves = winrt::get_self<AddonsViewModel>(m_viewModel)->MovesFor(id);
            if (!moves.Offered)
            {
                return;
            }
            args.Handled(true);

            Microsoft::UI::Xaml::Controls::MenuFlyout menu;
            auto const addMove = [&menu, weak = get_weak(), id](wchar_t const* text, wchar_t const* glyph, std::int32_t offset, bool enabled)
            {
                Microsoft::UI::Xaml::Controls::MenuFlyoutItem item;
                item.Text(text);
                Microsoft::UI::Xaml::Controls::FontIcon icon;
                icon.Glyph(glyph);
                item.Icon(icon);
                item.IsEnabled(enabled);
                item.Click([weak, id, offset](auto const&, auto const&)
                {
                    if (auto const self = weak.get())
                    {
                        self->m_viewModel.MoveAddon(id, offset);
                    }
                });
                menu.Items().Append(item);
            };
            addMove(L"Move up", L"\xE74A", -1, moves.CanMoveUp);
            addMove(L"Move down", L"\xE74B", 1, moves.CanMoveDown);

            Microsoft::UI::Xaml::Controls::Primitives::FlyoutShowOptions options;
            winrt::Windows::Foundation::Point point{};
            if (args.TryGetPosition(container, point))
            {
                options.Position(point);
            }
            menu.ShowAt(container, options);
        }
        catch (winrt::hresult_error const&)
        {
        }
    }

    Microsoft::UI::Xaml::Controls::ContentDialog AddonsPage::MakeConfirmation(::HaloDesktop::Services::ConfirmationCopy const& copy)
    {
        auto dialog = ::HaloDesktop::Views::MakeDialog(
            XamlRoot(),
            ActualTheme(),
            winrt::hstring{ copy.Title },
            winrt::hstring{ copy.Body },
            copy.Destructive ? ::HaloDesktop::Views::DialogTone::Destructive : ::HaloDesktop::Views::DialogTone::Standard);
        dialog.PrimaryButtonText(winrt::hstring{ copy.Primary });
        dialog.CloseButtonText(winrt::hstring{ copy.Close });
        return dialog;
    }

    winrt::fire_and_forget AddonsPage::ShowDeleteAddonDialog(winrt::hstring id)
    {
        auto lifetime = get_strong();
        try
        {
            auto const copy = winrt::get_self<AddonsViewModel>(m_viewModel)->RemoveConfirmation(id);
            if (!copy)
            {
                co_return;
            }
            auto dialog = MakeConfirmation(*copy);
            if (co_await dialog.ShowAsync() == Microsoft::UI::Xaml::Controls::ContentDialogResult::Primary)
            {
                m_viewModel.RemoveAddon(id);
            }
        }
        catch (...)
        {
        }
    }

    winrt::fire_and_forget AddonsPage::ShowInstallForEveryoneDialog(winrt::hstring id)
    {
        auto lifetime = get_strong();
        try
        {
            // Checked before asking: a global list read without its URLs cannot
            // be sent back whole, and says so instead of asking.
            auto const copy = winrt::get_self<AddonsViewModel>(m_viewModel)->BeginInstallForEveryone(id);
            if (!copy)
            {
                co_return;
            }
            auto dialog = MakeConfirmation(*copy);
            if (co_await dialog.ShowAsync() == Microsoft::UI::Xaml::Controls::ContentDialogResult::Primary)
            {
                m_viewModel.InstallForEveryone(id);
            }
        }
        catch (...)
        {
        }
    }
}
