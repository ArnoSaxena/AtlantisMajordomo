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
 * File: MapUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include <map>
#include <vector>
#include <memory>
#include "Data/AppData.hpp"
#include "Data/Faction.hpp"
#include "Data/StructInfo.hpp"
#include "Data/StructInfoRepository.hpp"
#include "Function/MapUtils.hpp"
#include "Data/Structure.hpp"
#include "Data/Unit.hpp"
#include "Data/UnitRepository.hpp"

namespace
{
struct MarkerFactionMock : Faction
{
  explicit MarkerFactionMock(int numberValue = 12)
    : Faction(numberValue, L"Main", true), number(numberValue) {}

  int getFactionNumber() const override { return number; }
  Attitude getDefaultAttitude() const override { return defaultAttitude; }
  const std::map<int, Attitude>& getDeclaredAttitudes() const override { return attitudes; }

  int number;
  Attitude defaultAttitude { Attitude::Neutral };
  std::map<int, Attitude> attitudes;
};

struct AttitudeMarkerUnitMock : Unit
{
  explicit AttitudeMarkerUnitMock(int factionValue)
    : Unit(0, L"", 0, 0, 0, 0, 0, {}, 0, 0, 0, 0, 0, {}, 0, 0),
      faction(factionValue) {}

  int getFactionNumber() const override { return faction; }
  int getXCoordinate() const override { return x; }
  int getYCoordinate() const override { return 20; }
  int getZCoordinate() const override { return 1; }

  int faction;
  int x { 10 };
};

struct AttitudeMarkerUnitRepositoryMock : UnitRepository
{
  std::size_t size() const override { return units.size(); }
  const Unit& at(std::size_t index) const override { return units.at(index); }

  std::vector<AttitudeMarkerUnitMock> units;
};

struct MarkerAttitudeFixture
{
  MapUtils::RegionUnitMarkerType marker() const
  {
    return MapUtils::resolveRegionUnitMarkerType(units, 10, 20, 1, &mainFaction, 2);
  }

  MarkerFactionMock mainFaction;
  AttitudeMarkerUnitRepositoryMock units;
};

struct MarkerUnitRepositoryMock : UnitRepository
{
  std::size_t size() const override { return units.size(); }
  const Unit& at(std::size_t index) const override { return units.at(index); }

  std::vector<Unit> units;
};

struct MarkerStructInfoRepositoryMock : StructInfoRepository
{
  const StructInfo* findByType(const std::wstring& structureType) const override
  {
    for (const StructInfo& info : entries)
    {
      if (info.getStructureType() == structureType)
      {
        return &info;
      }
    }
    return nullptr;
  }

  std::vector<StructInfo> entries;
};

template<typename Repository>
struct PathUnusedRepositoryMock : Repository {};

struct PathRegionMock : Region
{
  PathRegionMock(int x, int y, std::wstring terrain)
    : Region(x, y, 1, terrain, L"", false, L"", L"", L"", 0),
      terrain(std::move(terrain)) {}
  const std::wstring& getRegionType() const override { return terrain; }
  std::wstring terrain;
};

struct PathRegionRepositoryMock : RegionRepository
{
  void addRegion(int x, int y, std::wstring terrain)
  {
    regions.push_back(std::make_unique<PathRegionMock>(x, y, std::move(terrain)));
  }
  const Region* findByCoordinates(int x, int y, int z) const override
  {
    for (const auto& region : regions)
      if (region->getXCoordinate() == x && region->getYCoordinate() == y && z == 1)
        return region.get();
    return nullptr;
  }
  std::vector<std::unique_ptr<PathRegionMock>> regions;
};

struct PathRoadMock : Structure
{
  PathRoadMock(int x, int y, std::wstring type)
    : Structure(1, x, y, 1, type, L"", false, 0, 0), type(std::move(type)) {}
  const std::wstring& getStructureType() const override { return type; }
  std::wstring type;
};

struct PathStructureRepositoryMock : StructureRepository
{
  void addRoad(int x, int y, std::wstring type) { roads.emplace_back(x, y, std::move(type)); }
  std::size_t size() const override { return roads.size(); }
  const Structure& at(std::size_t index) const override { return roads.at(index); }
  std::vector<PathRoadMock> roads;
};

struct PathBudgetFixture
{
  PathUnusedRepositoryMock<ReportRepository> reports;
  PathUnusedRepositoryMock<FactionRepository> factions;
  PathUnusedRepositoryMock<ItemRepository> items;
  PathUnusedRepositoryMock<SkillRepository> skills;
  PathRegionRepositoryMock regions;
  PathUnusedRepositoryMock<UnitRepository> units;
  PathUnusedRepositoryMock<UnitNewRepository> newUnits;
  PathUnusedRepositoryMock<BattleRepository> battles;
  PathUnusedRepositoryMock<EventRepository> events;
  PathStructureRepositoryMock structures;
  PathUnusedRepositoryMock<StructInfoRepository> structureInfo;
  PathUnusedRepositoryMock<OrderRepository> orders;
  AppData appData { AppData::Repositories {
    reports, factions, items, skills, regions, units, newUnits,
    battles, events, structures, structureInfo, orders
  } };
  MapUtils::UnitMovePath path { { {0, 6}, {0, 4}, {0, 2}, {0, 0} }, false };

  std::vector<MapUtils::MoveStepState> evaluate(int points, bool canSwim = true,
                                              bool overloaded = false, bool flyingShip = false) const
  {
    return MapUtils::evaluateMovePath(path, 1, points, canSwim, appData, std::nullopt, overloaded, flyingShip);
  }
};
}

TEST_CASE_METHOD(PathBudgetFixture, "Movement arrows spend destination costs and allow an exact budget", "[MapUtils][MovementBudget]")
{
  regions.addRegion(0, 6, L"plain");
  regions.addRegion(0, 4, L"forest");
  regions.addRegion(0, 2, L"plain");
  regions.addRegion(0, 0, L"plain");

  const auto states = evaluate(3);
  const std::vector expected { MapUtils::MoveStepState::Reachable, MapUtils::MoveStepState::Reachable,
                               MapUtils::MoveStepState::Unreachable };
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "An unaffordable step makes later cheap steps unreachable", "[MapUtils][MovementBudget]")
{
  regions.addRegion(0, 4, L"forest");
  regions.addRegion(0, 2, L"plain");
  regions.addRegion(0, 0, L"plain");

  const auto states = evaluate(1);
  const std::vector expected(3, MapUtils::MoveStepState::Unreachable);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "Connecting roads extend the affordable movement path", "[MapUtils][MovementBudget]")
{
  appData.appConfig().setRegionMovementCost(L"forest", 3);
  regions.addRegion(0, 6, L"plain");
  regions.addRegion(0, 4, L"forest");
  regions.addRegion(0, 2, L"forest");
  structures.addRoad(0, 6, L"Road N");
  structures.addRoad(0, 4, L"Road S");

  const auto states = evaluate(2);
  const std::vector expected { MapUtils::MoveStepState::Reachable, MapUtils::MoveStepState::Unreachable,
                               MapUtils::MoveStepState::Unreachable };
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "Unknown terrain cost makes the remaining movement path unknown", "[MapUtils][MovementBudget]")
{
  regions.addRegion(0, 4, L"plain");
  regions.addRegion(0, 2, L"crystal");
  regions.addRegion(0, 0, L"plain");

  const auto states = evaluate(10);
  const std::vector expected { MapUtils::MoveStepState::Reachable, MapUtils::MoveStepState::Unknown,
                               MapUtils::MoveStepState::Unknown };
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A missing region makes the remaining movement path unknown", "[MapUtils][MovementBudget]")
{
  regions.addRegion(0, 2, L"plain");
  regions.addRegion(0, 0, L"plain");

  const auto states = evaluate(10);
  const std::vector expected(3, MapUtils::MoveStepState::Unknown);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "Overloading overrides unknown movement information", "[MapUtils][MovementBudget]")
{
  const auto states = evaluate(10, true, true);
  const std::vector expected(3, MapUtils::MoveStepState::Unreachable);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "Sailing spends one point per step regardless of terrain cost settings", "[MapUtils][MovementBudget]")
{
  path.isSail = true;
  appData.appConfig().setRegionMovementCost(L"ocean", -1);
  regions.addRegion(0, 6, L"ocean");
  regions.addRegion(0, 4, L"ocean");
  regions.addRegion(0, 2, L"ocean");
  regions.addRegion(0, 0, L"ocean");

  const auto states = evaluate(2, false);
  const std::vector expected { MapUtils::MoveStepState::Reachable, MapUtils::MoveStepState::Reachable,
                               MapUtils::MoveStepState::Unreachable };
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A non-flying ship cannot sail between land regions", "[MapUtils][SailRoute]")
{
  path = { { {0, 6}, {0, 4} }, true };
  regions.addRegion(0, 6, L"plain");
  regions.addRegion(0, 4, L"forest");
  const auto states = evaluate(10);
  const std::vector expected(1, MapUtils::MoveStepState::Unreachable);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A ship starting on land can leave through any water border", "[MapUtils][SailRoute]")
{
  path = { { {0, 6}, {1, 5} }, true };
  regions.addRegion(0, 6, L"plain");
  regions.addRegion(1, 5, L"lake");
  const auto states = evaluate(1);
  const std::vector expected(1, MapUtils::MoveStepState::Reachable);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A ship can end its sailing order on land", "[MapUtils][SailRoute]")
{
  path = { { {0, 6}, {0, 4} }, true };
  regions.addRegion(0, 6, L"ocean");
  regions.addRegion(0, 4, L"plain");
  const auto states = evaluate(1);
  const std::vector expected(1, MapUtils::MoveStepState::Reachable);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A ship can leave land through the border it just entered", "[MapUtils][SailRoute]")
{
  path = { { {0, 6}, {0, 4}, {0, 6} }, true };
  regions.addRegion(0, 6, L"ocean");
  regions.addRegion(0, 4, L"plain");
  const auto states = evaluate(2);
  const std::vector expected(2, MapUtils::MoveStepState::Reachable);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A ship cannot cross land between different water borders", "[MapUtils][SailRoute]")
{
  path = { { {0, 6}, {0, 4}, {1, 3}, {1, 1} }, true };
  regions.addRegion(0, 6, L"ocean");
  regions.addRegion(0, 4, L"plain");
  regions.addRegion(1, 3, L"lake");
  regions.addRegion(1, 1, L"ocean");
  const auto states = evaluate(10);
  const std::vector expected { MapUtils::MoveStepState::Reachable, MapUtils::MoveStepState::Unreachable,
                               MapUtils::MoveStepState::Unreachable };
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A flying ship can sail directly between land regions", "[MapUtils][SailRoute]")
{
  path = { { {0, 6}, {0, 4} }, true };
  regions.addRegion(0, 6, L"plain");
  regions.addRegion(0, 4, L"forest");
  const auto states = evaluate(1, false, false, true);
  const std::vector expected(1, MapUtils::MoveStepState::Reachable);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A flying ship can cross a coastal land region", "[MapUtils][SailRoute]")
{
  path = { { {0, 6}, {0, 4}, {1, 3} }, true };
  regions.addRegion(0, 6, L"ocean");
  regions.addRegion(0, 4, L"plain");
  regions.addRegion(1, 3, L"lake");
  const auto states = evaluate(2, false, false, true);
  const std::vector expected(2, MapUtils::MoveStepState::Reachable);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "Unknown sailing regions make the remaining route gray", "[MapUtils][SailRoute]")
{
  path.isSail = true;
  regions.addRegion(0, 6, L"ocean");
  regions.addRegion(0, 4, L"ocean");
  regions.addRegion(0, 0, L"ocean");
  const auto states = evaluate(10);
  const std::vector expected { MapUtils::MoveStepState::Reachable, MapUtils::MoveStepState::Unknown,
                               MapUtils::MoveStepState::Unknown };
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "Flying ships must still afford each sailing step", "[MapUtils][SailRoute]")
{
  path = { { {0, 6}, {0, 4}, {0, 2} }, true };
  regions.addRegion(0, 6, L"plain");
  regions.addRegion(0, 4, L"forest");
  regions.addRegion(0, 2, L"mountain");
  const auto states = evaluate(1, false, false, true);
  const std::vector expected { MapUtils::MoveStepState::Reachable, MapUtils::MoveStepState::Unreachable };
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "Sailing must reverse its entry border even when wrapping leads to the same water region", "[MapUtils][SailRoute]")
{
  path = { { {1, 3}, {2, 2}, {3, 3} }, true };
  regions.addRegion(1, 3, L"ocean");
  regions.addRegion(0, 2, L"plain");
  const auto states = MapUtils::evaluateMovePath(
    path, 1, 2, false, appData, MapUtils::HorizontalWrap {0, 1});
  const std::vector expected { MapUtils::MoveStepState::Reachable, MapUtils::MoveStepState::Unreachable };
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A non-swimmer cannot enter ocean after a reachable land step", "[MapUtils][MovementBudget]")
{
  regions.addRegion(0, 4, L"plain");
  regions.addRegion(0, 2, L"ocean");
  regions.addRegion(0, 0, L"plain");

  const auto states = evaluate(10, false);
  const std::vector expected { MapUtils::MoveStepState::Reachable, MapUtils::MoveStepState::Unreachable,
                               MapUtils::MoveStepState::Unreachable };
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A non-swimmer cannot enter a lake", "[MapUtils][MovementBudget]")
{
  regions.addRegion(0, 4, L"lake");

  const auto states = evaluate(10, false);
  const std::vector expected(3, MapUtils::MoveStepState::Unreachable);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "A swimmer can use land movement to enter water", "[MapUtils][MovementBudget]")
{
  regions.addRegion(0, 4, L"lake");
  regions.addRegion(0, 2, L"plain");
  regions.addRegion(0, 0, L"plain");

  const auto states = evaluate(3);
  const std::vector expected(3, MapUtils::MoveStepState::Reachable);
  CHECK(states == expected);
}

TEST_CASE_METHOD(PathBudgetFixture, "Movement cost lookup and roads work across horizontal wrapping", "[MapUtils][MovementBudget]")
{
  path.coordinates = { {5, 5}, {6, 4}, {7, 3} };
  appData.appConfig().setRegionMovementCost(L"forest", 3);
  regions.addRegion(5, 5, L"plain");
  regions.addRegion(0, 4, L"forest");
  regions.addRegion(1, 3, L"plain");
  structures.addRoad(5, 5, L"Road NE");
  structures.addRoad(0, 4, L"Road SW");

  const auto states = MapUtils::evaluateMovePath(
    path, 1, 2, true, appData, MapUtils::HorizontalWrap {0, 5});
  const std::vector expected { MapUtils::MoveStepState::Reachable, MapUtils::MoveStepState::Unreachable };
  CHECK(states == expected);
}

TEST_CASE("Movement visuals include arrows into unreported hexes", "[MapUtils][MovementBudget]")
{
  const std::vector<std::pair<int, int>> path { {0, 2}, {0, 0} };
  const auto visuals = MapUtils::buildMovePathVisualCoordinates(path, 0, 0, 3, 3, std::nullopt);
  const auto segments = MapUtils::findMovePathVisualSegments(visuals, path.front(), path.back(), std::nullopt);

  REQUIRE(segments.size() == 1);
  const auto& endpoint = visuals.at(segments.front().second);
  CHECK(endpoint.regionX == 0);
  CHECK(endpoint.regionY == 0);
}

TEST_CASE("Movement visuals mirror unreported destinations across the map boundary", "[MapUtils][MovementBudget]")
{
  const std::vector<std::pair<int, int>> path { {5, 5}, {6, 4} };
  const MapUtils::HorizontalWrap wrap {0, 5};
  const auto visuals = MapUtils::buildMovePathVisualCoordinates(path, 0, 5, 3, 3, wrap);
  const auto segments = MapUtils::findMovePathVisualSegments(visuals, path.front(), path.back(), wrap);

  CHECK(segments.size() == 2);
}

// Test formatCoordinates function
TEST_CASE("MapUtils formatCoordinates default z omitted with no spaces")
{
  std::wstring result = MapUtils::formatCoordinates(10, 20, 1, true, false);
  CHECK(result == L"(10,20)");
}

TEST_CASE("MapUtils formatCoordinates default z omitted with spaces")
{
  std::wstring result = MapUtils::formatCoordinates(10, 20, 1, true, true);
  CHECK(result == L"(10, 20)");
}

TEST_CASE("MapUtils formatCoordinates non-default z included")
{
  std::wstring result = MapUtils::formatCoordinates(10, 20, 2, true, false);
  CHECK(result == L"(10,20,2)");
}

TEST_CASE("MapUtils formatCoordinates always includes z when omitDefaultZ false")
{
  std::wstring result = MapUtils::formatCoordinates(10, 20, 1, false, false);
  CHECK(result == L"(10,20,1)");
}

// Test tryParseCoordinates function
TEST_CASE("MapUtils tryParseCoordinates valid format without z")
{
  int x = 0, y = 0, z = 0;
  bool result = MapUtils::tryParseCoordinates(L"(10,20)", x, y, z);
  CHECK(result);
  CHECK(x == 10);
  CHECK(y == 20);
  CHECK(z == 1);
}

TEST_CASE("MapUtils tryParseCoordinates valid format with z")
{
  int x = 0, y = 0, z = 0;
  bool result = MapUtils::tryParseCoordinates(L"(10,20,2)", x, y, z);
  CHECK(result);
  CHECK(x == 10);
  CHECK(y == 20);
  CHECK(z == 2);
}

TEST_CASE("MapUtils tryParseCoordinates with spaces")
{
  int x = 0, y = 0, z = 0;
  bool result = MapUtils::tryParseCoordinates(L"(10, 20, 2)", x, y, z);
  CHECK(result);
  CHECK(x == 10);
  CHECK(y == 20);
  CHECK(z == 2);
}

TEST_CASE("MapUtils tryParseCoordinates negative coordinates")
{
  int x = 0, y = 0, z = 0;
  bool result = MapUtils::tryParseCoordinates(L"(-5,-10,-3)", x, y, z);
  CHECK(result);
  CHECK(x == -5);
  CHECK(y == -10);
  CHECK(z == -3);
}

TEST_CASE("MapUtils tryParseCoordinates invalid formats")
{
  int x = 0, y = 0, z = 0;
  CHECK(!MapUtils::tryParseCoordinates(L"10,20)", x, y, z));
  CHECK(!MapUtils::tryParseCoordinates(L"(10,20", x, y, z));
  CHECK(!MapUtils::tryParseCoordinates(L"", x, y, z));
}

TEST_CASE("MapUtils round-trip format and parse")
{
  std::wstring formatted = MapUtils::formatCoordinates(15, 25, 3, true, false);
  int x = 0, y = 0, z = 0;
  bool parsed = MapUtils::tryParseCoordinates(formatted, x, y, z);
  CHECK(parsed);
  CHECK(x == 15);
  CHECK(y == 25);
  CHECK(z == 3);
}

// Test direction functions
TEST_CASE("MapUtils isWestDirection")
{
  CHECK(MapUtils::isWestDirection(L"W"));
  CHECK(MapUtils::isWestDirection(L"w"));
  CHECK(MapUtils::isWestDirection(L"WEST"));
  CHECK(MapUtils::isWestDirection(L"NW"));
  CHECK(!MapUtils::isWestDirection(L"E"));
}

TEST_CASE("MapUtils isEastDirection")
{
  CHECK(MapUtils::isEastDirection(L"E"));
  CHECK(MapUtils::isEastDirection(L"e"));
  CHECK(MapUtils::isEastDirection(L"EAST"));
  CHECK(MapUtils::isEastDirection(L"NE"));
  CHECK(!MapUtils::isEastDirection(L"W"));
}

TEST_CASE("MapUtils normalizeHexDirection")
{
  CHECK(MapUtils::normalizeHexDirection(L"N") == L"N");
  CHECK(MapUtils::normalizeHexDirection(L"north") == L"N");
  CHECK(MapUtils::normalizeHexDirection(L"NE") == L"NE");
  CHECK(MapUtils::normalizeHexDirection(L"northeast") == L"NE");
  CHECK(MapUtils::normalizeHexDirection(L"X") == L"");
}

TEST_CASE("MapUtils normalizeHexDirection with whitespace")
{
  CHECK(MapUtils::normalizeHexDirection(L" N ") == L"N");
  CHECK(MapUtils::normalizeHexDirection(L"  NORTHEAST  ") == L"NE");
}

// Test path calculation
TEST_CASE("MapUtils calculateMovePathCoordinates empty directions")
{
  const std::vector<std::wstring> directions;
  const auto path = MapUtils::calculateMovePathCoordinates(10, 20, directions);
  
  CHECK(path.size() == 1);
  const auto p0_x = path[0].first;
  const auto p0_y = path[0].second;
  CHECK(p0_x == 10);
  CHECK(p0_y == 20);
}

TEST_CASE("MapUtils calculateMovePathCoordinates single direction")
{
  const std::vector<std::wstring> directions = {L"N"};
  const auto path = MapUtils::calculateMovePathCoordinates(10, 20, directions);
  
  CHECK(path.size() == 2);
  const auto p0_x = path[0].first;
  const auto p0_y = path[0].second;
  const auto p1_x = path[1].first;
  const auto p1_y = path[1].second;
  CHECK(p0_x == 10);
  CHECK(p0_y == 20);
  CHECK(p1_x == 10);
  CHECK(p1_y == 18);
}

TEST_CASE("MapUtils calculateMovePathCoordinates multiple directions")
{
  const std::vector<std::wstring> directions = {L"N", L"NE", L"S"};
  const auto path = MapUtils::calculateMovePathCoordinates(10, 20, directions);
  
  CHECK(path.size() == 4);
  const auto p0_x = path[0].first;
  const auto p0_y = path[0].second;
  CHECK(p0_x == 10);
  CHECK(p0_y == 20);
}

TEST_CASE("MapUtils calculateMovePathCoordinates with invalid directions")
{
  const std::vector<std::wstring> directions = {L"N", L"INVALID", L"S"};
  const auto path = MapUtils::calculateMovePathCoordinates(10, 20, directions);
  
  CHECK(path.size() == 4);
}

TEST_CASE("MapUtils uses the first selected new unit's movement orders")
{
  const std::vector<std::wstring> orders {
    L"FORM 1", L"MOVE N", L"END", L"FORM 2", L"MOVE SE", L"END", L"MOVE S"
  };
  const std::vector<std::pair<int, int>> expected { { 10, 20 }, { 10, 18 } };

  const auto path = MapUtils::calculateUnitMovePath(orders, 1, 10, 20);

  CHECK(path.coordinates == expected);
  CHECK_FALSE(path.isSail);
}

TEST_CASE("MapUtils uses the second selected new unit's movement orders")
{
  const std::vector<std::wstring> orders {
    L"FORM 1", L"MOVE N", L"END", L"FORM 2", L"MOVE SE", L"END", L"MOVE S"
  };
  const std::vector<std::pair<int, int>> expected { { 10, 20 }, { 11, 21 } };

  const auto path = MapUtils::calculateUnitMovePath(orders, 2, 10, 20);

  CHECK(path.coordinates == expected);
  CHECK_FALSE(path.isSail);
}

TEST_CASE("MapUtils ignores FORM blocks for the origin unit's movement")
{
  const std::vector<std::wstring> orders {
    L"FORM 1", L"MOVE N", L"END", L"FORM 2", L"MOVE SE", L"END", L"MOVE S"
  };
  const std::vector<std::pair<int, int>> expected { { 10, 20 }, { 10, 22 } };

  const auto path = MapUtils::calculateUnitMovePath(orders, 0, 10, 20);

  CHECK(path.coordinates == expected);
}

TEST_CASE("MapUtils returns no path for a new unit without movement")
{
  const std::vector<std::wstring> orders {
    L"MOVE N", L"FORM 1", L"STUDY COMB", L"END"
  };

  const auto path = MapUtils::calculateUnitMovePath(orders, 1, 10, 20);

  CHECK(path.coordinates.empty());
}

TEST_CASE("MapUtils returns no origin path when only new units have movement")
{
  const std::vector<std::wstring> orders { L"FORM 1", L"MOVE N", L"END" };

  const auto path = MapUtils::calculateUnitMovePath(orders, 0, 10, 20);

  CHECK(path.coordinates.empty());
}

TEST_CASE("MapUtils returns no path when the selected FORM block is missing")
{
  const std::vector<std::wstring> orders { L"FORM 1", L"MOVE N", L"END" };

  const auto path = MapUtils::calculateUnitMovePath(orders, 2, 10, 20);

  CHECK(path.coordinates.empty());
}

TEST_CASE("MapUtils calculates advance paths for new units")
{
  const std::vector<std::wstring> orders { L"FORM 1", L"@ADVANCE NE 42 IN S", L"END" };
  const std::vector<std::pair<int, int>> expected { { 10, 20 }, { 11, 19 }, { 11, 21 } };

  const auto path = MapUtils::calculateUnitMovePath(orders, 1, 10, 20);

  CHECK(path.coordinates == expected);
  CHECK_FALSE(path.isSail);
}

TEST_CASE("MapUtils recognizes repeat-marked sailing and ignores comments")
{
  const std::vector<std::wstring> orders { L"@ SAIL NW ; S" };
  const std::vector<std::pair<int, int>> expected { { 10, 20 }, { 9, 19 } };

  const auto path = MapUtils::calculateUnitMovePath(orders, 0, 10, 20);

  CHECK(path.coordinates == expected);
  CHECK(path.isSail);
}

// Test map wrapping
TEST_CASE("MapUtils detects a westward wrap from a reported exit")
{
  const std::wstring report = L"plain (0,8) in Province.\nExits:\n"
                              L"  Northwest : ocean (99,7) in Sea.\n";

  const auto wrap = MapUtils::findHorizontalWrap(0, 8, report);

  REQUIRE(wrap.has_value());
  CHECK(wrap->minX == 0);
  CHECK(wrap->maxX == 99);
}

TEST_CASE("MapUtils detects an eastward wrap with a nonzero western boundary")
{
  const std::wstring report = L"Exits:\n  Southeast : plain (10,9) in Province.\n";

  const auto wrap = MapUtils::findHorizontalWrap(29, 8, report);

  REQUIRE(wrap.has_value());
  CHECK(wrap->minX == 10);
  CHECK(wrap->maxX == 29);
}

TEST_CASE("MapUtils detects a wrapped exit split across report lines")
{
  const std::wstring report = L"Exits:\n  Northeast : ocean\n    (0,7) in Sea.\n";

  const auto wrap = MapUtils::findHorizontalWrap(99, 8, report);

  REQUIRE(wrap.has_value());
  CHECK(wrap->maxX == 99);
}

TEST_CASE("MapUtils does not infer a world boundary from an ordinary exit")
{
  const std::wstring report = L"Exits:\n  Northwest : plain (9,7) in Province.\n";

  CHECK_FALSE(MapUtils::findHorizontalWrap(10, 8, report));
}

TEST_CASE("MapUtils rejects a distant exit with an incorrect row")
{
  const std::wstring report = L"Exits:\n  Northwest : plain (99,12) in Province.\n";

  CHECK_FALSE(MapUtils::findHorizontalWrap(0, 8, report));
}

TEST_CASE("MapUtils mirrors eastern regions into western padding")
{
  const std::vector<int> expected { -1 };

  const auto columns = MapUtils::wrappedVisualColumns(
    99, 0, 99, 3, 3, MapUtils::HorizontalWrap { 0, 99 });

  CHECK(columns == expected);
}

TEST_CASE("MapUtils mirrors western regions into eastern padding")
{
  const std::vector<int> expected { 100 };

  const auto columns = MapUtils::wrappedVisualColumns(
    0, 0, 99, 3, 3, MapUtils::HorizontalWrap { 0, 99 });

  CHECK(columns == expected);
}

TEST_CASE("MapUtils does not mirror partially explored maps without a known seam")
{
  const auto columns = MapUtils::wrappedVisualColumns(9, 0, 9, 3, 3, std::nullopt);

  CHECK(columns.empty());
}

TEST_CASE("MapUtils repeats small wrapped maps across the available padding")
{
  const std::vector<int> expected { -2, 2, 4 };

  const auto columns = MapUtils::wrappedVisualColumns(
    0, 0, 1, 3, 3, MapUtils::HorizontalWrap { 0, 1 });

  CHECK(columns == expected);
}

TEST_CASE("MapUtils draws eastward seam movement at both map edges")
{
  const std::vector<MapUtils::MapVisualCoordinate> visuals {
    { 99, 9, 99 }, { 0, 8, 0 }, { 0, 8, 100 }, { 99, 9, -1 }
  };
  const std::vector<std::pair<std::size_t, std::size_t>> expected { { 0, 2 }, { 3, 1 } };

  const auto segments = MapUtils::findMovePathVisualSegments(
    visuals, { 99, 9 }, { 100, 8 }, MapUtils::HorizontalWrap { 0, 99 });

  CHECK(segments == expected);
}

TEST_CASE("MapUtils draws westward seam movement at both map edges")
{
  const std::vector<MapUtils::MapVisualCoordinate> visuals {
    { 99, 9, 99 }, { 0, 8, 0 }, { 0, 8, 100 }, { 99, 9, -1 }
  };
  const std::vector<std::pair<std::size_t, std::size_t>> expected { { 1, 3 }, { 2, 0 } };

  const auto segments = MapUtils::findMovePathVisualSegments(
    visuals, { 0, 8 }, { -1, 9 }, MapUtils::HorizontalWrap { 0, 99 });

  CHECK(segments == expected);
}

TEST_CASE("MapUtils continues a movement path after crossing the seam")
{
  const std::vector<MapUtils::MapVisualCoordinate> visuals {
    { 0, 8, 0 }, { 1, 7, 1 }, { 0, 8, 100 }, { 1, 7, 101 }
  };
  const std::vector<std::pair<std::size_t, std::size_t>> expected { { 0, 1 }, { 2, 3 } };

  const auto segments = MapUtils::findMovePathVisualSegments(
    visuals, { 100, 8 }, { 101, 7 }, MapUtils::HorizontalWrap { 0, 99 });

  CHECK(segments == expected);
}

TEST_CASE("MapUtils does not wrap movement without a discovered boundary")
{
  const std::vector<MapUtils::MapVisualCoordinate> visuals {
    { 99, 9, 99 }, { 0, 8, 0 }
  };

  const auto segments = MapUtils::findMovePathVisualSegments(
    visuals, { 99, 9 }, { 100, 8 }, std::nullopt);

  CHECK(segments.empty());
}

TEST_CASE("MapUtils wrapMapXCoordinate no wrapping")
{
  CHECK(MapUtils::wrapMapXCoordinate(50, 0, 100) == 50);
  CHECK(MapUtils::wrapMapXCoordinate(0, 0, 100) == 0);
  CHECK(MapUtils::wrapMapXCoordinate(100, 0, 100) == 100);
}

TEST_CASE("MapUtils wrapMapXCoordinate positive overflow")
{
  CHECK(MapUtils::wrapMapXCoordinate(101, 0, 100) == 0);
  CHECK(MapUtils::wrapMapXCoordinate(102, 0, 100) == 1);
}

TEST_CASE("MapUtils wrapMapXCoordinate negative underflow")
{
  CHECK(MapUtils::wrapMapXCoordinate(-1, 0, 100) == 100);
  CHECK(MapUtils::wrapMapXCoordinate(-2, 0, 100) == 99);
}

TEST_CASE("MapUtils wrapMapXCoordinate with non-zero min")
{
  CHECK(MapUtils::wrapMapXCoordinate(50, 10, 110) == 50);
  CHECK(MapUtils::wrapMapXCoordinate(10, 10, 110) == 10);
  CHECK(MapUtils::wrapMapXCoordinate(111, 10, 110) == 10);
}

// Test road extraction
TEST_CASE("MapUtils extractRoadDirectionFromStructure")
{
  Structure structure(1, 0, 0, 1, L"road N", L"Road", false, 1, 1);
  
  const auto roadDirection = MapUtils::extractRoadDirectionFromStructure(structure);
  CHECK(roadDirection == L"N");
}

TEST_CASE("MapUtils extractRoadDirectionFromStructure multiple directions")
{
  Structure structure(1, 0, 0, 1, L"road NE", L"Road", false, 1, 1);
  
  const auto roadDirection = MapUtils::extractRoadDirectionFromStructure(structure);
  CHECK(roadDirection == L"NE");
}

TEST_CASE("MapUtils extractRoadDirectionFromStructure non-road")
{
  Structure structure(1, 0, 0, 1, L"tower", L"Tower", false, 1, 1);
  
  const auto roadDirection = MapUtils::extractRoadDirectionFromStructure(structure);
  CHECK(roadDirection == L"");
}

// Test hexagon polygon generation
TEST_CASE("MapUtils buildHexagonPolygon")
{
  const auto polygon = MapUtils::buildHexagonPolygon(100, 100, 50);
  
  CHECK(polygon.size() == 6);
}

TEST_CASE("MapUtils buildHexagonPolygon at different coordinates")
{
  const auto small = MapUtils::buildHexagonPolygon(50, 50, 20);
  const auto large = MapUtils::buildHexagonPolygon(50, 50, 40);
  
  CHECK(small.size() == 6);
  CHECK(large.size() == 6);
}

TEST_CASE("MapUtils buildHexagonPolygon at origin")
{
  const auto polygon = MapUtils::buildHexagonPolygon(0, 0, 40);
  
  CHECK(polygon.size() == 6);
}

TEST_CASE("MapUtils buildHexagonPolygon with large coordinates")
{
  const auto polygon = MapUtils::buildHexagonPolygon(10000, 10000, 100);
  
  CHECK(polygon.size() == 6);
}

TEST_CASE("MapUtils buildHexagonPolygon with negative coordinates")
{
  const auto polygon = MapUtils::buildHexagonPolygon(-100, -100, 50);
  
  CHECK(polygon.size() == 6);
}

// Test road endpoint extraction
TEST_CASE("MapUtils getRoadEndpointForDirection")
{
  const auto polygon = MapUtils::buildHexagonPolygon(100, 100, 50);
  const std::vector<std::wstring> directions = {L"N", L"NE", L"SE", L"S", L"SW", L"NW"};
  
  for (const auto& dir : directions)
  {
    const auto endpoint = MapUtils::getRoadEndpointForDirection(polygon, dir);
    // Verify endpoint is not at origin (0, 0)
    const bool notAtOrigin = endpoint.x != 0 || endpoint.y != 0;
    CHECK(notAtOrigin);
  }
}

TEST_CASE("MapUtils getRoadEndpointForDirection returns different points")
{
  const auto polygon = MapUtils::buildHexagonPolygon(100, 100, 50);
  const auto north = MapUtils::getRoadEndpointForDirection(polygon, L"N");
  const auto south = MapUtils::getRoadEndpointForDirection(polygon, L"S");
  
  const bool different = north.x != south.x || north.y != south.y;
  CHECK(different);
}

TEST_CASE("Map faction marker is absent when only main-faction units are present")
{
  MarkerFactionMock mainFaction;
  MarkerUnitRepositoryMock units;
  units.units.emplace_back(1, L"Main", 12, 0, 10, 20, 1, std::map<std::wstring, int>{},
                           0, 0, 0, 0, 0, std::map<std::wstring, int>{}, 1, 1);

  const auto marker = MapUtils::resolveRegionUnitMarkerType(units, 10, 20, 1, &mainFaction, 2);
  CHECK(marker == MapUtils::RegionUnitMarkerType::None);
}

TEST_CASE("Map faction marker is gray for unknown-affiliation units")
{
  MarkerFactionMock mainFaction;
  MarkerUnitRepositoryMock units;
  units.units.emplace_back(1, L"Unknown", 0, 0, 10, 20, 1, std::map<std::wstring, int>{},
                           0, 0, 0, 0, 0, std::map<std::wstring, int>{}, 1, 1);

  const auto marker = MapUtils::resolveRegionUnitMarkerType(units, 10, 20, 1, &mainFaction, 2);
  CHECK(marker == MapUtils::RegionUnitMarkerType::OtherFaction);
}

TEST_CASE("Map faction marker is red for the configured creature faction")
{
  MarkerFactionMock mainFaction;
  MarkerUnitRepositoryMock units;
  units.units.emplace_back(1, L"Creature", 7, 0, 10, 20, 1, std::map<std::wstring, int>{},
                           0, 0, 0, 0, 0, std::map<std::wstring, int>{}, 1, 1);

  const auto marker = MapUtils::resolveRegionUnitMarkerType(units, 10, 20, 1, &mainFaction, 7);
  CHECK(marker == MapUtils::RegionUnitMarkerType::HostileFaction);
}

TEST_CASE("Map faction marker prioritizes red over gray")
{
  MarkerFactionMock mainFaction;
  MarkerUnitRepositoryMock units;
  units.units.emplace_back(1, L"Other", 5, 0, 10, 20, 1, std::map<std::wstring, int>{},
                           0, 0, 0, 0, 0, std::map<std::wstring, int>{}, 1, 1);
  units.units.emplace_back(2, L"Creature", 2, 0, 10, 20, 1, std::map<std::wstring, int>{},
                           0, 0, 0, 0, 0, std::map<std::wstring, int>{}, 1, 1);

  const auto marker = MapUtils::resolveRegionUnitMarkerType(units, 10, 20, 1, &mainFaction, 2);
  CHECK(marker == MapUtils::RegionUnitMarkerType::HostileFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker is red for an unfriendly faction")
{
  mainFaction.attitudes[5] = Faction::Attitude::Unfriendly;
  units.units.emplace_back(5);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::HostileFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker is red for a hostile faction")
{
  mainFaction.attitudes[5] = Faction::Attitude::Hostile;
  units.units.emplace_back(5);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::HostileFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker is green for a friendly faction")
{
  mainFaction.attitudes[5] = Faction::Attitude::Friendly;
  units.units.emplace_back(5);
  units.units.emplace_back(12);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::FriendlyFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker is green for an allied faction")
{
  mainFaction.attitudes[5] = Faction::Attitude::Ally;
  units.units.emplace_back(5);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::FriendlyFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker prioritizes neutral gray over friendly green")
{
  mainFaction.attitudes[5] = Faction::Attitude::Friendly;
  units.units.emplace_back(5);
  units.units.emplace_back(6);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::OtherFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker prioritizes hostile red over green and gray")
{
  mainFaction.attitudes[5] = Faction::Attitude::Friendly;
  mainFaction.attitudes[7] = Faction::Attitude::Hostile;
  units.units.emplace_back(5);
  units.units.emplace_back(6);
  units.units.emplace_back(7);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::HostileFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker keeps creature red even when its declared attitude is allied")
{
  mainFaction.attitudes[2] = Faction::Attitude::Ally;
  units.units.emplace_back(2);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::HostileFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker uses a friendly default attitude for undeclared factions")
{
  mainFaction.defaultAttitude = Faction::Attitude::Friendly;
  units.units.emplace_back(5);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::FriendlyFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker uses a hostile default attitude for undeclared factions")
{
  mainFaction.defaultAttitude = Faction::Attitude::Hostile;
  units.units.emplace_back(5);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::HostileFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker uses the declared attitude instead of the default")
{
  mainFaction.defaultAttitude = Faction::Attitude::Hostile;
  mainFaction.attitudes[5] = Faction::Attitude::Neutral;
  units.units.emplace_back(5);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::OtherFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker keeps unknown affiliation gray despite a friendly default")
{
  mainFaction.defaultAttitude = Faction::Attitude::Friendly;
  units.units.emplace_back(0);

  CHECK(marker() == MapUtils::RegionUnitMarkerType::OtherFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker ignores hostile units in another region")
{
  mainFaction.attitudes[5] = Faction::Attitude::Friendly;
  mainFaction.attitudes[6] = Faction::Attitude::Hostile;
  units.units.emplace_back(5);
  units.units.emplace_back(6).x = 11;

  CHECK(marker() == MapUtils::RegionUnitMarkerType::FriendlyFaction);
}

TEST_CASE_METHOD(MarkerAttitudeFixture, "Map faction marker remains gray without main-faction attitude data")
{
  units.units.emplace_back(5);

  const auto result = MapUtils::resolveRegionUnitMarkerType(units, 10, 20, 1, nullptr, 2);
  CHECK(result == MapUtils::RegionUnitMarkerType::OtherFaction);
}

TEST_CASE("Map marker data places all three dots inward from their region sides")
{
  MarkerFactionMock mainFaction(1);
  MarkerStructInfoRepositoryMock structInfo;
  MarkerUnitRepositoryMock units;
  const std::vector<const Structure*> structures;
  const auto polygon = MapUtils::buildHexagonPolygon(100, 100, 40);

  const auto markerData = MapUtils::resolveRegionMapMarkerData(
    10, 20, 1, polygon, POINT { 100, 100 }, structures, structInfo, units,
    1000, false, 0, 0, &mainFaction, 2);

  const long structureX = markerData.structurePosition.x;
  const long structureY = markerData.structurePosition.y;
  const long shipX = markerData.shipPosition.x;
  const long shipY = markerData.shipPosition.y;
  const long unitX = markerData.unitPosition.x;
  const long unitY = markerData.unitPosition.y;
  CHECK(structureX == 94);
  CHECK(structureY == 90);
  CHECK(shipX == 94);
  CHECK(shipY == 109);
  CHECK(unitX == 85);
  CHECK(unitY == 100);
}

TEST_CASE("Map marker data identifies structures, ships, and creature faction units")
{
  MarkerFactionMock mainFaction(1);
  MarkerStructInfoRepositoryMock structInfo;
  structInfo.entries.emplace_back(L"boat", 0, 0, true, false);
  MarkerUnitRepositoryMock units;
  units.units.emplace_back(1, L"Creature", 2, 0, 10, 20, 1, std::map<std::wstring, int>{},
                           0, 0, 0, 0, 0, std::map<std::wstring, int>{}, 1, 1);
  Structure tower(1, 10, 20, 1, L"tower", L"Tower", false, 1, 1);
  Structure caravanserai(2, 10, 20, 1, L"caravanserai", L"Caravanserai", false, 1, 1);
  Structure shaft(3, 10, 20, 1, L"shaft", L"Shaft", false, 1, 1);
  Structure boat(11, 10, 20, 1, L"boat", L"Boat", false, 1, 1);
  const std::vector<const Structure*> structures { &tower, &caravanserai, &shaft, &boat };
  const auto polygon = MapUtils::buildHexagonPolygon(100, 100, 40);

  const auto markerData = MapUtils::resolveRegionMapMarkerData(
    10, 20, 1, polygon, POINT { 100, 100 }, structures, structInfo, units,
    10, true, 1, 1, &mainFaction, 2);

  CHECK(markerData.hasStructureMarker);
  CHECK(markerData.hasCaravanserai);
  CHECK(markerData.hasShaft);
  CHECK(markerData.hasShip);
  CHECK(markerData.unitMarkerType == MapUtils::RegionUnitMarkerType::HostileFaction);
}

