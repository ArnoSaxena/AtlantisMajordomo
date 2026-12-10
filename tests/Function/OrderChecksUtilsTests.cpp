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
#include "Data/Region.hpp"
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

class RegionMock : public Region
{
public:
  RegionMock() : Region(4, 5, 2, L"plain", L"", false, L"", L"", L"", 0) {}
  int getXCoordinate() const override { return 4; }
  int getYCoordinate() const override { return 5; }
  int getZCoordinate() const override { return 2; }
};

class RegionRepositoryMock : public RegionRepository
{
public:
  const Region* findByCoordinates(int x, int y, int z) const override
  {
    return x == region.getXCoordinate() && y == region.getYCoordinate() && z == region.getZCoordinate()
      ? &region : nullptr;
  }

  RegionMock region;
};

class UnitMock : public Unit
{
public:
  explicit UnitMock(int number)
    : Unit(number, L"Test Unit", 1, 0, number, 0, 1, {}, 0, 0, 0, 0, 0, {}, 6, 10),
      number_(number) {}
  int getUnitNumber() const override { return number_; }

private:
  int number_;
};

class UnitNewMock : public UnitNew
{
public:
  UnitNewMock(int number, int x, int y, int z)
    : UnitNew(number, L"Test New Unit", 0, x, y, z, UnitFlags{}, {},
              0, 0, 0, 0, 0, {}, 6, 10, 1),
      number_(number) {}
  int getUnitNumber() const override { return number_; }
  int getFactionNumber() const override { return 1; }

private:
  int number_;
};

struct OrderChecksUtilsFixture
{
  ReportRepositoryMock reports;
  EmptyRepositoryMock<FactionRepository> factions;
  EmptyRepositoryMock<ItemRepository> items;
  EmptyRepositoryMock<SkillRepository> skills;
  RegionRepositoryMock regions;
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
    auto unit = std::make_unique<UnitMock>(unitNumber);
    Unit* result = unit.get();
    ownedUnits.push_back(std::move(unit));
    units.entries.push_back(result);
    return *result;
  }

  UnitNew& createNewUnit(int unitNumber, int x = 4, int y = 5, int z = 2)
  {
    auto unit = std::make_unique<UnitNewMock>(unitNumber, x, y, z);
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

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils previous warning selection sorts units and preserves NEW identity", "[OrderChecksUtils]")
{
  for (int unitNumber : { 30, 10, 20 })
  {
    createUnit(unitNumber).addWarning(L"warning");
  }
  createNewUnit(15).addWarning(L"warning");

  const auto selectedUnit = OrderChecksUtils::selectPreviousWarningUnit(appData, {20});

  REQUIRE(selectedUnit.has_value());
  CHECK(selectedUnit->unitNumber == 15);
  CHECK(selectedUnit->isNewUnit);
  CHECK(selectedUnit->xCoordinate == 4);
  CHECK(selectedUnit->yCoordinate == 5);
  CHECK(selectedUnit->zCoordinate == 2);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils next warning selection sorts units and preserves NEW identity", "[OrderChecksUtils]")
{
  createUnit(30).addWarning(L"warning");
  createUnit(10).addWarning(L"warning");
  createUnit(20).addWarning(L"warning");
  createNewUnit(15).addWarning(L"warning");

  const auto selectedUnit = OrderChecksUtils::selectNextWarningUnit(appData, {10});

  REQUIRE(selectedUnit.has_value());
  CHECK(selectedUnit->unitNumber == 15);
  CHECK(selectedUnit->isNewUnit);
  CHECK(selectedUnit->xCoordinate == 4);
  CHECK(selectedUnit->yCoordinate == 5);
  CHECK(selectedUnit->zCoordinate == 2);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils previous warning selection wraps from the first regular unit", "[OrderChecksUtils]")
{
  createUnit(10).addWarning(L"warning");
  createUnit(20).addWarning(L"warning");

  const auto selectedUnit = OrderChecksUtils::selectPreviousWarningUnit(appData, {10});

  REQUIRE(selectedUnit.has_value());
  CHECK(selectedUnit->unitNumber == 20);
  CHECK_FALSE(selectedUnit->isNewUnit);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils next warning selection wraps from the last regular unit", "[OrderChecksUtils]")
{
  createUnit(10).addWarning(L"warning");
  createUnit(20).addWarning(L"warning");

  const auto selectedUnit = OrderChecksUtils::selectNextWarningUnit(appData, {20});

  REQUIRE(selectedUnit.has_value());
  CHECK(selectedUnit->unitNumber == 10);
  CHECK_FALSE(selectedUnit->isNewUnit);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils warning selection recognizes a selected new unit", "[OrderChecksUtils]")
{
  createUnit(10).addWarning(L"warning");
  createNewUnit(15).addWarning(L"warning");
  createUnit(20).addWarning(L"warning");

  const UnitSearchUtils::UnitSelectionTarget selected {15, true, 4, 5, 2};
  const auto previousUnit = OrderChecksUtils::selectPreviousWarningUnit(appData, selected);
  const auto nextUnit = OrderChecksUtils::selectNextWarningUnit(appData, selected);

  REQUIRE(previousUnit.has_value());
  REQUIRE(nextUnit.has_value());
  CHECK(previousUnit->unitNumber == 10);
  CHECK(nextUnit->unitNumber == 20);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils warning selection wraps around an unlisted selected unit", "[OrderChecksUtils]")
{
  createUnit(10).addWarning(L"warning");
  createUnit(20).addWarning(L"warning");

  const auto previousUnit = OrderChecksUtils::selectPreviousWarningUnit(appData, {99});
  const auto nextUnit = OrderChecksUtils::selectNextWarningUnit(appData, {99});

  REQUIRE(previousUnit.has_value());
  REQUIRE(nextUnit.has_value());
  CHECK(previousUnit->unitNumber == 20);
  CHECK(nextUnit->unitNumber == 10);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils warning selection returns no target when there are no warnings", "[OrderChecksUtils]")
{
  createUnit(10);

  const auto previousUnit = OrderChecksUtils::selectPreviousWarningUnit(appData, {10});
  const auto nextUnit = OrderChecksUtils::selectNextWarningUnit(appData, {10});

  CHECK_FALSE(previousUnit.has_value());
  CHECK_FALSE(nextUnit.has_value());
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils NEW warning navigation ignores an unwarned regular unit with the same number", "[OrderChecksUtils]")
{
  createUnit(15);
  createNewUnit(15).addWarning(L"warning");

  const auto target = OrderChecksUtils::selectNextWarningUnit(appData, {});

  REQUIRE(target.has_value());
  CHECK(target->isNewUnit);
  UnitSearchUtils::UnitSelectionContext context;
  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, *target, context);
  REQUIRE(found);
  CHECK(context.unitNumber == 15);
  CHECK(context.xCoordinate == 4);
  CHECK(context.yCoordinate == 5);
  CHECK(context.zCoordinate == 2);
  CHECK(context.region == &regions.region);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils warning navigation retains regular and NEW warnings sharing a number", "[OrderChecksUtils]")
{
  createUnit(15).addWarning(L"regular warning");
  createNewUnit(15).addWarning(L"new warning");

  const auto nextUnit = OrderChecksUtils::selectNextWarningUnit(appData, {15});
  const auto previousUnit = OrderChecksUtils::selectPreviousWarningUnit(appData, {15, true, 4, 5, 2});

  REQUIRE(nextUnit.has_value());
  REQUIRE(previousUnit.has_value());
  CHECK(nextUnit->unitNumber == 15);
  CHECK(nextUnit->isNewUnit);
  CHECK(previousUnit->unitNumber == 15);
  CHECK_FALSE(previousUnit->isNewUnit);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils warning navigation distinguishes NEW numbers reused in different regions", "[OrderChecksUtils]")
{
  createNewUnit(15, 4, 5, 2).addWarning(L"first warning");
  createNewUnit(15, 8, 9, 2).addWarning(L"second warning");

  const auto nextUnit = OrderChecksUtils::selectNextWarningUnit(appData, {15, true, 4, 5, 2});
  const auto previousUnit = OrderChecksUtils::selectPreviousWarningUnit(appData, {15, true, 8, 9, 2});

  REQUIRE(nextUnit.has_value());
  REQUIRE(previousUnit.has_value());
  CHECK(nextUnit->xCoordinate == 8);
  CHECK(nextUnit->yCoordinate == 9);
  CHECK(previousUnit->xCoordinate == 4);
  CHECK(previousUnit->yCoordinate == 5);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils warning navigation distinguishes NEW numbers reused on different levels", "[OrderChecksUtils]")
{
  createNewUnit(15, 4, 5, 2).addWarning(L"first warning");
  createNewUnit(15, 4, 5, 3).addWarning(L"second warning");

  const auto nextUnit = OrderChecksUtils::selectNextWarningUnit(appData, {15, true, 4, 5, 2});

  REQUIRE(nextUnit.has_value());
  CHECK(nextUnit->zCoordinate == 3);
}

TEST_CASE_METHOD(OrderChecksUtilsFixture, "OrderChecksUtils warning navigation visits each unit once despite multiple warnings", "[OrderChecksUtils]")
{
  auto& unit = createNewUnit(15);
  unit.addWarning(L"first warning");
  unit.addWarning(L"second warning");
  createUnit(20).addWarning(L"next unit");

  const auto nextUnit = OrderChecksUtils::selectNextWarningUnit(appData, {15, true, 4, 5, 2});

  REQUIRE(nextUnit.has_value());
  CHECK(nextUnit->unitNumber == 20);
}
