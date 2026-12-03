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
 * File: OrderChecksUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Data/AppData.hpp"
#include "Data/Unit.hpp"
#include "Data/UnitNew.hpp"
#include "Function/OrderChecksUtils.hpp"

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{

template<typename Repository>
class EmptyRepositoryMock : public Repository
{
};

class ReportRepositoryMock : public ReportRepository
{
public:
  bool getLatestPeriod(int& month, int& year) const override
  {
    if (!hasLatestPeriod)
    {
      return false;
    }

    month = latestMonth;
    year = latestYear;
    return true;
  }

  bool hasLatestPeriod { true };
  int latestMonth { 6 };
  int latestYear { 10 };
};

class UnitRepositoryMock : public UnitRepository
{
public:
  Unit* findByNumber(int unitNumber) override
  {
    for (Unit* unit : entries)
    {
      if (unit->getUnitNumber() == unitNumber) return unit;
    }
    return nullptr;
  }

  const Unit* findByNumber(int unitNumber) const override
  {
    for (const Unit* unit : entries)
    {
      if (unit->getUnitNumber() == unitNumber) return unit;
    }
    return nullptr;
  }

  std::size_t size() const override
  {
    return entries.size();
  }

  const Unit& at(std::size_t index) const override
  {
    return *entries.at(index);
  }

  std::vector<Unit*> entries;
};

class UnitNewRepositoryMock : public UnitNewRepository
{
public:
  std::size_t size() const override
  {
    return entries.size();
  }

  const UnitNew& at(std::size_t index) const override
  {
    return *entries.at(index);
  }

  std::vector<UnitNew*> entries;
};

struct OrderChecksUtilsFixture
{
  ReportRepositoryMock reports;
  EmptyRepositoryMock<FactionRepository> factions;
  EmptyRepositoryMock<ItemRepository> items;
  EmptyRepositoryMock<SkillRepository> skills;
  EmptyRepositoryMock<RegionRepository> regions;
  UnitRepositoryMock units;
  UnitNewRepositoryMock newUnits;
  EmptyRepositoryMock<BattleRepository> battles;
  EmptyRepositoryMock<EventRepository> events;
  EmptyRepositoryMock<StructureRepository> structures;
  EmptyRepositoryMock<StructInfoRepository> structureInfo;
  EmptyRepositoryMock<OrderRepository> orders;

  AppData appData{
    AppData::Repositories{
      reports,
      factions,
      items,
      skills,
      regions,
      units,
      newUnits,
      battles,
      events,
      structures,
      structureInfo,
      orders
    }
  };

  Unit& createUnit(int unitNumber)
  {
    auto unit = std::make_unique<Unit>(
      unitNumber, L"Test Unit", 1, 0, unitNumber, 0, 1,
      std::vector<std::wstring>{},
      std::map<std::wstring, int>{},
      0, 0, 0, 0, 0,
      std::map<std::wstring, int>{},
      6, 10, false);
    Unit* result = unit.get();
    ownedUnits.push_back(std::move(unit));
    units.entries.push_back(result);
    return *result;
  }

  UnitNew& createNewUnit(int unitNumber)
  {
    auto unit = std::make_unique<UnitNew>(
      unitNumber, L"Test New Unit", 0, unitNumber, 0, 1,
      std::vector<std::wstring>{},
      std::map<std::wstring, int>{},
      0, 0, 0, 0, 0,
      std::map<std::wstring, int>{},
      6, 10, 1);
    UnitNew* result = unit.get();
    ownedNewUnits.push_back(std::move(unit));
    newUnits.entries.push_back(result);
    return *result;
  }

private:
  std::vector<std::unique_ptr<Unit>> ownedUnits;
  std::vector<std::unique_ptr<UnitNew>> ownedNewUnits;
};

} // namespace

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils runs order-check callbacks in sequence around warning refresh", "[OrderChecksUtils]")
{
  Unit& unit = createUnit(42);
  unit.addWarning(L"existing warning");

  std::vector<std::wstring> callbackOrder;
  bool warningsPresentWhenSaving = false;
  bool warningsClearedWhenPopulating = false;
  int updatedUnitNumber = 0;

  OrderChecksUtils::runOrderChecksForMainFaction(
    appData,
    42,
    [&]
    {
      callbackOrder.push_back(L"save");
      warningsPresentWhenSaving = !unit.getWarnings().empty();
    },
    [&]
    {
      callbackOrder.push_back(L"populate");
      warningsClearedWhenPopulating = unit.getWarnings().empty();
    },
    [&] { callbackOrder.push_back(L"summary"); },
    [&](int unitNumber)
    {
      callbackOrder.push_back(L"details");
      updatedUnitNumber = unitNumber;
    });

  const std::vector<std::wstring> expectedOrder{ L"save", L"populate", L"summary", L"details" };
  const bool callbacksAreInOrder = callbackOrder == expectedOrder;
  CHECK(callbacksAreInOrder);
  CHECK(warningsPresentWhenSaving);
  CHECK(warningsClearedWhenPopulating);
  CHECK(updatedUnitNumber == 42);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils skips selected-unit details when no unit is selected", "[OrderChecksUtils]")
{
  int detailsUpdateCount = 0;

  OrderChecksUtils::runOrderChecksForMainFaction(
    appData,
    0,
    {},
    {},
    {},
    [&](int) { ++detailsUpdateCount; });

  CHECK(detailsUpdateCount == 0);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils previous warning selection sorts units and encodes new units", "[OrderChecksUtils]")
{
  for (int unitNumber : { 30, 10, 20 })
  {
    createUnit(unitNumber).addWarning(L"warning");
  }
  createNewUnit(15).addWarning(L"warning");

  const int selectedUnitNumber =
    OrderChecksUtils::selectPreviousWarningUnitNumber(appData, 20, false);

  CHECK(selectedUnitNumber == -15);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils next warning selection sorts units and encodes new units", "[OrderChecksUtils]")
{
  createUnit(30).addWarning(L"warning");
  createUnit(10).addWarning(L"warning");
  createUnit(20).addWarning(L"warning");
  createNewUnit(15).addWarning(L"warning");

  const int selectedUnitNumber =
    OrderChecksUtils::selectNextWarningUnitNumber(appData, 10, false);

  CHECK(selectedUnitNumber == -15);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils previous warning selection wraps from the first regular unit", "[OrderChecksUtils]")
{
  createUnit(10).addWarning(L"warning");
  createUnit(20).addWarning(L"warning");

  const int selectedUnitNumber =
    OrderChecksUtils::selectPreviousWarningUnitNumber(appData, 10, false);

  CHECK(selectedUnitNumber == 20);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils next warning selection wraps from the last regular unit", "[OrderChecksUtils]")
{
  createUnit(10).addWarning(L"warning");
  createUnit(20).addWarning(L"warning");

  const int selectedUnitNumber =
    OrderChecksUtils::selectNextWarningUnitNumber(appData, 20, false);

  CHECK(selectedUnitNumber == 10);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils warning selection recognizes a selected new unit", "[OrderChecksUtils]")
{
  createUnit(10).addWarning(L"warning");
  createNewUnit(15).addWarning(L"warning");
  createUnit(20).addWarning(L"warning");

  const int previousUnitNumber =
    OrderChecksUtils::selectPreviousWarningUnitNumber(appData, 15, true);
  const int nextUnitNumber =
    OrderChecksUtils::selectNextWarningUnitNumber(appData, 15, true);

  CHECK(previousUnitNumber == 10);
  CHECK(nextUnitNumber == 20);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils warning selection wraps around an unlisted selected unit", "[OrderChecksUtils]")
{
  createUnit(10).addWarning(L"warning");
  createUnit(20).addWarning(L"warning");

  const int previousUnitNumber =
    OrderChecksUtils::selectPreviousWarningUnitNumber(appData, 99, false);
  const int nextUnitNumber =
    OrderChecksUtils::selectNextWarningUnitNumber(appData, 99, false);

  CHECK(previousUnitNumber == 20);
  CHECK(nextUnitNumber == 10);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils warning selection returns zero when there are no warnings", "[OrderChecksUtils]")
{
  createUnit(10);

  const int previousUnitNumber =
    OrderChecksUtils::selectPreviousWarningUnitNumber(appData, 10, false);
  const int nextUnitNumber =
    OrderChecksUtils::selectNextWarningUnitNumber(appData, 10, false);

  CHECK(previousUnitNumber == 0);
  CHECK(nextUnitNumber == 0);
}
