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
 * File: AppDataUtils.hpp
 */

// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once

#include <string>
#include <utility>
#include <vector>

class AppConfig;
class AppData;
class Event;

namespace AppDataUtils
{
struct WarningRow
{
    int unitNumber { 0 };
    bool isNewUnit { false };
    int xCoordinate { 0 };
    int yCoordinate { 0 };
    int zCoordinate { 1 };
    std::wstring text;
};

std::wstring buildDateLabelText(const AppData* appData);

// Imports a report from filePath into appData. Optionally updates appConfig with the
// import folder and/or data file path and saves config. Returns true on success.
bool importReportFromFile(AppData& appData,
                          AppConfig* appConfig,
                          const std::wstring& filePath,
                          bool syncFactionFromHeader,
                          bool rememberReportImportFolder,
                          bool rememberDataFilePath);

// Returns the unit/new-unit numbers that have at least one warning and belong to
// the latest report period. The list is unsorted and de-duplicated by unit number
// so navigation and clearing remain consistent across both unit types.
std::vector<int> getWarningUnitNumbersForLatestPeriod(const AppData& appData);

// Returns every warning belonging to a unit/new-unit in the latest report
// period as warning rows, retaining the identity and coordinates of new units.
std::vector<WarningRow> getWarningsForLatestPeriod(const AppData& appData);

// Returns only this unit's errors from the latest report turn; history is retained.
std::vector<const Event*> getUnitErrorsForLatestPeriod(const AppData& appData, int unitNumber);
}
