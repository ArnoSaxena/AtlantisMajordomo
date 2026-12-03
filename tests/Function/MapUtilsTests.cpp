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
#include <vector>
#include "Function/MapUtils.hpp"
#include "Data/Structure.hpp"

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

// Test map wrapping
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

