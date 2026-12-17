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
 * File: TradeTaxUtils.hpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once

#include "Function/UnitSearchUtils.hpp"

#include <string>
#include <cstdint>
#include <vector>

class AppData;
class Region;

namespace TradeTaxUtils
{
enum class RowSeverity
{
  Green,
  Yellow,
  Red,
};

struct TaxRow
{
  std::wstring coordinates;
  int maxTax { 0 };
  int untaxed { 0 };
  int potentialTaxers { 0 };
  RowSeverity severity { RowSeverity::Green };
};

struct ResourceRow
{
  std::wstring coordinates;
  std::wstring resourceToken;
  int maxAmount { 0 };
  int afterCommandsAmount { 0 };
  RowSeverity severity { RowSeverity::Green };
};

struct TradeRow
{
  std::wstring itemToken;
  std::wstring saleSettlement;
  std::wstring saleCoordinates;
  int saleAmount { 0 };
  int salePrice { 0 };
  std::wstring wantedSettlement;
  std::wstring wantedCoordinates;
  int wantedAmount { 0 };
  int wantedPrice { 0 };
};

struct MaintenanceRow
{
  std::wstring coordinates;
  std::int64_t requiredSilver { 0 };
  std::int64_t availableSilver { 0 };
  std::int64_t silverChange { 0 };
  RowSeverity severity { RowSeverity::Red };
};

struct TaxingUnitRow
{
  int men { 0 };
  UnitSearchUtils::UnitSelectionTarget target;
  std::wstring unitName;
  int factionNumber { 0 };
  std::wstring factionName;
};

struct TaxReport
{
  std::wstring summaryText;
  std::vector<TaxingUnitRow> taxingUnits;
};

std::vector<TaxRow> buildTaxRows(const AppData& appData);
std::vector<ResourceRow> buildResourceRows(const AppData& appData);
// Matches all reported settlement markets, without filtering by report date or profit.
std::vector<TradeRow> buildTradeRows(const AppData& appData);
// Uses projected movement destinations and after-orders inventories; silver is pooled per region.
// Silver change subtracts maintenance and the region's reported silver from available silver.
// Unknown movement costs are estimated at 1; passengers follow their sailing fleet owner.
std::vector<MaintenanceRow> buildMaintenanceRows(const AppData& appData,
                                                int maintenancePerMan,
                                                int maintenancePerLeader);

// Taxers are people in main-faction units with TAX orders, using their after-orders inventory.
// Maximum/potential taxers use the configured positive taxPerMan amount.
// Additional taxers needed exclude already assigned people and cannot be negative.
TaxReport buildTaxReport(const AppData& appData, const Region& region);
std::wstring buildTaxReportText(const AppData& appData, const Region& region);
}
