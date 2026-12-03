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
 * File: UnitSearchUtils.hpp
 */

// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once

#include <string>

class AppData;
class Region;

namespace UnitSearchUtils
{
enum class UnitSearchStatus
{
  EmptyInput,
  InvalidInput,
  NotFound,
  Found,
};

struct UnitSearchResult
{
  UnitSearchStatus status { UnitSearchStatus::EmptyInput };
  int unitNumber { 0 };
};

struct UnitSelectionContext
{
  int unitNumber { 0 };
  int xCoordinate { 0 };
  int yCoordinate { 0 };
  int zCoordinate { 1 };
  const Region* region { nullptr };
};

struct UnitSelectionTarget
{
  int unitNumber { 0 };
  bool isNewUnit { false };
  int xCoordinate { 0 };
  int yCoordinate { 0 };
  int zCoordinate { 1 };
};

bool tryParsePositiveUnitNumber(const std::wstring& text, int& unitNumber);
std::wstring buildUnitNotFoundMessage(int unitNumber);
UnitSearchResult resolveUnitSearch(const AppData& appData, const std::wstring& unitIdText);
bool tryBuildUnitSelectionContext(const AppData& appData, int unitNumber, UnitSelectionContext& context);
// Resolves current map targets, excluding stale units and disambiguating region-local NEW numbers.
bool tryBuildUnitSelectionContext(const AppData& appData, const UnitSelectionTarget& target,
                                  UnitSelectionContext& context);
}

