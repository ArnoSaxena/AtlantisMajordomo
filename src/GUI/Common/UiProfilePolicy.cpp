/*
 * Copyright (C) 2026 Arno Saxena
 *
 * Atlantis Majordomo
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * File: UiProfilePolicy.cpp
 */

#include "GUI/Common/UiProfilePolicy.hpp"

namespace UiProfilePolicy
{

Profile detectAutoProfile(const DisplayInfo& displayInfo)
{
  const int width = displayInfo.availableWidth;
  const int height = displayInfo.availableHeight;
  const double dpi = displayInfo.dpi;

  // Constrained work areas take precedence, including mixed-DPI placements.
  if (width <= 1366 || height <= 768)
  {
    return Profile::Compact;
  }

  // Large pixel dimensions can justify the roomy profile independently of DPI.
  if (width >= 2560 || height >= 1440)
  {
    return Profile::Large;
  }

  if (dpi >= 168.0)
  {
    return Profile::Large;
  }

  if (dpi >= 144.0 && (width >= 1920 || height >= 1200))
  {
    return Profile::Large;
  }

  return Profile::Standard;
}

Profile resolveProfile(Profile requestedProfile, const DisplayInfo& displayInfo)
{
  return requestedProfile == Profile::Auto
    ? detectAutoProfile(displayInfo)
    : requestedProfile;
}

double getUiScaleFactor(Profile profile)
{
  switch (profile)
  {
    case Profile::Compact:
      return 0.9;
    case Profile::Large:
      return 1.2;
    case Profile::Auto:
    case Profile::Standard:
    default:
      return 1.0;
  }
}

double getMapHexScaleFactor(MapHexProfile profile)
{
  switch (profile)
  {
    case MapHexProfile::Small:
      return 1.2;
    case MapHexProfile::Medium:
      return 1.4;
    case MapHexProfile::Large:
      return 1.6;
    default:
      return 1.4;
  }
}

} // namespace UiProfilePolicy
