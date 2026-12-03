#pragma once

#include <cstdint>

namespace HaloDesktop::Shell
{
    // Physical pixels of the shorter side of the monitor the window is on: what
    // the source ranking compares a picture's height with. The app is per-monitor
    // DPI aware, so the monitor's rectangle is already in physical pixels. Zero
    // (unknown, so no cap) for no window or a monitor that cannot be asked.
    [[nodiscard]] double ScreenShortSidePixels(std::uintptr_t windowHandle) noexcept;
}
