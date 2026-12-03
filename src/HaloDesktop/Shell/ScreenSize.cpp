#include "pch.h"
#include "Shell/ScreenSize.h"

#include <algorithm>
#include <windows.h>

namespace HaloDesktop::Shell
{
    double ScreenShortSidePixels(std::uintptr_t windowHandle) noexcept
    {
        if (windowHandle == 0) return 0.0;
        auto const monitor = MonitorFromWindow(reinterpret_cast<HWND>(windowHandle), MONITOR_DEFAULTTONEAREST);
        if (!monitor) return 0.0;
        MONITORINFO info{ sizeof(MONITORINFO) };
        if (!GetMonitorInfoW(monitor, &info)) return 0.0;
        auto const width = info.rcMonitor.right - info.rcMonitor.left;
        auto const height = info.rcMonitor.bottom - info.rcMonitor.top;
        if (width <= 0 || height <= 0) return 0.0;
        return static_cast<double>((std::min)(width, height));
    }
}
