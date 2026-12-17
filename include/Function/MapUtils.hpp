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
 * File: MapUtils.hpp
 */

// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
// Win32-compatible point shape for non-Windows builds.
struct POINT
{
	long x;
	long y;
};
#endif

class Faction;
class AppData;
class Region;
class RegionRepository;
class Structure;
class StructInfoRepository;
class UnitRepository;

/**
 * @brief Shared hex-map geometry, markers, and movement overlays.
 *
 * These functions have no dependency on Win32 GUI state and are designed
 * to be reusable by both the Win32 and Qt builds.
 */
namespace MapUtils
{

enum class RegionUnitMarkerType
{
  None,
  OtherFaction,
  FriendlyFaction,
  HostileFaction
};

RegionUnitMarkerType resolveRegionUnitMarkerType(const UnitRepository& unitRepository,
                                                  int regionX,
                                                  int regionY,
                                                  int regionZ,
                                                  const Faction* mainFaction,
                                                  int creatureFactionNumber);

struct RegionMapMarkerData
{
  bool hasStructureMarker { false };
  bool hasCaravanserai { false };
  bool hasShaft { false };
  bool hasShip { false };
  bool hasFlyingShip { false };
  RegionUnitMarkerType unitMarkerType { RegionUnitMarkerType::None };
  POINT structurePosition {};
  POINT shipPosition {};
  POINT unitPosition {};
};

RegionMapMarkerData resolveRegionMapMarkerData(
  int regionX,
  int regionY,
  int regionZ,
  const std::array<POINT, 6>& polygon,
  POINT center,
  const std::vector<const Structure*>& structures,
  const StructInfoRepository& structInfoRepository,
  const UnitRepository& unitRepository,
  int shipStructureIdThreshold,
  bool hasLatestPeriod,
  int latestMonth,
  int latestYear,
  const Faction* mainFaction,
  int creatureFactionNumber);

// --- Hexagon rendering ---

/**
 * @brief Computes the six vertices of a flat-top hexagon.
 *
 * @param centerX  Pixel x-coordinate of the hex centre.
 * @param centerY  Pixel y-coordinate of the hex centre.
 * @param hexWidth Pixel width of the hexagon (tip-to-tip).
 * @return Array of six POINT values in clockwise order starting from the
 *         left vertex.
 */
std::array<POINT, 6> buildHexagonPolygon(int centerX, int centerY, int hexWidth);

/**
 * @brief Returns the midpoint of the hexagon edge for a compass direction.
 *
 * @param polygon Hexagon vertices in clockwise order starting from the left vertex.
 * @param direction Compass direction: N, NE, SE, S, SW, or NW.
 */
POINT getRoadEndpointForDirection(const std::array<POINT, 6>& polygon, const std::wstring& direction);

// --- Coordinate formatting ---

/**
 * @brief Formats coordinates as a string in the format (x,y) or (x,y,z).
 *
 * @param xCoordinate The x coordinate.
 * @param yCoordinate The y coordinate.
 * @param zCoordinate The z coordinate (default 1).
 * @param omitDefaultZ If true, omits z if it equals 1; if false, always includes z.
 * @param includeSpaces If true, uses ", " as delimiter; if false, uses ",".
 * @return Formatted coordinate string.
 */
std::wstring formatCoordinates(int xCoordinate,
                               int yCoordinate,
                               int zCoordinate,
                               bool omitDefaultZ = true,
                               bool includeSpaces = false);

/**
 * @brief Attempts to parse a coordinate string in the format (x,y) or (x,y,z).
 *
 * @param coordinates The coordinate string to parse.
 * @param xCoordinate Output parameter for x coordinate.
 * @param yCoordinate Output parameter for y coordinate.
 * @param zCoordinate Output parameter for z coordinate (defaults to 1 if not provided).
 * @return True if parsing succeeded, false otherwise.
 */
bool tryParseCoordinates(const std::wstring& coordinates, int& xCoordinate, int& yCoordinate, int& zCoordinate);

// --- Hex direction helpers ---

/**
 * @brief Checks if a direction string represents a westerly direction.
 *
 * @param direction The direction string (e.g., "W", "west", "NW", "northwest").
 * @return True if the direction is westerly (W, NW, or SW); false otherwise.
 */
bool isWestDirection(const std::wstring& direction);

/**
 * @brief Checks if a direction string represents an easterly direction.
 *
 * @param direction The direction string (e.g., "E", "east", "NE", "northeast").
 * @return True if the direction is easterly (E, NE, or SE); false otherwise.
 */
bool isEastDirection(const std::wstring& direction);

/**
 * @brief Normalizes a direction string to a standard hex direction.
 *
 * @param direction The direction string (case-insensitive).
 * @return Normalized direction as "N", "NE", "SE", "S", "SW", or "NW"; empty string if unrecognized.
 */
std::wstring normalizeHexDirection(const std::wstring& direction);

/**
 * @brief Calculates the path of coordinates following a series of movement directions.
 *
 * @param startX The starting x coordinate.
 * @param startY The starting y coordinate.
 * @param directions Vector of normalized hex directions (N, NE, SE, S, SW, NW).
 * @return Vector of coordinate pairs representing the path, including the starting position.
 */
std::vector<std::pair<int, int>> calculateMovePathCoordinates(int startX, int startY, const std::vector<std::wstring>& directions);

struct UnitMovePath
{
  std::vector<std::pair<int, int>> coordinates;
  bool isSail { false };
};

// A zero new-unit number selects the origin unit's orders; a positive number selects its FORM block.
UnitMovePath calculateUnitMovePath(const std::vector<std::wstring>& originOrders,
                                   int newUnitNumber,
                                   int startX,
                                   int startY);

/**
 * @brief Wraps an x-coordinate to the valid map range using modulo arithmetic.
 *
 * @param xCoordinate The coordinate to wrap.
 * @param minX The minimum valid x coordinate.
 * @param maxX The maximum valid x coordinate (inclusive).
 * @return The wrapped x coordinate within [minX, maxX].
 */
int wrapMapXCoordinate(int xCoordinate, int minX, int maxX);

struct HorizontalWrap
{
  int minX;
  int maxX;
};

enum class MoveStepState
{
  Reachable,
  Unreachable,
  Unknown
};

enum class UnknownMovementPolicy
{
  Stop,
  EstimateCostOne
};

// One state per path edge. By default, unknown or impossible steps affect the remaining route.
// Maintenance can estimate unknown costs as 1 without changing the map's gray arrows.
std::vector<MoveStepState> evaluateMovePath(
  const UnitMovePath& path, int z, int movementPoints, bool canSwim,
  const AppData& appData, const std::optional<HorizontalWrap>& wrap = std::nullopt,
  bool forceUnreachable = false, bool flyingShip = false,
  UnknownMovementPolicy unknownPolicy = UnknownMovementPolicy::Stop);

std::optional<HorizontalWrap> findHorizontalWrap(int regionX, int regionY,
                                                  const std::wstring& regionReport);
std::optional<HorizontalWrap> findHorizontalWrap(const std::vector<const Region*>& regions);
std::optional<HorizontalWrap> findHorizontalWrap(const RegionRepository& regions, int z);

// Doubled-coordinate hex distance, using the shortest horizontal route when an exit proves wrapping.
long long hexDistance(int x1, int y1, int x2, int y2,
                      const std::optional<HorizontalWrap>& wrap = std::nullopt);

std::vector<int> wrappedVisualColumns(int regionX, int mapMinX, int mapMaxX,
                                      int leftPadding, int rightPadding,
                                      const std::optional<HorizontalWrap>& wrap);

struct MapVisualCoordinate
{
  int regionX;
  int regionY;
  int displayX;
};

// Includes unreported hexes so unknown steps can still be drawn.
std::vector<MapVisualCoordinate> buildMovePathVisualCoordinates(
  const std::vector<std::pair<int, int>>& path, int mapMinX, int mapMaxX,
  int leftPadding, int rightPadding, const std::optional<HorizontalWrap>& wrap);

std::vector<std::pair<std::size_t, std::size_t>> findMovePathVisualSegments(
  const std::vector<MapVisualCoordinate>& visuals,
  const std::pair<int, int>& start,
  const std::pair<int, int>& end,
  const std::optional<HorizontalWrap>& wrap);

/**
 * @brief Extracts the road direction from a structure's type.
 *
 * @param structure The structure to extract from.
 * @return The road direction (e.g., "N", "NE", "SE", etc.) or empty string if no road.
 */
std::wstring extractRoadDirectionFromStructure(const Structure& structure);

} // namespace MapUtils
