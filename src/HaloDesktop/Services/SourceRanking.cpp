#include "pch.h"
#include "Services/SourceRanking.h"

#include "Services/StreamInfo.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <numeric>
#include <string>

namespace
{
    namespace Services = ::HaloDesktop::Services;

    // Nominal picture height of each quality, in pixels; empty for a quality
    // outside the parser's vocabulary, which the screen never demotes.
    std::optional<double> QualityHeight(std::optional<winrt::hstring> const& quality) noexcept
    {
        if (!quality) return std::nullopt;
        if (*quality == L"2160p") return 2160.0;
        if (*quality == L"1440p") return 1440.0;
        if (*quality == L"1080p") return 1080.0;
        if (*quality == L"720p") return 720.0;
        if (*quality == L"480p" || *quality == L"SD") return 480.0;
        return std::nullopt;
    }

    int FitTier(Services::SourceFit fit) noexcept
    {
        switch (fit)
        {
        case Services::SourceFit::ExceedsScreen: return 1;
        case Services::SourceFit::OverBudget: return 2;
        case Services::SourceFit::Fits: break;
        }
        return 0;
    }

    struct Ranked final
    {
        std::size_t Index{};
        Services::RankableSource const* Source{};
        Services::SourceFit Fit{ Services::SourceFit::Fits };
    };

    // Negative when `a` ranks first, positive when `b` does, zero for a full tie.
    int Compare(Ranked const& a, Ranked const& b) noexcept
    {
        auto const cachedA = a.Source->Cached == true ? 0 : 1;
        auto const cachedB = b.Source->Cached == true ? 0 : 1;
        if (cachedA != cachedB) return cachedA - cachedB;
        auto const tier = FitTier(a.Fit) - FitTier(b.Fit);
        if (tier != 0) return tier;
        auto const quality = Services::QualityRank(a.Source->Quality) - Services::QualityRank(b.Source->Quality);
        // Nothing in this tier plays smoothly: the lightest file buffers least.
        if (a.Fit == Services::SourceFit::OverBudget)
        {
            if (a.Source->NeededMbps != b.Source->NeededMbps) return a.Source->NeededMbps < b.Source->NeededMbps ? -1 : 1;
            return quality;
        }
        // The larger file at equal resolution, since bitrate is the only quality
        // signal left once the labels match.
        if (quality != 0) return quality;
        auto const sizeA = a.Source->SizeBytes.value_or(0);
        auto const sizeB = b.Source->SizeBytes.value_or(0);
        if (sizeA == sizeB) return 0;
        return sizeA > sizeB ? -1 : 1;
    }

    bool IsReading(double mbps) noexcept
    {
        return std::isfinite(mbps) && mbps > 0.0;
    }

    double ClampLine(double mbps) noexcept
    {
        return std::clamp(mbps, Services::MinimumLineMbps, Services::MaximumLineMbps);
    }

    double BoundedOrZero(double value, double maximum) noexcept
    {
        if (!std::isfinite(value) || value <= 0.0 || value > maximum) return 0.0;
        return value;
    }
}

namespace HaloDesktop::Services
{
    double BudgetMbps(double lineMbps) noexcept
    {
        return (lineMbps > 0.0 ? lineMbps : AssumedLineMbps) * LineHeadroom;
    }

    double NeededMbps(std::optional<std::uint64_t> sizeBytes, double runtimeSeconds) noexcept
    {
        if (!sizeBytes || *sizeBytes == 0 || !(runtimeSeconds > 0.0) || !std::isfinite(runtimeSeconds)) return 0.0;
        return static_cast<double>(*sizeBytes) * 8.0 / runtimeSeconds / 1'000'000.0;
    }

    SourceFit FitOf(RankableSource const& source, RankingDevice const& device) noexcept
    {
        if (source.NeededMbps > 0.0 && source.NeededMbps > BudgetMbps(device.LineMbps)) return SourceFit::OverBudget;
        if (device.ScreenHeight > 0.0)
        {
            auto const height = QualityHeight(source.Quality);
            if (height && *height > device.ScreenHeight * ScreenMargin) return SourceFit::ExceedsScreen;
        }
        return SourceFit::Fits;
    }

    std::vector<SourceRank> RankSources(std::vector<RankableSource> const& sources, RankingDevice const& device)
    {
        std::vector<Ranked> ranked;
        ranked.reserve(sources.size());
        for (std::size_t index{}; index < sources.size(); ++index)
        {
            ranked.push_back({ index, &sources[index], FitOf(sources[index], device) });
        }
        // Stable, so full ties keep their input order.
        std::stable_sort(ranked.begin(), ranked.end(), [](Ranked const& left, Ranked const& right)
        {
            return Compare(left, right) < 0;
        });
        std::vector<SourceRank> answer(sources.size());
        for (std::size_t position{}; position < ranked.size(); ++position)
        {
            answer[ranked[position].Index] = { static_cast<std::uint32_t>(position), ranked[position].Fit };
        }
        return answer;
    }

    double FoldLineSpeed(double previousMbps, double sessionPeakMbps, bool stalled) noexcept
    {
        if (!IsReading(sessionPeakMbps)) return IsReading(previousMbps) ? ClampLine(previousMbps) : 0.0;
        if (!IsReading(previousMbps)) return ClampLine(sessionPeakMbps);
        if (sessionPeakMbps > previousMbps || stalled) return ClampLine(sessionPeakMbps);
        return ClampLine(previousMbps);
    }

    StreamRankingInput NormalizeRankingInput(StreamRankingInput const& input) noexcept
    {
        return {
            std::round(BoundedOrZero(input.LineMbps, MaximumLineMbps) * 100.0) / 100.0,
            std::round(BoundedOrZero(input.ScreenHeight, MaximumScreenHeight)),
            std::round(BoundedOrZero(input.RuntimeSeconds, MaximumRuntimeSeconds)),
        };
    }

    std::optional<SourceRank> ReadSourceRank(double rank, std::wstring_view fit) noexcept
    {
        constexpr auto MaximumRank = static_cast<double>((std::numeric_limits<std::uint32_t>::max)());
        if (!std::isfinite(rank) || rank < 0.0 || rank > MaximumRank || std::floor(rank) != rank) return std::nullopt;
        SourceFit parsed{};
        if (fit == L"fits") parsed = SourceFit::Fits;
        else if (fit == L"exceedsScreen") parsed = SourceFit::ExceedsScreen;
        else if (fit == L"overBudget") parsed = SourceFit::OverBudget;
        else return std::nullopt;
        return SourceRank{ static_cast<std::uint32_t>(rank), parsed };
    }

    winrt::hstring FormatRankingNumber(double value)
    {
        if (!std::isfinite(value) || value <= 0.0) return L"0";
        auto text = std::format(L"{:.2f}", value);
        while (text.back() == L'0') text.pop_back();
        if (text.back() == L'.') text.pop_back();
        return winrt::hstring{ text };
    }
}
