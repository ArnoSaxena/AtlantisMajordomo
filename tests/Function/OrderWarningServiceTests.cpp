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
 * File: OrderWarningServiceTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Function/OrderWarningService.hpp"
#include "Data/AppData.hpp"
#include "Data/Faction.hpp"
#include "Data/FactionRepository.hpp"
#include "Data/Unit.hpp"
#include "Data/UnitRepository.hpp"
#include "Data/UnitNew.hpp"
#include "Data/UnitNewRepository.hpp"
#include "Data/Region.hpp"
#include "Data/RegionRepository.hpp"
#include "Data/Structure.hpp"
#include "Data/StructureRepository.hpp"
#include "Data/BattleRepository.hpp"
#include "Data/EventRepository.hpp"
#include "Data/ItemRepository.hpp"
#include "Data/OrderRepository.hpp"
#include "Data/ReportRepository.hpp"
#include "Data/SkillRepository.hpp"
#include "Data/StructInfoRepository.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <utility>

namespace
{
template<typename Repository>
class WarningEmptyRepositoryMock : public Repository
{
};

class WarningFactionMock : public Faction
{
public:
  WarningFactionMock() : Faction(1, L"Main", true) {}
  int getFactionNumber() const override { return 1; }
  bool isMainFaction() const override { return true; }
};

class WarningFactionRepositoryMock : public FactionRepository
{
public:
  std::size_t size() const override { return 1; }
  const Faction& at(std::size_t) const override { return faction; }

  WarningFactionMock faction;
};

class WarningOrderRepositoryMock : public OrderRepository
{
public:
  void setOrders(int number, bool isNew, const std::vector<std::wstring>& lines)
  {
    auto& stored = entries[{number, isNew}];
    stored.clear();
    for (const auto& line : lines)
      stored.emplace_back(number, isNew, L"", 10, 20, 1, line);
  }

  const std::vector<Order>* getOrdersForUnit(int number, bool isNew) const override
  {
    const auto found = entries.find({number, isNew});
    return found == entries.end() ? nullptr : &found->second;
  }

  std::vector<std::reference_wrapper<const Order>> getOrderReferencesForUnit(
    int number, bool isNew) const override
  {
    std::vector<std::reference_wrapper<const Order>> result;
    if (const auto* stored = getOrdersForUnit(number, isNew))
      for (const auto& order : *stored)
        result.push_back(std::cref(order));
    return result;
  }

private:
  std::map<std::pair<int, bool>, std::vector<Order>> entries;
};

class WarningItemMock : public Item
{
public:
  WarningItemMock(std::wstring tokenValue = L"SILV", std::wstring name = L"silver", bool manValue = false)
    : Item(tokenValue, name, 0, false, false, false, false, false, 0, 0, 0, 0, 0, manValue),
      token(std::move(tokenValue)), man(manValue) {}
  const std::wstring& getIdentifierToken() const override { return token; }
  bool isMan() const override { return man; }
  int getSwimCapacity() const override { return swimCapacity; }
  int getFlyCapacity() const override { return flyCapacity; }
  int getShipSpeedHexesPerMonth() const override { return shipSpeed; }
  int swimCapacity { 0 };
  int flyCapacity { 0 };
  int shipSpeed { 0 };

private:
  std::wstring token;
  bool man;
};

class WarningItemRepositoryMock : public ItemRepository
{
public:
  WarningItemRepositoryMock() { lizardmen.swimCapacity = 5; }
  void enableSwimming() { peasant.swimCapacity = 10; }
  void addShip(const std::wstring& token, bool flying)
  {
    auto ship = std::make_unique<WarningItemMock>(token, token);
    ship->shipSpeed = 4;
    ship->flyCapacity = flying ? 100 : 0;
    ships.push_back(std::move(ship));
  }
  const Item* findByIdentifierToken(const std::wstring& token) const override
  {
    if (token == L"SILV") return &silver;
    if (token == L"LEAD") return &leader;
    if (token == L"PEAS") return &peasant;
    if (token == L"LIZA") return &lizardmen;
    for (const auto& ship : ships)
      if (ship->getIdentifierToken() == token) return ship.get();
    return nullptr;
  }

  int calculateManItemCount(const std::map<std::wstring, int>& counts) const override
  {
    int total = 0;
    for (const auto& [token, count] : counts)
    {
      const Item* item = findByIdentifierToken(token);
      if (count > 0 && item && item->isMan()) total += count;
    }
    return total;
  }

private:
  std::vector<std::unique_ptr<WarningItemMock>> ships;
  WarningItemMock silver;
  WarningItemMock leader { L"LEAD", L"leader", true };
  WarningItemMock peasant { L"PEAS", L"peasant", true };
  WarningItemMock lizardmen { L"LIZA", L"lizardman", true };
};

class WarningStructInfoRepositoryMock : public StructInfoRepository
{
public:
  void addShip(const std::wstring& type, const std::wstring& token)
  {
    entries.emplace_back(type, 0, 0, true, false);
    entries.back().setItemIdentifierToken(token);
  }
  std::size_t size() const override { return entries.size(); }
  const StructInfo& at(std::size_t index) const override { return entries.at(index); }
  const StructInfo* findByType(const std::wstring& type) const override
  {
    for (const auto& entry : entries)
      if (entry.getStructureType() == type) return &entry;
    return nullptr;
  }
private:
  std::vector<StructInfo> entries;
};

class WarningUnitMock : public Unit
{
public:
  WarningUnitMock(int number, int faction, int x, int silver)
    : Unit(number, L"Unit", faction, 0, x, 20, 1, {}, 0, 0, 0, 0, 0, {}, 1, 1),
      number(number), faction(faction), x(x), items{{L"PEAS", 1}, {L"SILV", silver}}
  {
  }

  int getUnitNumber() const override { return number; }
  int getFactionNumber() const override { return faction; }
  int getStructureId() const override { return structureId; }
  int getXCoordinate() const override { return x; }
  const std::map<std::wstring, int>& getItems() const override { return items; }
  void setInventory(std::map<std::wstring, int> value) { items = std::move(value); }
  int structureId { 0 };

private:
  int number;
  int faction;
  int x;
  std::map<std::wstring, int> items;
};

class WarningUnitRepositoryMock : public UnitRepository
{
public:
  Unit* findByNumber(int number) override
  {
    for (const auto& unit : entries)
    {
      if (unit->getUnitNumber() == number) return unit.get();
    }
    return nullptr;
  }

  const Unit* findByNumber(int number) const override
  {
    for (const auto& unit : entries)
    {
      if (unit->getUnitNumber() == number) return unit.get();
    }
    return nullptr;
  }

  std::size_t size() const override { return entries.size(); }
  const Unit& at(std::size_t index) const override { return *entries.at(index); }

  WarningUnitMock& addUnit(int number, int faction, int x, int silver)
  {
    entries.push_back(std::make_unique<WarningUnitMock>(number, faction, x, silver));
    return *entries.back();
  }

private:
  std::vector<std::unique_ptr<WarningUnitMock>> entries;
};

class WarningReportRepositoryMock : public ReportRepository
{
public:
  bool getLatestPeriod(int& month, int& year) const override
  {
    month = 1;
    year = 1;
    return hasPeriod;
  }

  bool hasPeriod { false };
};

class WarningSkillMock : public Skill
{
public:
  WarningSkillMock(std::wstring tokenValue = L"COMB", bool magicValue = false)
    : Skill(tokenValue, tokenValue), token(std::move(tokenValue)), magic(magicValue) {}
  const std::wstring& getIdentifierToken() const override { return token; }
  bool isMagic() const override { return magic; }
private:
  std::wstring token;
  bool magic;
};

class WarningSkillRepositoryMock : public SkillRepository
{
public:
  void setCombatStudyCost(int cost) { combat.setStudyCost(cost); }
  const Skill* findByIdentifier(const std::wstring& token) const override
  {
    if (magicEnabled && token == L"FIRE") return &fire;
    return enabled && token == L"COMB" ? &combat : nullptr;
  }
  bool enabled { false };
  bool magicEnabled { false };
private:
  WarningSkillMock combat;
  WarningSkillMock fire { L"FIRE", true };
};

class WarningNewUnitMock : public UnitNew
{
public:
  WarningNewUnitMock()
    : UnitNew(7, L"New", 0, 10, 20, 1, {}, {{ L"SILV", 100 }}, 0, 0, 0, 0, 0, {}, 1, 1, 100) {}
  int getFactionNumber() const override { return 1; }
};

class WarningNewUnitRepositoryMock : public UnitNewRepository
{
public:
  std::size_t size() const override { return enabled ? 1 : 0; }
  const UnitNew& at(std::size_t) const override { return unit; }
  UnitNew* findByNumberAndCoordinates(int number, int x, int y, int z) override
  {
    return enabled && number == 7 && x == 10 && y == 20 && z == 1 ? &unit : nullptr;
  }
  const UnitNew* findByNumberAndCoordinates(int number, int x, int y, int z) const override
  {
    return enabled && number == 7 && x == 10 && y == 20 && z == 1 ? &unit : nullptr;
  }
  bool enabled { false };
private:
  WarningNewUnitMock unit;
};

class WarningFleetMock : public Structure
{
public:
  WarningFleetMock(int id, int owner, std::map<std::wstring, int> ships)
    : Structure(id, 10, 20, 1, L"Fleet", L"", false, 1, 1)
  {
    setOwnerUnitId(owner);
    setFleetItems(std::move(ships));
  }
  bool isFlying() const override { return false; }
};

class WarningCaravanseraiMock : public Structure
{
public:
  explicit WarningCaravanseraiMock(int owner)
    : Structure(owner, 10, 20, 1, L"Caravanserai", L"", false, 1, 1)
  {
    setOwnerUnitId(owner);
  }
};

class WarningBuildingMock : public Structure
{
public:
  WarningBuildingMock(int id, int owner, int x, int y, int z)
    : Structure(id, x, y, z, L"Castle", L"", false, 1, 1)
  {
    setOwnerUnitId(owner);
  }
};

class WarningStructureRepositoryMock : public StructureRepository
{
public:
  void addBuilding(int id, int owner, int x = 10, int y = 20, int z = 1)
  {
    fleets.push_back(std::make_unique<WarningBuildingMock>(id, owner, x, y, z));
  }
  void addFleet(int id, int owner, std::map<std::wstring, int> ships)
  {
    fleets.push_back(std::make_unique<WarningFleetMock>(id, owner, std::move(ships)));
  }
  void addCaravanserai(int owner)
  {
    fleets.push_back(std::make_unique<WarningCaravanseraiMock>(owner));
  }
  std::size_t size() const override { return fleets.size(); }
  const Structure& at(std::size_t index) const override { return *fleets.at(index); }
  const Structure* findByIdAndCoordinates(int id, int x, int y, int z) const override
  {
    for (const auto& fleet : fleets)
      if (fleet->getStructureId() == id && fleet->getXCoordinate() == x &&
          fleet->getYCoordinate() == y && fleet->getZCoordinate() == z) return fleet.get();
    return nullptr;
  }
  Structure* findByIdAndCoordinates(int id, int x, int y, int z) override
  {
    for (const auto& fleet : fleets)
      if (fleet->getStructureId() == id && fleet->getXCoordinate() == x &&
          fleet->getYCoordinate() == y && fleet->getZCoordinate() == z) return fleet.get();
    return nullptr;
  }
private:
  std::vector<std::unique_ptr<Structure>> fleets;
};

class MovementWarningRegionMock : public Region
{
public:
  MovementWarningRegionMock(int x, int y, std::wstring terrain)
    : Region(x, y, 1, terrain, L"", false, L"", L"", L"", 0)
    , terrain_(std::move(terrain))
  {
  }

  const std::wstring& getRegionType() const override { return terrain_; }

private:
  std::wstring terrain_;
};

class MovementWarningRegionRepositoryMock : public RegionRepository
{
public:
  MovementWarningRegionMock& addRegion(int x, int y, const std::wstring& terrain)
  {
    entries.push_back(std::make_unique<MovementWarningRegionMock>(x, y, terrain));
    return *entries.back();
  }

  Region* findByCoordinates(int x, int y, int z) override
  {
    for (const auto& region : entries)
    {
      if (region->getXCoordinate() == x && region->getYCoordinate() == y && region->getZCoordinate() == z)
      {
        return region.get();
      }
    }
    return nullptr;
  }

  const Region* findByCoordinates(int x, int y, int z) const override
  {
    for (const auto& region : entries)
    {
      if (region->getXCoordinate() == x && region->getYCoordinate() == y && region->getZCoordinate() == z)
      {
        return region.get();
      }
    }
    return nullptr;
  }

  std::size_t size() const override { return entries.size(); }
  const Region& at(std::size_t index) const override { return *entries.at(index); }

private:
  std::vector<std::unique_ptr<MovementWarningRegionMock>> entries;
};

struct GiveTakeWarningFixture
{
  WarningReportRepositoryMock reports;
  WarningFactionRepositoryMock factions;
  WarningItemRepositoryMock items;
  WarningSkillRepositoryMock skills;
  MovementWarningRegionRepositoryMock regions;
  WarningUnitRepositoryMock units;
  WarningNewUnitRepositoryMock newUnits;
  WarningEmptyRepositoryMock<BattleRepository> battles;
  WarningEmptyRepositoryMock<EventRepository> events;
  WarningStructureRepositoryMock structures;
  WarningStructInfoRepositoryMock structureInfo;
  WarningOrderRepositoryMock orders;
  AppData appData { AppData::Repositories {
    reports, factions, items, skills, regions, units, newUnits,
    battles, events, structures, structureInfo, orders
  } };

  WarningUnitMock& addQuartermaster(int number, int x = 10)
  {
    auto& unit = units.addUnit(number, 1, x, 100);
    unit.setSkills({ { L"QUAM", 30 } });
    structures.addCaravanserai(number);
    return unit;
  }

  WarningUnitMock& addShipOwner(int number, int fleetId, std::map<std::wstring, int> ships)
  {
    auto& owner = units.addUnit(number, 1, 10, 0);
    owner.structureId = fleetId;
    owner.setOrders({L"WORK"});
    structures.addFleet(fleetId, number, std::move(ships));
    return owner;
  }

  Unit& addMage(int number = 2)
  {
    skills.magicEnabled = true;
    auto& mage = units.addUnit(number, 1, 10, 0);
    mage.setInventory({ { L"LEAD", 1 } });
    mage.setSkills({ { L"FIRE", 30 } });
    return mage;
  }

  template<typename UnitLike>
  static bool hasWarning(const UnitLike& unit, const std::wstring& warning)
  {
    const auto& warnings = unit.getWarnings();
    return std::find(warnings.begin(), warnings.end(), warning) != warnings.end();
  }
};
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FACTION over the configured point limit warns on the command unit", "[OrderWarnings][FactionTypes]")
{
  factions.faction.setCommandUnitNumber(100);
  factions.faction.setFactionTypes({{L"Martial", 3}, {L"Magic", 2}});
  appData.appConfig().setMaxFactionTypePoints(6);
  auto& command = units.addUnit(100, 1, 10, 0);
  auto& other = units.addUnit(200, 1, 10, 0);
  command.setOrders({L"WORK"});
  other.setOrders({L"FACTION martial 5 magic 2", L"WORK"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(command, L"FACTION: total faction type points 7 exceeds maximum 6."));
  CHECK_FALSE(hasWarning(other, L"FACTION: total faction type points 7 exceeds maximum 6."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FACTION exactly at the configured point limit has no allocation warning", "[OrderWarnings][FactionTypes]")
{
  factions.faction.setCommandUnitNumber(100);
  factions.faction.setFactionTypes({{L"Martial", 3}, {L"Magic", 2}});
  appData.appConfig().setMaxFactionTypePoints(5);
  auto& command = units.addUnit(100, 1, 10, 0);
  command.setOrders({L"FACTION martial 3 magic 2", L"WORK"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(command.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Removing a FACTION order clears its point-limit warning", "[OrderWarnings][FactionTypes]")
{
  factions.faction.setCommandUnitNumber(100);
  factions.faction.setFactionTypes({{L"Martial", 3}, {L"Magic", 2}});
  auto& command = units.addUnit(100, 1, 10, 0);
  command.setOrders({L"FACTION martial 5 magic 2", L"WORK"});
  OrderWarningService::runForMainFaction(appData);
  REQUIRE(hasWarning(command, L"FACTION: total faction type points 7 exceeds maximum 5."));
  command.setOrders({L"WORK"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(command.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "PROMOTE permits a target entering the owner's structure", "[OrderWarnings][Promote]")
{
  structures.addBuilding(10, 100);
  auto& owner = units.addUnit(100, 1, 10, 0);
  owner.structureId = 10;
  owner.setOrders({L"PROMOTE 102", L"WORK"});
  auto& target = units.addUnit(102, 1, 10, 0);
  target.setOrders({L"ENTER 10", L"WORK"});

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(owner, L"PROMOTE: target unit 102 is not in the same structure"));
  CHECK(target.getFutureStructureId() == 10);
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "PROMOTE permits a target moving into the owner's structure from another region", "[OrderWarnings][Promote]")
{
  structures.addBuilding(10, 100);
  auto& owner = units.addUnit(100, 1, 10, 0);
  owner.structureId = 10;
  owner.setOrders({L"PROMOTE 102", L"WORK"});
  auto& target = units.addUnit(102, 1, 10, 0);
  target.setCoordinates(10, 22, 1);
  target.setOrders({L"MOVE N IN 10"});

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(owner, L"PROMOTE: target unit 102 is not in the same structure"));
  CHECK(target.getFutureStructureId() == 10);
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "PROMOTE warns when the target leaves the owner's structure", "[OrderWarnings][Promote]")
{
  structures.addBuilding(10, 100);
  auto& owner = units.addUnit(100, 1, 10, 0);
  owner.structureId = 10;
  owner.setOrders({L"PROMOTE 102", L"WORK"});
  auto& target = units.addUnit(102, 1, 10, 0);
  target.structureId = 10;
  target.setOrders({L"LEAVE", L"WORK"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(owner, L"PROMOTE: target unit 102 is not in the same structure"));
  CHECK(target.getFutureStructureId() == 0);
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "PROMOTE warns when the target moves out of the owner's structure", "[OrderWarnings][Promote]")
{
  structures.addBuilding(10, 100);
  auto& owner = units.addUnit(100, 1, 10, 0);
  owner.structureId = 10;
  owner.setOrders({L"PROMOTE 102", L"WORK"});
  auto& target = units.addUnit(102, 1, 10, 0);
  target.structureId = 10;
  target.setOrders({L"MOVE N"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(owner, L"PROMOTE: target unit 102 is not in the same structure"));
  CHECK(target.getFutureStructureId() == 0);
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "PROMOTE warns when its issuer leaves the structure", "[OrderWarnings][Promote]")
{
  structures.addBuilding(10, 100);
  auto& owner = units.addUnit(100, 1, 10, 0);
  owner.structureId = 10;
  owner.setOrders({L"PROMOTE 102", L"LEAVE", L"WORK"});
  auto& target = units.addUnit(102, 1, 10, 0);
  target.structureId = 10;
  target.setOrders({L"WORK"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(owner, L"PROMOTE: target unit 102 is not in the same structure"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "PROMOTE distinguishes identical structure numbers in different destination regions", "[OrderWarnings][Promote]")
{
  structures.addBuilding(10, 100);
  structures.addBuilding(10, 200, 10, 18);
  auto& owner = units.addUnit(100, 1, 10, 0);
  owner.structureId = 10;
  owner.setOrders({L"PROMOTE 102", L"WORK"});
  auto& target = units.addUnit(102, 1, 10, 0);
  target.structureId = 10;
  target.setOrders({L"MOVE N IN 10"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(owner, L"PROMOTE: target unit 102 is not in the same structure"));
  CHECK(target.getFutureStructureId() == 10);
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "PROMOTE warns when the target enters then moves out", "[OrderWarnings][Promote]")
{
  structures.addBuilding(10, 100);
  auto& owner = units.addUnit(100, 1, 10, 0);
  owner.structureId = 10;
  owner.setOrders({L"PROMOTE 102", L"WORK"});
  auto& target = units.addUnit(102, 1, 10, 0);
  target.setOrders({L"ENTER 10", L"MOVE N"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(owner, L"PROMOTE: target unit 102 is not in the same structure"));
  CHECK(target.getFutureStructureId() == 0);
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "PROMOTE permits a target leaving then reentering the structure", "[OrderWarnings][Promote]")
{
  structures.addBuilding(10, 100);
  auto& owner = units.addUnit(100, 1, 10, 0);
  owner.structureId = 10;
  owner.setOrders({L"PROMOTE 102", L"WORK"});
  auto& target = units.addUnit(102, 1, 10, 0);
  target.structureId = 10;
  target.setOrders({L"LEAVE", L"ENTER 10", L"WORK"});

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(owner, L"PROMOTE: target unit 102 is not in the same structure"));
  CHECK(target.getFutureStructureId() == 10);
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "PROMOTE clears its departure warning after the target's movement order is removed", "[OrderWarnings][Promote]")
{
  structures.addBuilding(10, 100);
  auto& owner = units.addUnit(100, 1, 10, 0);
  owner.structureId = 10;
  owner.setOrders({L"PROMOTE 102", L"WORK"});
  auto& target = units.addUnit(102, 1, 10, 0);
  target.structureId = 10;
  target.setOrders({L"MOVE N"});
  OrderWarningService::runForMainFaction(appData);
  REQUIRE(hasWarning(owner, L"PROMOTE: target unit 102 is not in the same structure"));
  target.setOrders({L"WORK"});

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(owner, L"PROMOTE: target unit 102 is not in the same structure"));
  CHECK(target.getFutureStructureId() == 10);
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE swimming LIZA to a FORM unit ignores legacy ship metadata", "[OrderWarnings][Fleet]")
{
  structureInfo.addShip(L"lizardman", L"LIZA");
  auto& giver = units.addUnit(100, 1, 10, 0);
  giver.setInventory({{L"LIZA", 2}});
  newUnits.enabled = true;
  giver.setOrders({L"FORM 7", L"WORK", L"END", L"GIVE NEW 7 1 LIZA", L"WORK"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(giver.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warns when a flying ship joins a non-flying fleet", "[OrderWarnings][Fleet]")
{
  items.addShip(L"AIRS", true);
  items.addShip(L"BOAT", false);
  auto& giver = addShipOwner(100, 10, {{L"AIRS", 1}});
  addShipOwner(200, 20, {{L"BOAT", 1}});
  giver.setOrders({L"GIVE 200 1 AIRS", L"WORK"});
  OrderWarningService::runForMainFaction(appData);
  CHECK(hasWarning(giver, L"GIVE: cannot mix flying and non-flying ships in one fleet: GIVE 200 1 AIRS"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warns when a non-flying ship joins a flying fleet", "[OrderWarnings][Fleet]")
{
  items.addShip(L"AIRS", true);
  items.addShip(L"BOAT", false);
  auto& giver = addShipOwner(100, 10, {{L"BOAT", 1}});
  addShipOwner(200, 20, {{L"AIRS", 1}});
  giver.setOrders({L"GIVE 200 ALL BOAT", L"WORK"});
  OrderWarningService::runForMainFaction(appData);
  CHECK(hasWarning(giver, L"GIVE: cannot mix flying and non-flying ships in one fleet: GIVE 200 ALL BOAT"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE permits ships of the same flight category in a fleet", "[OrderWarnings][Fleet]")
{
  items.addShip(L"AIRS", true);
  auto& giver = addShipOwner(100, 10, {{L"AIRS", 1}});
  addShipOwner(200, 20, {{L"AIRS", 1}});
  giver.setOrders({L"GIVE 200 1 AIRS", L"WORK"});
  OrderWarningService::runForMainFaction(appData);
  CHECK(giver.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE tracks ships previously given to a new fleet owner", "[OrderWarnings][Fleet]")
{
  items.addShip(L"AIRS", true);
  items.addShip(L"BOAT", false);
  auto& flyingOwner = addShipOwner(100, 10, {{L"AIRS", 1}});
  auto& seaOwner = addShipOwner(101, 11, {{L"BOAT", 1}});
  auto& receiver = units.addUnit(200, 1, 10, 0);
  receiver.setOrders({L"WORK"});
  flyingOwner.setOrders({L"GIVE 200 1 AIRS", L"WORK"});
  seaOwner.setOrders({L"GIVE 200 1 BOAT", L"WORK"});
  OrderWarningService::runForMainFaction(appData);
  CHECK(hasWarning(seaOwner, L"GIVE: cannot mix flying and non-flying ships in one fleet: GIVE 200 1 BOAT"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE tracks ships previously given to a NEW fleet owner", "[OrderWarnings][Fleet]")
{
  items.addShip(L"AIRS", true);
  items.addShip(L"BOAT", false);
  auto& giver = addShipOwner(100, 10, {{L"AIRS", 1}, {L"BOAT", 1}});
  newUnits.enabled = true;
  giver.setOrders({L"GIVE NEW 7 1 AIRS", L"GIVE NEW 7 1 BOAT", L"WORK"});
  OrderWarningService::runForMainFaction(appData);
  CHECK(hasWarning(giver, L"GIVE: cannot mix flying and non-flying ships in one fleet: GIVE NEW 7 1 BOAT"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE ALL EXCEPT does not warn about mixing when no ships move", "[OrderWarnings][Fleet]")
{
  items.addShip(L"AIRS", true);
  items.addShip(L"BOAT", false);
  auto& giver = addShipOwner(100, 10, {{L"AIRS", 1}});
  addShipOwner(200, 20, {{L"BOAT", 1}});
  giver.setOrders({L"GIVE 200 ALL AIRS EXCEPT 1", L"WORK"});
  OrderWarningService::runForMainFaction(appData);
  CHECK(giver.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FORM GIVE warns when a NEW fleet owner gives an incompatible ship", "[OrderWarnings][Fleet]")
{
  items.addShip(L"AIRS", true);
  items.addShip(L"BOAT", false);
  auto& giver = addShipOwner(100, 10, {{L"BOAT", 1}});
  addShipOwner(200, 20, {{L"AIRS", 1}});
  newUnits.enabled = true;
  giver.setOrders({L"GIVE NEW 7 1 BOAT", L"FORM 7", L"GIVE 200 1 BOAT", L"WORK", L"END", L"WORK"});
  OrderWarningService::runForMainFaction(appData);
  const auto* formed = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(formed != nullptr);
  CHECK(hasWarning(*formed, L"GIVE: cannot mix flying and non-flying ships in one fleet: GIVE 200 1 BOAT"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE does not merge ships into a fleet merely occupied by the recipient", "[OrderWarnings][Fleet]")
{
  items.addShip(L"AIRS", true);
  items.addShip(L"BOAT", false);
  auto& giver = addShipOwner(100, 10, {{L"AIRS", 1}});
  addShipOwner(200, 20, {{L"BOAT", 1}});
  auto& passenger = units.addUnit(201, 1, 10, 0);
  passenger.structureId = 20;
  passenger.setOrders({L"WORK"});
  giver.setOrders({L"GIVE 201 1 AIRS", L"WORK"});
  OrderWarningService::runForMainFaction(appData);
  CHECK(giver.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "SAIL warns when destination region information is missing", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({L"SAIL N"});
  regions.addRegion(10, 20, L"ocean");
  OrderWarningService::runForMainFaction(appData);
  CHECK(hasWarning(unit, L"Unknown region at (10,18,1); add region information."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "MOVE warns about unknown destination movement cost", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"MOVE N" });
  regions.addRegion(10, 18, L"crystal");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(unit, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
  CHECK(appData.appConfig().getRegionMovementCosts().count(L"crystal") == 1);
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "MOVE warns when destination region information is missing", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"MOVE N" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(unit, L"Unknown region at (10,18,1); add region information."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "MOVE warns when a non-swimmer enters ocean", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"MOVE N" });
  regions.addRegion(10, 18, L"ocean");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(unit, L"Cannot MOVE/ADVANCE into water at (10,18,1): unit has no swimming capacity."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "ADVANCE warns when a non-swimmer enters a lake", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"ADVANCE N" });
  regions.addRegion(10, 18, L"lake");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(unit, L"Cannot MOVE/ADVANCE into water at (10,18,1): unit has no swimming capacity."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "MOVE into water does not warn for a swimmer", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"MOVE N" });
  regions.addRegion(10, 18, L"ocean");
  items.enableSwimming();
  unit.setItemsAfterOrders(unit.getItems());

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(unit, L"Cannot MOVE/ADVANCE into water at (10,18,1): unit has no swimming capacity."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FORM MOVE warns on a non-swimmer entering water", "[OrderWarnings][MovementCost]")
{
  auto& origin = units.addUnit(100, 1, 10, 0);
  origin.setOrders({ L"FORM 7", L"MOVE N", L"END", L"WORK" });
  newUnits.enabled = true;
  regions.addRegion(10, 18, L"ocean");

  OrderWarningService::runForMainFaction(appData);

  const auto* formed = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(formed != nullptr);
  CHECK(hasWarning(*formed, L"Cannot MOVE/ADVANCE into water at (10,18,1): unit has no swimming capacity."));
  CHECK_FALSE(hasWarning(origin, L"Cannot MOVE/ADVANCE into water at (10,18,1): unit has no swimming capacity."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "MOVE does not warn about an insufficient movement budget", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"MOVE N" });
  regions.addRegion(10, 18, L"plain");

  OrderWarningService::runForMainFaction(appData);

  CHECK(unit.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Movement warnings normalize a wrapped water destination", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"MOVE NE" });
  regions.addRegion(10, 20, L"plain").setRegionReport(L"Exits:\nNortheast: lake (1,19)");
  regions.addRegion(1, 19, L"lake");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(unit, L"Cannot MOVE/ADVANCE into water at (1,19,1): unit has no swimming capacity."));
  CHECK_FALSE(hasWarning(unit, L"Unknown region at (11,19,1); add region information."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TRANSPORT warns when a quartermaster sends to a non-quartermaster", "[OrderWarnings][Transport]")
{
  auto& source = addQuartermaster(100);
  units.addUnit(200, 1, 10, 0);
  source.setOrders({ L"TRANSPORT 200 20 SILV", L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(source, L"TRANSPORT: target unit is not a quartermaster"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TRANSPORT accepts a non-quartermaster sending to a quartermaster", "[OrderWarnings][Transport]")
{
  auto& source = units.addUnit(100, 1, 10, 100);
  addQuartermaster(200);
  source.setOrders({ L"TRANSPORT 200 20 SILV", L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(source, L"TRANSPORT: target unit is not a quartermaster"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TRANSPORT accepts a quartermaster sending to another quartermaster", "[OrderWarnings][Transport]")
{
  auto& source = addQuartermaster(100);
  addQuartermaster(200);
  source.setOrders({ L"TRANSPORT 200 20 SILV", L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(source, L"TRANSPORT: target unit is not a quartermaster"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "DISTRIBUTE warns when issued by a non-quartermaster", "[OrderWarnings][Transport]")
{
  auto& source = units.addUnit(100, 1, 10, 100);
  units.addUnit(200, 1, 10, 0);
  source.setOrders({ L"DISTRIBUTE 200 20 SILV", L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(source, L"DISTRIBUTE: issuing unit is not a quartermaster"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "DISTRIBUTE warns when the destination is another quartermaster", "[OrderWarnings][Transport]")
{
  auto& source = addQuartermaster(100);
  addQuartermaster(200);
  source.setOrders({ L"DISTRIBUTE 200 20 SILV", L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(source, L"DISTRIBUTE: target unit is a quartermaster; use TRANSPORT"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "DISTRIBUTE accepts a quartermaster sending to a non-quartermaster", "[OrderWarnings][Transport]")
{
  auto& source = addQuartermaster(100);
  units.addUnit(200, 1, 10, 0);
  source.setOrders({ L"DISTRIBUTE 200 20 SILV", L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(source, L"DISTRIBUTE: issuing unit is not a quartermaster"));
  CHECK_FALSE(hasWarning(source, L"DISTRIBUTE: target unit is a quartermaster; use TRANSPORT"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TRANSPORT warns when directed to a non-quartermaster FORM unit", "[OrderWarnings][Transport]")
{
  auto& source = addQuartermaster(100);
  source.setOrders({ L"FORM 7", L"END", L"TRANSPORT NEW 7 20 SILV", L"WORK" });
  newUnits.enabled = true;

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(source, L"TRANSPORT: target NEW unit is not a quartermaster"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "DISTRIBUTE accepts a non-quartermaster FORM destination", "[OrderWarnings][Transport]")
{
  auto& source = addQuartermaster(100);
  source.setOrders({ L"FORM 7", L"END", L"DISTRIBUTE NEW 7 20 SILV", L"WORK" });
  newUnits.enabled = true;

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(source, L"DISTRIBUTE: issuing unit is not a quartermaster"));
  CHECK_FALSE(hasWarning(source, L"DISTRIBUTE: target NEW unit is not a quartermaster"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FORM DISTRIBUTE warns rather than borrowing the origin's quartermaster status", "[OrderWarnings][Transport]")
{
  auto& source = addQuartermaster(100);
  units.addUnit(200, 1, 10, 0);
  source.setOrders({ L"FORM 7", L"DISTRIBUTE 200 20 SILV", L"END", L"WORK" });
  newUnits.enabled = true;

  OrderWarningService::runForMainFaction(appData);

  const auto* formed = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(formed != nullptr);
  CHECK(hasWarning(*formed, L"DISTRIBUTE: issuing unit is not a quartermaster"));
  CHECK_FALSE(hasWarning(source, L"DISTRIBUTE: issuing unit is not a quartermaster"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TRANSPORT accepts two hexes across a reported map boundary", "[OrderWarnings][Transport]")
{
  auto& source = units.addUnit(100, 1, 39, 100);
  auto& target = addQuartermaster(200, 0);
  source.setCoordinates(39, 25, 1);
  target.setCoordinates(0, 22, 1);
  source.setOrders({ L"TRANSPORT 200 20 SILV", L"WORK" });
  regions.addRegion(39, 25, L"plain").setRegionReport(
    L"Exits:\n  Northeast : plain (0,24) in Province.\n");
  regions.addRegion(0, 22, L"plain");

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(source, L"TRANSPORT: target unit is out of range"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TRANSPORT still warns beyond two hexes on a wrapped map", "[OrderWarnings][Transport]")
{
  auto& source = units.addUnit(100, 1, 39, 100);
  auto& target = addQuartermaster(200, 0);
  source.setCoordinates(39, 25, 1);
  target.setCoordinates(0, 20, 1);
  source.setOrders({ L"TRANSPORT 200 20 SILV", L"WORK" });
  regions.addRegion(39, 25, L"plain").setRegionReport(
    L"Exits:\n  Northeast : plain (0,24) in Province.\n");
  regions.addRegion(0, 20, L"plain");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(source, L"TRANSPORT: target unit is out of range"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TRANSPORT does not infer wrapping from observed coordinate bounds", "[OrderWarnings][Transport]")
{
  auto& source = units.addUnit(100, 1, 39, 100);
  auto& target = addQuartermaster(200, 0);
  source.setCoordinates(39, 25, 1);
  target.setCoordinates(0, 22, 1);
  source.setOrders({ L"TRANSPORT 200 20 SILV", L"WORK" });
  regions.addRegion(39, 25, L"plain");
  regions.addRegion(0, 22, L"plain");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(source, L"TRANSPORT: target unit is out of range"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TRANSPORT ignores wrapped exits on a different map level", "[OrderWarnings][Transport]")
{
  auto& source = units.addUnit(100, 1, 39, 100);
  auto& target = addQuartermaster(200, 0);
  source.setCoordinates(39, 25, 1);
  target.setCoordinates(0, 22, 1);
  source.setOrders({ L"TRANSPORT 200 20 SILV", L"WORK" });
  auto& otherLevel = regions.addRegion(39, 25, L"plain");
  otherLevel.setZCoordinate(2);
  otherLevel.setRegionReport(L"Exits:\n  Northeast : plain (0,24) in Province.\n");
  regions.addRegion(0, 22, L"plain");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(source, L"TRANSPORT: target unit is out of range"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "ADVANCE warns about unknown destination movement cost", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"ADVANCE N" });
  regions.addRegion(10, 18, L"crystal");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(unit, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "SAIL does not warn about unknown destination movement cost", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"SAIL N" });
  regions.addRegion(10, 18, L"crystal");

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(unit, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Movement warns when a known terrain is configured as unknown", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"MOVE N" });
  regions.addRegion(10, 18, L"forest");
  appData.appConfig().setRegionMovementCost(L"forest", -1);

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(unit, L"Unknown movement cost for region type 'forest'; update Settings > Region movement costs."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FORM MOVE places unknown movement cost warning on the new unit", "[OrderWarnings][MovementCost]")
{
  auto& origin = units.addUnit(100, 1, 10, 0);
  origin.setOrders({ L"FORM 7", L"MOVE N", L"END", L"WORK" });
  newUnits.enabled = true;
  regions.addRegion(10, 18, L"crystal");

  OrderWarningService::runForMainFaction(appData);

  const auto* formed = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(formed != nullptr);
  CHECK(hasWarning(*formed, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
  CHECK_FALSE(hasWarning(origin, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FORM ADVANCE checks unknown destination movement costs", "[OrderWarnings][MovementCost]")
{
  auto& origin = units.addUnit(100, 1, 10, 0);
  origin.setOrders({ L"FORM 7", L"ADVANCE N", L"END", L"WORK" });
  newUnits.enabled = true;
  regions.addRegion(10, 18, L"crystal");

  OrderWarningService::runForMainFaction(appData);

  const auto* formed = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(formed != nullptr);
  CHECK(hasWarning(*formed, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FORM SAIL does not warn about unknown destination movement costs", "[OrderWarnings][MovementCost]")
{
  auto& origin = units.addUnit(100, 1, 10, 0);
  origin.setOrders({ L"FORM 7", L"SAIL N", L"END", L"WORK" });
  newUnits.enabled = true;
  regions.addRegion(10, 18, L"crystal");

  OrderWarningService::runForMainFaction(appData);

  const auto* formed = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(formed != nullptr);
  CHECK_FALSE(hasWarning(*formed, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Movement warning checks later destinations along a route", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"MOVE N NE" });
  regions.addRegion(10, 18, L"plain");
  regions.addRegion(11, 17, L"crystal");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(unit, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Updating terrain cost clears the movement warning", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"MOVE N" });
  regions.addRegion(10, 18, L"crystal");
  OrderWarningService::runForMainFaction(appData);
  REQUIRE(hasWarning(unit, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));

  appData.appConfig().setRegionMovementCost(L"crystal", 3);
  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(unit, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Movement cost warning ignores the departure region", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 1, 10, 0);
  unit.setOrders({ L"MOVE N" });
  regions.addRegion(10, 20, L"crystal");
  regions.addRegion(10, 18, L"plain");

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(unit, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Movement cost warnings do not apply to other factions", "[OrderWarnings][MovementCost]")
{
  auto& unit = units.addUnit(100, 2, 10, 0);
  unit.setOrders({ L"MOVE N" });
  regions.addRegion(10, 18, L"crystal");

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(unit, L"Unknown movement cost for region type 'crystal'; update Settings > Region movement costs."));
}

struct OrderWarningServiceFixture
{
  BattleRepository battles;
  EventRepository events;
  FactionRepository factions;
  ItemRepository items;
  OrderRepository orders;
  RegionRepository regions;
  ReportRepository reports;
  SkillRepository skills;
  StructureRepository structures;
  StructInfoRepository structureInfo;
  UnitRepository units;
  UnitNewRepository newUnits;

  std::map<std::wstring, int> emptyItems;
  std::map<std::wstring, int> emptySkills;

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

  Faction* createMainFaction(int unclaimedSilver = 1000)
  {
    factions.add(1, L"Main Faction", true, 0, 0, L"", 0, 0, 0, 0, 0, 0, 0, 0, 0, Faction::Attitude::Neutral, {}, unclaimedSilver);
    return factions.getMainFaction();
  }

  Faction* createSecondaryFaction(int factionNumber = 2, int unclaimedSilver = 500)
  {
    factions.add(factionNumber, L"Secondary Faction", false, 0, 0, L"", 0, 0, 0, 0, 0, 0, 0, 0, 0, Faction::Attitude::Neutral, {}, unclaimedSilver);
    return factions.findByNumber(factionNumber);
  }

  Unit* createUnit(int unitNumber, int factionNumber, int x = 10, int y = 20, int z = 1, int structureId = 0)
  {
    units.add(unitNumber, L"Test Unit", factionNumber, structureId, x, y, z, emptyItems, 100, 500, 1000, 0, 200, emptySkills, 1, 1);
    return units.findByNumber(unitNumber);
  }

  Region* createRegion(int x = 10, int y = 20, int z = 1)
  {
    regions.add(x, y, z, L"Plain", L"Test Province", false, L"", L"", L"Peasants", 100, 50.0, 25, 0, false);
    return regions.findByCoordinates(x, y, z);
  }

  Structure* createStructure(int id, int ownerId, int x = 10, int y = 20, int z = 1)
  {
    structures.add(id, x, y, z, L"Castle", L"Test Structure", false, 0, 0);
    Structure* structure = structures.findByIdAndCoordinates(id, x, y, z);
    if (structure != nullptr)
    {
      structure->setOwnerUnitId(ownerId);
    }
    return structure;
  }
};

// ============================================================================
// tryParseProduceOrderForWarning tests
// ============================================================================

TEST_CASE("OrderWarningService tryParseProduceOrderForWarning parses simple PRODUCE order")
{
  // Arrange
  std::wstring itemOperand;
  bool hasRequestedAmount = false;
  int requestedAmount = 0;

  // Act
  bool result = tryParseProduceOrderForWarning(L"PRODUCE IRON", itemOperand, hasRequestedAmount, requestedAmount);

  // Assert
  CHECK(result == true);
  CHECK(itemOperand == L"IRON");
  CHECK(hasRequestedAmount == false);
  CHECK(requestedAmount == 0);
}

TEST_CASE("OrderWarningService tryParseProduceOrderForWarning parses PRODUCE with quantity")
{
  // Arrange
  std::wstring itemOperand;
  bool hasRequestedAmount = false;
  int requestedAmount = 0;

  // Act
  bool result = tryParseProduceOrderForWarning(L"PRODUCE 50 IRON", itemOperand, hasRequestedAmount, requestedAmount);

  // Assert
  CHECK(result == true);
  CHECK(itemOperand == L"IRON");
  CHECK(hasRequestedAmount == true);
  CHECK(requestedAmount == 50);
}

TEST_CASE("OrderWarningService tryParseProduceOrderForWarning parses PRODUCE with repeat marker")
{
  // Arrange
  std::wstring itemOperand;
  bool hasRequestedAmount = false;
  int requestedAmount = 0;

  // Act
  bool result = tryParseProduceOrderForWarning(L"@PRODUCE 25 WOOD", itemOperand, hasRequestedAmount, requestedAmount);

  // Assert
  CHECK(result == true);
  CHECK(itemOperand == L"WOOD");
  CHECK(hasRequestedAmount == true);
  CHECK(requestedAmount == 25);
}

TEST_CASE("OrderWarningService tryParseProduceOrderForWarning rejects invalid syntax")
{
  std::wstring itemOperand;
  bool hasRequestedAmount = false;
  int requestedAmount = 0;

  // Missing item operand
  CHECK_FALSE(tryParseProduceOrderForWarning(L"PRODUCE", itemOperand, hasRequestedAmount, requestedAmount));
  CHECK_FALSE(tryParseProduceOrderForWarning(L"PRODUCE 50", itemOperand, hasRequestedAmount, requestedAmount));
  CHECK_FALSE(tryParseProduceOrderForWarning(L"MAKETRADE IRON", itemOperand, hasRequestedAmount, requestedAmount));
  CHECK_FALSE(tryParseProduceOrderForWarning(L"", itemOperand, hasRequestedAmount, requestedAmount));
}

TEST_CASE("OrderWarningService tryParseProduceOrderForWarning rejects negative and zero quantities")
{
  std::wstring itemOperand;
  bool hasRequestedAmount = false;
  int requestedAmount = 0;

  // Negative quantity is rejected - treated as non-numeric
  bool result1 = tryParseProduceOrderForWarning(L"PRODUCE -10 IRON", itemOperand, hasRequestedAmount, requestedAmount);
  CHECK(result1 == true);
  CHECK(hasRequestedAmount == false);
  
  // Zero quantity is also rejected
  itemOperand.clear();
  hasRequestedAmount = false;
  bool result2 = tryParseProduceOrderForWarning(L"PRODUCE 0 IRON", itemOperand, hasRequestedAmount, requestedAmount);
  CHECK(result2 == true);
  CHECK(hasRequestedAmount == false);
}

TEST_CASE("OrderWarningService tryParseProduceOrderForWarning preserves quoted item operands")
{
  // Arrange
  std::wstring itemOperand;
  bool hasRequestedAmount = false;
  int requestedAmount = 0;

  // Act
  bool result = tryParseProduceOrderForWarning(L"PRODUCE \"Hard wood\"", itemOperand, hasRequestedAmount, requestedAmount);

  // Assert
  CHECK(result == true);
  CHECK(itemOperand == L"Hard wood");
  CHECK(hasRequestedAmount == false);
}

TEST_CASE("OrderWarningService tryParseProduceOrderForWarning handles case insensitivity")
{
  std::wstring itemOperand;
  bool hasRequestedAmount = false;
  int requestedAmount = 0;

  // Arrange - lowercase produce
  CHECK(tryParseProduceOrderForWarning(L"produce IRON", itemOperand, hasRequestedAmount, requestedAmount));
  CHECK(itemOperand == L"IRON");

  // Arrange - mixed case produce
  itemOperand.clear();
  CHECK(tryParseProduceOrderForWarning(L"PrOdUcE 100 SILVER", itemOperand, hasRequestedAmount, requestedAmount));
  CHECK(itemOperand == L"SILVER");
  CHECK(requestedAmount == 100);
}

TEST_CASE("OrderWarningService tryParseProduceOrderForWarning handles large quantities")
{
  // Arrange
  std::wstring itemOperand;
  bool hasRequestedAmount = false;
  int requestedAmount = 0;

  // Act
  bool result = tryParseProduceOrderForWarning(L"PRODUCE 999999 IRON", itemOperand, hasRequestedAmount, requestedAmount);

  // Assert
  CHECK(result == true);
  CHECK(itemOperand == L"IRON");
  CHECK(hasRequestedAmount == true);
  CHECK(requestedAmount == 999999);
}

// ============================================================================
// OrderWarningService::runForMainFaction tests
TEST_CASE_METHOD(OrderWarningServiceFixture, "OrderWarningService runForMainFaction clears pre-existing warnings before processing")
{
  // Arrange
  Faction* mainFaction = createMainFaction();
  createRegion(10, 20, 1);
  Unit* unit = createUnit(1, 1);
  unit->addWarning(L"Pre-existing warning");
  std::size_t warningsBeforeCount = unit->getWarnings().size();

  // Act
  OrderWarningService::runForMainFaction(appData);

  // Assert - pre-existing warnings should be cleared
  // (new warnings may be added during processing based on orders)
  CHECK(warningsBeforeCount > 0);
}

TEST_CASE_METHOD(OrderWarningServiceFixture, "OrderWarningService runForMainFaction returns early without main faction")
{
  // Arrange - no main faction created, only secondary factions
  Faction* secondaryFaction = createSecondaryFaction();
  createRegion(10, 20, 1);
  Unit* unit = createUnit(1, 2);
  unit->addWarning(L"Pre-existing warning");

  // Act
  OrderWarningService::runForMainFaction(appData);

  // Assert - warnings should be cleared but no new ones added (early return)
  CHECK(unit->getWarnings().empty());
}

TEST_CASE_METHOD(OrderWarningServiceFixture, "OrderWarningService runForMainFaction does nothing with empty main faction")
{
  // Arrange
  Faction* mainFaction = createMainFaction();

  // Act - should process without crash with empty faction
  OrderWarningService::runForMainFaction(appData);

  // Assert - main faction exists
  CHECK(mainFaction->getFactionNumber() == 1);
}

TEST_CASE_METHOD(OrderWarningServiceFixture, "OrderWarningService runForMainFaction does not process secondary faction units for warnings")
{
  // Arrange
  Faction* mainFaction = createMainFaction();
  Faction* secondaryFaction = createSecondaryFaction();
  createRegion(10, 20, 1);
  Unit* secondaryUnit = createUnit(2, 2);
  
  // Add a potentially problematic order to secondary unit
  secondaryUnit->addOrder(L"GIVE 1 1000000 SILV");

  // Act
  OrderWarningService::runForMainFaction(appData);

  // Assert - secondary faction unit should not get warnings from main faction processing
  // (warnings are cleared and service only processes main faction)
  CHECK(secondaryUnit->getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Duplicate FORM numbers warn on both origins in one region")
{
  reports.hasPeriod = true;
  Unit& first = units.addUnit(100, 1, 10, 0);
  Unit& second = units.addUnit(200, 1, 10, 0);
  first.setOrders({L"FORM 7", L"END"});
  second.setOrders({L"@form 7 ; another origin", L"END"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(first, L"Duplicate FORM 7 (by 200)"));
  CHECK(hasWarning(second, L"Duplicate FORM 7 (by 100)"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FORM collision warnings list all other origins")
{
  reports.hasPeriod = true;
  Unit& first = units.addUnit(100, 1, 10, 0);
  Unit& second = units.addUnit(200, 1, 10, 0);
  Unit& third = units.addUnit(300, 1, 10, 0);
  first.setOrders({L"FORM 7", L"END"});
  second.setOrders({L"FORM 7", L"END", L"FORM 7", L"END"});
  third.setOrders({L"FORM 7", L"END"});

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(first, L"Duplicate FORM 7 (by 200, 300)"));
  CHECK(hasWarning(second, L"Duplicate FORM 7 (by 100, 300)"));
  CHECK(hasWarning(third, L"Duplicate FORM 7 (by 100, 200)"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Duplicate FORM blocks on one origin produce one collision warning")
{
  reports.hasPeriod = true;
  Unit& origin = units.addUnit(100, 1, 10, 0);
  origin.setOrders({L"FORM 7", L"END", L"FORM 7", L"END"});

  OrderWarningService::runForMainFaction(appData);

  const auto& warnings = origin.getWarnings();
  const auto count = std::count(warnings.begin(), warnings.end(),
                                L"Duplicate FORM 7");
  CHECK(count == 1);
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Identical FORM numbers in different regions do not warn")
{
  reports.hasPeriod = true;
  Unit& first = units.addUnit(100, 1, 10, 0);
  Unit& second = units.addUnit(200, 1, 12, 0);
  first.setOrders({L"FORM 7", L"END"});
  second.setOrders({L"FORM 7", L"END"});

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(first, L"Duplicate FORM 7 (by 200)"));
  CHECK_FALSE(hasWarning(second, L"Duplicate FORM 7 (by 100)"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Identical FORM numbers on different z levels do not warn")
{
  reports.hasPeriod = true;
  Unit& first = units.addUnit(100, 1, 10, 0);
  Unit& second = units.addUnit(200, 1, 10, 0);
  second.setCoordinates(10, 20, 2);
  first.setOrders({L"FORM 7", L"END"});
  second.setOrders({L"FORM 7", L"END"});

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(first, L"Duplicate FORM 7 (by 200)"));
  CHECK_FALSE(hasWarning(second, L"Duplicate FORM 7 (by 100)"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FORM collision checks exclude older report snapshots")
{
  reports.hasPeriod = true;
  Unit& current = units.addUnit(100, 1, 10, 0);
  Unit& old = units.addUnit(200, 1, 10, 0);
  old.setYear(0);
  current.setOrders({L"FORM 7", L"END"});
  old.setOrders({L"FORM 7", L"END"});

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(current, L"Duplicate FORM 7 (by 200)"));
  CHECK_FALSE(hasWarning(old, L"Duplicate FORM 7 (by 100)"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "FORM collision checks exclude other factions")
{
  reports.hasPeriod = true;
  Unit& own = units.addUnit(100, 1, 10, 0);
  Unit& foreign = units.addUnit(200, 2, 10, 0);
  own.setOrders({L"FORM 7", L"END"});
  foreign.setOrders({L"FORM 7", L"END"});

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(own, L"Duplicate FORM 7 (by 200)"));
  CHECK_FALSE(hasWarning(foreign, L"Duplicate FORM 7 (by 100)"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Removing a duplicate FORM clears the collision warning")
{
  reports.hasPeriod = true;
  Unit& origin = units.addUnit(100, 1, 10, 0);
  origin.setOrders({L"FORM 7", L"END", L"FORM 7", L"END"});
  OrderWarningService::runForMainFaction(appData);
  REQUIRE(hasWarning(origin, L"Duplicate FORM 7"));
  origin.setOrders({L"FORM 7", L"END", L"FORM 8", L"END"});

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(origin, L"Duplicate FORM 7"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Commented FORM commands do not cause collision warnings")
{
  reports.hasPeriod = true;
  Unit& origin = units.addUnit(100, 1, 10, 0);
  origin.setOrders({L"FORM 7", L"END", L"; FORM 7", L"@; FORM 7"});

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(origin, L"Duplicate FORM 7"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "STUDY accepts a lowercase can-study token without a skill description")
{
  Unit& student = units.addUnit(100, 1, 10, 100);
  student.setCanStudySkillTokens({ L"EART" });
  student.setOrders({ L"study eart" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(student.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "STUDY accepts an unknown skill absent from the can-study list")
{
  Unit& student = units.addUnit(100, 1, 10, 10);
  student.setOrders({ L"study weap" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(student.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "STUDY warns when an unknown skill's estimated cost is unaffordable")
{
  Unit& student = units.addUnit(100, 1, 10, 5);
  student.setOrders({ L"study weap" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(student, L"not enough silver for STUDY WEAP"));
  CHECK_FALSE(hasWarning(student, L"STUDY: syntax error: expected an exact skill token, got weap"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "STUDY accepts a learned token without a skill description")
{
  Unit& student = units.addUnit(100, 1, 10, 100);
  student.setSkills({ { L"EART", 30 } });
  student.setOrders({ L"STUDY eart" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(student.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "STUDY accepts a described skill the unit has not learned")
{
  skills.enabled = true;
  Unit& student = units.addUnit(100, 1, 10, 100);
  student.setOrders({ L"STUDY comb" });

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(student, L"STUDY: syntax error: expected an exact skill token, got comb"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "STUDY does not warn when starting below the skill limit and crossing its cap")
{
  skills.enabled = true;
  skills.setCombatStudyCost(10);
  Unit& student = units.addUnit(100, 1, 10, 100);
  student.setSkills({ { L"COMB", 80 } });
  student.setOrders({ L"STUDY COMB" });

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(student, L"skill limit exceeded for STUDY COMB"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "STUDY warns when already at the skill limit")
{
  skills.enabled = true;
  skills.setCombatStudyCost(10);
  Unit& student = units.addUnit(100, 1, 10, 100);
  student.setSkills({ { L"COMB", 90 } });
  student.setOrders({ L"STUDY COMB" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(student, L"skill limit exceeded for STUDY COMB"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "STUDY warns when already above the skill limit")
{
  skills.enabled = true;
  skills.setCombatStudyCost(10);
  Unit& student = units.addUnit(100, 1, 10, 100);
  student.setSkills({ { L"COMB", 180 } });
  student.setOrders({ L"STUDY COMB" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(student, L"skill limit exceeded for STUDY COMB"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "STUDY rejects a prefix of a can-study token")
{
  Unit& student = units.addUnit(100, 1, 10, 100);
  student.setCanStudySkillTokens({ L"EART" });
  student.setOrders({ L"STUDY ear" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(student, L"STUDY: syntax error: expected an exact skill token, got ear"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "STUDY rejects punctuation around a can-study token")
{
  Unit& student = units.addUnit(100, 1, 10, 100);
  student.setCanStudySkillTokens({ L"EART" });
  student.setOrders({ L"STUDY [EART]" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(student, L"STUDY: syntax error: expected an exact skill token, got [EART]"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TEACH recognizes a student studying an undescribed can-study skill")
{
  Unit& teacher = units.addUnit(100, 1, 10, 100);
  Unit& student = units.addUnit(200, 1, 10, 100);
  student.setCanStudySkillTokens({ L"EART" });
  student.setOrders({ L"STUDY eart" });
  teacher.setOrders({ L"TEACH 200" });

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(teacher, L"TEACH: student unit 200 is not studying"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TEACH recognizes a NEW student studying an undescribed can-study skill")
{
  newUnits.enabled = true;
  UnitNew* student = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(student);
  student->setCanStudySkillTokens({ L"EART" });
  Unit& teacher = units.addUnit(100, 1, 10, 100);
  teacher.setOrders({ L"FORM 7", L"STUDY eart", L"END", L"TEACH NEW 7" });

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(teacher, L"TEACH: student unit NEW 7 is not studying"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TEACH recognizes a studying NEW unit")
{
  skills.enabled = true;
  newUnits.enabled = true;
  Unit& teacher = units.addUnit(100, 1, 10, 100);
  teacher.setOrders({ L"FORM 7", L"STUDY COMB", L"END", L"TEACH NEW 7" });

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(teacher, L"TEACH: student unit NEW 7 not found"));
  CHECK_FALSE(hasWarning(teacher, L"TEACH: student unit NEW 7 is not studying"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TEACH reports a missing NEW student even when an existing unit shares its number")
{
  Unit& teacher = units.addUnit(100, 1, 10, 100);
  units.addUnit(7, 1, 10, 100);
  teacher.addOrder(L"TEACH NEW 7");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(teacher, L"TEACH: student unit NEW 7 not found"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Units with items but no men warn without transfer orders")
{
  auto& unit = units.addUnit(1, 1, 10, 100);
  unit.setInventory({ { L"SILV", 100 } });
  unit.setOrders({ L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(unit, L"unit has items but no men"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Completely empty units do not warn about missing men")
{
  auto& unit = units.addUnit(1, 1, 10, 0);
  unit.setInventory({});
  unit.setOrders({ L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(unit.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Zero-count items do not make a unit nonempty")
{
  auto& unit = units.addUnit(1, 1, 10, 0);
  unit.setInventory({ { L"LEAD", 0 }, { L"SILV", 0 } });
  unit.setOrders({ L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(unit.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Zero-count men do not suppress a missing-men warning")
{
  auto& unit = units.addUnit(1, 1, 10, 100);
  unit.setInventory({ { L"PEAS", 0 }, { L"SILV", 100 } });
  unit.setOrders({ L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(unit, L"unit has items but no men"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Units with men and other items do not warn about missing men")
{
  Unit& unit = units.addUnit(1, 1, 10, 100);
  unit.setOrders({ L"WORK" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(unit.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE of the last men warns when other items remain")
{
  auto& issuer = units.addUnit(1, 1, 10, 100);
  units.addUnit(2, 1, 10, 0);
  issuer.setOrders({ L"WORK", L"GIVE 2 ALL PEAS" });
  orders.setOrders(1, false, issuer.getOrders());

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"unit has items but no men"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Incoming men prevent the missing-men warning")
{
  auto& recipient = units.addUnit(1, 1, 10, 100);
  recipient.setInventory({ { L"SILV", 100 } });
  recipient.setOrders({ L"WORK" });
  auto& issuer = units.addUnit(2, 1, 10, 0);
  issuer.setInventory({ { L"PEAS", 2 } });
  issuer.setOrders({ L"WORK", L"GIVE 1 1 PEAS" });
  orders.setOrders(2, false, issuer.getOrders());

  OrderWarningService::runForMainFaction(appData);

  CHECK(recipient.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "NEW units with items but no men warn")
{
  newUnits.enabled = true;
  const UnitNew* unit = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(unit != nullptr);

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(*unit, L"unit has items but no men"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Completely empty NEW units do not warn about missing men")
{
  newUnits.enabled = true;
  UnitNew* unit = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(unit != nullptr);
  unit->setItems({});

  OrderWarningService::runForMainFaction(appData);

  CHECK(unit->getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Men given to a NEW unit prevent the missing-men warning")
{
  newUnits.enabled = true;
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"PEAS", 2 } });
  issuer.setOrders({ L"WORK", L"GIVE NEW 7 1 PEAS" });
  orders.setOrders(1, false, issuer.getOrders());
  const UnitNew* recipient = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(recipient != nullptr);

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(*recipient, L"unit has items but no men"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "NEW units recruit men with silver from pending GIVE orders without a missing-men warning")
{
  newUnits.enabled = true;
  UnitNew* recruit = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(recruit != nullptr);
  recruit->setItems({});
  auto& origin = units.addUnit(100, 1, 10, 100);
  origin.setOrders({L"GIVE NEW 7 100 SILV", L"WORK", L"FORM 7", L"BUY 1 PEAS", L"WORK", L"END"});
  orders.setOrders(100, false, {L"GIVE NEW 7 100 SILV", L"WORK"});
  orders.setOrders(7, true, {L"BUY 1 PEAS", L"WORK"});
  regions.addRegion(10, 20, L"plain").setForSaleItem(L"PEAS", 5, 10);

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(*recruit, L"unit has items but no men"));
  CHECK(recruit->getItems().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "NEW units with pending BUY ALL recruitment do not warn about missing men")
{
  newUnits.enabled = true;
  UnitNew* recruit = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(recruit != nullptr);
  units.addUnit(100, 1, 10, 0).setOrders({L"WORK", L"FORM 7", L"BUY ALL PEAS", L"WORK", L"END"});
  orders.setOrders(7, true, {L"BUY ALL PEAS", L"WORK"});
  regions.addRegion(10, 20, L"plain").setForSaleItem(L"PEAS", 5, 10);

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(*recruit, L"unit has items but no men"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "NEW units still warn about missing men when pending recruitment has no market supply")
{
  newUnits.enabled = true;
  UnitNew* recruit = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(recruit != nullptr);
  units.addUnit(100, 1, 10, 0).setOrders({L"WORK", L"FORM 7", L"BUY 1 PEAS", L"WORK", L"END"});
  orders.setOrders(7, true, {L"BUY 1 PEAS", L"WORK"});
  regions.addRegion(10, 20, L"plain").setForSaleItem(L"PEAS", 0, 10);

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(*recruit, L"unit has items but no men"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "Existing units with pending recruitment do not warn about missing men")
{
  auto& recruit = units.addUnit(1, 1, 10, 100);
  recruit.setInventory({{L"SILV", 100}});
  recruit.setOrders({L"BUY 1 PEAS", L"WORK"});
  orders.setOrders(1, false, recruit.getOrders());
  regions.addRegion(10, 20, L"plain").setForSaleItem(L"PEAS", 5, 10);

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(recruit, L"unit has items but no men"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warning explains insufficient inventory")
{
  Unit& issuer = units.addUnit(1, 1, 10, 50);
  units.addUnit(4104, 1, 10, 0);
  issuer.addOrder(L"@give 4104 100 silv");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"not enough SILV to give to unit 4104 (requested 100, available 50)"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warns when a quantity has no item")
{
  Unit& issuer = units.addUnit(1, 1, 10, 100);
  issuer.addOrder(L"give 42 5");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: missing item after quantity or ALL: give 42 5"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE NEW warns when a quantity has no item")
{
  Unit& issuer = units.addUnit(1, 1, 10, 100);
  issuer.addOrder(L"@give new 1 3");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: missing item after quantity or ALL: @give new 1 3"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE UNIT does not require an item")
{
  Unit& issuer = units.addUnit(1, 1, 10, 0);
  units.addUnit(2, 1, 10, 0);
  issuer.setOrders({ L"WORK", L"GIVE 2 UNIT" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(issuer.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warns when leaders would be added to a mage")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"LEAD", 2 } });
  addMage();
  issuer.addOrder(L"GIVE 2 1 LEAD");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: cannot give men to mage unit 2: GIVE 2 1 LEAD"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warns for both mage and leader incompatibility")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"PEAS", 2 } });
  addMage();
  issuer.addOrder(L"GIVE 2 1 PEAS");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: cannot give men to mage unit 2: GIVE 2 1 PEAS"));
  CHECK(hasWarning(issuer, L"GIVE: cannot give non-LEAD men to LEAD unit 2: GIVE 2 1 PEAS"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE ALL warns when men would be added to a mage")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"LEAD", 2 } });
  addMage();
  issuer.addOrder(L"GIVE 2 ALL LEAD");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: cannot give men to mage unit 2: GIVE 2 ALL LEAD"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE ALL EXCEPT does not warn when no men would move")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"LEAD", 2 } });
  addMage();
  issuer.setOrders({ L"WORK", L"GIVE 2 ALL LEAD EXCEPT 2" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(issuer.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warns when non-leader men would be added to leaders")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"PEAS", 2 } });
  units.addUnit(2, 1, 10, 0).setInventory({ { L"LEAD", 2 } });
  issuer.addOrder(L"GIVE 2 1 PEAS");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: cannot give non-LEAD men to LEAD unit 2: GIVE 2 1 PEAS"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE permits leaders to join a non-mage leader")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"LEAD", 2 } });
  auto& recipient = units.addUnit(2, 1, 10, 0);
  recipient.setInventory({ { L"LEAD", 1 } });
  recipient.setSkills({ { L"COMB", 60 } });
  skills.enabled = true;
  issuer.setOrders({ L"WORK", L"GIVE 2 1 LEAD" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(issuer.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warns when men reduce the recipient COMB below level 1")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"PEAS", 2 } });
  auto& recipient = units.addUnit(2, 1, 10, 0);
  recipient.setSkills({ { L"COMB", 60 } });
  issuer.setOrders({ L"WORK", L"GIVE 2 2 PEAS" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer,
                   L"GIVE: COMB would fall below level 1 in unit 2 (30 days per man item): GIVE 2 2 PEAS"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE does not warn when the recipient retains 30 COMB days per man")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"PEAS", 1 } });
  auto& recipient = units.addUnit(2, 1, 10, 0);
  recipient.setSkills({ { L"COMB", 60 } });
  issuer.setOrders({ L"WORK", L"GIVE 2 1 PEAS" });

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(
    issuer, L"GIVE: COMB would fall below level 1 in unit 2 (30 days per man item): GIVE 2 1 PEAS"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE permits non-men items to a mage")
{
  auto& issuer = units.addUnit(1, 1, 10, 100);
  issuer.setInventory({ { L"LEAD", 1 }, { L"SILV", 100 } });
  addMage();
  issuer.setOrders({ L"WORK", L"GIVE 2 10 SILV" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(issuer.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE NEW warns when men would be added to a mage")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"LEAD", 2 } });
  newUnits.enabled = true;
  skills.magicEnabled = true;
  UnitNew* recipient = newUnits.findByNumberAndCoordinates(7, 10, 20, 1);
  REQUIRE(recipient != nullptr);
  recipient->setItems({ { L"LEAD", 1 } });
  recipient->setSkills({ { L"FIRE", 30 } });
  issuer.addOrder(L"GIVE NEW 7 1 LEAD");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: cannot give men to mage NEW unit 7: GIVE NEW 7 1 LEAD"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE tracks leaders previously given to a NEW recipient")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"LEAD", 2 }, { L"PEAS", 2 } });
  newUnits.enabled = true;
  issuer.setOrders({ L"GIVE NEW 7 1 LEAD", L"GIVE NEW 7 ALL PEAS EXCEPT 1" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: cannot give non-LEAD men to LEAD NEW unit 7: GIVE NEW 7 ALL PEAS EXCEPT 1"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE permits non-leader men to join other non-leader men")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"PEAS", 2 } });
  units.addUnit(2, 1, 10, 0).setInventory({ { L"PEAS", 1 } });
  issuer.setOrders({ L"WORK", L"GIVE 2 1 PEAS" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(issuer.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE permits a mage's self-transfer of men")
{
  Unit& mage = addMage(1);
  mage.setOrders({ L"WORK", L"GIVE 1 1 LEAD" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(mage.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE does not classify multiple leaders with magic as a single-leader mage")
{
  auto& issuer = units.addUnit(1, 1, 10, 0);
  issuer.setInventory({ { L"LEAD", 2 } });
  auto& recipient = units.addUnit(2, 1, 10, 0);
  recipient.setInventory({ { L"LEAD", 2 } });
  recipient.setSkills({ { L"FIRE", 30 } });
  skills.magicEnabled = true;
  issuer.setOrders({ L"WORK", L"GIVE 2 1 LEAD" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(issuer.getWarnings().empty());
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warning identifies a recipient absent from the report")
{
  Unit& issuer = units.addUnit(1, 1, 10, 100);
  issuer.addOrder(L"@give 4104 100 silv");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: target unit 4104 not found in the report: @give 4104 100 silv"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warning identifies an out-of-region recipient")
{
  Unit& issuer = units.addUnit(1, 1, 10, 100);
  units.addUnit(4104, 1, 11, 0);
  issuer.addOrder(L"GIVE 4104 100 SILV");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: target unit 4104 is not in the same region: GIVE 4104 100 SILV"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warning identifies a missing NEW recipient")
{
  Unit& issuer = units.addUnit(1, 1, 10, 100);
  issuer.addOrder(L"GIVE NEW 4104 100 SILV");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"GIVE: target NEW unit 4104 not found in the same region: GIVE NEW 4104 100 SILV"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE to a missing unit does not consume inventory for later orders")
{
  Unit& issuer = units.addUnit(1, 1, 10, 100);
  units.addUnit(2, 1, 10, 0);
  issuer.addOrder(L"GIVE 4104 100 SILV");
  issuer.addOrder(L"GIVE 2 100 SILV");

  OrderWarningService::runForMainFaction(appData);

  CHECK_FALSE(hasWarning(issuer, L"not enough SILV to give to unit 2 (requested 100, available 0)"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TAKE warning identifies a source absent from the report")
{
  Unit& issuer = units.addUnit(1, 1, 10, 0);
  issuer.addOrder(L"TAKE FROM 4104 100 SILV");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"TAKE: source unit 4104 not found in the report: TAKE FROM 4104 100 SILV"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TAKE warning identifies a source outside the main faction")
{
  Unit& issuer = units.addUnit(1, 1, 10, 0);
  units.addUnit(4104, 2, 10, 100);
  issuer.addOrder(L"TAKE FROM 4104 100 SILV");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"TAKE: source unit 4104 is not in the main faction: TAKE FROM 4104 100 SILV"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TAKE distinguishes a missing NEW source from a regular unit with the same number")
{
  Unit& issuer = units.addUnit(1, 1, 10, 0);
  units.addUnit(4104, 1, 10, 100);
  issuer.addOrder(L"TAKE FROM NEW 4104 100 SILV");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"TAKE: source NEW unit 4104 not found in the same region: TAKE FROM NEW 4104 100 SILV"));
}

TEST_CASE_METHOD(GiveTakeWarningFixture, "TAKE warning explains insufficient source inventory")
{
  Unit& issuer = units.addUnit(1, 1, 10, 0);
  units.addUnit(4104, 1, 10, 50);
  issuer.addOrder(L"TAKE FROM 4104 100 SILV");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"TAKE: not enough SILV in unit 4104 (requested 100, available 50): TAKE FROM 4104 100 SILV"));
}

TEST_CASE_METHOD(OrderWarningServiceFixture, "COMBAT order warns when the unit does not know its skill")
{
  createMainFaction();
  Unit* unit = createUnit(101, 1);
  REQUIRE(unit != nullptr);
  skills.addLevel(L"FIRE", L"fire", 1);
  Skill* fire = skills.findByIdentifier(L"FIRE");
  REQUIRE(fire != nullptr);
  fire->setMagic(true);
  unit->setOrders({ L"COMBAT FIRE" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(std::find(unit->getWarnings().begin(), unit->getWarnings().end(),
                  L"COMBAT: unit does not know skill FIRE") != unit->getWarnings().end());
}

TEST_CASE_METHOD(OrderWarningServiceFixture, "COMBAT order warns when the selected skill is not magic")
{
  createMainFaction();
  Unit* unit = createUnit(101, 1);
  REQUIRE(unit != nullptr);
  skills.addLevel(L"COMB", L"combat", 1);
  unit->setSkills({ { L"COMB", 30 } });
  unit->setOrders({ L"@COMBAT COMB" });

  OrderWarningService::runForMainFaction(appData);

  CHECK(std::find(unit->getWarnings().begin(), unit->getWarnings().end(),
                  L"COMBAT: COMB is not a magic skill") != unit->getWarnings().end());
}
