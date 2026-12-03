/* 
 * Copyright (C) 2026 Arno Saxena
 *
 * Atlantis Majordomo
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * File: UiSizeProfile.cpp
 */

// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65

#include "GUI/Win32/UiSizeProfile.hpp"

#include <algorithm>
#include <cmath>

namespace UiSizeProfile
{

DisplayInfo queryDisplayInfoForWindow(HWND hwnd)
{
  DisplayInfo displayInfo;

  const HWND referenceWindow = hwnd ? hwnd : GetDesktopWindow();
  HMONITOR monitor = MonitorFromWindow(referenceWindow, MONITOR_DEFAULTTONEAREST);

  MONITORINFO monitorInfo {};
  monitorInfo.cbSize = sizeof(monitorInfo);
  if (monitor && GetMonitorInfoW(monitor, &monitorInfo) != FALSE)
  {
    displayInfo.availableWidth =
      (std::max)(0, static_cast<int>(monitorInfo.rcWork.right - monitorInfo.rcWork.left));
    displayInfo.availableHeight =
      (std::max)(0, static_cast<int>(monitorInfo.rcWork.bottom - monitorInfo.rcWork.top));
  }

  UINT dpi = 0;
  if (referenceWindow)
  {
    dpi = GetDpiForWindow(referenceWindow);
  }

  if (dpi == 0)
  {
    HDC screenDc = GetDC(nullptr);
    if (screenDc)
    {
      const int logicalDpiX = GetDeviceCaps(screenDc, LOGPIXELSX);
      if (logicalDpiX > 0)
      {
        dpi = static_cast<UINT>(logicalDpiX);
      }
      ReleaseDC(nullptr, screenDc);
    }
  }

  displayInfo.dpi = (dpi == 0) ? 96.0 : static_cast<double>(dpi);
  return displayInfo;
}

Metrics getMetrics(Profile profile)
{
  const double scale = UiProfilePolicy::getUiScaleFactor(profile);
  const auto scaled = [scale](int value)
  {
    return static_cast<int>(std::lround(value * scale));
  };

  return Metrics {
    .baseFontPx = scaled(11),
    .smallFontPx = scaled(9),
    .buttonHeight = scaled(18),
    .buttonMinWidth = scaled(70),
    .rowHeight = scaled(16),
    .headerHeight = scaled(18),
    .spacing = scaled(3),
    .margin = scaled(5),
    .dialogWidthScale = 0.82 * scale,
    .dialogHeightScale = 0.82 * scale,
  };
}

} // namespace UiSizeProfile
