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
 * File: UnitCapacityUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Data/AppData.hpp"
#include "Data/Item.hpp"
#include "Data/Structure.hpp"
#include "Data/StructInfo.hpp"
#include "Data/Unit.hpp"
#include "Data/UnitNew.hpp"
#include "Function/UnitCapacityUtils.hpp"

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

class ItemRepositoryMock : public ItemRepository
{
public:
  Item& addItem(const std::wstring& token,
                const std::wstring& name,
                int weight,
                int walkCapacity = 0,
                int rideCapacity = 0,
                int swimCapacity = 0,
                int flyCapacity = 0,
                bool isMan = false,
                int sailingSkillRequired = 0)
  {
    auto item = std::make_unique<Item>(
      token, name, weight, false, false, false, false, false,
      0, walkCapacity, rideCapacity, swimCapacity, flyCapacity, isMan);
    item->setShipSailingSkillRequired(sailingSkillRequired);
    Item& result = *item;
    items.push_back(std::move(item));
    return result;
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

  int calculateTotalWeight(const std::map<std::wstring, int>& itemCounts) const override
  {
    int totalWeight = 0;
    for (const auto& [token, count] : itemCounts)
    {
      const Item* item = findByIdentifierToken(token);
      if (count > 0 && item)
      {
        totalWeight += item->getWeight() * count;
      }
    }
    return totalWeight;
  }

  int calculateManItemCount(const std::map<std::wstring, int>& itemCounts) const override
  {
    int count = 0;
    for (const auto& [token, amount] : itemCounts)
    {
      const Item* item = findByIdentifierToken(token);
      if (amount > 0 && item && item->isMan())
      {
        count += amount;
      }
    }
    return count;
  }

private:
  std::vector<std::unique_ptr<Item>> items;
};

class StructureMock : public Structure
{
public:
  StructureMock(int structureId,
                int x,
                int y,
                int z,
                std::wstring type,
                std::wstring name,
                bool flying)
    : Structure(structureId, x, y, z, std::move(type), std::move(name), false, 6, 10)
    , flying_(flying)
  {
  }

  bool isFlying() const override
  {
    return flying_;
  }

private:
  bool flying_;
};

class StructureRepositoryMock : public StructureRepository
{
public:
  StructureMock& addStructure(int structureId,
                              int x,
                              int y,
                              int z,
                              std::wstring type,
                              std::wstring name,
                              bool flying,
                              int ownerUnitId = 0,
                              std::map<std::wstring, int> fleetItems = {})
  {
    auto structure = std::make_unique<StructureMock>(
      structureId, x, y, z, std::move(type), std::move(name), flying);
    structure->setOwnerUnitId(ownerUnitId);
    structure->setFleetItems(std::move(fleetItems));
    StructureMock& result = *structure;
    structures.push_back(std::move(structure));
    return result;
  }

  const Structure* findByIdAndCoordinates(int structureId,
                                          int x,
                                          int y,
                                          int z) const override
  {
    for (const auto& structure : structures)
    {
      if (structure->getStructureId() == structureId &&
          structure->getXCoordinate() == x &&
          structure->getYCoordinate() == y &&
          structure->getZCoordinate() == z)
      {
        return structure.get();
      }
    }
    return nullptr;
  }

private:
  std::vector<std::unique_ptr<StructureMock>> structures;
};

class StructInfoRepositoryMock : public StructInfoRepository
{
public:
  StructInfo& addInfo(std::wstring type,
                      bool isShip,
                      bool isFlying,
                      std::wstring itemToken = L"")
  {
    auto info = std::make_unique<StructInfo>(std::move(type), 0, 0, isShip, isFlying);
    info->setItemIdentifierToken(std::move(itemToken));
    StructInfo& result = *info;
    entries.push_back(std::move(info));
    return result;
  }

  const StructInfo* findByType(const std::wstring& type) const override
  {
    for (const auto& info : entries)
    {
      if (info->getStructureType() == type)
      {
        return info.get();
      }
    }
    return nullptr;
  }

private:
  std::vector<std::unique_ptr<StructInfo>> entries;
};

class UnitRepositoryMock : public UnitRepository
{
public:
  Unit& addUnit(int unitNumber,
                int structureId,
                int x,
                int y,
                int z,
                std::map<std::wstring, int> items,
                int futureStructureId = -1,
                std::map<std::wstring, int> itemsAfterOrders = {})
  {
    auto unit = std::make_unique<Unit>(
      unitNumber, L"Test Unit", 42, structureId, x, y, z,
      std::vector<std::wstring>{},
      std::move(items),
      0, 0, 0, 0, 0,
      std::map<std::wstring, int>{},
      6, 10, false);
    unit->setFutureStructureId(futureStructureId);
    unit->setItemsAfterOrders(std::move(itemsAfterOrders));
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
                      int structureId,
                      int x,
                      int y,
                      int z,
                      std::map<std::wstring, int> items)
  {
    auto unit = std::make_unique<UnitNew>(
      unitNumber, L"Test New Unit", structureId, x, y, z,
      std::vector<std::wstring>{},
      std::move(items),
      0, 0, 0, 0, 0,
      std::map<std::wstring, int>{},
      6, 10, 1);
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

struct UnitCapacityUtilsFixture
{
  EmptyRepositoryMock<ReportRepository> reports;
  EmptyRepositoryMock<FactionRepository> factions;
  ItemRepositoryMock items;
  EmptyRepositoryMock<SkillRepository> skills;
  EmptyRepositoryMock<RegionRepository> regions;
  UnitRepositoryMock units;
  UnitNewRepositoryMock newUnits;
  EmptyRepositoryMock<BattleRepository> battles;
  EmptyRepositoryMock<EventRepository> events;
  StructureRepositoryMock structures;
  StructInfoRepositoryMock structureInfo;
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

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils derives all movement capacities from carried items", "[UnitCapacityUtils]")
{
  items.addItem(L"CARRY", L"Carried item", 2, 10, 5, 3, 4);
  const Unit unit(
    1, L"Test Unit", 42, 0, 1, 2, 1,
    {}, { { L"CARRY", 2 } },
    0, 0, 0, 0, 0, {}, 6, 10, false);

  const UnitCapacityUtils::UnitCapacities capacities =
    UnitCapacityUtils::getUnitCapacities(unit, appData);

  CHECK(capacities.totalWeight == 4);
  CHECK(capacities.walkCapacity == 20);
  CHECK(capacities.rideCapacity == 10);
  CHECK(capacities.flyCapacity == 8);
  CHECK(capacities.swimCapacity == 6);
  CHECK(capacities.hasRideSource);
  CHECK(capacities.hasFlySource);
  CHECK(capacities.hasSwimSource);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils uses the post-order inventory when available", "[UnitCapacityUtils]")
{
  items.addItem(L"CARRY", L"Carried item", 2, 10, 5, 3, 4);
  const Unit unit(
    1, L"Test Unit", 42, 0, 1, 2, 1,
    {}, { { L"CARRY", 2 } },
    0, 0, 0, 0, 0, {}, 6, 10, false);
  Unit unitWithOrders = unit;
  unitWithOrders.setItemsAfterOrders({ { L"CARRY", 1 }, { L"MISSING", 4 } });

  const UnitCapacityUtils::UnitCapacities capacities =
    UnitCapacityUtils::getUnitCapacities(unitWithOrders, appData);

  CHECK(capacities.totalWeight == 2);
  CHECK(capacities.walkCapacity == 10);
  CHECK(capacities.rideCapacity == 5);
  CHECK(capacities.flyCapacity == 4);
  CHECK(capacities.swimCapacity == 3);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils derives capacities for a new unit", "[UnitCapacityUtils]")
{
  items.addItem(L"CARRY", L"Carried item", 3, 8, 0, 0, 0);
  const UnitNew unit(
    90, L"Test New Unit", 0, 1, 2, 1,
    {}, { { L"CARRY", 2 } },
    0, 0, 0, 0, 0, {}, 6, 10, 1);

  const UnitCapacityUtils::UnitCapacities capacities =
    UnitCapacityUtils::getUnitCapacities(unit, appData);

  CHECK(capacities.totalWeight == 6);
  CHECK(capacities.walkCapacity == 16);
  CHECK(capacities.rideCapacity == -6);
  CHECK_FALSE(capacities.hasRideSource);
  CHECK_FALSE(capacities.hasFlySource);
  CHECK_FALSE(capacities.hasSwimSource);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils ignores unknown and non-positive inventory counts", "[UnitCapacityUtils]")
{
  items.addItem(L"CARRY", L"Carried item", 2, 10, 5, 3, 4);
  const Unit unit(
    1, L"Test Unit", 42, 0, 1, 2, 1,
    {}, { { L"CARRY", 0 }, { L"MISSING", 3 } },
    0, 0, 0, 0, 0, {}, 6, 10, false);

  const UnitCapacityUtils::UnitCapacities capacities =
    UnitCapacityUtils::getUnitCapacities(unit, appData);

  CHECK(capacities.totalWeight == 0);
  CHECK(capacities.walkCapacity == 0);
  CHECK(capacities.rideCapacity == 0);
  CHECK(capacities.flyCapacity == 0);
  CHECK(capacities.swimCapacity == 0);
  CHECK_FALSE(capacities.hasRideSource);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils returns empty ship capacities when the unit has no structure", "[UnitCapacityUtils]")
{
  const Unit unit(
    1, L"Test Unit", 42, 0, 1, 2, 1,
    {}, {}, 0, 0, 0, 0, 0, {}, 6, 10, false);

  const UnitCapacityUtils::ShipCapacities capacities =
    UnitCapacityUtils::getShipCapacities(unit, appData);

  CHECK_FALSE(capacities.hasCapacityValues);
  CHECK(capacities.shipCapacity == 0);
  CHECK(capacities.shipFreeCapacity == 0);
  CHECK_FALSE(capacities.hasOwnerSkillValues);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils rejects a structure that is not a ship", "[UnitCapacityUtils]")
{
  structures.addStructure(7, 1, 2, 1, L"building", L"Hall", false);
  structureInfo.addInfo(L"building", false, false);
  const Unit unit(
    1, L"Test Unit", 42, 7, 1, 2, 1,
    {}, {}, 0, 0, 0, 0, 0, {}, 6, 10, false);

  const UnitCapacityUtils::ShipCapacities capacities =
    UnitCapacityUtils::getShipCapacities(unit, appData);

  CHECK_FALSE(capacities.hasCapacityValues);
  CHECK(capacities.shipCapacity == 0);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils falls back to the StructInfo ship item", "[UnitCapacityUtils]")
{
  items.addItem(L"BOAT", L"Boat", 0, 0, 0, 100, 0, false, 3);
  structures.addStructure(7, 1, 2, 1, L"ship", L"Boat", false);
  structureInfo.addInfo(L"ship", true, false, L"BOAT");
  const Unit unit(
    1, L"Test Unit", 42, 7, 1, 2, 1,
    {}, {}, 0, 0, 0, 0, 0, {}, 6, 10, false);

  const UnitCapacityUtils::ShipCapacities capacities =
    UnitCapacityUtils::getShipCapacities(unit, appData);

  CHECK(capacities.hasCapacityValues);
  CHECK(capacities.shipCapacity == 100);
  CHECK(capacities.shipFreeCapacity == 100);
  CHECK(capacities.shipSkillNeed == 3);
  CHECK_FALSE(capacities.isFlying);
  CHECK_FALSE(capacities.isCapableOfFlying);
  CHECK_FALSE(capacities.hasOwnerSkillValues);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils sums flying fleet capacity and sailing skill requirements", "[UnitCapacityUtils]")
{
  items.addItem(L"BOAT", L"Boat", 0, 0, 0, 100, 40, false, 3);
  structures.addStructure(
    7, 1, 2, 1, L"fleet", L"Fleet", true, 99,
    { { L"BOAT", 2 }, { L"MISSING", 1 }, { L"ZERO", 0 } });
  structureInfo.addInfo(L"fleet", true, false);
  const Unit unit(
    1, L"Test Unit", 42, 7, 1, 2, 1,
    {}, {}, 0, 0, 0, 0, 0, {}, 6, 10, false);

  const UnitCapacityUtils::ShipCapacities capacities =
    UnitCapacityUtils::getShipCapacities(unit, appData);

  CHECK(capacities.hasCapacityValues);
  CHECK(capacities.shipCapacity == 80);
  CHECK(capacities.shipFreeCapacity == 80);
  CHECK(capacities.shipSkillNeed == 6);
  CHECK(capacities.isFlying);
  CHECK(capacities.isCapableOfFlying);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils includes projected ship occupants and computes owner sailing contribution", "[UnitCapacityUtils]")
{
  items.addItem(L"BOAT", L"Boat", 0, 0, 0, 200, 0, false, 3);
  items.addItem(L"MAN", L"Man", 10, 0, 0, 0, 0, true);
  structures.addStructure(7, 1, 2, 1, L"ship", L"Boat", false, 1, { { L"BOAT", 1 } });
  structureInfo.addInfo(L"ship", true, false);
  Unit& owner = units.addUnit(1, 7, 1, 2, 1, { { L"MAN", 3 } }, -1, { { L"MAN", 2 } });
  owner.addSkill(L"SAIL", 90);
  units.addUnit(2, 7, 1, 2, 1, { { L"MAN", 1 } }, -1);
  units.addUnit(3, 7, 1, 2, 1, { { L"MAN", 8 } }, 0);
  units.addUnit(4, 8, 1, 2, 1, { { L"MAN", 2 } }, 7);
  units.addUnit(5, 7, 9, 9, 1, { { L"MAN", 3 } }, 7);
  newUnits.addNewUnit(90, 7, 1, 2, 1, { { L"MAN", 1 } });

  const UnitCapacityUtils::ShipCapacities capacities =
    UnitCapacityUtils::getShipCapacities(owner, appData);

  CHECK(capacities.shipCapacity == 200);
  CHECK(capacities.shipFreeCapacity == 140);
  CHECK(capacities.ownerSailContrib == 4);
  CHECK(capacities.hasOwnerSkillValues);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils never assigns owner sailing values to a new unit", "[UnitCapacityUtils]")
{
  items.addItem(L"BOAT", L"Boat", 0, 0, 0, 100, 0, false, 2);
  structures.addStructure(7, 1, 2, 1, L"ship", L"Boat", false, 90);
  structureInfo.addInfo(L"ship", true, false, L"BOAT");
  const UnitNew unit(
    90, L"Test New Unit", 7, 1, 2, 1,
    {}, {}, 0, 0, 0, 0, 0, {}, 6, 10, 1);

  const UnitCapacityUtils::ShipCapacities capacities =
    UnitCapacityUtils::getShipCapacities(unit, appData);

  CHECK(capacities.hasCapacityValues);
  CHECK(capacities.shipCapacity == 100);
  CHECK_FALSE(capacities.hasOwnerSkillValues);
  CHECK(capacities.ownerSailContrib == 0);
}
