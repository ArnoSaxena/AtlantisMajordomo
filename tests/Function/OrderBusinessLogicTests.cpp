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

  std::vector<std::wstring> emptyFlags;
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
    units.add(unitNumber, L"Test Unit", factionNumber, structureId, x, y, z, emptyFlags, emptyItems, 100, 500, 1000, 0, 200, emptySkills, 1, 1, false);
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
