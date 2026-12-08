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
 * File: RegionDetailsUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include <map>
#include "Data/AppData.hpp"
#include "Data/Item.hpp"
#include "Data/Region.hpp"
#include "Function/RegionDetailsUtils.hpp"

namespace
{

class MockHoverRegion : public Region
{
public:
  MockHoverRegion() : Region(0, 0, 1, L"", L"", false, L"", L"", L"", 0) {}

  int getXCoordinate() const override { return x; }
  int getYCoordinate() const override { return y; }
  int getZCoordinate() const override { return z; }
  const std::wstring& getRegionType() const override { return type; }
  const std::wstring& getPeasantType() const override { return peasantType; }

  int x { 10 };
  int y { 20 };
  int z { 1 };
  std::wstring type { L"forest" };
  std::wstring peasantType { L"elf" };
};

class MockItemRepository : public ItemRepository
{
public:
  Item* findByIdentifierToken(const std::wstring& token) override
  {
    const auto item = items.find(token);
    return item != items.end() ? item->second : nullptr;
  }

  const Item* findByIdentifierToken(const std::wstring& token) const override
  {
    const auto item = items.find(token);
    return item != items.end() ? item->second : nullptr;
  }

  std::map<std::wstring, Item*> items;
};

struct RegionDetailsUtilsAppDataFixture
{
  ReportRepository reports;
  FactionRepository factions;
  MockItemRepository items;
  SkillRepository skills;
  RegionRepository regions;
  UnitRepository units;
  UnitNewRepository newUnits;
  BattleRepository battles;
  EventRepository events;
  StructureRepository structures;
  StructInfoRepository structureInfo;
  OrderRepository orders;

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

TEST_CASE("Region hover text includes terrain and known peasant type", "[RegionDetailsUtils]")
{
  MockHoverRegion region;
  region.z = 2;

  const std::wstring text = RegionDetailsUtils::buildRegionHoverText(region);

  CHECK(text == L"Hover: (10,20,2) forest, elf");
}

TEST_CASE("Region hover text omits an unknown peasant type", "[RegionDetailsUtils]")
{
  MockHoverRegion region;
  region.peasantType = L"unknown";

  const std::wstring text = RegionDetailsUtils::buildRegionHoverText(region);

  CHECK(text == L"Hover: (10,20) forest");
}

TEST_CASE("Region hover text omits an empty peasant type", "[RegionDetailsUtils]")
{
  MockHoverRegion region;
  region.peasantType.clear();

  const std::wstring text = RegionDetailsUtils::buildRegionHoverText(region);

  CHECK(text == L"Hover: (10,20) forest");
}

TEST_CASE("Region hover text handles a known peasant type without terrain", "[RegionDetailsUtils]")
{
  MockHoverRegion region;
  region.type.clear();

  const std::wstring text = RegionDetailsUtils::buildRegionHoverText(region);

  CHECK(text == L"Hover: (10,20) elf");
}

TEST_CASE("RegionDetailsUtils builds settlement summary text with the requested line break", "[RegionDetailsUtils]")
{
  Region region{ 10, 20, 2, L"plain", L"Westmarch", true, L"Harbor", L"town", L"human", 1000, 1.26 };

  const std::wstring summary = RegionDetailsUtils::buildRegionSummaryText(region, nullptr, 0, 2, L"|");

  CHECK(summary == L"Coordinates: (10,20,2)|Region Type: plain|Peasants: human|Province: Westmarch|Settlement Type: town|Settlement Name: Harbor|Wages: 1.3");
}

TEST_CASE("RegionDetailsUtils summary uses default line breaks and omits absent settlement", "[RegionDetailsUtils]")
{
  Region region{ 4, 7, 1, L"forest", L"Northvale", false, L"", L"", L"elf", 500, 2.0 };

  const std::wstring summary = RegionDetailsUtils::buildRegionSummaryText(region, nullptr, 0, 1, nullptr);

  CHECK(summary == L"Coordinates: (4,7)\r\nRegion Type: forest\r\nPeasants: elf\r\nProvince: Northvale\r\n\r\nWages: 2.0");
}

TEST_CASE("RegionDetailsUtils builds resource rows with base values and after-order fallbacks", "[RegionDetailsUtils]")
{
  Region region{ 1, 2, 1, L"plain", L"Province", false, L"", L"", L"human", 100 };
  region.setEntertainment(100);
  region.setEntertainmentAfterOrders(80);
  region.setTaxableIncome(200);
  region.setTaxableIncomeAfterOrders(175);
  region.setWagesMax(300);
  region.setWagesAfterOrders(250);
  region.setResources({ { L"IRON", 7 }, { L"WOOD", 9 }, { L"ZINC", 11 } });
  region.setResourcesAfterOrders({ { L"IRON", 6 }, { L"WOOD", 8 } });

  const auto rows = RegionDetailsUtils::buildResourcesRows(region);

  REQUIRE(rows.size() == 6);
  const auto entertainmentRow = rows[0];
  const auto taxesRow = rows[1];
  const auto wagesRow = rows[2];
  const auto ironRow = rows[3];
  const auto woodRow = rows[4];
  const auto zincRow = rows[5];
  CHECK(entertainmentRow.token == L"Entertainment");
  CHECK(entertainmentRow.amount == 100);
  CHECK(entertainmentRow.amountAfterOrders == 80);
  CHECK(taxesRow.token == L"Taxes");
  CHECK(taxesRow.amount == 200);
  CHECK(taxesRow.amountAfterOrders == 175);
  CHECK(wagesRow.token == L"Work wages");
  CHECK(wagesRow.amount == 300);
  CHECK(wagesRow.amountAfterOrders == 250);
  CHECK(ironRow.amountAfterOrders == 6);
  CHECK(woodRow.amountAfterOrders == 8);
  CHECK(zincRow.amountAfterOrders == 0);
}

TEST_CASE("RegionDetailsUtils builds for-sale rows with prices and after-order fallbacks", "[RegionDetailsUtils]")
{
  Region region{ 1, 2, 1, L"plain", L"Province", false, L"", L"", L"human", 100 };
  region.setForSale({ { L"IRON", { 12, 7 } }, { L"wood", { 5, 3 } }, { L"ZINC", { 2, 9 } } });
  region.setForSaleAfterOrders({ { L"IRON", { 9, 6 } }, { L"WOOD", { 4, 2 } } });

  const auto rows = RegionDetailsUtils::buildForSaleRows(region, nullptr);

  REQUIRE(rows.size() == 3);
  const auto ironRow = rows[0];
  const auto zincRow = rows[1];
  const auto woodRow = rows[2];
  CHECK(ironRow.token == L"IRON");
  CHECK(ironRow.amount == 12);
  CHECK(ironRow.price == 7);
  CHECK(ironRow.amountAfterOrders == 9);
  CHECK(zincRow.token == L"ZINC");
  CHECK(zincRow.amountAfterOrders == 2);
  CHECK(woodRow.token == L"wood");
  CHECK(woodRow.amount == 5);
  CHECK(woodRow.price == 3);
  CHECK(woodRow.amountAfterOrders == 4);
}

TEST_CASE_METHOD(RegionDetailsUtilsAppDataFixture, "RegionDetailsUtils prioritizes man items in for-sale rows", "[RegionDetailsUtils]")
{
  Item manItem{ L"MAN", L"man", 0, false, false, false, false, false, 0, 0, 0, 0, 0, true };
  Item ironItem{ L"IRON", L"iron", 0, false, false, false, false, false, 0, 0, 0, 0, 0, false };
  Item woodItem{ L"WOOD", L"wood", 0, false, false, false, false, false, 0, 0, 0, 0, 0, false };
  items.items.emplace(L"MAN", &manItem);
  items.items.emplace(L"IRON", &ironItem);
  items.items.emplace(L"WOOD", &woodItem);

  Region region{ 1, 2, 1, L"plain", L"Province", false, L"", L"", L"human", 100 };
  region.setForSale({ { L"IRON", { 1, 1 } }, { L"MAN", { 2, 2 } }, { L"WOOD", { 3, 3 } } });

  const auto rows = RegionDetailsUtils::buildForSaleRows(region, &appData);

  REQUIRE(rows.size() == 3);
  const auto firstRow = rows[0];
  const auto secondRow = rows[1];
  const auto thirdRow = rows[2];
  CHECK(firstRow.token == L"MAN");
  CHECK(secondRow.token == L"IRON");
  CHECK(thirdRow.token == L"WOOD");
}

TEST_CASE("RegionDetailsUtils builds wanted rows with prices and after-order fallbacks", "[RegionDetailsUtils]")
{
  Region region{ 1, 2, 1, L"plain", L"Province", false, L"", L"", L"human", 100 };
  region.setWanted({ { L"IRON", { 6, 8 } }, { L"WOOD", { 10, 4 } } });
  region.setWantedAfterOrders({ { L"IRON", { 3, 5 } } });

  const auto rows = RegionDetailsUtils::buildWantedRows(region);

  REQUIRE(rows.size() == 2);
  const auto ironRow = rows[0];
  const auto woodRow = rows[1];
  CHECK(ironRow.token == L"IRON");
  CHECK(ironRow.amount == 6);
  CHECK(ironRow.price == 8);
  CHECK(ironRow.amountAfterOrders == 3);
  CHECK(woodRow.token == L"WOOD");
  CHECK(woodRow.amount == 10);
  CHECK(woodRow.price == 4);
  CHECK(woodRow.amountAfterOrders == 10);
}
