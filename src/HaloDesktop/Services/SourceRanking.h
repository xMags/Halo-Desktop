#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>
#include <winrt/base.h>

namespace HaloDesktop::Services
{
    // Which source plays best on this device: the one rule the Halo API and every
    // Halo client order sources by (the reference's `sources/ranking.ts`). Pure,
    // with no I/O, so a ranking the server sent and one made here from the same
    // streams cannot differ.
    //
    // The old order (cached, then resolution, then the largest file) made the
    // best pick on a 4K title the heaviest remux, which stalls on an ordinary
    // line. This one still prefers a file that plays at once, but only ranks the
    // biggest picture first when the line can carry it and the screen can show it.
    //
    // The reference's TypeScript and Kotlin copies of this rule are held to the
    // cases in its `source-ranking.json`, and so is this one
    // (tests/StabilityTests/SourceRankingTests.cpp). Change a rule in all of them.

    // The line speed assumed before anything has measured it, in megabits per
    // second: an ordinary broadband line, so a first run neither trusts every
    // remux nor writes off every 4K file.
    inline constexpr double AssumedLineMbps = 40.0;
    // The share of the line a stream may use and still be called safe. A line is
    // never all available (other traffic, the debrid host's own pace), and a file
    // needing exactly the line's speed would buffer at every busy scene.
    inline constexpr double LineHeadroom = 0.7;
    // How far a picture may outgrow the screen before its extra lines count as
    // wasted. A 1440p file on a 1200-pixel screen still looks sharper; a 2160p
    // file on a 1080p screen mostly costs bandwidth.
    inline constexpr double ScreenMargin = 1.25;
    // Bounds of a kept line reading, in megabits per second.
    inline constexpr double MinimumLineMbps = 0.5;
    inline constexpr double MaximumLineMbps = 100'000.0;
    // Largest accepted ranking inputs. Anything above is not a real device or
    // title, and is treated as unknown rather than trusted.
    inline constexpr double MaximumScreenHeight = 100'000.0;
    // A week: longer than any title, short enough to reject nonsense.
    inline constexpr double MaximumRuntimeSeconds = 604'800.0;

    // How a source sits on this device: it fits, its picture is far larger than
    // the screen, or it needs more than the line's safe share (and may buffer).
    // A source whose bitrate is unknown fits.
    enum class SourceFit
    {
        Fits,
        ExceedsScreen,
        OverBudget,
    };

    // What the device says about itself. Zero means unknown in both fields.
    struct RankingDevice final
    {
        // Measured line speed in megabits per second; 0 = not measured yet.
        double LineMbps{};
        // Physical pixels of the screen's shorter side; 0 = unknown, so no cap.
        double ScreenHeight{};
    };

    // A device plus the title's runtime, which turns file sizes into bitrates.
    struct StreamRankingInput final
    {
        double LineMbps{};
        double ScreenHeight{};
        // Runtime of the video in seconds; 0 = unknown, so every bitrate is unknown.
        double RuntimeSeconds{};

        [[nodiscard]] RankingDevice Device() const noexcept { return { LineMbps, ScreenHeight }; }
        // Whether two normalized inputs would rank the same streams the same way.
        bool operator==(StreamRankingInput const&) const = default;
    };

    // The facts of one source the rule reads.
    struct RankableSource final
    {
        // True when already on the debrid; false and empty rank the same.
        std::optional<bool> Cached;
        // The parser's vocabulary: 2160p, 1440p, 1080p, 720p, 480p, SD.
        std::optional<winrt::hstring> Quality;
        std::optional<std::uint64_t> SizeBytes;
        // Megabits per second the file needs; 0 when its size or runtime is unknown.
        double NeededMbps{};
    };

    // A source's place in the best-first order (0 is the pick) and its fit.
    struct SourceRank final
    {
        std::uint32_t Rank{};
        SourceFit Fit{ SourceFit::Fits };

        bool operator==(SourceRank const&) const = default;
    };

    // The share of the line, in megabits per second, a source may need and still fit.
    [[nodiscard]] double BudgetMbps(double lineMbps) noexcept;
    // Megabits per second a file of this size needs to play at its runtime; 0 when
    // either is unknown. Computed in the same order as the reference, so the same
    // inputs give the same number.
    [[nodiscard]] double NeededMbps(std::optional<std::uint64_t> sizeBytes, double runtimeSeconds) noexcept;
    [[nodiscard]] SourceFit FitOf(RankableSource const& source, RankingDevice const& device) noexcept;
    // Ranks sources best-first for this device. The answer is in input order:
    // entry `i` says where source `i` ranks and how it fits. Full ties keep their
    // input order.
    [[nodiscard]] std::vector<SourceRank> RankSources(
        std::vector<RankableSource> const& sources,
        RankingDevice const& device);
    // The line speed to keep after a playback session, from the reading kept so
    // far and the session's peak. A faster peak is new evidence and replaces it.
    // A slower peak replaces it only when playback stalled for buffering, since a
    // file that never needed the full line says nothing about the line getting
    // slower. A session that measured nothing changes nothing, and "not measured
    // yet" (0) stays 0 rather than becoming the lower bound.
    [[nodiscard]] double FoldLineSpeed(double previousMbps, double sessionPeakMbps, bool stalled) noexcept;
    // The ranking inputs as every caller must use them: anything not a finite
    // number, not positive or out of bounds is unknown (0); the line speed is kept
    // to two decimals and the others to whole numbers, so a value sent to the
    // server is always written in plain decimals and reads back the same.
    [[nodiscard]] StreamRankingInput NormalizeRankingInput(StreamRankingInput const& input) noexcept;
    // A ranking annotation as a client may trust it: a whole, non-negative rank
    // and a known fit name. A server is still untrusted input; anything else
    // (an older server sends none) is empty.
    [[nodiscard]] std::optional<SourceRank> ReadSourceRank(double rank, std::wstring_view fit) noexcept;
    // A normalized input value as the query string carries it: plain decimals,
    // never an exponent, with no trailing zeros ("12.5", "1080").
    [[nodiscard]] winrt::hstring FormatRankingNumber(double value);
}
