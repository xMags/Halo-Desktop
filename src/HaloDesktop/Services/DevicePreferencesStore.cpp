#include "pch.h"
#include "Services/DevicePreferencesStore.h"

#include "Services/SourceRanking.h"
#include "Storage/FileStorage.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace
{
    constexpr std::uint64_t MaximumPreferencesBytes = 1024u * 1024u;
    constexpr std::size_t MaximumHistoryItems = 20;
    constexpr std::size_t MaximumHistoryItemLength = HaloDesktop::Services::SearchHistoryTermLimit;
    constexpr double MaximumExactMilliseconds = 9007199254740992.0;
    // Counted in UTF-8 bytes as written, so the memory at its limit plus every
    // other field at theirs (about 45 KB with JSON escapes) stays well inside
    // the file limit above and a save that was accepted always reads back.
    constexpr std::size_t MaximumSubtitleMemoryBytes = 512u * 1024u;
    // A residential line faster than this is not something the warning needs to
    // model, and it keeps a corrupted file from producing an absurd threshold.
    constexpr double MaximumLineMbps = 100000.0;
    // A new peak has to clear the stored one by a tenth before it is worth a write.
    constexpr double LineMbpsWriteMargin = 1.1;
    // The sign-in form's server field limit, and a generous bound for a URL.
    constexpr std::size_t MaximumServerAddressLength = 512;
    constexpr std::size_t MaximumServerUrlLength = 4096;

    using HaloDesktop::Services::DevicePreferences;
    using JsonObject = winrt::Windows::Data::Json::JsonObject;
    using JsonValue = winrt::Windows::Data::Json::JsonValue;
    using JsonValueType = winrt::Windows::Data::Json::JsonValueType;

    std::wstring BoundedString(JsonObject const& root, wchar_t const* name, std::size_t maximumLength)
    {
        auto const value = root.TryLookup(name);
        if (!value || value.ValueType() != JsonValueType::String)
        {
            return {};
        }
        std::wstring text{ value.GetString() };
        return text.size() > maximumLength ? std::wstring{} : text;
    }

    // The saved window, or nothing when any part of it is missing or not a whole
    // number within a desktop's reach; RestorableBounds checks the rest.
    std::optional<HaloDesktop::Shell::SavedWindowPlacement> ReadWindowPlacement(JsonObject const& root)
    {
        constexpr double CoordinateLimit = 100000.0;
        auto const value = root.TryLookup(L"window");
        if (!value || value.ValueType() != JsonValueType::Object)
        {
            return std::nullopt;
        }
        auto const window = value.GetObject();
        auto const coordinate = [&window](wchar_t const* name) -> std::optional<std::int32_t>
        {
            auto const number = window.TryLookup(name);
            if (!number || number.ValueType() != JsonValueType::Number)
            {
                return std::nullopt;
            }
            auto const n = number.GetNumber();
            if (!std::isfinite(n) || std::floor(n) != n || n <= -CoordinateLimit || n >= CoordinateLimit)
            {
                return std::nullopt;
            }
            return static_cast<std::int32_t>(n);
        };
        auto const left = coordinate(L"left");
        auto const top = coordinate(L"top");
        auto const right = coordinate(L"right");
        auto const bottom = coordinate(L"bottom");
        if (!left || !top || !right || !bottom || *right <= *left || *bottom <= *top)
        {
            return std::nullopt;
        }
        auto const maximized = window.TryLookup(L"maximized");
        return HaloDesktop::Shell::SavedWindowPlacement{
            .Normal = { *left, *top, *right, *bottom },
            .Maximized = maximized && maximized.ValueType() == JsonValueType::Boolean && maximized.GetBoolean(),
        };
    }

    // A preferences file a newer Halo Desktop wrote: never replaced, so a
    // change made by this build is refused and the file waits for that build.
    class NewerPreferencesError final : public std::runtime_error
    {
    public:
        NewerPreferencesError()
            : std::runtime_error{ "These preferences were saved by a newer version of Halo Desktop." }
        {
        }
    };

    std::size_t SerializedBytes(JsonObject const& value)
    {
        return winrt::to_string(value.Stringify()).size();
    }

    DevicePreferences Parse(std::string const& raw)
    {
        DevicePreferences result;
        if (raw.empty())
        {
            return result;
        }
        auto const root = JsonObject::Parse(winrt::to_hstring(raw));
        auto const version = root.GetNamedNumber(L"version");
        if (std::isfinite(version) && version > 1.0)
        {
            throw NewerPreferencesError{};
        }
        if (!std::isfinite(version) || version != 1.0)
        {
            throw std::invalid_argument{ "The device preference version is unsupported." };
        }

        auto const theme = root.GetNamedNumber(L"theme", 2.0);
        if (std::isfinite(theme) && std::floor(theme) == theme && theme >= 0.0 && theme <= 2.0)
        {
            result.Theme = static_cast<std::int32_t>(theme);
        }

        if (root.HasKey(L"searchHistory"))
        {
            auto const history = root.GetNamedArray(L"searchHistory");
            auto const count = (std::min)(history.Size(), static_cast<std::uint32_t>(MaximumHistoryItems));
            result.SearchHistory.reserve(count);
            for (std::uint32_t index{}; index < count; ++index)
            {
                if (auto entry = HaloDesktop::Services::ParseSearchHistoryEntry(history.GetAt(index)))
                {
                    result.SearchHistory.push_back(std::move(*entry));
                }
            }
        }

        if (root.HasKey(L"subtitleSelectionMemory"))
        {
            auto const memory = root.GetNamedObject(L"subtitleSelectionMemory");
            if (SerializedBytes(memory) <= MaximumSubtitleMemoryBytes)
            {
                result.SubtitleSelectionMemory = JsonObject::Parse(memory.Stringify());
            }
        }
        auto const line = root.GetNamedNumber(L"measuredLineMbps", 0.0);
        if (std::isfinite(line) && line > 0.0)
        {
            result.MeasuredLineMbps = (std::min)(line, MaximumLineMbps);
        }
        result.SourceRankingTipDismissed = root.GetNamedBoolean(L"sourceRankingTipDismissed", false);
        result.ResumePlayback = root.GetNamedBoolean(L"resumePlayback", true);
        result.HardwareDecoding = root.GetNamedBoolean(L"hardwareDecoding", true);
        result.DiscordPresence = root.GetNamedBoolean(L"discordPresence", true);
        result.FillPicture = root.GetNamedBoolean(L"fillPicture", false);
        result.TranslucentWindow = root.GetNamedBoolean(L"translucentWindow", true);
        result.Window = ReadWindowPlacement(root);
        result.LastServerAddress = BoundedString(root, L"lastServerAddress", MaximumServerAddressLength);
        result.SessionServerUrl = BoundedString(root, L"sessionServerUrl", MaximumServerUrlLength);
        return result;
    }

    std::string Serialize(DevicePreferences const& value)
    {
        JsonObject root;
        root.Insert(L"version", JsonValue::CreateNumberValue(1));
        root.Insert(L"theme", JsonValue::CreateNumberValue(std::clamp(value.Theme, 0, 2)));

        winrt::Windows::Data::Json::JsonArray history;
        std::size_t count{};
        for (auto const& entry : value.SearchHistory)
        {
            if (count == MaximumHistoryItems)
            {
                break;
            }
            if (entry.Term.empty() || entry.Term.size() > MaximumHistoryItemLength)
            {
                continue;
            }
            JsonObject row;
            row.Insert(L"term", JsonValue::CreateStringValue(entry.Term));
            row.Insert(L"at", JsonValue::CreateNumberValue(static_cast<double>((std::max)(entry.At, std::int64_t{}))));
            history.Append(row);
            ++count;
        }
        root.Insert(L"searchHistory", history);

        auto memory = value.SubtitleSelectionMemory;
        if (memory && SerializedBytes(memory) <= MaximumSubtitleMemoryBytes)
        {
            root.Insert(L"subtitleSelectionMemory", JsonObject::Parse(memory.Stringify()));
        }
        else
        {
            root.Insert(L"subtitleSelectionMemory", JsonObject{});
        }
        root.Insert(
            L"measuredLineMbps",
            JsonValue::CreateNumberValue(std::clamp(value.MeasuredLineMbps, 0.0, MaximumLineMbps)));
        root.Insert(L"sourceRankingTipDismissed", JsonValue::CreateBooleanValue(value.SourceRankingTipDismissed));
        root.Insert(L"resumePlayback", JsonValue::CreateBooleanValue(value.ResumePlayback));
        root.Insert(L"hardwareDecoding", JsonValue::CreateBooleanValue(value.HardwareDecoding));
        root.Insert(L"discordPresence", JsonValue::CreateBooleanValue(value.DiscordPresence));
        root.Insert(L"fillPicture", JsonValue::CreateBooleanValue(value.FillPicture));
        root.Insert(L"translucentWindow", JsonValue::CreateBooleanValue(value.TranslucentWindow));
        if (value.Window)
        {
            JsonObject window;
            window.Insert(L"left", JsonValue::CreateNumberValue(value.Window->Normal.Left));
            window.Insert(L"top", JsonValue::CreateNumberValue(value.Window->Normal.Top));
            window.Insert(L"right", JsonValue::CreateNumberValue(value.Window->Normal.Right));
            window.Insert(L"bottom", JsonValue::CreateNumberValue(value.Window->Normal.Bottom));
            window.Insert(L"maximized", JsonValue::CreateBooleanValue(value.Window->Maximized));
            root.Insert(L"window", window);
        }
        if (!value.LastServerAddress.empty() && value.LastServerAddress.size() <= MaximumServerAddressLength)
        {
            root.Insert(L"lastServerAddress", JsonValue::CreateStringValue(value.LastServerAddress));
        }
        if (!value.SessionServerUrl.empty() && value.SessionServerUrl.size() <= MaximumServerUrlLength)
        {
            root.Insert(L"sessionServerUrl", JsonValue::CreateStringValue(value.SessionServerUrl));
        }
        auto serialized = winrt::to_string(root.Stringify());
        // The bounds above keep this from happening; if they ever drift, no
        // file is written that the next read would refuse.
        if (serialized.size() > MaximumPreferencesBytes)
        {
            throw std::length_error{ "The device preferences exceed their size limit." };
        }
        return serialized;
    }

    // `<stem>.corrupt-<milliseconds><extension>` beside the file.
    std::filesystem::path CorruptCopyPath(std::filesystem::path const& path, std::int64_t at)
    {
        return path.parent_path()
            / (path.stem().wstring() + L".corrupt-" + std::to_wstring(at) + path.extension().wstring());
    }

    bool IsCorruptCopyOf(std::filesystem::path const& candidate, std::filesystem::path const& path)
    {
        auto const name = candidate.filename().wstring();
        auto const prefix = path.stem().wstring() + L".corrupt-";
        auto const extension = path.extension().wstring();
        if (name.size() <= prefix.size() + extension.size()) return false;
        if (name.compare(0, prefix.size(), prefix) != 0) return false;
        if (name.compare(name.size() - extension.size(), extension.size(), extension) != 0) return false;
        auto const digits = name.substr(prefix.size(), name.size() - prefix.size() - extension.size());
        return std::all_of(digits.begin(), digits.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; });
    }

    // Copies a file that was read but is not a preferences document aside
    // before defaults replace it, keeping only this newest copy so a file that
    // keeps breaking cannot fill the folder. Throws when the copy cannot be
    // made, which refuses the change: the file is then left as it is.
    void KeepCorruptCopy(std::filesystem::path const& path, std::string const& raw)
    {
        auto const at = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        auto const copy = CorruptCopyPath(path, at);
        HaloDesktop::Storage::WriteUtf8FileAtomic(copy, raw);
        std::error_code error;
        std::vector<std::filesystem::path> older;
        for (auto const& entry : std::filesystem::directory_iterator{ path.parent_path(), error })
        {
            if (entry.path() != copy && IsCorruptCopyOf(entry.path(), path)) older.push_back(entry.path());
        }
        for (auto const& stale : older)
        {
            std::filesystem::remove(stale, error);
        }
    }

    template <typename Mutation>
    void Mutate(
        std::filesystem::path const& path,
        std::mutex& processMutex,
        Mutation&& mutation)
    {
        std::scoped_lock const processLock{ processMutex };
        HaloDesktop::Storage::FileMutationLock const fileLock{ path };
        // A file that could not be read (held open by another program, over
        // the size limit, a disk error) throws out of here and is left as it
        // is: writing defaults over it would lose every preference it holds.
        // The next mutation tries again. A missing file reads as empty.
        auto const raw = HaloDesktop::Storage::ReadUtf8File(path, MaximumPreferencesBytes);
        DevicePreferences current;
        try
        {
            current = Parse(raw);
        }
        catch (NewerPreferencesError const&)
        {
            // A newer build's file: left exactly as it is.
            throw;
        }
        catch (...)
        {
            // Read, but not a preferences document: a copy is kept aside, and
            // then it starts again from the defaults.
            KeepCorruptCopy(path, raw);
            current = {};
        }
        std::invoke(std::forward<Mutation>(mutation), current);
        HaloDesktop::Storage::WriteUtf8FileAtomic(path, Serialize(current));
    }
}

namespace HaloDesktop::Services
{
    std::optional<SearchHistoryEntry> ParseSearchHistoryEntry(
        winrt::Windows::Data::Json::IJsonValue const& value)
    {
        if (!value)
        {
            return std::nullopt;
        }
        SearchHistoryEntry entry;
        if (value.ValueType() == JsonValueType::String)
        {
            entry.Term = std::wstring{ value.GetString() };
        }
        else if (value.ValueType() == JsonValueType::Object)
        {
            auto const object = value.GetObject();
            auto const term = object.TryLookup(L"term");
            if (!term || term.ValueType() != JsonValueType::String)
            {
                return std::nullopt;
            }
            entry.Term = std::wstring{ term.GetString() };
            if (auto const at = object.TryLookup(L"at"); at && at.ValueType() == JsonValueType::Number)
            {
                // Milliseconds since the epoch fit a double exactly up to 2^53.
                auto const number = at.GetNumber();
                if (std::isfinite(number) && number >= 0.0 && number <= MaximumExactMilliseconds)
                {
                    entry.At = static_cast<std::int64_t>(std::floor(number));
                }
            }
        }
        else
        {
            return std::nullopt;
        }
        if (entry.Term.empty() || entry.Term.size() > MaximumHistoryItemLength)
        {
            return std::nullopt;
        }
        return entry;
    }

    DevicePreferencesStore::DevicePreferencesStore(std::filesystem::path path)
        : m_path(std::filesystem::absolute(std::move(path)).lexically_normal())
    {
        if (m_path.empty() || m_path.parent_path().empty())
        {
            throw std::invalid_argument{ "A device preference path is required." };
        }
    }

    std::int32_t DevicePreferencesStore::Theme() const noexcept
    {
        try { return Read().Theme; } catch (...) { return 2; }
    }

    void DevicePreferencesStore::Theme(std::int32_t value)
    {
        Mutate(m_path, m_mutex, [value](DevicePreferences& current)
        {
            current.Theme = std::clamp(value, 0, 2);
        });
    }

    std::vector<SearchHistoryEntry> DevicePreferencesStore::SearchHistory() const
    {
        try { return Read().SearchHistory; } catch (...) { return {}; }
    }

    void DevicePreferencesStore::SearchHistory(std::vector<SearchHistoryEntry> value)
    {
        Mutate(m_path, m_mutex, [value = std::move(value)](DevicePreferences& current) mutable
        {
            current.SearchHistory = std::move(value);
        });
    }

    winrt::Windows::Data::Json::JsonObject DevicePreferencesStore::SubtitleSelectionMemory() const
    {
        try { return Read().SubtitleSelectionMemory; } catch (...) { return {}; }
    }

    void DevicePreferencesStore::SubtitleSelectionMemory(
        winrt::Windows::Data::Json::JsonObject const& value)
    {
        auto const snapshot = value ? JsonObject::Parse(value.Stringify()) : JsonObject{};
        if (SerializedBytes(snapshot) > MaximumSubtitleMemoryBytes)
        {
            throw std::invalid_argument{ "Subtitle selection memory is too large." };
        }
        Mutate(m_path, m_mutex, [snapshot](DevicePreferences& current)
        {
            current.SubtitleSelectionMemory = JsonObject::Parse(snapshot.Stringify());
        });
    }

    bool DevicePreferencesStore::SourceRankingTipDismissed() const noexcept
    {
        try { return Read().SourceRankingTipDismissed; } catch (...) { return false; }
    }

    void DevicePreferencesStore::SourceRankingTipDismissed(bool value)
    {
        Mutate(m_path, m_mutex, [value](DevicePreferences& current)
        {
            current.SourceRankingTipDismissed = value;
        });
    }

    bool DevicePreferencesStore::ResumePlayback() const noexcept
    {
        try { return Read().ResumePlayback; } catch (...) { return true; }
    }

    void DevicePreferencesStore::ResumePlayback(bool value)
    {
        Mutate(m_path, m_mutex, [value](DevicePreferences& current)
        {
            current.ResumePlayback = value;
        });
    }

    bool DevicePreferencesStore::HardwareDecoding() const noexcept
    {
        try { return Read().HardwareDecoding; } catch (...) { return true; }
    }

    void DevicePreferencesStore::HardwareDecoding(bool value)
    {
        Mutate(m_path, m_mutex, [value](DevicePreferences& current)
        {
            current.HardwareDecoding = value;
        });
    }

    bool DevicePreferencesStore::DiscordPresence() const noexcept
    {
        try { return Read().DiscordPresence; } catch (...) { return true; }
    }

    void DevicePreferencesStore::DiscordPresence(bool value)
    {
        Mutate(m_path, m_mutex, [value](DevicePreferences& current)
        {
            current.DiscordPresence = value;
        });
    }

    bool DevicePreferencesStore::FillPicture() const noexcept
    {
        try { return Read().FillPicture; } catch (...) { return false; }
    }

    void DevicePreferencesStore::FillPicture(bool value)
    {
        Mutate(m_path, m_mutex, [value](DevicePreferences& current)
        {
            current.FillPicture = value;
        });
    }

    std::optional<::HaloDesktop::Shell::SavedWindowPlacement> DevicePreferencesStore::WindowPlacement() const noexcept
    {
        try { return Read().Window; } catch (...) { return std::nullopt; }
    }

    void DevicePreferencesStore::WindowPlacement(::HaloDesktop::Shell::SavedWindowPlacement const& value)
    {
        Mutate(m_path, m_mutex, [value](DevicePreferences& current)
        {
            current.Window = value;
        });
    }

    // An unreadable file keeps the window as it ships: translucent.
    bool DevicePreferencesStore::TranslucentWindow() const noexcept
    {
        try { return Read().TranslucentWindow; } catch (...) { return true; }
    }

    void DevicePreferencesStore::TranslucentWindow(bool value)
    {
        Mutate(m_path, m_mutex, [value](DevicePreferences& current)
        {
            current.TranslucentWindow = value;
        });
    }

    double DevicePreferencesStore::MeasuredLineMbps() const noexcept
    {
        {
            std::scoped_lock const lock{ m_mutex };
            if (m_lineMbps) return *m_lineMbps;
        }
        auto value = 0.0;
        try { value = Read().MeasuredLineMbps; } catch (...) { value = 0.0; }
        std::scoped_lock const lock{ m_mutex };
        m_lineMbps = value;
        return value;
    }

    void DevicePreferencesStore::RecordMeasuredLineMbps(double megabitsPerSecond)
    {
        if (!std::isfinite(megabitsPerSecond) || megabitsPerSecond <= 0.0) return;
        auto const sample = (std::min)(megabitsPerSecond, MaximumLineMbps);
        if (sample <= MeasuredLineMbps() * LineMbpsWriteMargin) return;
        try
        {
            Mutate(m_path, m_mutex, [sample](DevicePreferences& current)
            {
                if (sample > current.MeasuredLineMbps) current.MeasuredLineMbps = sample;
            });
        }
        catch (...)
        {
            return;
        }
        std::scoped_lock const lock{ m_mutex };
        m_lineMbps = sample;
    }

    void DevicePreferencesStore::FoldPlaybackLineMbps(double sessionPeakMbps, bool stalled)
    {
        auto const previous = MeasuredLineMbps();
        if (FoldLineSpeed(previous, sessionPeakMbps, stalled) == previous) return;
        auto stored = previous;
        try
        {
            // Folded again under the file lock, from what the file holds, so a
            // reading another process wrote meanwhile is not lost.
            Mutate(m_path, m_mutex, [sessionPeakMbps, stalled, &stored](DevicePreferences& current)
            {
                current.MeasuredLineMbps = FoldLineSpeed(current.MeasuredLineMbps, sessionPeakMbps, stalled);
                stored = current.MeasuredLineMbps;
            });
        }
        catch (...)
        {
            return;
        }
        std::scoped_lock const lock{ m_mutex };
        m_lineMbps = stored;
    }

    std::wstring DevicePreferencesStore::LastServerAddress() const
    {
        try { return Read().LastServerAddress; } catch (...) { return {}; }
    }

    void DevicePreferencesStore::LastServerAddress(std::wstring value)
    {
        if (value.size() > MaximumServerAddressLength)
        {
            throw std::invalid_argument{ "The server address is too long." };
        }
        Mutate(m_path, m_mutex, [value = std::move(value)](DevicePreferences& current) mutable
        {
            current.LastServerAddress = std::move(value);
        });
    }

    std::wstring DevicePreferencesStore::SessionServerUrl() const
    {
        try { return Read().SessionServerUrl; } catch (...) { return {}; }
    }

    void DevicePreferencesStore::SessionServerUrl(std::wstring value)
    {
        if (value.size() > MaximumServerUrlLength)
        {
            throw std::invalid_argument{ "The server URL is too long." };
        }
        Mutate(m_path, m_mutex, [value = std::move(value)](DevicePreferences& current) mutable
        {
            current.SessionServerUrl = std::move(value);
        });
    }

    bool DevicePreferencesStore::ImportIfMissing(DevicePreferences const& value)
    {
        std::scoped_lock const processLock{ m_mutex };
        HaloDesktop::Storage::FileMutationLock const fileLock{ m_path };
        if (std::filesystem::exists(m_path))
        {
            return false;
        }
        HaloDesktop::Storage::WriteUtf8FileAtomic(m_path, Serialize(value));
        return true;
    }

    std::filesystem::path const& DevicePreferencesStore::Path() const noexcept
    {
        return m_path;
    }

    DevicePreferences DevicePreferencesStore::Read() const
    {
        std::scoped_lock const processLock{ m_mutex };
        HaloDesktop::Storage::FileMutationLock const fileLock{ m_path };
        return Parse(HaloDesktop::Storage::ReadUtf8File(m_path, MaximumPreferencesBytes));
    }

    void DevicePreferencesStore::Write(DevicePreferences const& value)
    {
        std::scoped_lock const processLock{ m_mutex };
        HaloDesktop::Storage::FileMutationLock const fileLock{ m_path };
        HaloDesktop::Storage::WriteUtf8FileAtomic(m_path, Serialize(value));
    }
}
