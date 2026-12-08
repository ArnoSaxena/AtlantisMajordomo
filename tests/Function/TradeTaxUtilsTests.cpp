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
 * File: TradeTaxUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Data/AppData.hpp"
#include "Data/Faction.hpp"
#include "Data/Item.hpp"
#include "Data/Region.hpp"
#include "Data/Report.hpp"
#include "Data/Unit.hpp"
#include "Data/UnitNew.hpp"
#include "Function/TradeTaxUtils.hpp"

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{

class RegionMock : public Region
{
public:
  using Region::Region;

  int getTaxableIncome() const override
  {
    return taxableIncome;
  }

  int taxableIncome { 0 };
};

class UnitMock : public Unit
{
public:
  using Unit::Unit;

  const std::vector<std::wstring>& getOrders() const override
  {
    return orders;
  }

  void setOrders(std::vector<std::wstring> value) override
  {
    orders = std::move(value);
  }

private:
  std::vector<std::wstring> orders;
};

void setGuard(Unit& unit)
{
  UnitFlags flags = unit.getFlagsAfterOrders();
  flags.guard = true;
  unit.setFlagsAfterOrders(flags);
}

class UnitNewMock : public UnitNew
{
public:
  using UnitNew::UnitNew;

  int getOriginUnit() const override
  {
    return originUnit;
  }

  int originUnit { 0 };
};

template<typename Repository>
class EmptyRepositoryMock : public Repository
{
};

class FactionMock : public Faction
{
public:
  explicit FactionMock(std::wstring name)
    : Faction(0, L"", false), name_(std::move(name))
  {
  }

  const std::wstring& getName() const override
  {
    return name_;
  }

private:
  std::wstring name_;
};

class FactionRepositoryMock : public FactionRepository
{
public:
  int getMainFactionNumber() const override
  {
    return mainFactionNumber;
  }

  const Faction* findByNumber(int factionNumber) const override
  {
    const auto faction = byNumber.find(factionNumber);
    return faction == byNumber.end() ? nullptr : faction->second;
  }

  int mainFactionNumber { 42 };
  std::map<int, const Faction*> byNumber;
};

class ReportRepositoryMock : public ReportRepository
{
public:
  void addPeriod(int month, int year)
  {
    reports.emplace_back();
    reports.back().setMonth(month);
    reports.back().setYear(year);
  }

  std::size_t size() const override
  {
    return reports.size();
  }

  const Report& at(std::size_t index) const override
  {
    return reports.at(index);
  }

private:
  std::vector<Report> reports;
};

class ItemRepositoryMock : public ItemRepository
{
public:
  int calculateManItemCount(const std::map<std::wstring, int>& itemCounts) const override
  {
    const auto men = itemCounts.find(L"TEST_MEN");
    return men == itemCounts.end() ? 0 : men->second;
  }

  void addItem(std::wstring token, std::wstring name, bool isResource)
  {
    items.push_back(std::make_unique<Item>(
      std::move(token), std::move(name), 0, false, false, false, isResource, false,
      0, 0, 0, 0, 0, false));
  }

  const Item* findByIdentifierToken(const std::wstring& token) const override
  {
    for (const auto& item : items)
    {
      if (item->getIdentifierToken() == token)
      {
        return item.get();
      }
    }
    return nullptr;
  }

  const Item* findByItemName(const std::wstring& name) const override
  {
    for (const auto& item : items)
    {
      if (item->getItemName() == name)
      {
        return item.get();
      }
    }
    return nullptr;
  }

private:
  std::vector<std::unique_ptr<Item>> items;
};

class RegionRepositoryMock : public RegionRepository
{
public:
  Region& addRegion(int x,
                    int y,
                    int z,
                    int month,
                    int year,
                    int taxableIncome,
                    int taxableIncomeAfterOrders)
  {
    auto region = std::make_unique<RegionMock>(
      x, y, z, L"plain", L"Test Province", false, L"", L"", L"human", 100,
      0.0, 0, taxableIncome, month, year, false);
    region->taxableIncome = taxableIncome;
    region->setTaxableIncomeAfterOrders(taxableIncomeAfterOrders);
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

class UnitRepositoryMock : public UnitRepository
{
public:
  Unit& addUnit(int unitNumber,
                int factionNumber,
                int x,
                int y,
                int z,
                int month,
                int year,
                std::vector<std::wstring> orders = {})
  {
    auto unit = std::make_unique<UnitMock>(
      unitNumber, L"Test Unit", factionNumber, 0, x, y, z,
      std::map<std::wstring, int>{},
      0, 0, 0, 0, 0,
      std::map<std::wstring, int>{},
      month, year);
    unit->setOrders(std::move(orders));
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

  std::size_t size() const override
  {
    return units.size();
  }

  const Unit& at(std::size_t index) const override
  {
    return *units.at(index);
  }

private:
  std::vector<std::unique_ptr<Unit>> units;
};

class UnitNewRepositoryMock : public UnitNewRepository
{
public:
  UnitNew& addNewUnit(int unitNumber,
                      int x,
                      int y,
                      int z,
                      int month,
                      int year,
                      int originUnit)
  {
    auto unit = std::make_unique<UnitNewMock>(
      unitNumber, L"New Unit", 0, x, y, z,
      UnitFlags{},
      std::map<std::wstring, int>{},
      0, 0, 0, 0, 0,
      std::map<std::wstring, int>{},
      month, year, originUnit);
    unit->originUnit = originUnit;
    units.push_back(std::move(unit));
    return *units.back();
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

struct TradeTaxUtilsFixture
{
  ReportRepositoryMock reports;
  FactionRepositoryMock factions;
  ItemRepositoryMock items;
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

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report counts people with TAX orders once per unit", "[TradeTaxUtils][TaxReport]")
{
  reports.addPeriod(6, 10);
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 151, 0);
  Unit& first = units.addUnit(4104, 42, 4, 5, 1, 6, 10, { L"@tax", L"TAX" });
  first.setItems({ { L"TEST_MEN", 8 } });
  first.setItemsAfterOrders({ { L"TEST_MEN", 3 } });
  setGuard(first);
  Unit& second = units.addUnit(96, 42, 4, 5, 1, 6, 10, { L"TAX" });
  second.setItemsAfterOrders({ { L"TEST_MEN", 4 } });
  Unit& guard = units.addUnit(20, 99, 4, 5, 1, 6, 10);
  setGuard(guard);

  CHECK(TradeTaxUtils::buildTaxReportText(appData, region) ==
    L"Guarding faction: 42, 99\r\n"
    L"Region taxes: 151\r\n"
    L"Tax per man: 50\r\n"
    L"Current taxers: 7\r\n"
    L"Maximum possible taxers: 4\r\n"
    L"Additional taxers needed: 0\r\n\r\n"
    L"Taxing units:\r\n4104\r\n96");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report provides a separate summary and complete taxing unit row", "[TradeTaxUtils][TaxReport]")
{
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 105, 0);
  FactionMock faction(L"Tax Collectors");
  factions.byNumber.emplace(42, &faction);
  Unit& unit = units.addUnit(4104, 42, 4, 5, 1, 6, 10, { L"TAX" });
  unit.setUnitName(L"Regional Collectors");
  unit.setItemsAfterOrders({ { L"TEST_MEN", 2 } });

  const auto report = TradeTaxUtils::buildTaxReport(appData, region);

  CHECK(report.summaryText ==
    L"Guarding faction: none\r\n"
    L"Region taxes: 105\r\n"
    L"Tax per man: 50\r\n"
    L"Current taxers: 2\r\n"
    L"Maximum possible taxers: 3\r\n"
    L"Additional taxers needed: 1");
  REQUIRE(report.taxingUnits.size() == 1);
  const auto& row = report.taxingUnits.at(0);
  CHECK(row.men == 2);
  CHECK(row.target.unitNumber == 4104);
  CHECK_FALSE(row.target.isNewUnit);
  CHECK(row.target.xCoordinate == 4);
  CHECK(row.target.yCoordinate == 5);
  CHECK(row.target.zCoordinate == 1);
  CHECK(row.unitName == L"Regional Collectors");
  CHECK(row.factionNumber == 42);
  CHECK(row.factionName == L"Tax Collectors");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report explicitly identifies an unknown taxing faction name", "[TradeTaxUtils][TaxReport]")
{
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 50, 0);
  units.addUnit(4104, 42, 4, 5, 1, 6, 10, { L"TAX" });

  const auto report = TradeTaxUtils::buildTaxReport(appData, region);

  REQUIRE(report.taxingUnits.size() == 1);
  const auto& row = report.taxingUnits.at(0);
  CHECK(row.factionNumber == 42);
  CHECK(row.factionName == L"Unknown");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report displays a region with no guards or TAX orders", "[TradeTaxUtils][TaxReport]")
{
  reports.addPeriod(6, 10);
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 0, 0);
  Unit& unit = units.addUnit(4104, 42, 4, 5, 1, 6, 10, { L"WORK" });
  unit.setItemsAfterOrders({ { L"TEST_MEN", 3 } });

  CHECK(TradeTaxUtils::buildTaxReportText(appData, region) ==
    L"Guarding faction: none\r\n"
    L"Region taxes: 0\r\n"
    L"Tax per man: 50\r\n"
    L"Current taxers: 0\r\n"
    L"Maximum possible taxers: 0\r\n"
    L"Additional taxers needed: 0\r\n\r\n"
    L"Taxing units:\r\nnone");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report uses the configured amount to round up maximum taxers", "[TradeTaxUtils][TaxReport]")
{
  appData.setTaxPerMan(100);
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 151, 0);

  CHECK(TradeTaxUtils::buildTaxReportText(appData, region) ==
    L"Guarding faction: none\r\n"
    L"Region taxes: 151\r\n"
    L"Tax per man: 100\r\n"
    L"Current taxers: 0\r\n"
    L"Maximum possible taxers: 2\r\n"
    L"Additional taxers needed: 2\r\n\r\n"
    L"Taxing units:\r\nnone");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report shows additional people needed beyond assigned taxers", "[TradeTaxUtils][TaxReport]")
{
  appData.setTaxPerMan(100);
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 251, 0);
  Unit& unit = units.addUnit(4104, 42, 4, 5, 1, 6, 10, { L"TAX" });
  unit.setItemsAfterOrders({ { L"TEST_MEN", 1 } });

  CHECK(TradeTaxUtils::buildTaxReportText(appData, region) ==
    L"Guarding faction: none\r\n"
    L"Region taxes: 251\r\n"
    L"Tax per man: 100\r\n"
    L"Current taxers: 1\r\n"
    L"Maximum possible taxers: 3\r\n"
    L"Additional taxers needed: 2\r\n\r\n"
    L"Taxing units:\r\n4104");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report rounds one tenth of an additional taxer up to one", "[TradeTaxUtils][TaxReport]")
{
  appData.setTaxPerMan(50);
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 105, 0);
  Unit& unit = units.addUnit(4104, 42, 4, 5, 1, 6, 10, { L"TAX" });
  unit.setItemsAfterOrders({ { L"TEST_MEN", 2 } });

  CHECK(TradeTaxUtils::buildTaxReportText(appData, region) ==
    L"Guarding faction: none\r\n"
    L"Region taxes: 105\r\n"
    L"Tax per man: 50\r\n"
    L"Current taxers: 2\r\n"
    L"Maximum possible taxers: 3\r\n"
    L"Additional taxers needed: 1\r\n\r\n"
    L"Taxing units:\r\n4104");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "TradeTaxUtils uses the configured amount for potential taxers and severity", "[TradeTaxUtils]")
{
  appData.setTaxPerMan(100);
  reports.addPeriod(6, 10);
  regions.addRegion(4, 5, 1, 6, 10, 200, 60);
  units.addUnit(4104, 42, 4, 5, 1, 6, 10, { L"TAX" });

  const auto rows = TradeTaxUtils::buildTaxRows(appData);

  REQUIRE(rows.size() == 1);
  const auto row = rows.at(0);
  CHECK(row.potentialTaxers == 1);
  CHECK(row.severity == TradeTaxUtils::RowSeverity::Yellow);
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report distinguishes FORM taxers from their origin and regular unit numbers", "[TradeTaxUtils][TaxReport]")
{
  reports.addPeriod(6, 10);
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 300, 0);
  Unit& origin = units.addUnit(7, 42, 4, 5, 1, 6, 10, { L"FORM 1", L"@TAX", L"END" });
  origin.setItemsAfterOrders({ { L"TEST_MEN", 8 } });
  Unit& regular = units.addUnit(1, 42, 4, 5, 1, 6, 10, { L"TAX" });
  regular.setItemsAfterOrders({ { L"TEST_MEN", 2 } });
  UnitNew& formed = newUnits.addNewUnit(1, 4, 5, 1, 6, 10, 7);
  formed.setItemsAfterOrders({ { L"TEST_MEN", 4 } });

  CHECK(TradeTaxUtils::buildTaxReportText(appData, region) ==
    L"Guarding faction: none\r\n"
    L"Region taxes: 300\r\n"
    L"Tax per man: 50\r\n"
    L"Current taxers: 6\r\n"
    L"Maximum possible taxers: 6\r\n"
    L"Additional taxers needed: 0\r\n\r\n"
    L"Taxing units:\r\n1\r\nNEW 1");

  const auto report = TradeTaxUtils::buildTaxReport(appData, region);
  REQUIRE(report.taxingUnits.size() == 2);
  const auto& regularRow = report.taxingUnits.at(0);
  const auto& formedRow = report.taxingUnits.at(1);
  CHECK(regularRow.target.unitNumber == 1);
  CHECK_FALSE(regularRow.target.isNewUnit);
  CHECK(formedRow.target.unitNumber == 1);
  CHECK(formedRow.target.isNewUnit);
  CHECK(formedRow.target.xCoordinate == 4);
  CHECK(formedRow.target.yCoordinate == 5);
  CHECK(formedRow.target.zCoordinate == 1);
  CHECK(formedRow.men == 4);
  CHECK(formedRow.unitName == L"New Unit");
  CHECK(formedRow.factionNumber == 42);
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report excludes stale units and guards", "[TradeTaxUtils][TaxReport]")
{
  reports.addPeriod(6, 10);
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 50, 0);
  Unit& stale = units.addUnit(4104, 42, 4, 5, 1, 5, 10, { L"TAX" });
  stale.setItemsAfterOrders({ { L"TEST_MEN", 3 } });
  setGuard(stale);

  CHECK(TradeTaxUtils::buildTaxReportText(appData, region) ==
    L"Guarding faction: none\r\n"
    L"Region taxes: 50\r\n"
    L"Tax per man: 50\r\n"
    L"Current taxers: 0\r\n"
    L"Maximum possible taxers: 1\r\n"
    L"Additional taxers needed: 1\r\n\r\n"
    L"Taxing units:\r\nnone");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report excludes units and guards on another map level", "[TradeTaxUtils][TaxReport]")
{
  reports.addPeriod(6, 10);
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 50, 0);
  Unit& elsewhere = units.addUnit(4104, 42, 4, 5, 2, 6, 10, { L"TAX" });
  elsewhere.setItemsAfterOrders({ { L"TEST_MEN", 3 } });
  setGuard(elsewhere);

  CHECK(TradeTaxUtils::buildTaxReportText(appData, region) ==
    L"Guarding faction: none\r\n"
    L"Region taxes: 50\r\n"
    L"Tax per man: 50\r\n"
    L"Current taxers: 0\r\n"
    L"Maximum possible taxers: 1\r\n"
    L"Additional taxers needed: 1\r\n\r\n"
    L"Taxing units:\r\nnone");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report shows a foreign guarding faction without counting its TAX orders", "[TradeTaxUtils][TaxReport]")
{
  reports.addPeriod(6, 10);
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 50, 0);
  Unit& foreign = units.addUnit(4104, 99, 4, 5, 1, 6, 10, { L"TAX" });
  foreign.setItemsAfterOrders({ { L"TEST_MEN", 3 } });
  setGuard(foreign);

  CHECK(TradeTaxUtils::buildTaxReportText(appData, region) ==
    L"Guarding faction: 99\r\n"
    L"Region taxes: 50\r\n"
    L"Tax per man: 50\r\n"
    L"Current taxers: 0\r\n"
    L"Maximum possible taxers: 1\r\n"
    L"Additional taxers needed: 1\r\n\r\n"
    L"Taxing units:\r\nnone");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "Tax report follows the typed guard flag", "[TradeTaxUtils][TaxReport]")
{
  reports.addPeriod(6, 10);
  const Region& region = regions.addRegion(4, 5, 1, 6, 10, 50, 0);
  Unit& unit = units.addUnit(4104, 99, 4, 5, 1, 6, 10);
  setGuard(unit);
  CHECK(TradeTaxUtils::buildTaxReport(appData, region).summaryText.find(L"Guarding faction: 99") != std::wstring::npos);

  UnitFlags flags = unit.getFlagsAfterOrders();
  flags.guard = false;
  unit.setFlagsAfterOrders(flags);
  CHECK(TradeTaxUtils::buildTaxReport(appData, region).summaryText.find(L"Guarding faction: none") != std::wstring::npos);
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "TradeTaxUtils produces no rows without a main faction", "[TradeTaxUtils]")
{
  factions.mainFactionNumber = 0;

  const std::vector<TradeTaxUtils::TaxRow> taxRows = TradeTaxUtils::buildTaxRows(appData);
  const std::vector<TradeTaxUtils::ResourceRow> resourceRows =
    TradeTaxUtils::buildResourceRows(appData);

  CHECK(taxRows.empty());
  CHECK(resourceRows.empty());
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "TradeTaxUtils computes tax severity and potential taxers at income boundaries", "[TradeTaxUtils]")
{
  reports.addPeriod(6, 10);
  regions.addRegion(1, 1, 1, 6, 10, 100, 0);
  regions.addRegion(2, 1, 1, 6, 10, 100, 49);
  regions.addRegion(3, 1, 1, 6, 10, 100, 50);
  regions.addRegion(4, 1, 1, 6, 10, 100, 51);
  units.addUnit(1, 42, 1, 1, 1, 6, 10, { L"TAX" });
  units.addUnit(2, 42, 2, 1, 1, 6, 10, { L"TAX" });
  units.addUnit(3, 42, 3, 1, 1, 6, 10, { L"TAX" });
  units.addUnit(4, 42, 4, 1, 1, 6, 10, { L"TAX" });

  const std::vector<TradeTaxUtils::TaxRow> rows = TradeTaxUtils::buildTaxRows(appData);

  REQUIRE(rows.size() == 4);
  const TradeTaxUtils::TaxRow noIncome = rows.at(0);
  const TradeTaxUtils::TaxRow partialIncome = rows.at(1);
  const TradeTaxUtils::TaxRow fullIncome = rows.at(2);
  const TradeTaxUtils::TaxRow moreThanOneTaxer = rows.at(3);
  CHECK(noIncome.coordinates == L"(1,1)");
  CHECK(noIncome.maxTax == 100);
  CHECK(noIncome.untaxed == 0);
  CHECK(noIncome.potentialTaxers == 0);
  CHECK(noIncome.severity == TradeTaxUtils::RowSeverity::Green);
  CHECK(partialIncome.untaxed == 49);
  CHECK(partialIncome.potentialTaxers == 1);
  CHECK(partialIncome.severity == TradeTaxUtils::RowSeverity::Yellow);
  CHECK(fullIncome.untaxed == 50);
  CHECK(fullIncome.potentialTaxers == 1);
  CHECK(fullIncome.severity == TradeTaxUtils::RowSeverity::Red);
  CHECK(moreThanOneTaxer.untaxed == 51);
  CHECK(moreThanOneTaxer.potentialTaxers == 2);
  CHECK(moreThanOneTaxer.severity == TradeTaxUtils::RowSeverity::Red);
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "TradeTaxUtils filters tax orders by faction and latest valid report period", "[TradeTaxUtils]")
{
  reports.addPeriod(5, 10);
  reports.addPeriod(13, 10);
  reports.addPeriod(0, 99);
  reports.addPeriod(6, 10);
  regions.addRegion(1, 1, 1, 6, 10, 100, 40);
  regions.addRegion(2, 1, 1, 5, 10, 100, 40);
  units.addUnit(1, 42, 1, 1, 1, 6, 10, { L"TAX", L"TAX" });
  units.addUnit(2, 99, 2, 1, 1, 6, 10, { L"TAX" });
  units.addUnit(3, 42, 2, 1, 1, 5, 10, { L"TAX" });

  const std::vector<TradeTaxUtils::TaxRow> rows = TradeTaxUtils::buildTaxRows(appData);

  REQUIRE(rows.size() == 1);
  const TradeTaxUtils::TaxRow row = rows.at(0);
  CHECK(row.coordinates == L"(1,1)");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "TradeTaxUtils omits tax regions that are missing or outside the current period", "[TradeTaxUtils]")
{
  reports.addPeriod(6, 10);
  regions.addRegion(2, 1, 1, 5, 10, 100, 20);
  units.addUnit(1, 42, 1, 1, 1, 6, 10, { L"TAX" });
  units.addUnit(2, 42, 2, 1, 1, 6, 10, { L"TAX" });

  const std::vector<TradeTaxUtils::TaxRow> rows = TradeTaxUtils::buildTaxRows(appData);

  CHECK(rows.empty());
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "TradeTaxUtils accepts unit periods when no valid report period exists", "[TradeTaxUtils]")
{
  regions.addRegion(5, 6, 1, 4, 2025, 80, 30);
  units.addUnit(1, 42, 5, 6, 1, 4, 2025, { L"TAX" });

  const std::vector<TradeTaxUtils::TaxRow> rows = TradeTaxUtils::buildTaxRows(appData);

  REQUIRE(rows.size() == 1);
  const TradeTaxUtils::TaxRow row = rows.at(0);
  CHECK(row.untaxed == 30);
  CHECK(row.severity == TradeTaxUtils::RowSeverity::Yellow);
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "TradeTaxUtils excludes orders inside a FORM block from the origin unit", "[TradeTaxUtils]")
{
  reports.addPeriod(6, 10);
  regions.addRegion(4, 5, 1, 6, 10, 60, 10);
  units.addUnit(
    5, 42, 4, 5, 1, 6, 10,
    { L"FORM 90", L"TAX", L"END" });

  const std::vector<TradeTaxUtils::TaxRow> rows = TradeTaxUtils::buildTaxRows(appData);

  CHECK(rows.empty());
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "TradeTaxUtils builds resource rows from region inventory and produced resource orders", "[TradeTaxUtils]")
{
  reports.addPeriod(6, 10);
  items.addItem(L"IRON", L"Iron", true);
  items.addItem(L"SILV", L"Silver", true);
  items.addItem(L"SWORD", L"Sword", false);
  Region& region = regions.addRegion(1, 2, 1, 6, 10, 0, 0);
  region.setResources({ { L"IRON", 10 }, { L"WOOD", 20 }, { L"GOLD", 7 } });
  region.setResourcesAfterOrders({ { L"IRON", 10 }, { L"WOOD", 8 }, { L"GOLD", 0 } });
  units.addUnit(
    1, 42, 1, 2, 1, 6, 10,
    { L"PRODUCE IRON", L"PRODUCE \"Silver\"", L"PRODUCE GOLD",
      L"PRODUCE SWORD", L"PRODUCE UNKNOWN" });

  const std::vector<TradeTaxUtils::ResourceRow> rows =
    TradeTaxUtils::buildResourceRows(appData);

  REQUIRE(rows.size() == 4);
  const TradeTaxUtils::ResourceRow gold = rows.at(0);
  const TradeTaxUtils::ResourceRow iron = rows.at(1);
  const TradeTaxUtils::ResourceRow silver = rows.at(2);
  const TradeTaxUtils::ResourceRow wood = rows.at(3);
  CHECK(gold.resourceToken == L"GOLD");
  CHECK(gold.maxAmount == 7);
  CHECK(gold.afterCommandsAmount == 0);
  CHECK(gold.severity == TradeTaxUtils::RowSeverity::Green);
  CHECK(iron.resourceToken == L"IRON");
  CHECK(iron.maxAmount == 10);
  CHECK(iron.afterCommandsAmount == 10);
  CHECK(iron.severity == TradeTaxUtils::RowSeverity::Red);
  CHECK(silver.resourceToken == L"SILV");
  CHECK(silver.maxAmount == 0);
  CHECK(silver.afterCommandsAmount == 0);
  CHECK(silver.severity == TradeTaxUtils::RowSeverity::Green);
  CHECK(wood.resourceToken == L"WOOD");
  CHECK(wood.maxAmount == 20);
  CHECK(wood.afterCommandsAmount == 8);
  CHECK(wood.severity == TradeTaxUtils::RowSeverity::Yellow);
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "TradeTaxUtils filters produced resources by faction and current period", "[TradeTaxUtils]")
{
  reports.addPeriod(6, 10);
  items.addItem(L"IRON", L"Iron", true);
  items.addItem(L"GOLD", L"Gold", true);
  regions.addRegion(1, 1, 1, 6, 10, 0, 0);
  regions.addRegion(2, 1, 1, 5, 10, 0, 0);
  units.addUnit(1, 42, 1, 1, 1, 6, 10, { L"PRODUCE IRON" });
  units.addUnit(2, 99, 1, 1, 1, 6, 10, { L"PRODUCE GOLD" });
  units.addUnit(3, 42, 2, 1, 1, 5, 10, { L"PRODUCE GOLD" });

  const std::vector<TradeTaxUtils::ResourceRow> rows =
    TradeTaxUtils::buildResourceRows(appData);

  REQUIRE(rows.size() == 1);
  const TradeTaxUtils::ResourceRow row = rows.at(0);
  CHECK(row.resourceToken == L"IRON");
}

TEST_CASE_METHOD(TradeTaxUtilsFixture, "TradeTaxUtils collects tax and production orders from the matching FORM block", "[TradeTaxUtils]")
{
  reports.addPeriod(6, 10);
  items.addItem(L"SILV", L"Silver", true);
  Region& region = regions.addRegion(4, 5, 1, 6, 10, 60, 10);
  region.setResources({ { L"WOOD", 3 } });
  region.setResourcesAfterOrders({ { L"WOOD", 2 } });
  units.addUnit(
    5, 42, 4, 5, 1, 6, 10,
    { L"FORM 90", L"TAX", L"PRODUCE SILV", L"END" });
  newUnits.addNewUnit(90, 4, 5, 1, 6, 10, 5);

  const std::vector<TradeTaxUtils::TaxRow> taxRows = TradeTaxUtils::buildTaxRows(appData);
  const std::vector<TradeTaxUtils::ResourceRow> resourceRows =
    TradeTaxUtils::buildResourceRows(appData);

  REQUIRE(taxRows.size() == 1);
  CHECK(taxRows.at(0).coordinates == L"(4,5)");
  REQUIRE(resourceRows.size() == 2);
  const TradeTaxUtils::ResourceRow silver = resourceRows.at(0);
  const TradeTaxUtils::ResourceRow wood = resourceRows.at(1);
  CHECK(silver.resourceToken == L"SILV");
  CHECK(wood.resourceToken == L"WOOD");
}

