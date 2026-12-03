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
 * File: UiProfilePolicy.hpp
 */
#pragma once

namespace UiProfilePolicy
{

enum class Profile
{
  Auto,
  Compact,
  Standard,
  Large,
};

struct DisplayInfo
{
  int availableWidth { 1920 };
  int availableHeight { 1080 };
  double dpi { 96.0 };
};

Profile detectAutoProfile(const DisplayInfo& displayInfo);
Profile resolveProfile(Profile requestedProfile, const DisplayInfo& displayInfo);
double getUiScaleFactor(Profile profile);

enum class MapHexProfile
{
  Small,
  Medium,
  Large,
};

double getMapHexScaleFactor(MapHexProfile profile);

} // namespace UiProfilePolicy
