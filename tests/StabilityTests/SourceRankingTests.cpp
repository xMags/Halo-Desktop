#include "SourceRankingTests.h"

#include "SourceRankingVectors.h"

#include "Api/Dto.h"
#include "Playback/PlaybackLineSampler.h"
#include "Services/SourceRanking.h"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>

namespace
{
    namespace Json = winrt::Windows::Data::Json;
    namespace Services = HaloDesktop::Services;
    using HaloDesktop::Playback::PlaybackLineSampler;

    void Require(bool condition, std::string const& message)
    {
        if (!condition)
        {
            throw std::runtime_error{ message };
        }
    }

    std::string Narrow(winrt::hstring const& value)
    {
        return winrt::to_string(value);
    }

    std::optional<Services::SourceFit> FitNamed(winrt::hstring const& name)
    {
        if (name == L"fits") return Services::SourceFit::Fits;
        if (name == L"exceedsScreen") return Services::SourceFit::ExceedsScreen;
        if (name == L"overBudget") return Services::SourceFit::OverBudget;
        return std::nullopt;
    }

    Services::RankableSource ReadSource(Json::JsonObject const& source)
    {
        Services::RankableSource result;
        auto const cached = source.GetNamedValue(L"cached");
        if (cached.ValueType() == Json::JsonValueType::Boolean) result.Cached = cached.GetBoolean();
        auto const quality = source.GetNamedValue(L"quality");
        if (quality.ValueType() == Json::JsonValueType::String) result.Quality = quality.GetString();
        auto const size = source.GetNamedValue(L"sizeBytes");
        if (size.ValueType() == Json::JsonValueType::Number) result.SizeBytes = static_cast<std::uint64_t>(size.GetNumber());
        result.NeededMbps = source.GetNamedNumber(L"neededMbps");
        return result;
    }

    Json::JsonObject Vectors()
    {
        return Json::JsonObject::Parse(winrt::to_hstring(SourceRankingVectorsJson));
    }

    void TestRankingVectors()
    {
        auto const cases = Vectors().GetNamedArray(L"ranking");
        Require(cases.Size() > 0, "the ranking vectors held no case");
        for (auto const& value : cases)
        {
            auto const item = value.GetObject();
            auto const name = Narrow(item.GetNamedString(L"name"));
            auto const deviceObject = item.GetNamedObject(L"device");
            Services::RankingDevice const device{
                deviceObject.GetNamedNumber(L"lineMbps"),
                deviceObject.GetNamedNumber(L"screenHeight"),
            };
            std::vector<winrt::hstring> ids;
            std::vector<Services::RankableSource> sources;
            for (auto const& sourceValue : item.GetNamedArray(L"sources"))
            {
                auto const source = sourceValue.GetObject();
                ids.push_back(source.GetNamedString(L"id"));
                sources.push_back(ReadSource(source));
            }

            auto const ranks = Services::RankSources(sources, device);
            Require(ranks.size() == sources.size(), name + ": not every source was ranked");
            std::vector<winrt::hstring> order(sources.size());
            for (std::size_t index{}; index < ranks.size(); ++index)
            {
                Require(ranks[index].Rank < order.size() && order[ranks[index].Rank].empty(), name + ": the ranks were not a permutation");
                order[ranks[index].Rank] = ids[index];
            }
            auto const expected = item.GetNamedArray(L"order");
            Require(expected.Size() == order.size(), name + ": the expected order has another length");
            for (std::uint32_t position{}; position < expected.Size(); ++position)
            {
                Require(order[position] == expected.GetStringAt(position),
                    name + ": position " + std::to_string(position) + " was " + Narrow(order[position]));
            }
            auto const fits = item.GetNamedObject(L"fit");
            for (std::size_t index{}; index < ids.size(); ++index)
            {
                auto const fit = FitNamed(fits.GetNamedString(ids[index]));
                Require(fit && *fit == ranks[index].Fit, name + ": the fit of " + Narrow(ids[index]) + " was wrong");
            }
        }
    }

    void TestLineSpeedVectors()
    {
        for (auto const& value : Vectors().GetNamedArray(L"lineSpeed"))
        {
            auto const item = value.GetObject();
            auto const name = Narrow(item.GetNamedString(L"name"));
            auto const folded = Services::FoldLineSpeed(
                item.GetNamedNumber(L"previous"),
                item.GetNamedNumber(L"sessionPeak"),
                item.GetNamedBoolean(L"stalled"));
            Require(folded == item.GetNamedNumber(L"expect"), name + ": got " + std::to_string(folded));
        }
        auto const nan = std::numeric_limits<double>::quiet_NaN();
        auto const infinity = std::numeric_limits<double>::infinity();
        Require(Services::FoldLineSpeed(50.0, nan, true) == 50.0, "a broken peak changed the reading");
        Require(Services::FoldLineSpeed(nan, 30.0, false) == 30.0, "a broken reading was not replaced");
        Require(Services::FoldLineSpeed(50.0, infinity, false) == 50.0, "an infinite peak was taken");
    }

    void TestNeededMbps()
    {
        // 4.5 GB over an hour, as the reference computes it.
        Require(std::abs(Services::NeededMbps(4'500'000'000ull, 3600.0) - 10.0) < 1e-9, "the bitrate of a sized file was wrong");
        Require(Services::NeededMbps(std::nullopt, 3600.0) == 0.0, "a file of unknown size had a bitrate");
        Require(Services::NeededMbps(4'500'000'000ull, 0.0) == 0.0, "a file of unknown runtime had a bitrate");
        Require(Services::NeededMbps(0ull, 3600.0) == 0.0, "an empty size had a bitrate");
        Require(Services::BudgetMbps(0.0) == 28.0, "an unmeasured line did not leave a 28 Mbps budget");
        Require(Services::BudgetMbps(10.0) == 7.0, "a 10 Mbps line did not leave a 7 Mbps budget");
    }

    void TestNormalizedInput()
    {
        auto const nan = std::numeric_limits<double>::quiet_NaN();
        auto const normal = Services::NormalizeRankingInput({ 12.345, 1079.6, 7200.4 });
        Require(normal.LineMbps == 12.35 && normal.ScreenHeight == 1080.0 && normal.RuntimeSeconds == 7200.0,
            "the inputs were not rounded to two decimals and whole numbers");
        auto const broken = Services::NormalizeRankingInput({ nan, -5.0, 0.0 });
        Require(broken == Services::StreamRankingInput{}, "a broken, negative or zero input was not unknown");
        auto const huge = Services::NormalizeRankingInput({ 100'001.0, 100'001.0, 604'801.0 });
        Require(huge == Services::StreamRankingInput{}, "an out-of-bounds input was trusted");
        auto const bounds = Services::NormalizeRankingInput({ 100'000.0, 100'000.0, 604'800.0 });
        Require(bounds == Services::StreamRankingInput{ 100'000.0, 100'000.0, 604'800.0 }, "an input at its bound was dropped");

        // What the server's query schema accepts: plain decimals, no exponent.
        Require(Services::FormatRankingNumber(100'000.0) == L"100000", "a large reading was written with an exponent");
        Require(Services::FormatRankingNumber(12.35) == L"12.35", "a two-decimal reading was not kept");
        Require(Services::FormatRankingNumber(12.5) == L"12.5", "a trailing zero was kept");
        Require(Services::FormatRankingNumber(0.5) == L"0.5", "the lowest reading was written wrongly");
        Require(Services::FormatRankingNumber(1080.0) == L"1080", "a whole number was written with decimals");
        Require(Services::FormatRankingNumber(604'800.0) == L"604800", "the longest runtime was written wrongly");
    }

    void TestServedRank()
    {
        Require(Services::ReadSourceRank(3.0, L"overBudget") == Services::SourceRank{ 3, Services::SourceFit::OverBudget },
            "a well-formed rank was not read");
        Require(!Services::ReadSourceRank(-1.0, L"fits"), "a negative rank was trusted");
        Require(!Services::ReadSourceRank(1.5, L"fits"), "a fractional rank was trusted");
        Require(!Services::ReadSourceRank(std::numeric_limits<double>::quiet_NaN(), L"fits"), "a broken rank was trusted");
        Require(!Services::ReadSourceRank(0.0, L"Fits"), "an unknown fit was trusted");

        auto const payload = HaloDesktop::Api::Mappers::ParseStreams(Json::JsonValue::Parse(LR"({
            "results": [ { "addon": { "id": "a", "name": "A" }, "streams": [
                { "url": "https://cdn.test/1.mkv", "halo": { "rank": 1, "fit": "exceedsScreen" } },
                { "url": "https://cdn.test/2.mkv", "halo": { "rank": "0", "fit": "fits" } },
                { "url": "https://cdn.test/3.mkv", "halo": { "rank": 2 } },
                { "url": "https://cdn.test/4.mkv", "halo": [ 0, "fits" ] },
                { "url": "https://cdn.test/5.mkv" } ] } ],
            "errors": []
        })"));
        auto const& streams = payload.Results.at(0).Streams;
        Require(streams.size() == 5, "a stream with a malformed rank was dropped");
        Require(streams[0].Halo == Services::SourceRank{ 1, Services::SourceFit::ExceedsScreen }, "the server's rank was not read");
        Require(!streams[1].Halo && !streams[2].Halo && !streams[3].Halo, "a malformed rank was kept");
        Require(!streams[4].Halo, "a stream the server did not rank had a rank");
    }

    // 1 250 000 bytes a second is exactly 10 Mbps.
    constexpr double TenMbps = 1'250'000.0;

    void Filling(PlaybackLineSampler& sampler, double bytesPerSecond, std::size_t seconds)
    {
        sampler.CacheSpeed(bytesPerSecond);
        for (std::size_t second{}; second < seconds; ++second) sampler.Tick();
    }

    void TestLineSampler()
    {
        constexpr auto Window = PlaybackLineSampler::SampleWindow;
        {
            PlaybackLineSampler sampler;
            Filling(sampler, TenMbps, 10);
            Require(sampler.Result().PeakMbps == 0.0 && !sampler.Result().Stalled, "a line was measured before the cache said it was filling");
        }
        {
            // One burst second, then a steady 10 Mbps: the burst is averaged away.
            PlaybackLineSampler sampler;
            sampler.CacheIdleChanged(false);
            Filling(sampler, 10.0 * TenMbps, 1);
            Filling(sampler, TenMbps, Window - 2);
            Require(sampler.Result().PeakMbps == 0.0, "four samples were taken for a reading");
            Filling(sampler, TenMbps, 1);
            Require(sampler.Result().PeakMbps == (100.0 + 4.0 * 10.0) / 5.0, "the reading was not the five-second average");
            Filling(sampler, TenMbps, Window);
            Require(sampler.Result().PeakMbps == 28.0, "the peak was not kept once the window moved on");
        }
        {
            // An idle cache breaks the run, so its stale speed never counts.
            PlaybackLineSampler sampler;
            sampler.CacheIdleChanged(false);
            Filling(sampler, TenMbps, Window - 1);
            sampler.CacheIdleChanged(true);
            Filling(sampler, 50.0 * TenMbps, 10);
            sampler.CacheIdleChanged(false);
            Filling(sampler, TenMbps, Window - 1);
            Require(sampler.Result().PeakMbps == 0.0, "an idle cache did not break the run");
            Filling(sampler, TenMbps, 1);
            Require(sampler.Result().PeakMbps == 10.0, "a fresh run was not measured");
        }
        {
            // A broken speed reads as nothing arriving.
            PlaybackLineSampler sampler;
            sampler.CacheIdleChanged(false);
            Filling(sampler, std::numeric_limits<double>::quiet_NaN(), Window);
            sampler.CacheSpeed(-1.0);
            sampler.Tick();
            Require(sampler.Result().PeakMbps == 0.0, "a broken speed was measured");
        }
        {
            // A stall counts only after playback started and away from a seek.
            using Clock = PlaybackLineSampler::Clock;
            auto const at = [](std::int64_t milliseconds)
            {
                return Clock::time_point{ std::chrono::milliseconds{ milliseconds } };
            };
            auto const grace = PlaybackLineSampler::SeekStallGrace.count();

            PlaybackLineSampler opening;
            opening.PausedForCache(true, at(1'000));
            Require(!opening.Result().Stalled, "buffering before the first frame counted as a stall");

            PlaybackLineSampler seeking;
            seeking.PlaybackStarted();
            seeking.Seeked(at(10'000));
            seeking.PausedForCache(true, at(10'000 + grace - 1));
            Require(!seeking.Result().Stalled, "a seek's own refill counted as a stall");
            seeking.PausedForCache(false, at(10'000 + grace));
            Require(!seeking.Result().Stalled, "playing again counted as a stall");
            seeking.PausedForCache(true, at(10'000 + grace));
            Require(seeking.Result().Stalled, "a stall after the seek's grace did not count");

            PlaybackLineSampler playing;
            playing.PlaybackStarted();
            playing.PausedForCache(true, at(50'000));
            Require(playing.Result().Stalled, "a stall during playback did not count");
        }
    }
}

void RunSourceRankingTests()
{
    TestRankingVectors();
    TestLineSpeedVectors();
    TestNeededMbps();
    TestNormalizedInput();
    TestServedRank();
    TestLineSampler();
}
