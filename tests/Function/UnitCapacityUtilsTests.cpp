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

class ShipMovementItemMock : public Item
{
public:
  ShipMovementItemMock(std::wstring token, int speed)
    : Item(token, token, 0, false, false, false, false, false, 0, 0, 0, 0, 0, false)
    , token_(std::move(token))
    , speed_(speed)
  {
  }

  const std::wstring& getIdentifierToken() const override { return token_; }
  const std::wstring& getItemName() const override { return token_; }
  int getShipSpeedHexesPerMonth() const override { return speed_; }
  int getMoves() const override { return 99; }

private:
  std::wstring token_;
  int speed_;
};

class ItemRepositoryMock : public ItemRepository
{
public:
  void addShip(const std::wstring& token, int speed)
  {
    items.push_back(std::make_unique<ShipMovementItemMock>(token, speed));
  }

  int calculateMoves(const std::map<std::wstring, int>& itemCounts) const override
  {
    ++landMoveCalls;
    receivedMoveItems = itemCounts;
    return 3;
  }

  mutable int landMoveCalls{ 0 };
  mutable std::map<std::wstring, int> receivedMoveItems;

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
      std::move(items),
      0, 0, 0, 0, 0,
      std::map<std::wstring, int>{},
      6, 10);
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
      UnitFlags{},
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

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "Unit move rate uses post-order inventory instead of reported men", "[Unit][Moves]")
{
  auto& unit = units.addUnit(1, 0, 1, 2, 1, { { L"PEAS", 10 } });
  const std::map<std::wstring, int> projected{ { L"ELVE", 2 } };
  unit.setItemsAfterOrders(projected);

  CHECK(unit.getMoves(appData) == 3);
  CHECK(items.receivedMoveItems == projected);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "Unit move rate does not fall back after all men leave", "[Unit][Moves]")
{
  auto& unit = units.addUnit(1, 0, 1, 2, 1, { { L"PEAS", 10 } });
  unit.setItemsAfterOrders({});

  CHECK(unit.getMoves(appData) == 3);
  CHECK(items.receivedMoveItems.empty());
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitNew move rate uses men received after orders", "[UnitNew][Moves]")
{
  units.addUnit(1, 0, 1, 2, 1, {});
  auto& unit = newUnits.addNewUnit(7, 0, 1, 2, 1, {});
  const std::map<std::wstring, int> projected{ { L"ELVE", 2 } };
  unit.setItemsAfterOrders(projected);

  CHECK(unit.getMoves(appData) == 3);
  CHECK(items.receivedMoveItems == projected);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitNew move rate does not fall back after all men leave", "[UnitNew][Moves]")
{
  units.addUnit(1, 0, 1, 2, 1, {});
  auto& unit = newUnits.addNewUnit(7, 0, 1, 2, 1, { { L"PEAS", 10 } });
  unit.setItemsAfterOrders({});

  CHECK(unit.getMoves(appData) == 3);
  CHECK(items.receivedMoveItems.empty());
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "SAIL movement uses ship speed without calculating men or mount speed", "[Unit][Moves][Sail]")
{
  items.addShip(L"BOAT", 6);
  structureInfo.addInfo(L"Fleet", true, false);
  structures.addStructure(10, 1, 2, 1, L"Fleet", L"", false, 0, { { L"BOAT", 1 } });
  auto& unit = units.addUnit(1, 10, 1, 2, 1, {});
  unit.setOrders({ L"@sail N" });

  CHECK(unit.getMoves(appData) == 6);
  CHECK(items.landMoveCalls == 0);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "SAIL fleet movement uses its slowest ship regardless of quantities", "[Unit][Moves][Sail]")
{
  items.addShip(L"BOAT", 4);
  items.addShip(L"SHIP", 8);
  structureInfo.addInfo(L"Fleet", true, false);
  structures.addStructure(10, 1, 2, 1, L"Fleet", L"", false, 0, { { L"BOAT", 1 }, { L"SHIP", 100 } });
  auto& unit = units.addUnit(1, 10, 1, 2, 1, {});
  unit.setOrders({ L"SAIL N" });

  CHECK(unit.getMoves(appData) == 4);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "SAIL returns zero when any fleet ship has unknown speed", "[Unit][Moves][Sail]")
{
  items.addShip(L"BOAT", 0);
  items.addShip(L"SHIP", 8);
  structureInfo.addInfo(L"Fleet", true, false);
  structures.addStructure(10, 1, 2, 1, L"Fleet", L"", false, 0, { { L"BOAT", 1 }, { L"SHIP", 1 } });
  auto& unit = units.addUnit(1, 10, 1, 2, 1, {});
  unit.setOrders({ L"SAIL N" });

  CHECK(unit.getMoves(appData) == 0);
  CHECK(items.landMoveCalls == 0);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "SAIL does not substitute another ship for a missing fleet definition", "[Unit][Moves][Sail]")
{
  items.addShip(L"SHIP", 8);
  structureInfo.addInfo(L"Fleet", true, false, L"SHIP");
  structures.addStructure(10, 1, 2, 1, L"Fleet", L"", false, 0, { { L"UNKNOWN", 1 }, { L"SHIP", 1 } });
  auto& unit = units.addUnit(1, 10, 1, 2, 1, {});
  unit.setOrders({ L"SAIL N" });

  CHECK(unit.getMoves(appData) == 0);
  CHECK(items.landMoveCalls == 0);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "SAIL ignores zero-count fleet ships", "[Unit][Moves][Sail]")
{
  items.addShip(L"SHIP", 8);
  structureInfo.addInfo(L"Fleet", true, false);
  structures.addStructure(10, 1, 2, 1, L"Fleet", L"", false, 0, { { L"UNKNOWN", 0 }, { L"SHIP", 1 } });
  auto& unit = units.addUnit(1, 10, 1, 2, 1, {});
  unit.setOrders({ L"SAIL N" });

  CHECK(unit.getMoves(appData) == 8);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "SAIL resolves single-ship speed from its structure item token", "[Unit][Moves][Sail]")
{
  items.addShip(L"BOAT", 6);
  structureInfo.addInfo(L"Boat", true, false, L"BOAT");
  structures.addStructure(10, 1, 2, 1, L"Boat", L"My vessel", false);
  auto& unit = units.addUnit(1, 10, 1, 2, 1, {});
  unit.setOrders({ L"SAIL N" });

  CHECK(unit.getMoves(appData) == 6);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "SAIL resolves legacy single-ship speed by item name", "[Unit][Moves][Sail]")
{
  items.addShip(L"BOAT", 6);
  structureInfo.addInfo(L"Boat", true, false);
  structures.addStructure(10, 1, 2, 1, L"Boat", L"BOAT", false);
  auto& unit = units.addUnit(1, 10, 1, 2, 1, {});
  unit.setOrders({ L"SAIL N" });

  CHECK(unit.getMoves(appData) == 6);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "SAIL without a ship never falls back to land movement", "[Unit][Moves][Sail]")
{
  auto& unit = units.addUnit(1, 0, 1, 2, 1, {});
  unit.setOrders({ L"SAIL N" });

  CHECK(unit.getMoves(appData) == 0);
  CHECK(items.landMoveCalls == 0);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "MOVE aboard a ship still uses men and mount movement", "[Unit][Moves]")
{
  items.addShip(L"BOAT", 6);
  structureInfo.addInfo(L"Boat", true, false, L"BOAT");
  structures.addStructure(10, 1, 2, 1, L"Boat", L"", false);
  auto& unit = units.addUnit(1, 10, 1, 2, 1, {});
  unit.setOrders({ L"MOVE N" });

  CHECK(unit.getMoves(appData) == 3);
  CHECK(items.landMoveCalls == 1);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "ADVANCE aboard a ship still uses men and mount movement", "[Unit][Moves]")
{
  items.addShip(L"BOAT", 6);
  structureInfo.addInfo(L"Boat", true, false, L"BOAT");
  structures.addStructure(10, 1, 2, 1, L"Boat", L"", false);
  auto& unit = units.addUnit(1, 10, 1, 2, 1, {});
  unit.setOrders({ L"ADVANCE N" });

  CHECK(unit.getMoves(appData) == 3);
  CHECK(items.landMoveCalls == 1);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "SAIL uses the ship boarded after orders", "[Unit][Moves][Sail]")
{
  items.addShip(L"BOAT", 6);
  structureInfo.addInfo(L"Boat", true, false, L"BOAT");
  structures.addStructure(10, 1, 2, 1, L"Boat", L"", false);
  auto& unit = units.addUnit(1, 0, 1, 2, 1, {}, 10);
  unit.setOrders({ L"ENTER 10", L"SAIL N" });

  CHECK(unit.getMoves(appData) == 6);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "SAIL cannot use a ship the unit is leaving", "[Unit][Moves][Sail]")
{
  items.addShip(L"BOAT", 6);
  structureInfo.addInfo(L"Boat", true, false, L"BOAT");
  structures.addStructure(10, 1, 2, 1, L"Boat", L"", false);
  auto& unit = units.addUnit(1, 10, 1, 2, 1, {}, 0);
  unit.setOrders({ L"LEAVE", L"SAIL N" });

  CHECK(unit.getMoves(appData) == 0);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "FORM SAIL uses ship speed only for the new unit", "[UnitNew][Moves][Sail]")
{
  items.addShip(L"BOAT", 6);
  structureInfo.addInfo(L"Boat", true, false, L"BOAT");
  structures.addStructure(10, 1, 2, 1, L"Boat", L"", false);
  auto& origin = units.addUnit(1, 10, 1, 2, 1, {});
  origin.setOrders({ L"FORM 7", L"SAIL N", L"END", L"WORK" });
  auto& formed = newUnits.addNewUnit(7, 10, 1, 2, 1, {});

  CHECK(formed.getMoves(appData) == 6);
  CHECK(items.landMoveCalls == 0);
  CHECK(origin.getMoves(appData) == 3);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "FORM MOVE does not inherit the origin unit SAIL movement", "[UnitNew][Moves][Sail]")
{
  auto& origin = units.addUnit(1, 10, 1, 2, 1, {});
  origin.setOrders({ L"FORM 7", L"MOVE N", L"END", L"SAIL N" });
  auto& formed = newUnits.addNewUnit(7, 10, 1, 2, 1, {});

  CHECK(formed.getMoves(appData) == 3);
  CHECK(items.landMoveCalls == 1);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitNew movement is unknown without its origin orders", "[UnitNew][Moves]")
{
  auto& formed = newUnits.addNewUnit(7, 0, 1, 2, 1, {});

  CHECK(formed.getMoves(appData) == 0);
  CHECK(items.landMoveCalls == 0);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "UnitCapacityUtils derives all movement capacities from carried items", "[UnitCapacityUtils]")
{
  items.addItem(L"CARRY", L"Carried item", 2, 10, 5, 3, 4);
  const Unit unit(
    1, L"Test Unit", 42, 0, 1, 2, 1,
    { { L"CARRY", 2 } },
    0, 0, 0, 0, 0, {}, 6, 10);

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
    { { L"CARRY", 2 } },
    0, 0, 0, 0, 0, {}, 6, 10);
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
    { { L"CARRY", 0 }, { L"MISSING", 3 } },
    0, 0, 0, 0, 0, {}, 6, 10);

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
    {}, 0, 0, 0, 0, 0, {}, 6, 10);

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
    {}, 0, 0, 0, 0, 0, {}, 6, 10);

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
    {}, 0, 0, 0, 0, 0, {}, 6, 10);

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
    { { L"BOAT", 2 }, { L"ZERO", 0 } });
  structureInfo.addInfo(L"fleet", true, false);
  const Unit unit(
    1, L"Test Unit", 42, 7, 1, 2, 1,
    {}, 0, 0, 0, 0, 0, {}, 6, 10);

  const UnitCapacityUtils::ShipCapacities capacities =
    UnitCapacityUtils::getShipCapacities(unit, appData);

  CHECK(capacities.hasCapacityValues);
  CHECK(capacities.shipCapacity == 80);
  CHECK(capacities.shipFreeCapacity == 80);
  CHECK(capacities.shipSkillNeed == 6);
  CHECK(capacities.isFlying);
  CHECK(capacities.isCapableOfFlying);
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "A mixed fleet cannot fly even when its configured flying flag is true", "[UnitCapacityUtils]")
{
  items.addItem(L"BOAT", L"Boat", 0, 0, 0, 100, 0);
  items.addItem(L"AIRS", L"Airship", 0, 0, 0, 70, 90);
  structureInfo.addInfo(L"fleet", true, true);
  structures.addStructure(7, 1, 2, 1, L"fleet", L"Fleet", true, 0, {{L"BOAT", 1}, {L"AIRS", 1}});
  const Unit unit(1, L"Owner", 42, 7, 1, 2, 1, {}, 0, 0, 0, 0, 0, {}, 6, 10);
  const auto capacities = UnitCapacityUtils::getShipCapacities(unit, appData);
  CHECK_FALSE(capacities.isFlying);
  CHECK_FALSE(capacities.isCapableOfFlying);
  CHECK(capacities.shipCapacity == 170);
  const Structure* fleet = structures.findByIdAndCoordinates(7, 1, 2, 1);
  REQUIRE(fleet != nullptr);
  CHECK_FALSE(UnitCapacityUtils::isFlyingShip(*fleet, appData));
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "Reported flight capacity determines flight without a separate flying state", "[UnitCapacityUtils]")
{
  items.addItem(L"AIRS", L"Airship", 0, 0, 0, 70, 90);
  structureInfo.addInfo(L"ship", true, false, L"AIRS");
  structures.addStructure(7, 1, 2, 1, L"ship", L"Airship", false);
  const Unit unit(1, L"Owner", 42, 7, 1, 2, 1, {}, 0, 0, 0, 0, 0, {}, 6, 10);
  const auto capacities = UnitCapacityUtils::getShipCapacities(unit, appData);
  CHECK(capacities.isFlying);
  CHECK(capacities.isCapableOfFlying);
  CHECK(capacities.shipCapacity == 90);
  const Structure* ship = structures.findByIdAndCoordinates(7, 1, 2, 1);
  REQUIRE(ship != nullptr);
  CHECK(UnitCapacityUtils::isFlyingShip(*ship, appData));
}

TEST_CASE_METHOD(UnitCapacityUtilsFixture, "An unknown vessel prevents a fleet from qualifying as flying", "[UnitCapacityUtils]")
{
  items.addItem(L"AIRS", L"Airship", 0, 0, 0, 70, 90);
  structureInfo.addInfo(L"fleet", true, true);
  structures.addStructure(7, 1, 2, 1, L"fleet", L"Fleet", true, 0, {{L"AIRS", 1}, {L"UNKNOWN", 1}});
  const Unit unit(1, L"Owner", 42, 7, 1, 2, 1, {}, 0, 0, 0, 0, 0, {}, 6, 10);
  const auto capacities = UnitCapacityUtils::getShipCapacities(unit, appData);
  CHECK_FALSE(capacities.isFlying);
  CHECK_FALSE(capacities.isCapableOfFlying);
  CHECK(capacities.shipCapacity == 70);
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
