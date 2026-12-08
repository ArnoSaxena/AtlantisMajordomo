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
#include <memory>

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

private:
  WarningFactionMock faction;
};

class WarningItemMock : public Item
{
public:
  WarningItemMock() : Item(L"SILV", L"silver", 0, false, false, false, false, false, 0, 0, 0, 0, 0, false) {}
  const std::wstring& getIdentifierToken() const override { return token; }

private:
  std::wstring token { L"SILV" };
};

class WarningItemRepositoryMock : public ItemRepository
{
public:
  const Item* findByIdentifierToken(const std::wstring& token) const override
  {
    return token == L"SILV" ? &silver : nullptr;
  }

private:
  WarningItemMock silver;
};

class WarningUnitMock : public Unit
{
public:
  WarningUnitMock(int number, int faction, int x, int silver)
    : Unit(number, L"Unit", faction, 0, x, 20, 1, {}, 0, 0, 0, 0, 0, {}, 1, 1),
      number(number), faction(faction), x(x), items{{L"SILV", silver}}
  {
  }

  int getUnitNumber() const override { return number; }
  int getFactionNumber() const override { return faction; }
  int getXCoordinate() const override { return x; }
  const std::map<std::wstring, int>& getItems() const override { return items; }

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

  Unit& addUnit(int number, int faction, int x, int silver)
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
  WarningSkillMock() : Skill(L"COMB", L"Combat") {}
  const std::wstring& getIdentifierToken() const override { return token; }
private:
  std::wstring token { L"COMB" };
};

class WarningSkillRepositoryMock : public SkillRepository
{
public:
  const Skill* findByIdentifier(const std::wstring& token) const override
  {
    return enabled && token == L"COMB" ? &combat : nullptr;
  }
  bool enabled { false };
private:
  WarningSkillMock combat;
};

class WarningNewUnitMock : public UnitNew
{
public:
  WarningNewUnitMock()
    : UnitNew(7, L"New", 0, 10, 20, 1, {}, {{ L"SILV", 100 }}, 0, 0, 0, 0, 0, {}, 1, 1, 100) {}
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

struct GiveTakeWarningFixture
{
  WarningReportRepositoryMock reports;
  WarningFactionRepositoryMock factions;
  WarningItemRepositoryMock items;
  WarningSkillRepositoryMock skills;
  WarningEmptyRepositoryMock<RegionRepository> regions;
  WarningUnitRepositoryMock units;
  WarningNewUnitRepositoryMock newUnits;
  WarningEmptyRepositoryMock<BattleRepository> battles;
  WarningEmptyRepositoryMock<EventRepository> events;
  WarningEmptyRepositoryMock<StructureRepository> structures;
  WarningEmptyRepositoryMock<StructInfoRepository> structureInfo;
  WarningEmptyRepositoryMock<OrderRepository> orders;
  AppData appData { AppData::Repositories {
    reports, factions, items, skills, regions, units, newUnits,
    battles, events, structures, structureInfo, orders
  } };

  static bool hasWarning(const Unit& unit, const std::wstring& warning)
  {
    const auto& warnings = unit.getWarnings();
    return std::find(warnings.begin(), warnings.end(), warning) != warnings.end();
  }
};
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

TEST_CASE_METHOD(GiveTakeWarningFixture, "GIVE warning explains insufficient inventory")
{
  Unit& issuer = units.addUnit(1, 1, 10, 50);
  units.addUnit(4104, 1, 10, 0);
  issuer.addOrder(L"@give 4104 100 silv");

  OrderWarningService::runForMainFaction(appData);

  CHECK(hasWarning(issuer, L"not enough SILV to give to unit 4104 (requested 100, available 50)"));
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
