#include "pch.h"
#include "ViewModels/AddonsViewModel.h"
#if __has_include("AddonRowViewModel.g.cpp")
#include "AddonRowViewModel.g.cpp"
#endif
#if __has_include("AddonsViewModel.g.cpp")
#include "AddonsViewModel.g.cpp"
#endif

#include "Services/CatalogLanguagePolicy.h"
#include "Services/SettingsSyncService.h"
#include "ViewModels/ObservableHelper.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <stdexcept>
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

    std::vector<::HaloDesktop::Services::CatalogExtraDeclaration> ExtraDeclarations(
        ::HaloDesktop::Api::Dto::AddonRecord::Catalog const& catalog)
    {
        std::vector<::HaloDesktop::Services::CatalogExtraDeclaration> declarations;
        declarations.reserve(catalog.Extras.size());
        for (auto const& extra : catalog.Extras)
        {
            ::HaloDesktop::Services::CatalogExtraDeclaration declaration{ std::wstring{ extra.Name }, extra.IsRequired, {} };
            declaration.Options.reserve(extra.Options.size());
            for (auto const& option : extra.Options)
            {
                declaration.Options.emplace_back(option);
            }
            declarations.push_back(std::move(declaration));
        }
        return declarations;
    }

    // The add field shows the server's own sentence when it gave one.
    std::wstring AddFailureText(std::exception_ptr const& failure)
    {
        try
        {
            std::rethrow_exception(failure);
        }
        catch (winrt::hresult_error const& error)
        {
            std::wstring message{ error.message() };
            if (!message.empty())
            {
                return message;
            }
        }
        catch (std::exception const& error)
        {
            std::string const message{ error.what() };
            if (!message.empty())
            {
                return std::wstring{ winrt::to_hstring(message) };
            }
        }
        catch (...)
        {
        }
        return std::wstring{ ::HaloDesktop::Services::InvalidManifestLine };
    }

    std::vector<winrt::hstring> RowIds(
        winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable> const& rows)
    {
        std::vector<winrt::hstring> ids;
        ids.reserve(rows.Size());
        for (auto const& item : rows)
        {
            if (auto const row = item.try_as<winrt::HaloDesktop::AddonRowViewModel>())
            {
                ids.push_back(row.Id());
            }
        }
        return ids;
    }
}

namespace winrt::HaloDesktop::implementation
{
    AddonRowViewModel::AddonRowViewModel(Content content)
        : m_content(std::move(content)),
          m_initials(::HaloDesktop::Services::AddonInitials(std::wstring_view{ m_content.Name }))
    {
    }
    winrt::hstring AddonRowViewModel::Id() const { return m_content.Id; }
    winrt::hstring AddonRowViewModel::Initials() const { return m_initials; }
    winrt::hstring AddonRowViewModel::Name() const { return m_content.Name; }
    winrt::hstring AddonRowViewModel::Version() const { return m_content.Version; }
    winrt::hstring AddonRowViewModel::Provides() const { return m_content.Provides; }
    bool AddonRowViewModel::IsGlobal() const noexcept { return m_content.IsGlobal; }
    bool AddonRowViewModel::IsShadowed() const noexcept { return m_content.Actions.Shadowed; }
    bool AddonRowViewModel::CatalogsShown() const noexcept { return m_content.CatalogsShown; }
    void AddonRowViewModel::CatalogsShown(bool value)
    {
        if (value == m_content.CatalogsShown || !m_catalogToggle)
        {
            return;
        }
        // Copied first: the handler may rebuild the rows and release this one.
        auto const handler = m_catalogToggle;
        auto const id = m_content.Id;
        handler(id, value);
    }
    void AddonRowViewModel::SetCatalogToggleHandler(std::function<void(winrt::hstring const&, bool)> handler)
    {
        m_catalogToggle = std::move(handler);
    }
    bool AddonRowViewModel::CatalogSwitchEnabled() const noexcept { return m_content.Actions.CatalogSwitchEnabled; }
    winrt::hstring AddonRowViewModel::CatalogSwitchLabel() const
    {
        return winrt::hstring{ ::HaloDesktop::Services::AddonCatalogSwitchLabel(std::wstring_view{ m_content.Name }) };
    }
    winrt::hstring AddonRowViewModel::GripToolTip() const
    {
        return winrt::hstring{ ::HaloDesktop::Services::AddonGripToolTip(m_content.Actions.Grip) };
    }
    // A personal copy the global entry answers for is present but not in use.
    double AddonRowViewModel::IdentityOpacity() const noexcept { return m_content.Actions.Shadowed ? 0.5 : 1.0; }
    Microsoft::UI::Xaml::Visibility AddonRowViewModel::GlobalVisibility() const noexcept { return VisibleWhen(m_content.IsGlobal); }
    Microsoft::UI::Xaml::Visibility AddonRowViewModel::YoursVisibility() const noexcept { return VisibleWhen(!m_content.IsGlobal); }
    Microsoft::UI::Xaml::Visibility AddonRowViewModel::CatalogSwitchVisibility() const noexcept { return VisibleWhen(m_content.Actions.ShowCatalogSwitch); }
    Microsoft::UI::Xaml::Visibility AddonRowViewModel::InstallForEveryoneVisibility() const noexcept { return VisibleWhen(m_content.Actions.ShowInstallForEveryone); }
    Microsoft::UI::Xaml::Visibility AddonRowViewModel::RemoveVisibility() const noexcept { return VisibleWhen(m_content.Actions.ShowRemove); }
    bool AddonRowViewModel::ListActionsEnabled() const noexcept { return m_content.Actions.ListActionsEnabled; }
    Microsoft::UI::Xaml::Thickness AddonRowViewModel::DividerThickness() const noexcept
    {
        return Microsoft::UI::Xaml::Thickness{ 0, m_firstInCard ? 0.0 : 1.0, 0, 0 };
    }
    double AddonRowViewModel::ActionSlotWidth() const noexcept { return m_actionSlotWidth; }
    Microsoft::UI::Xaml::Visibility AddonRowViewModel::ActionSlotVisibility() const noexcept { return VisibleWhen(m_actionSlotWidth > 0.0); }
    double AddonRowViewModel::ActionsWidth() const noexcept { return ::HaloDesktop::Services::AddonActionsWidth(m_content.Actions); }
    void AddonRowViewModel::SetActionSlotWidth(double width)
    {
        if (m_actionSlotWidth == width)
        {
            return;
        }
        m_actionSlotWidth = width;
        Raise(L"ActionSlotWidth");
        Raise(L"ActionSlotVisibility");
    }
    winrt::event_token AddonRowViewModel::PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler) { return m_propertyChanged.add(handler); }
    void AddonRowViewModel::PropertyChanged(winrt::event_token const& token) noexcept { m_propertyChanged.remove(token); }
    bool AddonRowViewModel::IsMovable() const noexcept { return m_content.Actions.Movable; }
    void AddonRowViewModel::SetListBusy(bool busy)
    {
        if (m_content.Actions.ListActionsEnabled == !busy)
        {
            return;
        }
        m_content.Actions.ListActionsEnabled = !busy;
        Raise(L"ListActionsEnabled");
    }
    void AddonRowViewModel::SetFirstInCard(bool first)
    {
        if (m_firstInCard == first)
        {
            return;
        }
        m_firstInCard = first;
        Raise(L"DividerThickness");
    }
    void AddonRowViewModel::Raise(wchar_t const* propertyName) { ::HaloDesktop::detail::RaisePropertyChanged(m_propertyChanged, *this, propertyName); }

    AddonsViewModel::AddonsViewModel(::HaloDesktop::Services::AppServices const& services)
        : m_session(services.Session),
          m_addonService(services.Addons),
          m_catalog(services.Catalog),
          m_settings(services.SettingsSync),
          m_globalAddons(winrt::single_threaded_observable_vector<winrt::Windows::Foundation::IInspectable>()),
          m_ownAddons(winrt::single_threaded_observable_vector<winrt::Windows::Foundation::IInspectable>()),
          m_catalogLanguageOptions(winrt::single_threaded_observable_vector<winrt::Windows::Foundation::IInspectable>())
    {
        if (!m_session || !m_addonService || !m_catalog || !m_settings)
        {
            throw std::invalid_argument{ "AddonsViewModel requires the session, addon, catalog and settings services." };
        }
        Refresh();
    }
    AddonsViewModel::~AddonsViewModel()
    {
        if (m_settingsRevertedToken != 0) m_settings->RemoveRevertedHandler(m_settingsRevertedToken);
        if (m_profileChangedToken != 0) m_session->RemoveProfileChangedHandler(m_profileChangedToken);
    }
    winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable> AddonsViewModel::GlobalAddons() const { return m_globalAddons; }
    winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable> AddonsViewModel::OwnAddons() const { return m_ownAddons; }
    Microsoft::UI::Xaml::Visibility AddonsViewModel::GlobalAddonsVisibility() const noexcept { return VisibleWhen(m_globalAddons.Size() > 0); }
    Microsoft::UI::Xaml::Visibility AddonsViewModel::OwnAddonsVisibility() const noexcept { return VisibleWhen(m_ownAddons.Size() > 0); }
    bool AddonsViewModel::CanReorderGlobal() const noexcept
    {
        return ListShown() && !m_listBusy && m_addonService->CanEditScope(true);
    }
    bool AddonsViewModel::CanReorderOwn() const noexcept
    {
        return ListShown() && !m_listBusy && m_addonService->CanEditScope(false);
    }
    winrt::hstring AddonsViewModel::AddonUrl() const { return m_addonUrl; }
    void AddonsViewModel::AddonUrl(winrt::hstring const& value)
    {
        if (value == m_addonUrl)
        {
            return;
        }
        m_addonUrl = value;
        Raise(L"AddonUrl");
        Raise(L"CanAddAddon");
        // The message was about the URL that was there; editing it moves on.
        SetAddError({});
    }
    bool AddonsViewModel::CanAddAddon() const
    {
        return ::HaloDesktop::Services::CanSubmitAddon(::HaloDesktop::Services::AddFieldState{
            .Adding = m_adding,
            .ListBusy = m_listBusy,
            .ListLoaded = ListShown() && m_addonService->CanEditScope(false),
            .Url = std::wstring_view{ m_addonUrl },
        });
    }
    winrt::hstring AddonsViewModel::AddButtonText() const { return winrt::hstring{ ::HaloDesktop::Services::AddButtonLabel(m_adding) }; }
    winrt::hstring AddonsViewModel::AddErrorText() const { return winrt::hstring{ m_addError }; }
    Microsoft::UI::Xaml::Visibility AddonsViewModel::AddErrorVisibility() const noexcept { return VisibleWhen(!m_addError.empty()); }
    winrt::hstring AddonsViewModel::ListErrorText() const { return winrt::hstring{ m_listError }; }
    Microsoft::UI::Xaml::Visibility AddonsViewModel::ListErrorVisibility() const noexcept { return VisibleWhen(!m_listError.empty()); }
    winrt::hstring AddonsViewModel::AddonNoticeText() const { return m_addonNoticeText; }
    Microsoft::UI::Xaml::Visibility AddonsViewModel::AddonNoticeVisibility() const noexcept { return VisibleWhen(m_addonNoticeVisible); }
    // A refresh keeps showing the list it already had; only a first load with
    // nothing to show is a spinner or an error.
    Microsoft::UI::Xaml::Visibility AddonsViewModel::AddonLoadingVisibility() const noexcept { return VisibleWhen(m_addonsLoading && !ListShown()); }
    Microsoft::UI::Xaml::Visibility AddonsViewModel::AddonErrorVisibility() const noexcept { return VisibleWhen(!m_addonsLoading && m_addonsError && !ListShown()); }
    Microsoft::UI::Xaml::Visibility AddonsViewModel::AddonEmptyVisibility() const noexcept
    {
        return VisibleWhen(ListShown() && m_globalAddons.Size() + m_ownAddons.Size() == 0);
    }
    Microsoft::UI::Xaml::Visibility AddonsViewModel::AddonContentVisibility() const noexcept
    {
        return VisibleWhen(ListShown() && m_globalAddons.Size() + m_ownAddons.Size() > 0);
    }
    winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable> AddonsViewModel::CatalogLanguageOptions() const { return m_catalogLanguageOptions; }
    std::int32_t AddonsViewModel::CatalogLanguageIndex() const noexcept { return m_catalogLanguageIndex; }
    void AddonsViewModel::CatalogLanguageIndex(std::int32_t value)
    {
        // The list being rebuilt reports no selection; that is not a choice.
        if (value < 0 || value == m_catalogLanguageIndex
            || static_cast<std::size_t>(value) > m_catalogLanguageChoices.size())
        {
            return;
        }
        m_catalogLanguageIndex = value;
        auto const language = ::HaloDesktop::Services::CatalogLanguageForIndex(m_catalogLanguageChoices, value);
        m_settings->CatalogLanguage(language
            ? std::optional<winrt::hstring>{ winrt::hstring{ *language } }
            : std::nullopt);
        Raise(L"CatalogLanguageIndex");
        // Home's rows reload now rather than on the next visit, so Home shows the
        // new language when the viewer gets there instead of the old rows first.
        // Home adopts the result on arrival (it compares snapshot versions).
        m_catalog->RefreshCatalogsIfDirtyAsync().then([](concurrency::task<void> refreshed)
        {
            try { refreshed.get(); } catch (...) {}
        });
    }
    Microsoft::UI::Xaml::Visibility AddonsViewModel::CatalogLanguageVisibility() const noexcept { return VisibleWhen(!m_catalogLanguageChoices.empty()); }
    void AddonsViewModel::Refresh()
    {
        // What the service already holds for this account is shown at once, as
        // a cached list is; another account's rows never stay up.
        if (m_addonService->HasLoaded())
        {
            SynchronizeAddons();
        }
        else
        {
            ClearAddonRows();
        }
        RaiseAddonState();
        static_cast<void>(LoadAsync());
    }

    std::optional<::HaloDesktop::Api::Dto::AddonRecord> AddonsViewModel::FindRecord(winrt::hstring const& id) const
    {
        for (auto const& record : m_addonService->Records())
        {
            if (record.Id == id)
            {
                return record;
            }
        }
        return std::nullopt;
    }

    bool AddonsViewModel::ListShown() const noexcept { return m_listShown; }

    void AddonsViewModel::AddAddon()
    {
        if (!CanAddAddon())
        {
            return;
        }
        auto const url = ::HaloDesktop::Services::TrimAddonUrl(std::wstring_view{ m_addonUrl });
        std::vector<std::optional<std::wstring>> installed;
        for (auto const& record : m_addonService->Records())
        {
            installed.push_back(record.TransportUrl
                ? std::optional<std::wstring>{ std::wstring{ *record.TransportUrl } }
                : std::nullopt);
        }
        if (::HaloDesktop::Services::IsAddonInstalled(installed, url))
        {
            SetAddError(std::wstring{ ::HaloDesktop::Services::AlreadyInstalledLine });
            return;
        }
        static_cast<void>(AddAddonAsync(winrt::hstring{ url }));
    }

    void AddonsViewModel::ToggleAddon(winrt::hstring const& id, bool enabled)
    {
        auto const record = FindRecord(id);
        // Realising a row sets its switch, which reports the value it already
        // had; only a real change is sent.
        if (!record || !record->HideCatalogs == enabled)
        {
            return;
        }
        if (record->IsGlobal && !m_session->IsAdmin())
        {
            SynchronizeAddons();
            return;
        }
        SetListError({});
        static_cast<void>(ToggleAddonAsync(id, record->Name, enabled));
    }

    std::optional<::HaloDesktop::Services::ConfirmationCopy> AddonsViewModel::RemoveConfirmation(winrt::hstring const& id) const
    {
        auto const record = FindRecord(id);
        if (!record || m_listBusy)
        {
            return std::nullopt;
        }
        auto const scope = record->IsGlobal ? ::HaloDesktop::Services::AddonScope::Global : ::HaloDesktop::Services::AddonScope::Yours;
        auto const actions = ::HaloDesktop::Services::EvaluateAddonRow(
            ::HaloDesktop::Services::AddonRowFacts{
                .Scope = scope,
                .TransportUrl = record->TransportUrl ? std::optional<std::wstring_view>{ *record->TransportUrl } : std::nullopt,
                .ProvidedGlobally = record->ProvidedGlobally,
            },
            ::HaloDesktop::Services::AddonRowContext{ .IsAdmin = m_session->IsAdmin() });
        if (!actions.ShowRemove)
        {
            return std::nullopt;
        }
        return ::HaloDesktop::Services::RemoveAddonConfirmation(scope, std::wstring_view{ record->Name });
    }

    void AddonsViewModel::RemoveAddon(winrt::hstring const& id)
    {
        if (m_listBusy || !RemoveConfirmation(id))
        {
            return;
        }
        auto const record = FindRecord(id);
        SetListError({});
        SetListBusy(true);
        static_cast<void>(RemoveAddonAsync(id, record ? record->Name : winrt::hstring{}));
    }

    std::optional<::HaloDesktop::Services::ConfirmationCopy> AddonsViewModel::BeginInstallForEveryone(winrt::hstring const& id)
    {
        auto const record = FindRecord(id);
        if (!record || record->IsGlobal || m_listBusy)
        {
            return std::nullopt;
        }
        switch (m_addonService->CheckInstallForEveryone(id))
        {
        case ::HaloDesktop::Services::InstallForEveryoneCheck::Proceed:
            return ::HaloDesktop::Services::InstallForEveryoneConfirmation(std::wstring_view{ record->Name });
        case ::HaloDesktop::Services::InstallForEveryoneCheck::GlobalListIncomplete:
            SetListError(::HaloDesktop::Services::AddonListErrorLine(
                ::HaloDesktop::Services::AddonListFailure::GlobalListIncomplete, {}));
            return std::nullopt;
        default:
            return std::nullopt;
        }
    }

    void AddonsViewModel::InstallForEveryone(winrt::hstring const& id)
    {
        auto const record = FindRecord(id);
        if (!record || record->IsGlobal || m_listBusy)
        {
            return;
        }
        SetListError({});
        SetListBusy(true);
        static_cast<void>(InstallForEveryoneAsync(id, record->Name));
    }

    void AddonsViewModel::CommitReorder(bool global)
    {
        auto const rows = global ? m_globalAddons : m_ownAddons;
        auto ids = RowIds(rows);
        if (m_listBusy || !m_addonService->CanEditScope(global))
        {
            // Put the rows back where the account has them.
            SynchronizeAddons();
            return;
        }
        std::vector<winrt::hstring> current;
        for (auto const& record : m_addonService->Records())
        {
            if (record.IsGlobal == global)
            {
                current.push_back(record.Id);
            }
        }
        RefreshRowDividers();
        if (ids == current)
        {
            return;
        }
        SetListError({});
        SetListBusy(true);
        static_cast<void>(SaveOrderAsync(global, std::move(ids)));
    }

    AddonsViewModel::RowMoves AddonsViewModel::MovesFor(winrt::hstring const& id) const
    {
        RowMoves moves;
        for (auto const& rows : { m_globalAddons, m_ownAddons })
        {
            auto const ids = RowIds(rows);
            auto const found = std::find(ids.begin(), ids.end(), id);
            if (found == ids.end())
            {
                continue;
            }
            auto const row = rows.GetAt(static_cast<std::uint32_t>(found - ids.begin())).as<winrt::HaloDesktop::AddonRowViewModel>();
            auto const global = rows == m_globalAddons;
            auto const canReorder = global ? CanReorderGlobal() : CanReorderOwn();
            if (!canReorder || !winrt::get_self<AddonRowViewModel>(row)->IsMovable())
            {
                return moves;
            }
            moves.Offered = true;
            moves.CanMoveUp = found != ids.begin();
            moves.CanMoveDown = found + 1 != ids.end();
            return moves;
        }
        return moves;
    }

    void AddonsViewModel::MoveAddon(winrt::hstring const& id, std::int32_t offset)
    {
        auto const moves = MovesFor(id);
        if (!moves.Offered || (offset < 0 && !moves.CanMoveUp) || (offset > 0 && !moves.CanMoveDown) || offset == 0)
        {
            return;
        }
        for (auto const& rows : { m_globalAddons, m_ownAddons })
        {
            auto const ids = RowIds(rows);
            std::vector<std::wstring> plain(ids.begin(), ids.end());
            auto const moved = ::HaloDesktop::Services::MoveAddonId(plain, std::wstring_view{ id }, offset);
            if (!moved)
            {
                continue;
            }
            auto const from = static_cast<std::uint32_t>(std::find(ids.begin(), ids.end(), id) - ids.begin());
            auto const to = static_cast<std::uint32_t>(std::find(moved->begin(), moved->end(), std::wstring{ id }) - moved->begin());
            auto const item = rows.GetAt(from);
            rows.RemoveAt(from);
            rows.InsertAt(to, item);
            CommitReorder(rows == m_globalAddons);
            return;
        }
    }

    bool AddonsViewModel::CanDragRows(std::vector<winrt::hstring> const& ids) const
    {
        if (m_listBusy || ids.empty())
        {
            return false;
        }
        for (auto const& id : ids)
        {
            auto const moves = MovesFor(id);
            if (!moves.Offered)
            {
                return false;
            }
        }
        return true;
    }

    winrt::event_token AddonsViewModel::PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler) { return m_propertyChanged.add(handler); }
    void AddonsViewModel::PropertyChanged(winrt::event_token const& token) noexcept { m_propertyChanged.remove(token); }

    void AddonsViewModel::SynchronizeAddons()
    {
        if (!m_addonService->HasLoaded())
        {
            ClearAddonRows();
            return;
        }
        auto const isAdmin = m_session->IsAdmin();
        auto const globalComplete = m_addonService->CanEditScope(true);
        auto const ownComplete = m_addonService->CanEditScope(false);
        m_globalAddons.Clear();
        m_ownAddons.Clear();
        for (auto const& record : m_addonService->Records())
        {
            auto const scope = record.IsGlobal ? ::HaloDesktop::Services::AddonScope::Global : ::HaloDesktop::Services::AddonScope::Yours;
            // Built without the busy flag, which each row then follows on its own.
            auto const actions = ::HaloDesktop::Services::EvaluateAddonRow(
                ::HaloDesktop::Services::AddonRowFacts{
                    .Scope = scope,
                    .TransportUrl = record.TransportUrl ? std::optional<std::wstring_view>{ *record.TransportUrl } : std::nullopt,
                    .ProvidedGlobally = record.ProvidedGlobally,
                    .HideCatalogs = record.HideCatalogs,
                    .CatalogCount = record.Catalogs.size(),
                },
                ::HaloDesktop::Services::AddonRowContext{
                    .IsAdmin = isAdmin,
                    .ListBusy = false,
                    .ScopeListComplete = record.IsGlobal ? globalComplete : ownComplete,
                });
            std::vector<std::wstring> resources(record.Resources.begin(), record.Resources.end());
            auto const provides = actions.Shadowed
                ? std::wstring{ ::HaloDesktop::Services::ShadowedAddonLine }
                : ::HaloDesktop::Services::AddonProvidesLine(record.Catalogs.size(), resources, std::wstring_view{ record.Description });
            auto row = winrt::make_self<AddonRowViewModel>(AddonRowViewModel::Content{
                .Id = record.Id,
                .Name = record.Name,
                .Version = record.Version,
                .Provides = winrt::hstring{ provides },
                .IsGlobal = record.IsGlobal,
                .CatalogsShown = !record.HideCatalogs,
                .Actions = actions,
            });
            row->SetListBusy(m_listBusy);
            row->SetCatalogToggleHandler([weak = get_weak()](winrt::hstring const& id, bool shown)
            {
                if (auto const self = weak.get())
                {
                    self->ToggleAddon(id, shown);
                }
            });
            (record.IsGlobal ? m_globalAddons : m_ownAddons).Append(*row);
        }
        m_listShown = true;
        RefreshRowDividers();
        RefreshActionSlots();
        RebuildCatalogLanguage();
        RaiseAddonState();
    }

    void AddonsViewModel::ClearAddonRows()
    {
        m_globalAddons.Clear();
        m_ownAddons.Clear();
        m_listShown = false;
        RebuildCatalogLanguage();
    }

    void AddonsViewModel::RefreshRowDividers()
    {
        // One card holds both lists; only its very first row has no hairline above it.
        auto first = true;
        for (auto const& rows : { m_globalAddons, m_ownAddons })
        {
            for (auto const& item : rows)
            {
                if (auto const row = item.try_as<winrt::HaloDesktop::AddonRowViewModel>())
                {
                    winrt::get_self<AddonRowViewModel>(row)->SetFirstInCard(first);
                    first = false;
                }
            }
        }
    }

    void AddonsViewModel::RefreshActionSlots()
    {
        // Both lists share one card, so they share one slot width.
        auto width = 0.0;
        for (auto const& rows : { m_globalAddons, m_ownAddons })
        {
            for (auto const& item : rows)
            {
                if (auto const row = item.try_as<winrt::HaloDesktop::AddonRowViewModel>())
                {
                    width = (std::max)(width, winrt::get_self<AddonRowViewModel>(row)->ActionsWidth());
                }
            }
        }
        for (auto const& rows : { m_globalAddons, m_ownAddons })
        {
            for (auto const& item : rows)
            {
                if (auto const row = item.try_as<winrt::HaloDesktop::AddonRowViewModel>())
                {
                    winrt::get_self<AddonRowViewModel>(row)->SetActionSlotWidth(width);
                }
            }
        }
    }

    void AddonsViewModel::SetListBusy(bool busy)
    {
        if (m_listBusy == busy)
        {
            return;
        }
        m_listBusy = busy;
        for (auto const& rows : { m_globalAddons, m_ownAddons })
        {
            for (auto const& item : rows)
            {
                if (auto const row = item.try_as<winrt::HaloDesktop::AddonRowViewModel>())
                {
                    winrt::get_self<AddonRowViewModel>(row)->SetListBusy(busy);
                }
            }
        }
        RaiseAddonState();
    }

    void AddonsViewModel::SetAdding(bool adding)
    {
        if (m_adding == adding)
        {
            return;
        }
        m_adding = adding;
        Raise(L"AddButtonText");
        Raise(L"CanAddAddon");
    }

    void AddonsViewModel::SetAddError(std::wstring text)
    {
        if (m_addError == text)
        {
            return;
        }
        m_addError = std::move(text);
        Raise(L"AddErrorText");
        Raise(L"AddErrorVisibility");
    }

    void AddonsViewModel::SetListError(std::wstring text)
    {
        if (m_listError == text)
        {
            return;
        }
        m_listError = std::move(text);
        Raise(L"ListErrorText");
        Raise(L"ListErrorVisibility");
    }

    void AddonsViewModel::RebuildCatalogLanguage()
    {
        std::vector<std::vector<::HaloDesktop::Services::CatalogExtraDeclaration>> catalogs;
        if (m_listShown)
        {
            for (auto const& record : m_addonService->Records())
            {
                for (auto const& catalog : record.Catalogs)
                {
                    catalogs.push_back(ExtraDeclarations(catalog));
                }
            }
        }
        auto choices = ::HaloDesktop::Services::FirstLanguageChoices(catalogs).value_or(std::vector<std::wstring>{});
        if (choices != m_catalogLanguageChoices)
        {
            m_catalogLanguageChoices = std::move(choices);
            m_catalogLanguageOptions.Clear();
            if (!m_catalogLanguageChoices.empty())
            {
                m_catalogLanguageOptions.Append(winrt::box_value(winrt::hstring{ ::HaloDesktop::Services::AddonDefaultLanguageLabel }));
                for (auto const& choice : m_catalogLanguageChoices)
                {
                    m_catalogLanguageOptions.Append(winrt::box_value(winrt::hstring{ choice }));
                }
            }
            Raise(L"CatalogLanguageVisibility");
        }
        auto const current = m_settings->CatalogLanguage();
        m_catalogLanguageIndex = ::HaloDesktop::Services::CatalogLanguageIndex(
            m_catalogLanguageChoices,
            current ? std::optional<std::wstring_view>{ std::wstring_view{ *current } } : std::nullopt);
        Raise(L"CatalogLanguageIndex");
    }

    void AddonsViewModel::RaiseAddonState()
    {
        Raise(L"CanAddAddon");
        Raise(L"AddButtonText");
        Raise(L"CanReorderGlobal");
        Raise(L"CanReorderOwn");
        Raise(L"GlobalAddonsVisibility");
        Raise(L"OwnAddonsVisibility");
        Raise(L"AddonLoadingVisibility");
        Raise(L"AddonErrorVisibility");
        Raise(L"AddonEmptyVisibility");
        Raise(L"AddonContentVisibility");
    }

    winrt::Windows::Foundation::IAsyncAction AddonsViewModel::LoadAsync()
    {
        auto lifetime = get_strong();
        auto const uiContext = winrt::apartment_context{};
        auto const version = ++m_loadVersion;
        m_addonsLoading = true;
        m_addonsError = false;
        m_addonNoticeVisible = false;
        Raise(L"AddonNoticeVisibility");
        RaiseAddonState();
        bool addonsFailed{};
        try
        {
            co_await m_addonService->LoadAsync();
        }
        catch (...)
        {
            addonsFailed = true;
        }
        co_await uiContext;
        SubscribeToServiceChanges();
        if (version != m_loadVersion)
        {
            co_return;
        }
        m_addonsLoading = false;
        m_addonsError = addonsFailed;
        // A failed refresh leaves the service's last list in place, which
        // stays on screen; this account having none yet clears the rows.
        SynchronizeAddons();
        RaiseAddonState();
        if (!addonsFailed && m_addonService->HasLoaded() && !m_addonService->CanEditScope(false))
        {
            m_addonNoticeVisible = true;
            m_addonNoticeText = L"This addon list cannot be edited safely because one or more transport URLs are hidden.";
            Raise(L"AddonNoticeText");
            Raise(L"AddonNoticeVisibility");
        }
    }

    // Subscribed here rather than in the constructor: by the time a load has
    // resumed this object is fully built, so a weak reference to it can be had.
    // Both are removed in the destructor.
    void AddonsViewModel::SubscribeToServiceChanges()
    {
        if (m_settingsRevertedToken == 0)
        {
            // A language choice made before the account's settings were read is
            // dropped when none can be had; the picker then shows the stored one.
            m_settingsRevertedToken = m_settings->AddRevertedHandler([weak = get_weak()]()
            {
                if (auto const self = weak.get()) self->RebuildCatalogLanguage();
            });
        }
        if (m_profileChangedToken == 0)
        {
            // The admin flag can arrive after the addons did, and decides which
            // rows can be edited.
            m_profileChangedToken = m_session->AddProfileChangedHandler([weak = get_weak()]()
            {
                if (auto const self = weak.get()) self->OnProfileChanged();
            });
        }
    }

    void AddonsViewModel::OnProfileChanged()
    {
        // Idempotent, so whichever of this and the service's own handler runs
        // first does the work.
        m_addonService->RefreshEditability();
        if (m_listShown)
        {
            SynchronizeAddons();
        }
        RaiseAddonState();
    }

    winrt::Windows::Foundation::IAsyncAction AddonsViewModel::AddAddonAsync(winrt::hstring url)
    {
        auto lifetime = get_strong();
        auto const uiContext = winrt::apartment_context{};
        SetAddError({});
        SetAdding(true);
        SetListBusy(true);
        std::exception_ptr failure;
        try
        {
            co_await m_addonService->AddAsync(url);
        }
        catch (...)
        {
            failure = std::current_exception();
        }
        co_await uiContext;
        SetAdding(false);
        SetListBusy(false);
        if (failure)
        {
            SetAddError(AddFailureText(failure));
        }
        else
        {
            m_catalog->InvalidateCatalogs();
            m_addonUrl = winrt::hstring{};
            Raise(L"AddonUrl");
        }
        SynchronizeAddons();
    }

    winrt::Windows::Foundation::IAsyncAction AddonsViewModel::ToggleAddonAsync(winrt::hstring id, winrt::hstring name, bool enabled)
    {
        auto lifetime = get_strong();
        auto const uiContext = winrt::apartment_context{};
        bool failed{};
        try
        {
            co_await m_addonService->SetCatalogsVisibleAsync(std::move(id), enabled);
        }
        catch (...)
        {
            failed = true;
        }
        co_await uiContext;
        if (failed)
        {
            SetListError(::HaloDesktop::Services::AddonListErrorLine(
                ::HaloDesktop::Services::AddonListFailure::Catalogs, std::wstring_view{ name }));
        }
        else
        {
            m_catalog->InvalidateCatalogs();
        }
        // A refused change puts the switch back where the account has it.
        SynchronizeAddons();
    }

    winrt::Windows::Foundation::IAsyncAction AddonsViewModel::RemoveAddonAsync(winrt::hstring id, winrt::hstring name)
    {
        auto lifetime = get_strong();
        auto const uiContext = winrt::apartment_context{};
        bool failed{};
        try
        {
            co_await m_addonService->RemoveAsync(std::move(id));
        }
        catch (...)
        {
            failed = true;
        }
        co_await uiContext;
        SetListBusy(false);
        if (failed)
        {
            SetListError(::HaloDesktop::Services::AddonListErrorLine(
                ::HaloDesktop::Services::AddonListFailure::Remove, std::wstring_view{ name }));
        }
        else
        {
            m_catalog->InvalidateCatalogs();
        }
        SynchronizeAddons();
    }

    winrt::Windows::Foundation::IAsyncAction AddonsViewModel::InstallForEveryoneAsync(winrt::hstring id, winrt::hstring name)
    {
        auto lifetime = get_strong();
        auto const uiContext = winrt::apartment_context{};
        std::optional<::HaloDesktop::Services::InstallForEveryoneOutcome> outcome;
        try
        {
            outcome = co_await m_addonService->InstallForEveryoneAsync(std::move(id));
        }
        catch (...)
        {
        }
        co_await uiContext;
        SetListBusy(false);
        if (!outcome)
        {
            SetListError(::HaloDesktop::Services::AddonListErrorLine(
                ::HaloDesktop::Services::AddonListFailure::InstallForEveryone, std::wstring_view{ name }));
        }
        else
        {
            m_catalog->InvalidateCatalogs();
            if (*outcome == ::HaloDesktop::Services::InstallForEveryoneOutcome::OwnCopyKept)
            {
                SetListError(::HaloDesktop::Services::AddonListErrorLine(
                    ::HaloDesktop::Services::AddonListFailure::OwnCopyKept, std::wstring_view{ name }));
            }
        }
        SynchronizeAddons();
    }

    winrt::Windows::Foundation::IAsyncAction AddonsViewModel::SaveOrderAsync(bool global, std::vector<winrt::hstring> ids)
    {
        auto lifetime = get_strong();
        auto const uiContext = winrt::apartment_context{};
        bool failed{};
        try
        {
            co_await m_addonService->SaveOrderAsync(global, std::move(ids));
        }
        catch (...)
        {
            failed = true;
        }
        co_await uiContext;
        SetListBusy(false);
        if (failed)
        {
            SetListError(::HaloDesktop::Services::AddonListErrorLine(
                ::HaloDesktop::Services::AddonListFailure::Reorder, {}));
        }
        else
        {
            // Order is priority, and Home lists catalogs in it.
            m_catalog->InvalidateCatalogs();
        }
        // The rows follow the account's list: the new order once saved, the
        // old one when the save was refused.
        SynchronizeAddons();
    }

    void AddonsViewModel::Raise(wchar_t const* propertyName) { ::HaloDesktop::detail::RaisePropertyChanged(m_propertyChanged, *this, propertyName); }
}
