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
 * File: OrderBusinessLogicTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Function/OrderBusinessLogic.hpp"
#include "Data/AppData.hpp"
#include "Data/Faction.hpp"
#include "Data/FactionRepository.hpp"
#include "Data/Unit.hpp"
#include "Data/UnitRepository.hpp"
#include "Data/UnitNew.hpp"
#include "Data/UnitNewRepository.hpp"
#include "Data/Order.hpp"
#include "Data/OrderRepository.hpp"
#include "Data/Region.hpp"
#include "Data/RegionRepository.hpp"
#include "Data/Structure.hpp"
#include "Data/StructureRepository.hpp"
#include "Data/BattleRepository.hpp"
#include "Data/EventRepository.hpp"
#include "Data/ItemRepository.hpp"
#include "Data/ReportRepository.hpp"
#include "Data/SkillRepository.hpp"
#include "Data/StructInfoRepository.hpp"

#include <utility>
#include <memory>
#include <stdexcept>

namespace
{
class GiveAllItemsUnitMock : public Unit
{
public:
  GiveAllItemsUnitMock(int number, int x, int y, int z, std::map<std::wstring, int> items = {})
    : Unit(number, L"", 1, 0, x, y, z, {}, 0, 0, 0, 0, 0, {}, 1, 1),
      number_(number), x_(x), y_(y), z_(z), items_(std::move(items)) {}

  int getUnitNumber() const override { return number_; }
  int getXCoordinate() const override { return x_; }
  int getYCoordinate() const override { return y_; }
  int getZCoordinate() const override { return z_; }
  const std::map<std::wstring, int>& getItems() const override { return items_; }

private:
  int number_;
  int x_;
  int y_;
  int z_;
  std::map<std::wstring, int> items_;
};

class FactionTypeFactionMock : public Faction
{
public:
  FactionTypeFactionMock() : Faction(1, L"Main", true)
  {
    setFactionTypes({{L"Magic", 2}, {L"Martial", 3}});
    setCommandUnitNumber(42);
  }
};

class FactionTypeUnitRepositoryMock : public UnitRepository
{
public:
  GiveAllItemsUnitMock& addUnit(int number)
  {
    entries.push_back(std::make_unique<GiveAllItemsUnitMock>(number, 10, 20, 1));
    return *entries.back();
  }
  std::size_t size() const override { return entries.size(); }
  const Unit& at(std::size_t index) const override { return *entries.at(index); }
  Unit* findByNumber(int number) override
  {
    for (const auto& unit : entries)
      if (unit->getUnitNumber() == number)
        return unit.get();
    return nullptr;
  }
  const Unit* findByNumber(int number) const override
  {
    for (const auto& unit : entries)
      if (unit->getUnitNumber() == number)
        return unit.get();
    return nullptr;
  }
private:
  std::vector<std::unique_ptr<GiveAllItemsUnitMock>> entries;
};

struct FactionTypeOrderFixture
{
  FactionTypeFactionMock faction;
  FactionTypeUnitRepositoryMock units;
};

template<typename Repository>
class FactionTypeEmptyRepositoryMock : public Repository {};

class FactionTypeFactionRepositoryMock : public FactionRepository
{
public:
  explicit FactionTypeFactionRepositoryMock(Faction& faction) : faction_(faction) {}
  int getMainFactionNumber() const override { return faction_.getFactionNumber(); }
  std::size_t size() const override { return 1; }
  const Faction& at(std::size_t) const override { return faction_; }
  Faction* findByNumber(int number) override
  {
    return number == faction_.getFactionNumber() ? &faction_ : nullptr;
  }
  const Faction* findByNumber(int number) const override
  {
    return number == faction_.getFactionNumber() ? &faction_ : nullptr;
  }
private:
  Faction& faction_;
};

class FactionTypeOrderRepositoryMock : public OrderRepository
{
public:
  void addOrder(int number, bool, int, int, int, std::wstring, std::wstring line) override
  {
    saved[number].push_back(std::move(line));
  }
  std::map<int, std::vector<std::wstring>> saved;
};

struct FactionTypeOrderAppFixture : FactionTypeOrderFixture
{
  FactionTypeEmptyRepositoryMock<ReportRepository> reports;
  FactionTypeFactionRepositoryMock factions { faction };
  FactionTypeEmptyRepositoryMock<ItemRepository> items;
  FactionTypeEmptyRepositoryMock<SkillRepository> skills;
  FactionTypeEmptyRepositoryMock<RegionRepository> regions;
  FactionTypeEmptyRepositoryMock<UnitNewRepository> newUnits;
  FactionTypeEmptyRepositoryMock<BattleRepository> battles;
  FactionTypeEmptyRepositoryMock<EventRepository> events;
  FactionTypeEmptyRepositoryMock<StructureRepository> structures;
  FactionTypeEmptyRepositoryMock<StructInfoRepository> structureInfo;
  FactionTypeOrderRepositoryMock orders;
  AppData appData { AppData::Repositories {
    reports, factions, items, skills, regions, units, newUnits,
    battles, events, structures, structureInfo, orders
  } };
};
}

TEST_CASE_METHOD(FactionTypeOrderAppFixture, "Saving unit orders moves the newly edited FACTION order and synchronizes both units", "[FactionTypes]")
{
  auto& command = units.addUnit(42);
  auto& source = units.addUnit(43);
  command.setOrders({L"FACTION magic 2 martial 3", L"WORK"});
  source.setOrders({L"TAX", L"FACTION magic 4 martial 1"});

  OrderBusinessLogic::syncOrderRepositoryForSavedUnit(appData, 43, false);

  const std::vector<std::wstring> expectedCommand {L"FACTION magic 4 martial 1", L"WORK"};
  const std::vector<std::wstring> expectedSource {L"TAX"};
  CHECK(command.getOrders() == expectedCommand);
  CHECK(source.getOrders() == expectedSource);
  CHECK(orders.saved.at(42) == expectedCommand);
  CHECK(orders.saved.at(43) == expectedSource);
}

TEST_CASE("FACTION builds an order with all dynamic types and zero values", "[FactionTypes]")
{
  const auto order = OrderBusinessLogic::buildFactionTypeOrder({{L"Magic", 0}, {L"Martial", 5}});
  CHECK(order == L"FACTION magic 0 martial 5");
}

TEST_CASE("FACTION rejects negative point values", "[FactionTypes]")
{
  CHECK_THROWS_AS(OrderBusinessLogic::buildFactionTypeOrder({{L"Magic", -1}}), std::invalid_argument);
}

TEST_CASE("FACTION parses repeated mixed-case commands with comments", "[FactionTypes]")
{
  std::map<std::wstring, int> values;
  REQUIRE(OrderBusinessLogic::parseFactionTypeOrder(L"@faction martial 3 MAGIC 2 ; allocation", values));
  const std::map<std::wstring, int> expected {{L"MAGIC", 2}, {L"MARTIAL", 3}};
  CHECK(values == expected);
}

TEST_CASE("FACTION rejects duplicate types ignoring case", "[FactionTypes]")
{
  std::map<std::wstring, int> values;
  CHECK_FALSE(OrderBusinessLogic::parseFactionTypeOrder(L"FACTION magic 2 MAGIC 3", values));
}

TEST_CASE("FACTION rejects a missing point value", "[FactionTypes]")
{
  std::map<std::wstring, int> values;
  CHECK_FALSE(OrderBusinessLogic::parseFactionTypeOrder(L"FACTION magic", values));
}

TEST_CASE_METHOD(FactionTypeOrderFixture, "Faction type editor starts from report values", "[FactionTypes]")
{
  units.addUnit(42).setOrders({L"WORK"});
  const auto state = OrderBusinessLogic::getFactionTypeOrderState(units, faction);
  CHECK(state.values == faction.getFactionTypes());
  CHECK(state.order.empty());
}

TEST_CASE_METHOD(FactionTypeOrderFixture, "Faction type editor prefers the command unit allocation", "[FactionTypes]")
{
  units.addUnit(42).setOrders({L"FACTION martial 1 magic 4", L"WORK"});
  units.addUnit(43).setOrders({L"FACTION martial 2 magic 3"});
  const auto state = OrderBusinessLogic::getFactionTypeOrderState(units, faction);
  const std::map<std::wstring, int> expected {{L"Magic", 4}, {L"Martial", 1}};
  const std::map<std::wstring, int> reported {{L"Magic", 2}, {L"Martial", 3}};
  CHECK(state.error.empty());
  CHECK(state.values == expected);
  CHECK(faction.getFactionTypes() == reported);
}

TEST_CASE_METHOD(FactionTypeOrderFixture, "Saving faction types consolidates orders before FORM blocks", "[FactionTypes]")
{
  auto& command = units.addUnit(42);
  auto& other = units.addUnit(43);
  command.setOrders({L"FORM 7", L"WORK", L"END", L"@FACTION magic 3 martial 2", L"WORK"});
  other.setOrders({L"; FACTION magic 9", L"faction magic 1 martial 4", L"TAX", L"FACTION magic 4 martial 1"});

  const auto changed = OrderBusinessLogic::rewriteFactionTypeOrder(units, faction, L"FACTION magic 0 martial 5");

  const std::vector<std::wstring> expectedCommand {
    L"FACTION magic 0 martial 5", L"FORM 7", L"WORK", L"END", L"WORK"
  };
  const std::vector<std::wstring> expectedOther {L"; FACTION magic 9", L"TAX"};
  CHECK(changed.size() == 2);
  CHECK(command.getOrders() == expectedCommand);
  CHECK(other.getOrders() == expectedOther);
}

TEST_CASE_METHOD(FactionTypeOrderFixture, "Resetting faction types removes every pending allocation and restores report values", "[FactionTypes]")
{
  auto& command = units.addUnit(42);
  auto& other = units.addUnit(43);
  command.setOrders({L"FACTION magic 4 martial 1", L"WORK"});
  other.setOrders({L"FORM 7", L"@faction magic 0 martial 5", L"END", L"TAX"});

  OrderBusinessLogic::rewriteFactionTypeOrder(units, faction, L"");

  const auto state = OrderBusinessLogic::getFactionTypeOrderState(units, faction);
  const std::vector<std::wstring> expectedCommand {L"WORK"};
  const std::vector<std::wstring> expectedOther {L"FORM 7", L"END", L"TAX"};
  CHECK(state.values == faction.getFactionTypes());
  CHECK(state.order.empty());
  CHECK(command.getOrders() == expectedCommand);
  CHECK(other.getOrders() == expectedOther);
}

TEST_CASE_METHOD(FactionTypeOrderFixture, "Changing the faction command unit moves the existing allocation", "[FactionTypes]")
{
  auto& original = units.addUnit(42);
  auto& destination = units.addUnit(43);
  original.setOrders({L"FACTION magic 4 martial 1", L"WORK"});
  destination.setOrders({L"TAX"});
  faction.setCommandUnitNumber(43);

  const auto state = OrderBusinessLogic::getFactionTypeOrderState(units, faction);
  OrderBusinessLogic::rewriteFactionTypeOrder(units, faction, state.order);

  const std::vector<std::wstring> expectedOriginal {L"WORK"};
  const std::vector<std::wstring> expectedDestination {L"FACTION magic 4 martial 1", L"TAX"};
  CHECK(original.getOrders() == expectedOriginal);
  CHECK(destination.getOrders() == expectedDestination);
}

TEST_CASE_METHOD(FactionTypeOrderFixture, "Saving faction types twice does not duplicate the order", "[FactionTypes]")
{
  auto& command = units.addUnit(42);
  command.setOrders({L"WORK"});
  OrderBusinessLogic::rewriteFactionTypeOrder(units, faction, L"FACTION magic 4 martial 1");
  const auto changed = OrderBusinessLogic::rewriteFactionTypeOrder(units, faction, L"FACTION magic 4 martial 1");
  const std::vector<std::wstring> expected {L"FACTION magic 4 martial 1", L"WORK"};
  CHECK(changed.empty());
  CHECK(command.getOrders() == expected);
}

TEST_CASE_METHOD(FactionTypeOrderFixture, "An unavailable faction command unit leaves orders unchanged", "[FactionTypes]")
{
  auto& other = units.addUnit(43);
  const std::vector<std::wstring> original {L"FACTION magic 4 martial 1", L"WORK"};
  other.setOrders(original);
  CHECK_THROWS_AS(OrderBusinessLogic::rewriteFactionTypeOrder(units, faction, L"FACTION magic 3 martial 2"),
                  std::runtime_error);
  CHECK(other.getOrders() == original);
}

TEST_CASE_METHOD(FactionTypeOrderFixture, "Faction type editor reports malformed existing orders", "[FactionTypes]")
{
  units.addUnit(42).setOrders({L"FACTION magic -1 martial 6"});
  const auto state = OrderBusinessLogic::getFactionTypeOrderState(units, faction);
  CHECK_FALSE(state.error.empty());
  CHECK(state.values == faction.getFactionTypes());
}

TEST_CASE("Give all items creates one order per positive inventory count")
{
  GiveAllItemsUnitMock origin(1, 10, 20, 1,
                              {{L"HELF", 3}, {L"SILV", 20}, {L"STON", 6}, {L"WOOD", 0}});
  GiveAllItemsUnitMock target(42, 10, 20, 1);
  const auto result = OrderBusinessLogic::buildGiveAllItemsCommands(origin, &target, {L"WORK"});

  const std::vector<std::wstring> expected {
    L"GIVE 42 3 HELF", L"GIVE 42 20 SILV", L"GIVE 42 6 STON"
  };
  CHECK(result.error.empty());
  CHECK(result.orders == expected);
}

TEST_CASE("Give all items rejects a missing target")
{
  GiveAllItemsUnitMock origin(1, 10, 20, 1, {{L"SILV", 20}});
  const auto result = OrderBusinessLogic::buildGiveAllItemsCommands(origin, nullptr, {});

  CHECK(result.error == L"Receiving unit not found.");
  CHECK(result.orders.empty());
}

TEST_CASE("Give all items rejects a target in a different region")
{
  GiveAllItemsUnitMock origin(1, 10, 20, 1, {{L"SILV", 20}});
  GiveAllItemsUnitMock target(42, 11, 20, 1);
  const auto result = OrderBusinessLogic::buildGiveAllItemsCommands(origin, &target, {});

  CHECK(result.error == L"Receiving unit is not in the same region.");
  CHECK(result.orders.empty());
}

TEST_CASE("Give all items rejects a target on a different level")
{
  GiveAllItemsUnitMock origin(1, 10, 20, 1, {{L"SILV", 20}});
  GiveAllItemsUnitMock target(42, 10, 20, 2);
  const auto result = OrderBusinessLogic::buildGiveAllItemsCommands(origin, &target, {});

  CHECK(result.error == L"Receiving unit is not in the same region.");
  CHECK(result.orders.empty());
}

TEST_CASE("Give all items rejects an inventory without positive counts")
{
  GiveAllItemsUnitMock origin(1, 10, 20, 1, {{L"SILV", 0}});
  GiveAllItemsUnitMock target(42, 10, 20, 1);
  const auto result = OrderBusinessLogic::buildGiveAllItemsCommands(origin, &target, {});

  CHECK(result.error == L"The selected unit has no items to give.");
  CHECK(result.orders.empty());
}

TEST_CASE("Give all items rejects an unfinished FORM block")
{
  GiveAllItemsUnitMock origin(1, 10, 20, 1, {{L"SILV", 20}});
  GiveAllItemsUnitMock target(42, 10, 20, 1);
  const auto result = OrderBusinessLogic::buildGiveAllItemsCommands(origin, &target, {L"FORM 7", L"WORK"});

  CHECK(result.error == L"Complete the open FORM block before adding orders.");
  CHECK(result.orders.empty());
}

TEST_CASE("Give all items permits a completed FORM block")
{
  GiveAllItemsUnitMock origin(1, 10, 20, 1, {{L"SILV", 20}});
  GiveAllItemsUnitMock target(42, 10, 20, 1);
  const auto result = OrderBusinessLogic::buildGiveAllItemsCommands(origin, &target, {L"FORM 7", L"WORK", L"END"});

  const std::vector<std::wstring> expected {L"GIVE 42 20 SILV"};
  CHECK(result.error.empty());
  CHECK(result.orders == expected);
}

struct OrderBusinessLogicFixture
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

  UnitFlags emptyFlags;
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

  UnitNew* createUnitNew(int unitNumber, int x = 10, int y = 20, int z = 1)
  {
    newUnits.add(unitNumber, L"New Unit", 0, x, y, z, emptyFlags, emptyItems, 100, 500, 1000, 0, 200, emptySkills, 1, 1, 99);
    return newUnits.findByNumberAndCoordinates(unitNumber, x, y, z);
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

  void addOrder(int unitNumber, bool isNewUnit, int xCoordinate, int yCoordinate, int zCoordinate, const std::wstring& orderToken, const std::wstring& fullOrderText)
  {
    orders.addOrder(unitNumber, isNewUnit, xCoordinate, yCoordinate, zCoordinate, orderToken, fullOrderText);
    
    if (!isNewUnit)
    {
      Unit* unit = units.findByNumber(unitNumber);
      if (unit)
      {
        unit->addOrder(fullOrderText);
      }
    }
  }
};

// ============================================================================
// DeclaredAttitudeChange struct tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic DeclaredAttitudeChange default construction")
{
  OrderBusinessLogic::DeclaredAttitudeChange change;
  
  CHECK(change.targetFactionNumber == 0);
  CHECK(change.useDefault == false);
  CHECK(change.attitudeText.empty());
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic DeclaredAttitudeChange with values")
{
  OrderBusinessLogic::DeclaredAttitudeChange change;
  change.targetFactionNumber = 5;
  change.useDefault = true;
  change.attitudeText = L"Ally";
  
  CHECK(change.targetFactionNumber == 5);
  CHECK(change.useDefault == true);
  CHECK(change.attitudeText == L"Ally");
}

// ============================================================================
// CommandUnitResolution struct tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic CommandUnitResolution default construction")
{
  OrderBusinessLogic::CommandUnitResolution resolution;
  
  CHECK(resolution.commandUnitNumber == 0);
  CHECK(resolution.usedFallback == false);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic CommandUnitResolution with values")
{
  OrderBusinessLogic::CommandUnitResolution resolution;
  resolution.commandUnitNumber = 100;
  resolution.usedFallback = true;
  
  CHECK(resolution.commandUnitNumber == 100);
  CHECK(resolution.usedFallback == true);
}

// ============================================================================
// resolveFactionCommandUnit tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic resolveFactionCommandUnit with invalid faction number")
{
  OrderBusinessLogic::CommandUnitResolution resolution =
    OrderBusinessLogic::resolveFactionCommandUnit(appData, -1, 100);
  
  CHECK(resolution.commandUnitNumber == 0);
  CHECK(resolution.usedFallback == false);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic resolveFactionCommandUnit with zero faction number")
{
  OrderBusinessLogic::CommandUnitResolution resolution =
    OrderBusinessLogic::resolveFactionCommandUnit(appData, 0, 100);
  
  CHECK(resolution.commandUnitNumber == 0);
  CHECK(resolution.usedFallback == false);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic resolveFactionCommandUnit with valid command unit from same faction")
{
  Faction* faction = createMainFaction();
  Unit* commandUnit = createUnit(100, 1);
  
  OrderBusinessLogic::CommandUnitResolution resolution =
    OrderBusinessLogic::resolveFactionCommandUnit(appData, 1, 100);
  
  CHECK(resolution.commandUnitNumber == 100);
  CHECK(resolution.usedFallback == false);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic resolveFactionCommandUnit with unit from different faction")
{
  Faction* faction1 = createMainFaction();
  Faction* faction2 = createSecondaryFaction(2);
  Unit* unit100 = createUnit(100, 2);
  Unit* unit200 = createUnit(200, 1);
  
  OrderBusinessLogic::CommandUnitResolution resolution =
    OrderBusinessLogic::resolveFactionCommandUnit(appData, 1, 100);
  
  CHECK(resolution.commandUnitNumber == 200);
  CHECK(resolution.usedFallback == true);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic resolveFactionCommandUnit with zero requested unit")
{
  Faction* faction = createMainFaction();
  Unit* unit200 = createUnit(200, 1);
  
  OrderBusinessLogic::CommandUnitResolution resolution =
    OrderBusinessLogic::resolveFactionCommandUnit(appData, 1, 0);
  
  CHECK(resolution.commandUnitNumber == 200);
  CHECK(resolution.usedFallback == false);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic resolveFactionCommandUnit with nonexistent unit")
{
  Faction* faction = createMainFaction();
  Unit* unit200 = createUnit(200, 1);
  
  OrderBusinessLogic::CommandUnitResolution resolution =
    OrderBusinessLogic::resolveFactionCommandUnit(appData, 1, 999);
  
  CHECK(resolution.commandUnitNumber == 200);
  CHECK(resolution.usedFallback == true);
}

// ============================================================================
// updateDeclareDefaultOrder tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic updateDeclareDefaultOrder no main faction")
{
  bool changed = OrderBusinessLogic::updateDeclareDefaultOrder(appData, 100, L"Ally", true);
  
  CHECK(changed == false);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic updateDeclareDefaultOrder with valid command unit")
{
  Faction* mainFaction = createMainFaction();
  mainFaction->setDefaultAttitude(Faction::Attitude::Neutral);
  Unit* commandUnit = createUnit(100, 1);
  
  bool changed = OrderBusinessLogic::updateDeclareDefaultOrder(appData, 100, L"Ally", true);
  
  CHECK(changed == true);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic updateDeclareDefaultOrder removes order when not needed")
{
  Faction* mainFaction = createMainFaction();
  mainFaction->setDefaultAttitude(Faction::Attitude::Ally);
  Unit* commandUnit = createUnit(100, 1);
  addOrder(100, false, 10, 20, 1, L"DECLARE", L"DECLARE DEFAULT Ally");
  
  bool changed = OrderBusinessLogic::updateDeclareDefaultOrder(appData, 100, L"Ally", false);
  
  CHECK(changed == true);
}

// ============================================================================
// applyDeclaredAttitudeChanges tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic applyDeclaredAttitudeChanges empty changes")
{
  Faction* faction = createMainFaction();
  std::vector<OrderBusinessLogic::DeclaredAttitudeChange> changes;
  
  bool changed = OrderBusinessLogic::applyDeclaredAttitudeChanges(appData, 1, changes);
  
  CHECK(changed == false);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic applyDeclaredAttitudeChanges with single change")
{
  Faction* faction = createMainFaction();
  Faction* targetFaction = createSecondaryFaction(2);
  
  std::vector<OrderBusinessLogic::DeclaredAttitudeChange> changes;
  OrderBusinessLogic::DeclaredAttitudeChange change;
  change.targetFactionNumber = 2;
  change.useDefault = false;
  change.attitudeText = L"Ally";
  changes.push_back(change);
  
  bool changed = OrderBusinessLogic::applyDeclaredAttitudeChanges(appData, 1, changes);
  
  CHECK(changed == true);
}

// ============================================================================
// rewriteFactionDeclareOrders tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic rewriteFactionDeclareOrders no faction")
{
  std::map<int, std::wstring> declaredAttitudes;
  
  bool changed = OrderBusinessLogic::rewriteFactionDeclareOrders(appData, 999, 100, L"Neutral", declaredAttitudes);
  
  CHECK(changed == false);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic rewriteFactionDeclareOrders no declare orders")
{
  Faction* faction = createMainFaction();
  Unit* unit = createUnit(100, 1);
  std::map<int, std::wstring> declaredAttitudes;
  
  bool changed = OrderBusinessLogic::rewriteFactionDeclareOrders(appData, 1, 100, L"Neutral", declaredAttitudes);
  
  CHECK(changed == false);
}

// ============================================================================
// syncOrderRepositoryForSavedUnit tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic syncOrderRepositoryForSavedUnit unit not found")
{
  OrderBusinessLogic::syncOrderRepositoryForSavedUnit(appData, 999, true);
  
  auto ordersPtr = orders.getOrdersForUnit(999, false);
  bool isNullptrOrEmpty = (ordersPtr == nullptr) || (ordersPtr != nullptr && ordersPtr->empty());
  CHECK(isNullptrOrEmpty);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic syncOrderRepositoryForSavedUnit unit with no orders")
{
  Unit* unit = createUnit(100, 1);
  
  OrderBusinessLogic::syncOrderRepositoryForSavedUnit(appData, 100, true);
  
  auto ordersPtr = orders.getOrdersForUnit(100, false);
  bool isNullptrOrEmpty = (ordersPtr == nullptr) || (ordersPtr != nullptr && ordersPtr->empty());
  CHECK(isNullptrOrEmpty);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic syncOrderRepositoryForSavedUnit unit with simple orders")
{
  Unit* unit = createUnit(100, 1);
  unit->addOrder(L"MOVE 10 20");
  unit->addOrder(L"STUDY Weaponry");
  
  OrderBusinessLogic::syncOrderRepositoryForSavedUnit(appData, 100, true);
  
  auto ordersPtr = orders.getOrdersForUnit(100, false);
  CHECK(ordersPtr != nullptr);
}

// ============================================================================
// rebuildUnitNewRepositoryFromOrders tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic rebuildUnitNewRepositoryFromOrders no units")
{
  OrderBusinessLogic::rebuildUnitNewRepositoryFromOrders(units, newUnits, 1, 1);
  
  CHECK(newUnits.size() == 0);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic rebuildUnitNewRepositoryFromOrders unit without FORM orders")
{
  Unit* unit = createUnit(100, 1);
  unit->addOrder(L"MOVE 10 20");
  unit->addOrder(L"STUDY Weaponry");
  
  OrderBusinessLogic::rebuildUnitNewRepositoryFromOrders(units, newUnits, 1, 1);
  
  CHECK(newUnits.size() == 0);
}

// ============================================================================
// computeNextNewUnitNumber tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic computeNextNewUnitNumber no units at coordinates")
{
  int nextNumber = OrderBusinessLogic::computeNextNewUnitNumber(&appData, 10, 20, 1);
  
  CHECK(nextNumber > 0);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic computeNextNewUnitNumber with existing new units at same coordinates")
{
  UnitNew* newUnit1 = createUnitNew(1, 10, 20, 1);
  UnitNew* newUnit2 = createUnitNew(2, 10, 20, 1);
  
  int nextNumber = OrderBusinessLogic::computeNextNewUnitNumber(&appData, 10, 20, 1);
  
  CHECK(nextNumber == 3);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic computeNextNewUnitNumber different coordinates")
{
  UnitNew* newUnit = createUnitNew(1000, 10, 20, 1);
  
  int nextNumber = OrderBusinessLogic::computeNextNewUnitNumber(&appData, 15, 25, 2);
  
  CHECK(nextNumber > 0);
}

// ============================================================================
// buildGiveCommand tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic buildGiveCommand origin unit not found")
{
  std::wstring command = OrderBusinessLogic::buildGiveCommand(appData, 999, 100, false, L"Silver");
  
  CHECK(command.empty());
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic buildGiveCommand invalid target unit")
{
  Unit* origin = createUnit(100, 1);
  
  std::wstring command = OrderBusinessLogic::buildGiveCommand(appData, 100, 0, false, L"Silver");
  
  CHECK(command.empty());
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "OrderBusinessLogic buildGiveCommand empty item token")
{
  Unit* origin = createUnit(100, 1);
  Unit* target = createUnit(101, 1);
  
  std::wstring command = OrderBusinessLogic::buildGiveCommand(appData, 100, 101, false, L"");
  
  CHECK(command.empty());
}

// ============================================================================
// FactionAttitudeUtils tests
// ============================================================================

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils attitudeToText Neutral")
{
  const wchar_t* text = FactionAttitudeUtils::attitudeToText(Faction::Attitude::Neutral);
  
  CHECK(text != nullptr);
  CHECK(std::wstring(text) == L"Neutral");
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils attitudeToText Ally")
{
  const wchar_t* text = FactionAttitudeUtils::attitudeToText(Faction::Attitude::Ally);
  
  CHECK(text != nullptr);
  CHECK(std::wstring(text) == L"Ally");
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils attitudeToText Hostile")
{
  const wchar_t* text = FactionAttitudeUtils::attitudeToText(Faction::Attitude::Hostile);
  
  CHECK(text != nullptr);
  CHECK(std::wstring(text) == L"Hostile");
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils textToAttitude Neutral")
{
  Faction::Attitude attitude = FactionAttitudeUtils::textToAttitude(L"Neutral");
  
  CHECK(attitude == Faction::Attitude::Neutral);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils textToAttitude Ally")
{
  Faction::Attitude attitude = FactionAttitudeUtils::textToAttitude(L"Ally");
  
  CHECK(attitude == Faction::Attitude::Ally);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils textToAttitude Hostile")
{
  Faction::Attitude attitude = FactionAttitudeUtils::textToAttitude(L"Hostile");
  
  CHECK(attitude == Faction::Attitude::Hostile);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils textToAttitude invalid text defaults to Neutral")
{
  Faction::Attitude attitude = FactionAttitudeUtils::textToAttitude(L"Invalid");
  
  CHECK(attitude == Faction::Attitude::Neutral);
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils normalizeAttitudeText uppercase")
{
  std::wstring normalized = FactionAttitudeUtils::normalizeAttitudeText(L"NEUTRAL");
  
  CHECK(normalized == L"Neutral");
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils normalizeAttitudeText lowercase")
{
  std::wstring normalized = FactionAttitudeUtils::normalizeAttitudeText(L"ally");
  
  CHECK(normalized == L"Ally");
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils normalizeAttitudeText mixed case")
{
  std::wstring normalized = FactionAttitudeUtils::normalizeAttitudeText(L"HoStIlE");
  
  CHECK(normalized == L"Hostile");
}

TEST_CASE_METHOD(OrderBusinessLogicFixture, "FactionAttitudeUtils normalizeAttitudeText with whitespace")
{
  std::wstring normalized = FactionAttitudeUtils::normalizeAttitudeText(L"  Friendly  ");
  
  CHECK(normalized == L"Friendly");
}
