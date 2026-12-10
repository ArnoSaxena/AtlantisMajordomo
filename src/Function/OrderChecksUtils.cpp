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
 * File: OrderChecksUtils.cpp
 */

// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#include "Function/OrderChecksUtils.hpp"

#include "Data/AppData.hpp"
#include "Function/AppDataUtils.hpp"
#include "Function/OrderWarningService.hpp"

#include <algorithm>
#include <iterator>
#include <tuple>
#include <vector>

namespace OrderChecksUtils
{

namespace
{
std::optional<UnitSearchUtils::UnitSelectionTarget> selectWarningUnit(
  const AppData& appData, const UnitSearchUtils::UnitSelectionTarget& selectedUnit, bool forward)
{
  using UnitSearchUtils::UnitSelectionTarget;
  std::vector<UnitSelectionTarget> warningUnits;
  for (const auto& warning : AppDataUtils::getWarningsForLatestPeriod(appData))
  {
    warningUnits.push_back({warning.unitNumber, warning.isNewUnit,
                            warning.xCoordinate, warning.yCoordinate, warning.zCoordinate});
  }
  if (warningUnits.empty())
  {
    return std::nullopt;
  }

  const auto key = [](const UnitSelectionTarget& unit)
  {
    return std::tie(unit.unitNumber, unit.isNewUnit, unit.xCoordinate, unit.yCoordinate, unit.zCoordinate);
  };
  std::sort(warningUnits.begin(), warningUnits.end(), [&](const auto& left, const auto& right)
  {
    return key(left) < key(right);
  });
  warningUnits.erase(std::unique(warningUnits.begin(), warningUnits.end(),
    [&](const auto& left, const auto& right) { return key(left) == key(right); }), warningUnits.end());

  const auto selected = std::find_if(warningUnits.begin(), warningUnits.end(), [&](const auto& unit)
  {
    return unit.unitNumber == selectedUnit.unitNumber && unit.isNewUnit == selectedUnit.isNewUnit &&
      (!unit.isNewUnit || (unit.xCoordinate == selectedUnit.xCoordinate &&
                          unit.yCoordinate == selectedUnit.yCoordinate &&
                          unit.zCoordinate == selectedUnit.zCoordinate));
  });
  if (selected == warningUnits.end())
  {
    return forward ? warningUnits.front() : warningUnits.back();
  }

  const auto index = static_cast<std::size_t>(std::distance(warningUnits.begin(), selected));
  const auto targetIndex = forward
    ? (index + 1) % warningUnits.size()
    : (index + warningUnits.size() - 1) % warningUnits.size();
  return warningUnits[targetIndex];
}
}

void runOrderChecksForMainFaction(AppData& appData,
                                  int selectedUnitNumber,
                                  const std::function<void()>& saveOrders,
                                  const std::function<void()>& populateUnits,
                                  const std::function<void()>& updateWarningsSummary,
                                  const std::function<void(int)>& updateSelectedUnitDetails)
{
  if (saveOrders)
  {
    saveOrders();
  }

  OrderWarningService::runForMainFaction(appData);

  if (populateUnits)
  {
    populateUnits();
  }

  if (updateWarningsSummary)
  {
    updateWarningsSummary();
  }

  if (selectedUnitNumber != 0 && updateSelectedUnitDetails)
  {
    updateSelectedUnitDetails(selectedUnitNumber);
  }
}

std::optional<UnitSearchUtils::UnitSelectionTarget> selectPreviousWarningUnit(
  const AppData& appData, const UnitSearchUtils::UnitSelectionTarget& selectedUnit)
{
  return selectWarningUnit(appData, selectedUnit, false);
}

std::optional<UnitSearchUtils::UnitSelectionTarget> selectNextWarningUnit(
  const AppData& appData, const UnitSearchUtils::UnitSelectionTarget& selectedUnit)
{
  return selectWarningUnit(appData, selectedUnit, true);
}

} // namespace OrderChecksUtils
