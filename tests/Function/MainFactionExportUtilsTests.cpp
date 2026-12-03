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
 * File: MainFactionExportUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Data/AppData.hpp"
#include "Data/Faction.hpp"
#include "Function/MainFactionExportUtils.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace
{

template<typename Repository>
class EmptyRepositoryMock : public Repository
{
};

class FactionRepositoryMock : public FactionRepository
{
public:
  void addFaction(int factionNumber, bool isMainFaction, std::wstring password = L"")
  {
    factions.emplace_back(factionNumber, L"Test Faction", isMainFaction, 0, 0, password);
  }

  std::size_t size() const override
  {
    return factions.size();
  }

  const Faction& at(std::size_t index) const override
  {
    return factions.at(index);
  }

private:
  std::vector<Faction> factions;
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

  bool hasLatestPeriod { false };
  int latestMonth { 0 };
  int latestYear { 0 };
};

struct MainFactionExportUtilsFixture
{
  ReportRepositoryMock reports;
  FactionRepositoryMock factions;
  EmptyRepositoryMock<ItemRepository> items;
  EmptyRepositoryMock<SkillRepository> skills;
  EmptyRepositoryMock<RegionRepository> regions;
  EmptyRepositoryMock<UnitRepository> units;
  EmptyRepositoryMock<UnitNewRepository> newUnits;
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

TEST_CASE_METHOD(MainFactionExportUtilsFixture, "MainFactionExportUtils builds context for the next month", "[MainFactionExportUtils]")
{
  factions.addFaction(42, true, L"secret");
  reports.hasLatestPeriod = true;
  reports.latestMonth = 5;
  reports.latestYear = 17;

  MainFactionExportUtils::ExportContext context;
  std::wstring errorMessage = L"previous error";

  const bool result = MainFactionExportUtils::tryBuildContext(appData, context, errorMessage);

  CHECK(result);
  CHECK(context.factionNumber == 42);
  CHECK(context.password == L"secret");
  CHECK(context.currentMonth == 5);
  CHECK(context.currentYear == 17);
  CHECK(context.nextMonth == 6);
  CHECK(context.nextYear == 17);
  CHECK(errorMessage.empty());
}

TEST_CASE_METHOD(MainFactionExportUtilsFixture, "MainFactionExportUtils advances December into January of the next year", "[MainFactionExportUtils]")
{
  factions.addFaction(42, true);
  reports.hasLatestPeriod = true;
  reports.latestMonth = 12;
  reports.latestYear = 17;

  MainFactionExportUtils::ExportContext context;
  std::wstring errorMessage;

  const bool result = MainFactionExportUtils::tryBuildContext(appData, context, errorMessage);

  REQUIRE(result);
  CHECK(context.currentMonth == 12);
  CHECK(context.currentYear == 17);
  CHECK(context.nextMonth == 1);
  CHECK(context.nextYear == 18);
}

TEST_CASE_METHOD(MainFactionExportUtilsFixture, "MainFactionExportUtils rejects when no main faction is selected", "[MainFactionExportUtils]")
{
  factions.addFaction(42, false);
  reports.hasLatestPeriod = true;
  reports.latestMonth = 5;
  reports.latestYear = 17;

  MainFactionExportUtils::ExportContext context{ 99, L"unchanged", 3, 4, 5, 6 };
  std::wstring errorMessage;

  const bool result = MainFactionExportUtils::tryBuildContext(appData, context, errorMessage);

  CHECK_FALSE(result);
  CHECK(errorMessage == L"Cannot export orders: no main faction is selected.");
  CHECK(context.factionNumber == 99);
  CHECK(context.password == L"unchanged");
  CHECK(context.nextMonth == 5);
  CHECK(context.nextYear == 6);
}

TEST_CASE_METHOD(MainFactionExportUtilsFixture, "MainFactionExportUtils rejects when multiple main factions are selected", "[MainFactionExportUtils]")
{
  factions.addFaction(42, true);
  factions.addFaction(43, true);

  MainFactionExportUtils::ExportContext context;
  std::wstring errorMessage;

  const bool result = MainFactionExportUtils::tryBuildContext(appData, context, errorMessage);

  CHECK_FALSE(result);
  CHECK(errorMessage == L"Cannot export orders: more than one main faction is selected.");
}

TEST_CASE_METHOD(MainFactionExportUtilsFixture, "MainFactionExportUtils rejects when no valid report period is available", "[MainFactionExportUtils]")
{
  factions.addFaction(42, true);
  MainFactionExportUtils::ExportContext context{ 99, L"unchanged", 3, 4, 5, 6 };
  std::wstring errorMessage;

  const bool result = MainFactionExportUtils::tryBuildContext(appData, context, errorMessage);

  CHECK_FALSE(result);
  CHECK(errorMessage == L"Cannot export orders: no valid month/year was found in loaded reports.");
  CHECK(context.factionNumber == 99);
  CHECK(context.password == L"unchanged");
  CHECK(context.nextMonth == 5);
  CHECK(context.nextYear == 6);
}

TEST_CASE("MainFactionExportUtils pads single-digit months in suggested filenames", "[MainFactionExportUtils]")
{
  const MainFactionExportUtils::ExportContext context{ 42, L"", 12, 17, 1, 18 };

  const std::wstring filename = MainFactionExportUtils::buildSuggestedOrdersFilename(context);

  CHECK(filename == L"orders_42_18_01.ord");
}

TEST_CASE("MainFactionExportUtils does not pad two-digit months in suggested filenames", "[MainFactionExportUtils]")
{
  const MainFactionExportUtils::ExportContext context{ 42, L"", 11, 17, 12, 17 };

  const std::wstring filename = MainFactionExportUtils::buildSuggestedOrdersFilename(context);

  CHECK(filename == L"orders_42_17_12.ord");
}
