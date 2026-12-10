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
 * File: BattleFormattingUtils.hpp
 */

// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once

#include <string>
#include <vector>

class Battle;
class BattleRepository;
class ReportRepository;

namespace BattleFormattingUtils
{
struct UnitBattleIndicators
{
  std::wstring participation;
  std::wstring damage;
};

// Empty cells when there is no valid report period or no matching battle.
UnitBattleIndicators getUnitBattleIndicatorsForLatestReport(
  const ReportRepository& reports, const BattleRepository& battles, int unitNumber);

std::wstring formatPeriod(int month, int year);
std::wstring formatBattleCoordinates(const Battle& battle);
std::wstring formatBattleListEntry(const Battle& battle);
std::wstring formatSummary(const Battle& battle);
}
