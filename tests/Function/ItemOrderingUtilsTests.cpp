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
 * File: ItemOrderingUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>

#include "Data/Item.hpp"
#include "Data/ItemRepository.hpp"
#include "Function/ItemOrderingUtils.hpp"

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups empty repository")
{
  ItemRepository repository;
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  CHECK(groups.manItems.empty());
  CHECK(groups.otherItems.empty());
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups only lead item")
{
  ItemRepository repository;
  repository.add(L"LEAD", L"lead", 100, false, false, false, false, false, 0, 0, 0, 0, 0, true);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  REQUIRE(groups.manItems.size() == 1);
  CHECK(groups.manItems[0]->getIdentifierToken() == L"LEAD");
  CHECK(groups.otherItems.empty());
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups lead with other man items")
{
  ItemRepository repository;
  repository.add(L"LEAD", L"lead", 100, false, false, false, false, false, 0, 0, 0, 0, 0, true);
  repository.add(L"MAN", L"man", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  repository.add(L"PEASANT", L"peasant", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  REQUIRE(groups.manItems.size() == 3);
  CHECK(groups.manItems[0]->getIdentifierToken() == L"LEAD");
  CHECK(groups.manItems[1]->getIdentifierToken() == L"MAN");
  CHECK(groups.manItems[2]->getIdentifierToken() == L"PEASANT");
  CHECK(groups.otherItems.empty());
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups man items sorted alphabetically")
{
  ItemRepository repository;
  repository.add(L"PEASANT", L"peasant", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  repository.add(L"MAN", L"man", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  repository.add(L"ARCHER", L"archer", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  REQUIRE(groups.manItems.size() == 3);
  CHECK(groups.manItems[0]->getIdentifierToken() == L"ARCHER");
  CHECK(groups.manItems[1]->getIdentifierToken() == L"MAN");
  CHECK(groups.manItems[2]->getIdentifierToken() == L"PEASANT");
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups only other items")
{
  ItemRepository repository;
  repository.add(L"SILVER", L"silver", 1, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"IRON", L"iron", 2, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  CHECK(groups.manItems.empty());
  REQUIRE(groups.otherItems.size() == 2);
  CHECK(groups.otherItems[0]->getIdentifierToken() == L"IRON");
  CHECK(groups.otherItems[1]->getIdentifierToken() == L"SILVER");
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups other items sorted alphabetically")
{
  ItemRepository repository;
  repository.add(L"WOOD", L"wood", 1, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"STONE", L"stone", 2, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"IRON", L"iron", 3, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"SILVER", L"silver", 4, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  CHECK(groups.manItems.empty());
  REQUIRE(groups.otherItems.size() == 4);
  CHECK(groups.otherItems[0]->getIdentifierToken() == L"IRON");
  CHECK(groups.otherItems[1]->getIdentifierToken() == L"SILVER");
  CHECK(groups.otherItems[2]->getIdentifierToken() == L"STONE");
  CHECK(groups.otherItems[3]->getIdentifierToken() == L"WOOD");
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups mixed items with lead first")
{
  ItemRepository repository;
  repository.add(L"SILVER", L"silver", 1, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"MAN", L"man", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  repository.add(L"LEAD", L"lead", 100, false, false, false, false, false, 0, 0, 0, 0, 0, true);
  repository.add(L"IRON", L"iron", 2, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"ARCHER", L"archer", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  REQUIRE(groups.manItems.size() == 3);
  CHECK(groups.manItems[0]->getIdentifierToken() == L"LEAD");
  CHECK(groups.manItems[1]->getIdentifierToken() == L"ARCHER");
  CHECK(groups.manItems[2]->getIdentifierToken() == L"MAN");
  
  REQUIRE(groups.otherItems.size() == 2);
  CHECK(groups.otherItems[0]->getIdentifierToken() == L"IRON");
  CHECK(groups.otherItems[1]->getIdentifierToken() == L"SILVER");
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups multiple leads")
{
  ItemRepository repository;
  repository.add(L"LEAD", L"lead", 100, false, false, false, false, false, 0, 0, 0, 0, 0, true);
  repository.add(L"LEAD", L"lead", 100, false, false, false, false, false, 0, 0, 0, 0, 0, true);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  CHECK(groups.manItems.size() <= 2);
  CHECK(groups.otherItems.empty());
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups preserves item references")
{
  ItemRepository repository;
  repository.add(L"LEAD", L"lead", 100, false, false, false, false, false, 0, 0, 0, 0, 0, true);
  repository.add(L"IRON", L"iron", 2, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  CHECK(groups.manItems[0]->getWeight() == 100);
  CHECK(groups.otherItems[0]->getWeight() == 2);
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups man items separated from others")
{
  ItemRepository repository;
  repository.add(L"SILVER", L"silver", 1, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"PEASANT", L"peasant", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  repository.add(L"GOLD", L"gold", 2, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"ARCHER", L"archer", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  REQUIRE(groups.manItems.size() == 2);
  REQUIRE(groups.otherItems.size() == 2);
  
  for (const auto* item : groups.manItems)
  {
    CHECK(item->isMan());
  }
  
  for (const auto* item : groups.otherItems)
  {
    CHECK(!item->isMan());
  }
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups lead placement regardless of repository order")
{
  ItemRepository repository1;
  repository1.add(L"ARCHER", L"archer", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  repository1.add(L"LEAD", L"lead", 100, false, false, false, false, false, 0, 0, 0, 0, 0, true);
  
  ItemRepository repository2;
  repository2.add(L"LEAD", L"lead", 100, false, false, false, false, false, 0, 0, 0, 0, 0, true);
  repository2.add(L"ARCHER", L"archer", 1, false, false, false, false, false, 0, 1, 0, 0, 0, true);
  
  const auto groups1 = ItemOrderingUtils::buildOrderedItemGroups(repository1);
  const auto groups2 = ItemOrderingUtils::buildOrderedItemGroups(repository2);
  
  REQUIRE(groups1.manItems.size() == 2);
  REQUIRE(groups2.manItems.size() == 2);
  
  CHECK(groups1.manItems[0]->getIdentifierToken() == L"LEAD");
  CHECK(groups2.manItems[0]->getIdentifierToken() == L"LEAD");
  
  CHECK(groups1.manItems[1]->getIdentifierToken() == L"ARCHER");
  CHECK(groups2.manItems[1]->getIdentifierToken() == L"ARCHER");
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups reverse alphabetical input sorts correctly")
{
  ItemRepository repository;
  repository.add(L"ZEBRA", L"zebra", 1, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"YETI", L"yeti", 2, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"XRAY", L"xray", 3, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  REQUIRE(groups.otherItems.size() == 3);
  CHECK(groups.otherItems[0]->getIdentifierToken() == L"XRAY");
  CHECK(groups.otherItems[1]->getIdentifierToken() == L"YETI");
  CHECK(groups.otherItems[2]->getIdentifierToken() == L"ZEBRA");
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups case sensitivity in sorting")
{
  ItemRepository repository;
  repository.add(L"apple", L"apple", 1, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"APPLE", L"apple", 1, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"Apple", L"apple", 1, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  CHECK(groups.otherItems.size() >= 1);
}

TEST_CASE("ItemOrderingUtils buildOrderedItemGroups only lead no man items")
{
  ItemRepository repository;
  repository.add(L"LEAD", L"lead", 100, false, false, false, false, false, 0, 0, 0, 0, 0, true);
  repository.add(L"SILVER", L"silver", 1, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  repository.add(L"IRON", L"iron", 2, false, false, false, true, false, 0, 0, 0, 0, 0, false);
  
  const auto groups = ItemOrderingUtils::buildOrderedItemGroups(repository);
  
  REQUIRE(groups.manItems.size() == 1);
  CHECK(groups.manItems[0]->getIdentifierToken() == L"LEAD");
  
  REQUIRE(groups.otherItems.size() == 2);
  CHECK(groups.otherItems[0]->getIdentifierToken() == L"IRON");
  CHECK(groups.otherItems[1]->getIdentifierToken() == L"SILVER");
}
