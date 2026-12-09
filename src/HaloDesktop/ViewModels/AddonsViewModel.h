#pragma once

#include "AddonRowViewModel.g.h"
#include "AddonsViewModel.g.h"
#include "Services/AddonRowPolicy.h"
#include "Services/AppServices.h"
#include "Services/ServiceInterfaces.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <winrt/Microsoft.UI.Xaml.Data.h>

namespace winrt::HaloDesktop::implementation
{
    struct AddonRowViewModel : AddonRowViewModelT<AddonRowViewModel>
    {
        struct Content final
        {
            winrt::hstring Id;
            winrt::hstring Name;
            winrt::hstring Version;
            winrt::hstring Provides;
            bool IsGlobal{};
            bool CatalogsShown{};
            ::HaloDesktop::Services::AddonRowActions Actions;
        };

        explicit AddonRowViewModel(Content content);
        [[nodiscard]] winrt::hstring Id() const;
        [[nodiscard]] winrt::hstring Initials() const;
        [[nodiscard]] winrt::hstring Name() const;
        [[nodiscard]] winrt::hstring Version() const;
        [[nodiscard]] winrt::hstring Provides() const;
        [[nodiscard]] bool IsGlobal() const noexcept;
        [[nodiscard]] bool IsShadowed() const noexcept;
        [[nodiscard]] bool CatalogsShown() const noexcept;
        // Written by the row's switch. The row keeps showing what the server
        // holds: a different value is a request, passed to the handler, and
        // the rows are rebuilt once it is answered. Writing the value the row
        // already has does nothing, which is what a switch does whenever a
        // list row is built or reused for this addon.
        void CatalogsShown(bool value);
        [[nodiscard]] bool CatalogSwitchEnabled() const noexcept;
        [[nodiscard]] winrt::hstring CatalogSwitchLabel() const;
        [[nodiscard]] winrt::hstring GripToolTip() const;
        [[nodiscard]] double IdentityOpacity() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility GlobalVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility YoursVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility CatalogSwitchVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility InstallForEveryoneVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility RemoveVisibility() const noexcept;
        [[nodiscard]] bool ListActionsEnabled() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Thickness DividerThickness() const noexcept;
        // Room kept at the row's end for buttons: the widest any row in the card
        // needs, so the switches line up, and none when no row has a button.
        [[nodiscard]] double ActionSlotWidth() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility ActionSlotVisibility() const noexcept;
        winrt::event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
        void PropertyChanged(winrt::event_token const& token) noexcept;

        [[nodiscard]] bool IsMovable() const noexcept;
        void SetListBusy(bool busy);
        void SetFirstInCard(bool first);
        void SetActionSlotWidth(double width);
        // What this row's own buttons need; the card reserves the widest.
        [[nodiscard]] double ActionsWidth() const noexcept;
        // Called on the UI thread with the addon's id and the value asked for.
        void SetCatalogToggleHandler(std::function<void(winrt::hstring const&, bool)> handler);

    private:
        void Raise(wchar_t const* propertyName);

        Content m_content;
        std::function<void(winrt::hstring const&, bool)> m_catalogToggle;
        winrt::hstring m_initials;
        bool m_firstInCard{};
        double m_actionSlotWidth{};
        winrt::event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };

    // The Addons page: the account's two addon lists (for everyone, and yours),
    // the field that adds one, and the language Home's language rows use, which
    // is only offered while an installed catalog has such a row.
    //
    // UI thread only. Every async operation holds a strong reference while it
    // runs and resumes on the UI thread; a load started before a newer one
    // drops its result (m_loadVersion). Service handlers hold a weak reference
    // and are removed in the destructor.
    struct AddonsViewModel : AddonsViewModelT<AddonsViewModel>
    {
        explicit AddonsViewModel(::HaloDesktop::Services::AppServices const& services);
        ~AddonsViewModel();

        AddonsViewModel(AddonsViewModel const&) = delete;
        AddonsViewModel& operator=(AddonsViewModel const&) = delete;
        AddonsViewModel(AddonsViewModel&&) = delete;
        AddonsViewModel& operator=(AddonsViewModel&&) = delete;

        [[nodiscard]] winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable> GlobalAddons() const;
        [[nodiscard]] winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable> OwnAddons() const;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility GlobalAddonsVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility OwnAddonsVisibility() const noexcept;
        [[nodiscard]] bool CanReorderGlobal() const noexcept;
        [[nodiscard]] bool CanReorderOwn() const noexcept;
        [[nodiscard]] winrt::hstring AddonUrl() const;
        void AddonUrl(winrt::hstring const& value);
        [[nodiscard]] bool CanAddAddon() const;
        [[nodiscard]] winrt::hstring AddButtonText() const;
        [[nodiscard]] winrt::hstring AddErrorText() const;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility AddErrorVisibility() const noexcept;
        [[nodiscard]] winrt::hstring ListErrorText() const;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility ListErrorVisibility() const noexcept;
        [[nodiscard]] winrt::hstring AddonNoticeText() const;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility AddonNoticeVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility AddonLoadingVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility AddonErrorVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility AddonEmptyVisibility() const noexcept;
        [[nodiscard]] Microsoft::UI::Xaml::Visibility AddonContentVisibility() const noexcept;
        [[nodiscard]] winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable> CatalogLanguageOptions() const;
        [[nodiscard]] std::int32_t CatalogLanguageIndex() const noexcept;
        void CatalogLanguageIndex(std::int32_t value);
        [[nodiscard]] Microsoft::UI::Xaml::Visibility CatalogLanguageVisibility() const noexcept;
        void Refresh();
        void AddAddon();
        void ToggleAddon(winrt::hstring const& id, bool enabled);
        void RemoveAddon(winrt::hstring const& id);
        void InstallForEveryone(winrt::hstring const& id);
        void CommitReorder(bool global);
        void MoveAddon(winrt::hstring const& id, std::int32_t offset);
        winrt::event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
        void PropertyChanged(winrt::event_token const& token) noexcept;

        // Native-only calls from the page, which asks before it acts.
        // The confirmation for removing a row, or nothing when it cannot be removed now.
        [[nodiscard]] std::optional<::HaloDesktop::Services::ConfirmationCopy> RemoveConfirmation(winrt::hstring const& id) const;
        // The confirmation for sharing a row, or nothing when it cannot be
        // shared; a global list read without its URLs sets the error line.
        [[nodiscard]] std::optional<::HaloDesktop::Services::ConfirmationCopy> BeginInstallForEveryone(winrt::hstring const& id);
        struct RowMoves final
        {
            bool Offered{};
            bool CanMoveUp{};
            bool CanMoveDown{};
        };
        [[nodiscard]] RowMoves MovesFor(winrt::hstring const& id) const;
        // Whether a drag of these rows may start now.
        [[nodiscard]] bool CanDragRows(std::vector<winrt::hstring> const& ids) const;

    private:
        winrt::Windows::Foundation::IAsyncAction LoadAsync();
        winrt::Windows::Foundation::IAsyncAction AddAddonAsync(winrt::hstring url);
        winrt::Windows::Foundation::IAsyncAction ToggleAddonAsync(winrt::hstring id, winrt::hstring name, bool enabled);
        winrt::Windows::Foundation::IAsyncAction RemoveAddonAsync(winrt::hstring id, winrt::hstring name);
        winrt::Windows::Foundation::IAsyncAction InstallForEveryoneAsync(winrt::hstring id, winrt::hstring name);
        winrt::Windows::Foundation::IAsyncAction SaveOrderAsync(bool global, std::vector<winrt::hstring> ids);
        [[nodiscard]] std::optional<::HaloDesktop::Api::Dto::AddonRecord> FindRecord(winrt::hstring const& id) const;
        [[nodiscard]] bool ListShown() const noexcept;
        void SynchronizeAddons();
        void ClearAddonRows();
        void RefreshRowDividers();
        void RefreshActionSlots();
        void SetListBusy(bool busy);
        void SetAdding(bool adding);
        void SetAddError(std::wstring text);
        void SetListError(std::wstring text);
        void RebuildCatalogLanguage();
        void RaiseAddonState();
        void Raise(wchar_t const* propertyName);
        void SubscribeToServiceChanges();
        void OnProfileChanged();

        std::shared_ptr<::HaloDesktop::Services::ISessionService> m_session;
        std::shared_ptr<::HaloDesktop::Services::IAddonService> m_addonService;
        std::shared_ptr<::HaloDesktop::Services::ICatalogService> m_catalog;
        std::shared_ptr<::HaloDesktop::Services::SettingsSyncService> m_settings;
        winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable> m_globalAddons{ nullptr };
        winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable> m_ownAddons{ nullptr };
        winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable> m_catalogLanguageOptions{ nullptr };
        std::vector<std::wstring> m_catalogLanguageChoices;
        std::int32_t m_catalogLanguageIndex{};
        winrt::hstring m_addonUrl;
        std::wstring m_addError;
        std::wstring m_listError;
        winrt::hstring m_addonNoticeText;
        bool m_addonNoticeVisible{};
        bool m_addonsLoading{};
        bool m_addonsError{};
        // Rows for this account are on screen: a refresh keeps them, and only
        // a first load with nothing to show is an error.
        bool m_listShown{};
        // One whole-list save at a time; each sends the list as it was read.
        bool m_listBusy{};
        bool m_adding{};
        std::uint64_t m_loadVersion{};
        std::uint64_t m_settingsRevertedToken{};
        ::HaloDesktop::Services::IdentityChangedToken m_profileChangedToken{};
        winrt::event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}
