/*
 * Copyright (C) 2026 Arno Saxena
 *
 * Atlantis Majordomo
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 or later.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * File: UnitSearchUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Data/AppData.hpp"
#include "Data/Region.hpp"
#include "Data/Unit.hpp"
#include "Data/UnitNew.hpp"
#include "Function/UnitSearchUtils.hpp"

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
    month = latestMonth;
    year = latestYear;
    return latestMonth > 0 && latestYear > 0;
  }

  int latestMonth { 0 };
  int latestYear { 0 };
};

class UnitRepositoryMock : public UnitRepository
{
public:
  Unit& addUnit(int unitNumber, int x, int y, int z)
  {
    auto unit = std::make_unique<Unit>(
      unitNumber, L"Test Unit", 42, 0, x, y, z,
      std::vector<std::wstring>{},
      std::map<std::wstring, int>{},
      0, 0, 0, 0, 0,
      std::map<std::wstring, int>{},
      6, 10, false);
    Unit& result = *unit;
    units.push_back(std::move(unit));
    return result;
  }

  const Unit* findByNumber(int unitNumber) const override
  {
    for (const auto& unit : units)
    {
      if (unit->getUnitNumber() == unitNumber)
      {
        return unit.get();
      }
    }
    return nullptr;
  }

private:
  std::vector<std::unique_ptr<Unit>> units;
};

class UnitNewRepositoryMock : public UnitNewRepository
{
public:
  UnitNew& addNewUnit(int unitNumber, int x, int y, int z, bool hasWarning)
  {
    auto unit = std::make_unique<UnitNew>(
      unitNumber, L"Test New Unit", 0, x, y, z,
      std::vector<std::wstring>{},
      std::map<std::wstring, int>{},
      0, 0, 0, 0, 0,
      std::map<std::wstring, int>{},
      6, 10, 1);
    if (hasWarning)
    {
      unit->addWarning(L"test warning");
    }
    UnitNew& result = *unit;
    units.push_back(std::move(unit));
    return result;
  }

  std::size_t size() const override
  {
    return units.size();
  }

  const UnitNew& at(std::size_t index) const override
  {
    return *units.at(index);
  }

private:
  std::vector<std::unique_ptr<UnitNew>> units;
};

class RegionRepositoryMock : public RegionRepository
{
public:
  Region& addRegion(int x, int y, int z)
  {
    auto region = std::make_unique<Region>(
      x, y, z, L"plain", L"Test Province", false, L"", L"", L"human", 100);
    Region& result = *region;
    regions.push_back(std::move(region));
    return result;
  }

  const Region* findByCoordinates(int x, int y, int z) const override
  {
    for (const auto& region : regions)
    {
      if (region->getXCoordinate() == x &&
          region->getYCoordinate() == y &&
          region->getZCoordinate() == z)
      {
        return region.get();
      }
    }
    return nullptr;
  }

  const Region* findByCoordinates(int x, int y) const override
  {
    for (const auto& region : regions)
    {
      if (region->getXCoordinate() == x && region->getYCoordinate() == y)
      {
        return region.get();
      }
    }
    return nullptr;
  }

private:
  std::vector<std::unique_ptr<Region>> regions;
};

struct UnitSearchUtilsFixture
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
};

} // namespace

TEST_CASE("UnitSearchUtils parses a trimmed positive unit number", "[UnitSearchUtils]")
{
  int unitNumber = -1;

  const bool parsed = UnitSearchUtils::tryParsePositiveUnitNumber(L" 42 ", unitNumber);

  CHECK(parsed);
  CHECK(unitNumber == 42);
}

TEST_CASE("UnitSearchUtils rejects a zero unit number and resets output", "[UnitSearchUtils]")
{
  int unitNumber = 42;

  const bool parsed = UnitSearchUtils::tryParsePositiveUnitNumber(L"0", unitNumber);

  CHECK_FALSE(parsed);
  CHECK(unitNumber == 0);
}

TEST_CASE("UnitSearchUtils rejects a negative unit number", "[UnitSearchUtils]")
{
  int unitNumber = 42;

  const bool parsed = UnitSearchUtils::tryParsePositiveUnitNumber(L"-1", unitNumber);

  CHECK_FALSE(parsed);
  CHECK(unitNumber == 0);
}

TEST_CASE("UnitSearchUtils rejects trailing characters after the unit number", "[UnitSearchUtils]")
{
  int unitNumber = 42;

  const bool parsed = UnitSearchUtils::tryParsePositiveUnitNumber(L"42x", unitNumber);

  CHECK_FALSE(parsed);
  CHECK(unitNumber == 0);
}

TEST_CASE("UnitSearchUtils rejects an integer that overflows", "[UnitSearchUtils]")
{
  int unitNumber = 42;

  const bool parsed =
    UnitSearchUtils::tryParsePositiveUnitNumber(L"999999999999999999999", unitNumber);

  CHECK_FALSE(parsed);
  CHECK(unitNumber == 0);
}

TEST_CASE("UnitSearchUtils builds the unit-not-found message", "[UnitSearchUtils]")
{
  const std::wstring message = UnitSearchUtils::buildUnitNotFoundMessage(42);

  CHECK(message == L"Unit 42 was not found in the database.");
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils resolves empty unit-search input", "[UnitSearchUtils]")
{
  const UnitSearchUtils::UnitSearchResult result =
    UnitSearchUtils::resolveUnitSearch(appData, L" \t ");

  CHECK(result.status == UnitSearchUtils::UnitSearchStatus::EmptyInput);
  CHECK(result.unitNumber == 0);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils resolves invalid unit-search input", "[UnitSearchUtils]")
{
  const UnitSearchUtils::UnitSearchResult result =
    UnitSearchUtils::resolveUnitSearch(appData, L"42x");

  CHECK(result.status == UnitSearchUtils::UnitSearchStatus::InvalidInput);
  CHECK(result.unitNumber == 0);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils reports a valid unit number that is not found", "[UnitSearchUtils]")
{
  const UnitSearchUtils::UnitSearchResult result =
    UnitSearchUtils::resolveUnitSearch(appData, L" 42 ");

  CHECK(result.status == UnitSearchUtils::UnitSearchStatus::NotFound);
  CHECK(result.unitNumber == 42);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils resolves a unit present in the repository", "[UnitSearchUtils]")
{
  units.addUnit(42, 1, 2, 1);

  const UnitSearchUtils::UnitSearchResult result =
    UnitSearchUtils::resolveUnitSearch(appData, L"42");

  CHECK(result.status == UnitSearchUtils::UnitSearchStatus::Found);
  CHECK(result.unitNumber == 42);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils builds selection context using an exact region match", "[UnitSearchUtils]")
{
  units.addUnit(42, 1, 2, 3);
  Region& region = regions.addRegion(1, 2, 3);
  UnitSearchUtils::UnitSelectionContext context;

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, 42, context);

  CHECK(found);
  CHECK(context.unitNumber == 42);
  CHECK(context.xCoordinate == 1);
  CHECK(context.yCoordinate == 2);
  CHECK(context.zCoordinate == 3);
  CHECK(context.region == &region);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils falls back to a two-coordinate region lookup", "[UnitSearchUtils]")
{
  units.addUnit(42, 1, 2, 3);
  Region& region = regions.addRegion(1, 2, 1);
  UnitSearchUtils::UnitSelectionContext context;

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, 42, context);

  CHECK(found);
  CHECK(context.zCoordinate == 3);
  CHECK(context.region == &region);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils returns a unit context when its region is missing", "[UnitSearchUtils]")
{
  units.addUnit(42, 1, 2, 3);
  UnitSearchUtils::UnitSelectionContext context;

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, 42, context);

  CHECK(found);
  CHECK(context.unitNumber == 42);
  CHECK(context.region == nullptr);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils preserves context when a regular unit is missing", "[UnitSearchUtils]")
{
  Region& region = regions.addRegion(8, 9, 1);
  UnitSearchUtils::UnitSelectionContext context{ 7, 8, 9, 1, &region };

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, 42, context);

  CHECK_FALSE(found);
  CHECK(context.unitNumber == 7);
  CHECK(context.xCoordinate == 8);
  CHECK(context.yCoordinate == 9);
  CHECK(context.zCoordinate == 1);
  CHECK(context.region == &region);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils builds context for a new unit with warnings", "[UnitSearchUtils]")
{
  UnitNew& unitNew = newUnits.addNewUnit(90, 4, 5, 2, true);
  Region& region = regions.addRegion(4, 5, 2);
  UnitSearchUtils::UnitSelectionContext context;

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, -90, context);

  CHECK(found);
  CHECK(context.unitNumber == 90);
  CHECK(context.xCoordinate == unitNew.getXCoordinate());
  CHECK(context.yCoordinate == unitNew.getYCoordinate());
  CHECK(context.zCoordinate == unitNew.getZCoordinate());
  CHECK(context.region == &region);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils rejects a new unit without warnings", "[UnitSearchUtils]")
{
  newUnits.addNewUnit(90, 4, 5, 2, false);
  UnitSearchUtils::UnitSelectionContext context{ 7, 8, 9, 1, nullptr };

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, -90, context);

  CHECK_FALSE(found);
  CHECK(context.unitNumber == 7);
  CHECK(context.xCoordinate == 8);
  CHECK(context.yCoordinate == 9);
  CHECK(context.zCoordinate == 1);
  CHECK(context.region == nullptr);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils rejects a new unit that is not in the repository", "[UnitSearchUtils]")
{
  UnitSearchUtils::UnitSelectionContext context;

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, -90, context);

  CHECK_FALSE(found);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils resolves an event target at the unit's current coordinates", "[UnitSearchUtils]")
{
  units.addUnit(42, 4, 5, 2);
  reports.latestMonth = 6;
  reports.latestYear = 10;
  Region& region = regions.addRegion(4, 5, 2);
  const UnitSearchUtils::UnitSelectionTarget target { 42, false, 1, 2, 1 };
  UnitSearchUtils::UnitSelectionContext context;

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, target, context);

  REQUIRE(found);
  CHECK(context.unitNumber == 42);
  CHECK(context.xCoordinate == 4);
  CHECK(context.yCoordinate == 5);
  CHECK(context.zCoordinate == 2);
  CHECK(context.region == &region);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils leaves selection unchanged for a missing event target", "[UnitSearchUtils]")
{
  const UnitSearchUtils::UnitSelectionTarget target { 42 };
  UnitSearchUtils::UnitSelectionContext context { 7, 8, 9, 1, nullptr };

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, target, context);

  CHECK_FALSE(found);
  CHECK(context.unitNumber == 7);
  CHECK(context.xCoordinate == 8);
  CHECK(context.yCoordinate == 9);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils rejects an event target absent from the latest report", "[UnitSearchUtils]")
{
  units.addUnit(42, 4, 5, 2);
  reports.latestMonth = 7;
  reports.latestYear = 10;
  const UnitSearchUtils::UnitSelectionTarget target { 42 };
  UnitSearchUtils::UnitSelectionContext context;

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, target, context);

  CHECK_FALSE(found);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils resolves a NEW warning target by its region and level", "[UnitSearchUtils]")
{
  units.addUnit(90, 8, 9, 1);
  newUnits.addNewUnit(90, 4, 5, 1, true);
  newUnits.addNewUnit(90, 4, 5, 2, false);
  Region& region = regions.addRegion(4, 5, 2);
  const UnitSearchUtils::UnitSelectionTarget target { 90, true, 4, 5, 2 };
  UnitSearchUtils::UnitSelectionContext context;

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, target, context);

  REQUIRE(found);
  CHECK(context.unitNumber == 90);
  CHECK(context.xCoordinate == 4);
  CHECK(context.yCoordinate == 5);
  CHECK(context.zCoordinate == 2);
  CHECK(context.region == &region);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils rejects a missing NEW warning target despite a matching number elsewhere", "[UnitSearchUtils]")
{
  units.addUnit(90, 4, 5, 2);
  newUnits.addNewUnit(90, 4, 5, 1, true);
  const UnitSearchUtils::UnitSelectionTarget target { 90, true, 4, 5, 2 };
  UnitSearchUtils::UnitSelectionContext context;

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, target, context);

  CHECK_FALSE(found);
}

TEST_CASE_METHOD(UnitSearchUtilsFixture, "UnitSearchUtils rejects a stale NEW warning target", "[UnitSearchUtils]")
{
  newUnits.addNewUnit(90, 4, 5, 2, true);
  reports.latestMonth = 7;
  reports.latestYear = 10;
  const UnitSearchUtils::UnitSelectionTarget target { 90, true, 4, 5, 2 };
  UnitSearchUtils::UnitSelectionContext context;

  const bool found = UnitSearchUtils::tryBuildUnitSelectionContext(appData, target, context);

  CHECK_FALSE(found);
}
