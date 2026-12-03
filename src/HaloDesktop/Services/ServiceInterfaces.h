#pragma once

#include "Api/Dto.h"
#include "Services/AddonRowPolicy.h"
#include "Services/Auth/SignInFailurePolicy.h"
#include "Services/CatalogPagingPolicy.h"
#include "Services/Downloads/DownloadTypes.h"
#include "Services/SourceRanking.h"

#include <chrono>
#include <cstdint>
#include <cstddef>
#include <functional>
#include <filesystem>
#include <memory>
#include <optional>
#include <pplawait.h>
#include <ppltasks.h>
#include <string>
#include <vector>
#include <winrt/HaloDesktop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>

namespace HaloDesktop::Sources
{
    struct ParsedResolve;
}

namespace HaloDesktop::Services
{
    // How the built-in server signs people in, as the sign-in screen needs it:
    // its own accounts, OIDC in the browser, a sign-in add-on this build
    // carries for the server's mode, or a mode this build lacks.
    enum class SignInMode
    {
        Local,
        Oidc,
        Addon,
        Unsupported,
    };

    struct SignInDiscovery final
    {
        SignInMode Mode{ SignInMode::Local };
        // The server's mode as sent ("local", "oidc", or another name).
        std::wstring ModeName;
        // An add-on's button text.
        std::wstring ButtonLabel;
    };

    enum class SignInAttemptOutcome
    {
        Succeeded,
        Failed,
        // Cancelled or replaced while it was under way: whatever session it
        // got has been discarded, so it is neither switched to nor restored at
        // the next launch.
        Superseded,
    };

    struct SignInAttempt final
    {
        SignInAttemptOutcome Outcome{ SignInAttemptOutcome::Failed };
        // A failed browser sign-in: what went wrong, for ClassifySignInFailure.
        Auth::SignInErrorInfo Error;
        // A failed username and password sign-in: the server's HTTP status,
        // none when it could not be reached.
        std::optional<std::uint16_t> HttpStatus;
    };

    using DownloadChangedToken = std::uint64_t;
    using DownloadChangedHandler = std::function<void()>;

    enum class DownloadStartOutcome
    {
        Started,
        AlreadyExists,
        ReplacementRequired,
        Failed,
    };

    // How a download start went, and for a start the engine refused, its own
    // sentence saying why ("Sign in before downloading.", "There is not enough
    // free space for this video."). The reason is empty for anything that did not
    // come with one, and the caller then says something general.
    struct DownloadStartResult final
    {
        DownloadStartOutcome Outcome{ DownloadStartOutcome::Failed };
        std::wstring Reason;
    };

    // How an admin's "Install for every user" ended once the global list was
    // saved: the own copy went (or, being built in, stayed on purpose), or it
    // could not be removed. The account changing midway is Abandoned.
    enum class InstallForEveryoneOutcome
    {
        Installed,
        OwnCopyKept,
        Abandoned,
    };

    using CatalogChangedToken = std::uint64_t;
    using CatalogChangedHandler = std::function<void()>;

    using IdentityChangedToken = std::uint64_t;
    using IdentityChangedHandler = std::function<void()>;

    // The reference's session states: nobody signed in (the sign-in screen),
    // Halo used without an account on this PC's data, or an account.
    enum class SessionMode
    {
        SignedOut,
        Device,
        SignedIn,
    };

    // Who the data kept on this PC belongs to: downloads, the settings mirror
    // and unsent progress are keyed by Downloads::MakeAccountKey(Server, User).
    // For Halo without an account that is ("device", the profile's id), the
    // reference's opaqueDownloadOwner("device", id).
    struct LocalDataOwner final
    {
        std::wstring Server;
        std::wstring User;
    };

    // Home's carousel: the picks, once they can no longer change as slower
    // catalogs answer. Until then Settled is false and Items is empty.
    struct FeaturedSelection final
    {
        bool Settled{};
        winrt::Windows::Foundation::Collections::IVectorView<winrt::HaloDesktop::MediaSummary> Items{ nullptr };
    };

    // Where Home's catalog shelves stand as a whole.
    struct HomeCatalogStatus final
    {
        // The shelf list (titles, sources, order) is laid out.
        bool ListKnown{};
        // It holds at least one catalog.
        bool HasCatalogs{};
        // Every shelf's last answer was a failure.
        bool EveryShelfFailed{};
    };

    // A title page's "More like this": the genre it was picked by and the titles.
    struct SimilarShelf final
    {
        winrt::hstring Genre;
        std::vector<winrt::HaloDesktop::MediaSummary> Items;
    };

    // What one /streams request for a video answered, and how long it took.
    struct StreamFetch final
    {
        ::HaloDesktop::Api::Dto::StreamsPayload Payload;
        double ElapsedSeconds{};
        // The normalized ranking input the request asked the backend to rank
        // for, so a reader ranking for something else knows to rank itself.
        StreamRankingInput RankedFor;
    };

    // Whether a resolve may adopt the answer a recent request for the same video
    // already has (or is waiting on), or must ask the addons again.
    enum class StreamReuse
    {
        Recent,
        Fresh,
    };

    class ICatalogService
    {
    public:
        virtual ~ICatalogService() = default;
        // Completes once the addons, the library and the watch history are in and
        // Home's shelf list is laid out; the library and continue projections are
        // final by then. Each catalog shelf then loads on its own, in the
        // background, and the Home changed handlers hear of every one that lands.
        [[nodiscard]] virtual concurrency::task<void> LoadAsync() = 0;
        // True once the shelf list is laid out, so a caller can adopt what is
        // already in memory instead of fetching the catalogs a second time.
        [[nodiscard]] virtual bool HasLoaded() const = 0;
        // Advances every time what Home shows changes (a shelf landing included),
        // so a view holding an older state can tell without comparing contents.
        [[nodiscard]] virtual std::uint64_t SnapshotVersion() const = 0;
        [[nodiscard]] virtual HomeCatalogStatus CatalogStatus() const = 0;
        // Raised on the UI thread whenever SnapshotVersion advances because of a
        // load: the library and continue rows arriving, the shelf list being laid
        // out, a shelf landing. Not raised for the continue or user-state changes
        // that have handlers of their own.
        [[nodiscard]] virtual CatalogChangedToken AddHomeChangedHandler(
            CatalogChangedHandler handler) = 0;
        virtual void RemoveHomeChangedHandler(CatalogChangedToken token) noexcept = 0;
        // Addon mutations invalidate only the catalog portion of Home. A later
        // Home entry owns the refresh, which keeps ordinary navigation network free.
        virtual void InvalidateCatalogs() noexcept = 0;
        [[nodiscard]] virtual bool CatalogsDirty() const noexcept = 0;
        [[nodiscard]] virtual concurrency::task<void> RefreshCatalogsIfDirtyAsync() = 0;
        // Recomputes the continue row on its own. Synchronous and network free: the
        // watch state service holds what the server returned while the player was
        // reporting progress, so the rows behind this are already current.
        virtual void RefreshContinue() = 0;
        // Rebuilds the local library projections after a successful membership
        // mutation without refetching catalogs or any other server state.
        virtual void RebuildLibrary() = 0;
        [[nodiscard]] virtual winrt::HaloDesktop::MediaSummary Hero() const = 0;
        [[nodiscard]] virtual winrt::HaloDesktop::MediaSummary FeaturedForFilter(
            std::int32_t filterIndex) const = 0;
        // Up to count distinct titles for the home carousel, in catalog order,
        // held back until the shelves that have answered fix them.
        [[nodiscard]] virtual FeaturedSelection FeaturedForHome(std::int32_t filterIndex, std::uint32_t count) const = 0;
        [[nodiscard]] virtual winrt::Windows::Foundation::Collections::IVectorView<winrt::HaloDesktop::ContinueItem> ContinueWatching() const = 0;
        [[nodiscard]] virtual winrt::Windows::Foundation::Collections::IVectorView<winrt::HaloDesktop::Shelf> Shelves() const = 0;
        [[nodiscard]] virtual winrt::Windows::Foundation::Collections::IVectorView<winrt::HaloDesktop::MediaSummary> LibraryItems() const = 0;
        // Home's recently watched shelf: the last distinct titles played, newest
        // first, leaving out what the continue row already offers, following
        // the filter. Synchronous and network free.
        [[nodiscard]] virtual winrt::Windows::Foundation::Collections::IVectorView<winrt::HaloDesktop::MediaSummary>
            RecentlyWatchedForFilter(std::int32_t filterIndex) const = 0;
        // The page of a catalog after the first `skip` titles, as the addon sent
        // it, for a "See all" grid. Throws when the request fails, and cancels
        // when the account changes before it returns. UI thread in and out.
        [[nodiscard]] virtual concurrency::task<std::vector<winrt::HaloDesktop::MediaSummary>> FetchCatalogPageAsync(
            std::shared_ptr<CatalogPagingSource const> source,
            std::size_t skip) = 0;
        // Raised when the continue row changes on its own, which happens when a
        // next-episode lookup lands after the snapshot was already shown. Without
        // it a promoted card would not appear until Home was navigated to again.
        [[nodiscard]] virtual CatalogChangedToken AddContinueChangedHandler(
            CatalogChangedHandler handler) = 0;
        virtual void RemoveContinueChangedHandler(CatalogChangedToken token) noexcept = 0;
        // For a library or watch-history change made away from the page that shows
        // it, such as from a title's right-click menu: rebuilds the projections the
        // way RebuildLibrary does, then tells every subscriber, so the pages on
        // screen and the pane re-read them. Synchronous and network free.
        virtual void PublishUserStateChange() = 0;
        [[nodiscard]] virtual CatalogChangedToken AddUserStateChangedHandler(
            CatalogChangedHandler handler) = 0;
        virtual void RemoveUserStateChangedHandler(CatalogChangedToken token) noexcept = 0;
        // A title page's "More like this": titles of `type` from the first
        // shown addon catalog that filters by one of `genres` alone, this title
        // and repeats dropped, at most 20. Empty when no catalog can, or it
        // answered nothing. Throws when the request fails, and cancels when the
        // account changes before it returns. UI thread in and out.
        [[nodiscard]] virtual concurrency::task<std::optional<SimilarShelf>> FetchSimilarAsync(
            winrt::hstring type,
            winrt::hstring metaId,
            std::vector<winrt::hstring> genres) = 0;
    };

    class IMetadataService
    {
    public:
        virtual ~IMetadataService() = default;
        [[nodiscard]] virtual concurrency::task<void> LoadAsync(winrt::hstring type,winrt::hstring metaId) = 0;
        [[nodiscard]] virtual winrt::HaloDesktop::MediaDetail Detail() const = 0;
        // Title-level runtime in whole minutes, zero when the addon gave none or
        // the value did not parse. Episodes of a series share the title's value.
        [[nodiscard]] virtual std::int32_t RuntimeMinutes() const noexcept = 0;
        // The same figure for any title, without disturbing the loaded one: answered
        // from it when it is the title asked about, otherwise from the server.
        [[nodiscard]] virtual concurrency::task<std::int32_t> RuntimeMinutesForAsync(
            winrt::hstring type,
            winrt::hstring metaId) = 0;
        [[nodiscard]] virtual winrt::Windows::Foundation::Collections::IVectorView<winrt::HaloDesktop::Episode> Episodes(std::int32_t season) const = 0;
        // The validated meta of the title loaded last, as the server sent it;
        // empty before the first load and after an account change. A copy, so
        // a later load cannot change it under the caller.
        [[nodiscard]] virtual std::optional<::HaloDesktop::Api::Dto::MetaDetail> Meta() const = 0;
    };

    class ISourceService
    {
    public:
        virtual ~ISourceService() = default;
        // Resolves the sheet's sources. With StreamReuse::Recent it adopts the
        // request a title page already made for the same video, finished or still
        // waiting, rather than asking the addons a second time. Release names are
        // parsed off the UI thread. A failed resolve still completes the clear: the
        // previous title's answer is dropped before the failure is rethrown.
        // `ranking` is what a new request asks the backend to rank for; an adopted
        // request keeps what it was asked with (ParsedResolve::RankedFor says).
        [[nodiscard]] virtual concurrency::task<void> LoadAsync(
            winrt::HaloDesktop::SourcesNavParams const& parameters,
            StreamReuse reuse,
            StreamRankingInput ranking) = 0;
        // The streams for one video, shared with the sheet: one request answers
        // both. UI thread in and out. Throws when the request fails.
        [[nodiscard]] virtual concurrency::task<StreamFetch> RequestStreamsAsync(
            winrt::hstring type,
            winrt::hstring videoId) = 0;
        // What the last LoadAsync answered, parsed: never null, empty before the
        // first answer and after a failure or an account change. Shared and
        // immutable, so the sheet can rank it without a copy.
        [[nodiscard]] virtual std::shared_ptr<::HaloDesktop::Sources::ParsedResolve const> Current() const = 0;
        // Null for a key the current resolve does not hold. Request headers travel
        // with the request, never into a bound collection.
        [[nodiscard]] virtual winrt::HaloDesktop::PlaybackRequest BuildPlaybackRequest(winrt::hstring const& key) const = 0;
        [[nodiscard]] virtual concurrency::task<DownloadStartResult> StartDownloadAsync(
            winrt::hstring key,
            bool replaceExisting) = 0;
    };

    class IDownloadService
    {
    public:
        virtual ~IDownloadService() = default;
        virtual void Start() = 0;
        virtual void Stop() noexcept = 0;
        virtual void PauseAll() = 0;
        virtual void ResumeAll() = 0;
        virtual bool PauseTransfer(winrt::hstring const& id) = 0;
        virtual bool ResumeTransfer(winrt::hstring const& id) = 0;
        virtual bool CancelTransfer(winrt::hstring const& id) = 0;
        virtual bool DeleteReady(winrt::hstring const& id) = 0;
        virtual void RetryFailedTransfers() = 0;
        // Removes every download of the account signed in, finished or not,
        // with its files. Returns how many it asked the engine to remove.
        virtual std::size_t DeleteAllDownloads() = 0;
        virtual bool OpenDownloadDirectory() = 0;
        // Opens Explorer on a finished download's folder with its file selected.
        // A failure is returned rather than left in ActionError, because the caller
        // reports it where it happened instead of on the Downloads page.
        [[nodiscard]] virtual bool RevealInExplorer(winrt::hstring const& id) = 0;
        [[nodiscard]] virtual concurrency::task<DownloadStartResult> StartDownloadAsync(
            Downloads::DownloadStartRequest request) = 0;
        // Gives the downloads of partition `from` to `to` (both account keys)
        // and reads the list again (Downloads::TransferEngine::AdoptAccount).
        // Throws when the index cannot be rewritten, which changes nothing.
        // UI thread in and out.
        [[nodiscard]] virtual concurrency::task<void> AdoptAccountAsync(std::wstring from, std::wstring to) = 0;
        [[nodiscard]] virtual winrt::HaloDesktop::PlaybackRequest BuildPlaybackRequest(
            winrt::hstring const& id) const = 0;
        [[nodiscard]] virtual winrt::HaloDesktop::SourcesNavParams BuildSourcesNavigation(
            winrt::hstring const& id) const = 0;
        [[nodiscard]] virtual std::optional<winrt::HaloDesktop::PlaybackRequest> OfflineNext(
            winrt::hstring const& id) const = 0;
        [[nodiscard]] virtual std::optional<std::filesystem::path> SubtitlePath(
            winrt::hstring const& id) const = 0;
        [[nodiscard]] virtual bool IsRunning() const noexcept = 0;
        [[nodiscard]] virtual bool IsPausedAll() const noexcept = 0;
        [[nodiscard]] virtual bool HasCompleted(winrt::hstring const& videoId) const noexcept = 0;
        // Every finished download of this video, so the sources sheet can offer a
        // local copy without depending on an addon returning the same release again.
        [[nodiscard]] virtual std::vector<Downloads::CompletedDownloadSource> CompletedFor(
            winrt::hstring const& videoId) const = 0;
        // Every download of this video in any state, in index order, leaving out
        // one being deleted. What the sources sheet's saved copy card and save
        // states read.
        [[nodiscard]] virtual std::vector<Downloads::VideoDownload> DownloadsFor(
            winrt::hstring const& videoId) const = 0;
        [[nodiscard]] virtual std::int32_t ActiveCount() const noexcept = 0;
        // The signed-in account's downloads, oldest first, as the Downloads page
        // projects them. UI thread only. No URL or request header is in a record.
        [[nodiscard]] virtual std::vector<Downloads::DownloadRecord> const& Records() const noexcept = 0;
        // Combined transfer rate in MB/s, one sample per chart bar, oldest first.
        [[nodiscard]] virtual std::vector<double> const& Throughput() const noexcept = 0;
        [[nodiscard]] virtual std::optional<std::uint64_t> FreeBytes() const noexcept = 0;
        [[nodiscard]] virtual std::filesystem::path DownloadDirectory() const = 0;
        [[nodiscard]] virtual concurrency::task<void> SetDownloadDirectoryAsync(
            std::filesystem::path directory) = 0;
        [[nodiscard]] virtual winrt::hstring ActionError() const = 0;
        virtual DownloadChangedToken AddChangedHandler(DownloadChangedHandler handler) = 0;
        virtual void RemoveChangedHandler(DownloadChangedToken token) noexcept = 0;
    };

    class IAddonService
    {
    public:
        virtual ~IAddonService() = default;
        [[nodiscard]] virtual winrt::Windows::Foundation::Collections::IObservableVector<winrt::HaloDesktop::Addon> Items() const = 0;
        [[nodiscard]] virtual std::vector<::HaloDesktop::Api::Dto::AddonRecord> Records() const = 0;
        // Whether the caller's own list can be saved back, which needs every
        // personal row's transport URL. Global rows are judged per row.
        [[nodiscard]] virtual bool CanEditLists() const noexcept = 0;
        [[nodiscard]] virtual concurrency::task<void> LoadAsync() = 0;
        [[nodiscard]] virtual concurrency::task<void> AddAsync(winrt::hstring transportUrl) = 0;
        [[nodiscard]] virtual concurrency::task<void> RemoveAsync(winrt::hstring addonId) = 0;
        [[nodiscard]] virtual concurrency::task<void> SetCatalogsVisibleAsync(
            winrt::hstring addonId,
            bool visible) = 0;
        // Re-judges which rows can be edited against the session's admin flag
        // now, rebuilding Items when the answer changed. Cheap and idempotent.
        virtual void RefreshEditability() = 0;
        // Whether this account's list has been read and applied at least once.
        // A failed refresh keeps the list it had, so this stays true then.
        [[nodiscard]] virtual bool HasLoaded() const noexcept = 0;
        // Whether one scope's list can be sent back whole: every row of it
        // carries its transport URL (and, for the global list, the caller is
        // an admin).
        [[nodiscard]] virtual bool CanEditScope(bool global) const noexcept = 0;
        // Sends one scope's list in this id order. The ids must be exactly the
        // scope's rows; anything else throws without saving.
        [[nodiscard]] virtual concurrency::task<void> SaveOrderAsync(
            bool global,
            std::vector<winrt::hstring> orderedIds) = 0;
        // Whether the admin can share this own row with every user now.
        [[nodiscard]] virtual InstallForEveryoneCheck CheckInstallForEveryone(
            winrt::hstring const& addonId) const = 0;
        // Appends the row's URL to the global list, then removes the own copy
        // unless it is built in. Throws when the global save fails.
        [[nodiscard]] virtual concurrency::task<InstallForEveryoneOutcome> InstallForEveryoneAsync(
            winrt::hstring addonId) = 0;
    };

    class ISessionService
    {
    public:
        virtual ~ISessionService() = default;
        // The server the signed-in session talks to: the built-in one, or the
        // self-hosted server a username and password session was opened on.
        // The built-in one while signed out. Local data keyed by server and
        // account (downloads, the settings mirror, unsent progress) uses it.
        // Never shown on screen.
        [[nodiscard]] virtual winrt::hstring ServerUrl() const = 0;
        [[nodiscard]] virtual winrt::hstring UserId() const = 0;
        [[nodiscard]] virtual winrt::hstring UserName() const = 0;
        // Whether an account session exists. Halo used without an account has
        // none: ask Mode() whether there is anything to show.
        [[nodiscard]] virtual bool IsSignedIn() const noexcept = 0;
        [[nodiscard]] virtual SessionMode Mode() const noexcept = 0;
        // Empty while nobody is signed in, and while a signed-in account's id
        // is not known yet.
        [[nodiscard]] virtual std::optional<LocalDataOwner> DataOwner() const = 0;
        // Starts, or resumes, Halo without an account: an earlier profile is
        // used again (its data may still wait to move into an account), else
        // a new one is created. Completes once the built-in addons are in (as
        // far as they can be) and every service answers from this PC. Throws
        // when this PC's profile cannot be read or created; nothing changes
        // then. UI thread in and out; only while signed out.
        [[nodiscard]] virtual concurrency::task<void> ContinueWithoutAccountAsync() = 0;
        // Signed in while this PC still holds data from Halo without an
        // account, which has not moved into the account yet.
        [[nodiscard]] virtual bool HasDeviceDataToMove() const noexcept = 0;
        // The sign-in screen's line when this PC's profile could not be read
        // at launch; empty otherwise.
        [[nodiscard]] virtual std::wstring StartupDeviceError() const = 0;
        [[nodiscard]] virtual bool IsAdmin() const noexcept = 0;
        // The account's tier from a server that has tiers, and the fingerprint of
        // its profile picture. Both are empty until /auth/me has answered for the
        // signed-in account.
        [[nodiscard]] virtual std::optional<winrt::hstring> Plan() const = 0;
        [[nodiscard]] virtual std::optional<winrt::hstring> AvatarVersion() const = 0;
        [[nodiscard]] virtual std::uint64_t Generation() const noexcept = 0;
        [[nodiscard]] virtual concurrency::task<void> RestoreAsync() = 0;
        // Asks the built-in server how it signs people in. Throws when it
        // cannot be reached or answers nonsense; the error's message is the
        // sign-in screen's technical detail. UI thread in and out.
        [[nodiscard]] virtual concurrency::task<SignInDiscovery> DiscoverAuthenticationAsync() = 0;
        // A self-hosted server's /auth/config mode. Throws when it cannot be
        // reached. serverUrl is an address ParseServerAddress accepted.
        [[nodiscard]] virtual concurrency::task<std::wstring> CheckServerModeAsync(winrt::hstring serverUrl) = 0;
        // A username and password sign-in, on the built-in server (serverUrl
        // null) or on a self-hosted one, which the session then records and
        // talks to, and which is remembered for the form. The password is sent
        // once, to that exact server, and kept nowhere. A newer sign-in or
        // CancelSignIn supersedes it. UI thread in and out.
        [[nodiscard]] virtual concurrency::task<SignInAttempt> SignInWithPasswordAsync(
            std::optional<winrt::hstring> serverUrl,
            winrt::hstring username,
            winrt::hstring password) = 0;
        // The browser sign-in the last discovery found (OIDC or the add-on).
        // onOpened hears the sign-in page's address on the UI thread.
        [[nodiscard]] virtual concurrency::task<SignInAttempt> RequestBrowserSignInAsync(
            std::function<void(winrt::hstring const& authUrl)> onOpened) = 0;
        // The sign-in screen has taken a succeeded sign-in; it is no longer
        // discarded by CancelSignIn.
        virtual void AcknowledgeSignIn() noexcept = 0;
        // Supersedes the sign-in under way: a browser wait stops, and a
        // session it still gets is discarded.
        virtual void CancelSignIn() noexcept = 0;
        // The self-hosted server last signed in to from the form; empty for
        // none. Read off the UI thread.
        [[nodiscard]] virtual concurrency::task<winrt::hstring> LastServerAddressAsync() = 0;
        [[nodiscard]] virtual concurrency::task<std::optional<std::chrono::milliseconds>>
            ProbeHealthAsync() = 0;
        [[nodiscard]] virtual concurrency::task<void> SignOutAsync() = 0;
        // Raised on the UI thread when a sign-in, a sign-out or a rejected session
        // changes which account is signed in, after the services holding account
        // data have been reset for it. A view showing account data reloads here:
        // the page that was on screen when the account changed does not reload by
        // being navigated to again.
        [[nodiscard]] virtual IdentityChangedToken AddIdentityChangedHandler(
            IdentityChangedHandler handler) = 0;
        virtual void RemoveIdentityChangedHandler(IdentityChangedToken token) noexcept = 0;
        // Raised on the UI thread whenever what the account card shows (name,
        // admin flag, tier, picture fingerprint) changes, including when /auth/me
        // refreshes the same account, which raises no identity change. Raised
        // after the identity handlers when both apply.
        [[nodiscard]] virtual IdentityChangedToken AddProfileChangedHandler(
            IdentityChangedHandler handler) = 0;
        virtual void RemoveProfileChangedHandler(IdentityChangedToken token) noexcept = 0;
    };
}
