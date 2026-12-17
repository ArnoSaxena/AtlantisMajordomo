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
 * File: OrderItemTokenUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Data/AppData.hpp"
#include "Data/UnitNew.hpp"
#include "Function/OrderItemTokenUtils.hpp"

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{

template<typename Repository>
class EmptyRepositoryMock : public Repository
{
};

class UnitNewMock : public UnitNew
{
public:
  UnitNewMock(int number, int x, int y, int z)
    : UnitNew(0, L"", 0, 0, 0, 0, {}, {}, 0, 0, 0, 0, 0, {}, 0, 0, 0),
      number_(number), x_(x), y_(y), z_(z)
  {
  }

  int getUnitNumber() const override { return number_; }
  int getXCoordinate() const override { return x_; }
  int getYCoordinate() const override { return y_; }
  int getZCoordinate() const override { return z_; }

private:
  int number_;
  int x_;
  int y_;
  int z_;
};

class ItemRepositoryMock : public ItemRepository
{
public:
  void addItem(std::wstring identifierToken,
               std::wstring itemName,
               std::wstring itemNamePlural)
  {
    items.emplace_back(
      std::move(identifierToken),
      std::move(itemName),
      0, false, false, false, false, false, 0, 0, 0, 0, 0, false);
    items.back().setItemNamePlural(std::move(itemNamePlural));
  }

  const Item* findByIdentifierToken(const std::wstring& identifierToken) const override
  {
    for (const Item& item : items)
    {
      if (item.getIdentifierToken() == identifierToken)
      {
        return &item;
      }
    }
    return nullptr;
  }

  std::size_t size() const override
  {
    return items.size();
  }

  const Item& at(std::size_t index) const override
  {
    return items.at(index);
  }

private:
  std::vector<Item> items;
};

class OrderRepositoryMock : public OrderRepository
{
public:
  void addOrder(int unitNumber, bool isNewUnit, std::wstring orderText)
  {
    addOrderAtCoordinates(unitNumber, isNewUnit, std::move(orderText), 0, 0, 0);
  }

  void addOrderAtCoordinates(int unitNumber, bool isNewUnit, std::wstring orderText,
                            int x, int y, int z)
  {
    orders[{ unitNumber, isNewUnit }].emplace_back(
      unitNumber, isNewUnit, L"", x, y, z, std::move(orderText));
  }

  const std::vector<Order>* getOrdersForUnit(int unitNumber, bool isNewUnit) const override
  {
    const auto foundOrders = orders.find({ unitNumber, isNewUnit });
    return foundOrders == orders.end() ? nullptr : &foundOrders->second;
  }

private:
  std::map<std::pair<int, bool>, std::vector<Order>> orders;
};

struct OrderItemTokenUtilsFixture
{
  EmptyRepositoryMock<ReportRepository> reports;
  EmptyRepositoryMock<FactionRepository> factions;
  ItemRepositoryMock items;
  EmptyRepositoryMock<SkillRepository> skills;
  EmptyRepositoryMock<RegionRepository> regions;
  EmptyRepositoryMock<UnitRepository> units;
  EmptyRepositoryMock<UnitNewRepository> newUnits;
  EmptyRepositoryMock<BattleRepository> battles;
  EmptyRepositoryMock<EventRepository> events;
  EmptyRepositoryMock<StructureRepository> structures;
  EmptyRepositoryMock<StructInfoRepository> structureInfo;
  OrderRepositoryMock orders;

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

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils resolves normalized identifier tokens", "[OrderItemTokenUtils]")
{
  items.addItem(L"SILV", L"Silver", L"Silver coins");

  std::wstring resolvedToken;
  const bool resolved =
    OrderItemTokenUtils::tryResolveOrderItemToken(appData, L"  silv  ", resolvedToken);

  CHECK(resolved);
  CHECK(resolvedToken == L"SILV");
}

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils resolves singular and plural item names", "[OrderItemTokenUtils]")
{
  items.addItem(L"SILV", L"Silver", L"Silver coins");

  std::wstring singularToken;
  std::wstring pluralToken;
  REQUIRE(OrderItemTokenUtils::tryResolveOrderItemToken(appData, L"silver", singularToken));
  REQUIRE(OrderItemTokenUtils::tryResolveOrderItemToken(appData, L"SILVER COINS", pluralToken));

  CHECK(singularToken == L"SILV");
  CHECK(pluralToken == L"SILV");
}

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils preserves output for an unknown item name", "[OrderItemTokenUtils]")
{
  std::wstring resolvedToken = L"unchanged";

  const bool resolved =
    OrderItemTokenUtils::tryResolveOrderItemToken(appData, L"unknown item", resolvedToken);

  CHECK_FALSE(resolved);
  CHECK(resolvedToken == L"unchanged");
}

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils rejects an empty item operand", "[OrderItemTokenUtils]")
{
  std::wstring resolvedToken = L"unchanged";

  const bool resolved =
    OrderItemTokenUtils::tryResolveOrderItemToken(appData, L"  ", resolvedToken);

  CHECK_FALSE(resolved);
  CHECK(resolvedToken == L"unchanged");
}

TEST_CASE("OrderItemTokenUtils consumes a regular unit reference", "[OrderItemTokenUtils]")
{
  const std::vector<std::wstring> tokens{ L"GIVE", L"42", L"20" };
  std::size_t tokenIndex = 1;

  const bool consumed = OrderItemTokenUtils::tryConsumeUnitReference(tokens, tokenIndex);

  CHECK(consumed);
  CHECK(tokenIndex == 2);
}

TEST_CASE("OrderItemTokenUtils consumes a NEW unit reference case-insensitively", "[OrderItemTokenUtils]")
{
  const std::vector<std::wstring> tokens{ L"GIVE", L"nEw", L"42", L"20" };
  std::size_t tokenIndex = 1;

  const bool consumed = OrderItemTokenUtils::tryConsumeUnitReference(tokens, tokenIndex);

  CHECK(consumed);
  CHECK(tokenIndex == 3);
}

TEST_CASE("OrderItemTokenUtils rejects a zero unit number", "[OrderItemTokenUtils]")
{
  const std::vector<std::wstring> tokens{ L"0" };
  std::size_t tokenIndex = 0;

  CHECK_FALSE(OrderItemTokenUtils::tryConsumeUnitReference(tokens, tokenIndex));
}

TEST_CASE("OrderItemTokenUtils rejects a negative unit number", "[OrderItemTokenUtils]")
{
  const std::vector<std::wstring> tokens{ L"-2" };
  std::size_t tokenIndex = 0;

  CHECK_FALSE(OrderItemTokenUtils::tryConsumeUnitReference(tokens, tokenIndex));
}

TEST_CASE("OrderItemTokenUtils rejects a non-numeric unit number", "[OrderItemTokenUtils]")
{
  const std::vector<std::wstring> tokens{ L"unit" };
  std::size_t tokenIndex = 0;

  CHECK_FALSE(OrderItemTokenUtils::tryConsumeUnitReference(tokens, tokenIndex));
}

TEST_CASE("OrderItemTokenUtils rejects a missing unit number after NEW", "[OrderItemTokenUtils]")
{
  const std::vector<std::wstring> tokens{ L"NEW" };
  std::size_t tokenIndex = 0;

  CHECK_FALSE(OrderItemTokenUtils::tryConsumeUnitReference(tokens, tokenIndex));
}

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils collects item tokens from supported order commands", "[OrderItemTokenUtils]")
{
  items.addItem(L"SILV", L"Silver", L"Silver coins");
  items.addItem(L"IRON", L"Iron", L"Iron");
  orders.addOrder(42, false, L"@PRODUCE 5 silver");
  orders.addOrder(42, false, L"PRODUCE iron");
  orders.addOrder(42, false, L"BUY 5 \"Silver coins\"");
  orders.addOrder(42, false, L"SELL 3 IRON");
  orders.addOrder(42, false, L"TRANSPORT 2 ALL SILV");
  orders.addOrder(42, false, L"DISTRIBUTE 2 10 IRON");

  const std::set<std::wstring> touchedTokens =
    OrderItemTokenUtils::collectTouchedItemTokensForUnit(appData, 42);
  const std::set<std::wstring> expectedTokens{ L"IRON", L"SILV" };

  CHECK(touchedTokens == expectedTokens);
}

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils returns no item tokens when a unit has no orders", "[OrderItemTokenUtils]")
{
  const std::set<std::wstring> touchedTokens =
    OrderItemTokenUtils::collectTouchedItemTokensForUnit(appData, 42);

  CHECK(touchedTokens.empty());
}

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils ignores unsupported malformed and unresolved orders", "[OrderItemTokenUtils]")
{
  items.addItem(L"SILV", L"Silver", L"Silver coins");
  orders.addOrder(42, false, L"GIVE 2 5 SILV");
  orders.addOrder(42, false, L"PRODUCE MISSING");
  orders.addOrder(42, false, L"TRANSPORT 2 0 SILV");
  orders.addOrder(42, false, L"PRODUCE \"unterminated");

  const std::set<std::wstring> touchedTokens =
    OrderItemTokenUtils::collectTouchedItemTokensForUnit(appData, 42);

  CHECK(touchedTokens.empty());
}

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils collects orders for the requested unit kind", "[OrderItemTokenUtils]")
{
  items.addItem(L"SILV", L"Silver", L"Silver coins");
  items.addItem(L"IRON", L"Iron", L"Iron");
  orders.addOrder(42, false, L"PRODUCE SILV");
  orders.addOrder(42, true, L"PRODUCE IRON");

  const std::set<std::wstring> regularTokens =
    OrderItemTokenUtils::collectTouchedItemTokensForUnit(appData, 42);
  const UnitNewMock unitNew(42, 0, 0, 0);
  const std::set<std::wstring> newUnitTokens =
    OrderItemTokenUtils::collectTouchedItemTokensForUnit(appData, unitNew);

  const std::set<std::wstring> expectedRegularTokens{ L"SILV" };
  const std::set<std::wstring> expectedNewUnitTokens{ L"IRON" };
  CHECK(regularTokens == expectedRegularTokens);
  CHECK(newUnitTokens == expectedNewUnitTokens);
}

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils keeps FORM purchases separate across x coordinates", "[OrderItemTokenUtils]")
{
  items.addItem(L"LIZA", L"Lizardman", L"Lizardmen");
  items.addItem(L"HUMA", L"Human", L"Humans");
  orders.addOrderAtCoordinates(1, true, L"BUY 5 LIZA", 10, 20, 1);
  orders.addOrderAtCoordinates(1, true, L"BUY 9 HUMA", 12, 20, 1);
  const UnitNewMock unitNew(1, 10, 20, 1);

  const auto tokens = OrderItemTokenUtils::collectTouchedItemTokensForUnit(appData, unitNew);

  CHECK(tokens == std::set<std::wstring>{ L"LIZA" });
}

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils keeps FORM purchases separate across y coordinates", "[OrderItemTokenUtils]")
{
  items.addItem(L"LIZA", L"Lizardman", L"Lizardmen");
  items.addItem(L"HUMA", L"Human", L"Humans");
  orders.addOrderAtCoordinates(1, true, L"BUY 5 LIZA", 10, 20, 1);
  orders.addOrderAtCoordinates(1, true, L"BUY 9 HUMA", 10, 22, 1);
  const UnitNewMock unitNew(1, 10, 20, 1);

  const auto tokens = OrderItemTokenUtils::collectTouchedItemTokensForUnit(appData, unitNew);

  CHECK(tokens == std::set<std::wstring>{ L"LIZA" });
}

TEST_CASE_METHOD(OrderItemTokenUtilsFixture, "OrderItemTokenUtils keeps FORM purchases separate across map levels", "[OrderItemTokenUtils]")
{
  items.addItem(L"LIZA", L"Lizardman", L"Lizardmen");
  items.addItem(L"HUMA", L"Human", L"Humans");
  orders.addOrderAtCoordinates(1, true, L"BUY 5 LIZA", 10, 20, 1);
  orders.addOrderAtCoordinates(1, true, L"BUY 9 HUMA", 10, 20, 2);
  const UnitNewMock unitNew(1, 10, 20, 1);

  const auto tokens = OrderItemTokenUtils::collectTouchedItemTokensForUnit(appData, unitNew);

  CHECK(tokens == std::set<std::wstring>{ L"LIZA" });
}
