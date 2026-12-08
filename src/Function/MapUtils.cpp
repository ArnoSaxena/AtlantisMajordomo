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
 * File: MapUtils.cpp
 */

// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "Function/MapUtils.hpp"

#include "Data/StructInfo.hpp"
#include "Data/Structure.hpp"
#include "Function/OrderParsingUtils.hpp"
#include "Function/StringUtils.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <regex>

namespace MapUtils
{

std::array<POINT, 6> buildHexagonPolygon(int centerX, int centerY, int hexWidth)
{
  const int halfWidth    = hexWidth / 2;
  const int quarterWidth = (std::max)(1, hexWidth / 4);
  const int halfHeight   = (std::max)(1, static_cast<int>(
      std::lround(static_cast<double>(hexWidth) * std::sqrt(3.0) / 4.0)));

  std::array<POINT, 6> points {};
  points[0] = { centerX - halfWidth,    centerY              };
  points[1] = { centerX - quarterWidth, centerY - halfHeight };
  points[2] = { centerX + quarterWidth, centerY - halfHeight };
  points[3] = { centerX + halfWidth,    centerY              };
  points[4] = { centerX + quarterWidth, centerY + halfHeight };
  points[5] = { centerX - quarterWidth, centerY + halfHeight };
  return points;
}

POINT getRoadEndpointForDirection(const std::array<POINT, 6>& polygon, const std::wstring& direction)
{
  const auto midpoint = [&polygon](int firstIndex, int secondIndex)
  {
    POINT point {};
    point.x = (polygon[firstIndex].x + polygon[secondIndex].x) / 2;
    point.y = (polygon[firstIndex].y + polygon[secondIndex].y) / 2;
    return point;
  };

  if (direction == L"N")
  {
    return midpoint(1, 2);
  }
  if (direction == L"NE")
  {
    return midpoint(2, 3);
  }
  if (direction == L"SE")
  {
    return midpoint(3, 4);
  }
  if (direction == L"S")
  {
    return midpoint(4, 5);
  }
  if (direction == L"SW")
  {
    return midpoint(5, 0);
  }

  return midpoint(0, 1);
}

// --- Coordinate formatting ---

std::wstring formatCoordinates(int xCoordinate,
                               int yCoordinate,
                               int zCoordinate,
                               bool omitDefaultZ,
                               bool includeSpaces)
{
  const wchar_t* delimiter = includeSpaces ? L", " : L",";
  std::wstring result = L"(" + std::to_wstring(xCoordinate) + delimiter + std::to_wstring(yCoordinate);

  if (!omitDefaultZ || zCoordinate != 1)
  {
    result += delimiter + std::to_wstring(zCoordinate);
  }

  result += L")";
  return result;
}

bool tryParseCoordinates(const std::wstring& coordinates, int& xCoordinate, int& yCoordinate, int& zCoordinate)
{
  if (coordinates.empty() || coordinates.front() != L'(')
  {
    return false;
  }

  const std::wstring trimmed = StringUtils::trimWhitespace(coordinates);
  if (trimmed.back() != L')')
  {
    return false;
  }

  const std::wstring interior = trimmed.substr(1, trimmed.length() - 2);
  const auto parts = StringUtils::splitByComma(interior);

  if (parts.size() < 2 || parts.size() > 3)
  {
    return false;
  }

  try
  {
    size_t idx = 0;
    xCoordinate = std::stoi(parts[0], &idx);
    if (idx != parts[0].length())
      return false;
    
    yCoordinate = std::stoi(parts[1], &idx);
    if (idx != parts[1].length())
      return false;
    
    if (parts.size() == 3)
    {
      zCoordinate = std::stoi(parts[2], &idx);
      if (idx != parts[2].length())
        return false;
    }
    else
    {
      zCoordinate = 1;
    }
    return true;
  }
  catch (const std::exception&)
  {
    return false;
  }
}

// --- Hex direction helpers ---

bool isWestDirection(const std::wstring& direction)
{
  const std::wstring normalized = StringUtils::toLower(direction);
  return normalized == L"w" || normalized == L"west" || normalized == L"nw" ||
        normalized == L"northwest" || normalized == L"sw" || normalized == L"southwest";
}

bool isEastDirection(const std::wstring& direction)
{
  const std::wstring normalized = StringUtils::toLower(direction);
  return normalized == L"e" || normalized == L"east" || normalized == L"ne" ||
        normalized == L"northeast" || normalized == L"se" || normalized == L"southeast";
}

std::wstring normalizeHexDirection(const std::wstring& direction)
{
  const std::wstring normalized = StringUtils::toLower(StringUtils::trimWhitespace(direction));
  if (normalized == L"n" || normalized == L"north")
  {
    return L"N";
  }

  if (normalized == L"ne" || normalized == L"northeast")
  {
    return L"NE";
  }

  if (normalized == L"se" || normalized == L"southeast")
  {
    return L"SE";
  }

  if (normalized == L"s" || normalized == L"south")
  {
    return L"S";
  }

  if (normalized == L"sw" || normalized == L"southwest")
  {
    return L"SW";
  }

  if (normalized == L"nw" || normalized == L"northwest")
  {
    return L"NW";
  }

  return L"";
}

std::vector<std::pair<int, int>> calculateMovePathCoordinates(int startX, int startY, const std::vector<std::wstring>& directions)
{
  std::vector<std::pair<int, int>> path;
  path.push_back({startX, startY});

  int x = startX;
  int y = startY;

  for (const auto& direction : directions)
  {
    if (direction == L"N")
    {
      y -= 2;
    }
    else if (direction == L"S")
    {
      y += 2;
    }
    else if (direction == L"NE")
    {
      x += 1;
      y -= 1;
    }
    else if (direction == L"NW")
    {
      x -= 1;
      y -= 1;
    }
    else if (direction == L"SE")
    {
      x += 1;
      y += 1;
    }
    else if (direction == L"SW")
    {
      x -= 1;
      y += 1;
    }

    path.push_back({x, y});
  }

  return path;
}

UnitMovePath calculateUnitMovePath(const std::vector<std::wstring>& originOrders,
                                   int newUnitNumber,
                                   int startX,
                                   int startY)
{
  const auto orders = newUnitNumber > 0
    ? OrderParsingUtils::extractFormNewUnitBlock(originOrders, newUnitNumber)
    : OrderParsingUtils::filterOrdersIgnoringFormBlocks(originOrders);

  for (const auto& order : orders)
  {
    std::wstring keyword;
    if (!OrderParsingUtils::tryExtractOrderKeywordUpper(order, keyword) ||
        (keyword != L"MOVE" && keyword != L"ADVANCE" && keyword != L"SAIL"))
    {
      continue;
    }

    std::vector<std::wstring> tokens;
    std::vector<bool> quoted;
    if (!OrderParsingUtils::tokenizeOrderLine(order, tokens, quoted))
    {
      break;
    }
    const std::size_t commandIndex = tokens.front() == L"@" ? 1 : 0;
    std::vector<std::wstring> directions;
    for (std::size_t index = commandIndex + 1; index < tokens.size(); ++index)
    {
      const auto direction = normalizeHexDirection(tokens[index]);
      if (!direction.empty())
      {
        directions.push_back(direction);
      }
    }
    if (!directions.empty())
    {
      return { calculateMovePathCoordinates(startX, startY, directions), keyword == L"SAIL" };
    }
    break;
  }
  return {};
}

int wrapMapXCoordinate(int xCoordinate, int minX, int maxX)
{
  const long long width = static_cast<long long>(maxX) - minX + 1;
  if (width <= 0)
  {
    return xCoordinate;
  }

  long long wrappedOffset = (static_cast<long long>(xCoordinate) - minX) % width;
  if (wrappedOffset < 0)
  {
    wrappedOffset += width;
  }

  return static_cast<int>(minX + wrappedOffset);
}

std::optional<HorizontalWrap> findHorizontalWrap(int regionX, int regionY,
                                                  const std::wstring& regionReport)
{
  const auto exitsPosition = StringUtils::toLower(regionReport).find(L"exits:");
  if (exitsPosition == std::wstring::npos)
  {
    return std::nullopt;
  }
  const std::wstring exits = regionReport.substr(exitsPosition + 6);
  static const std::wregex exitPattern(
    LR"((?:^|\n)[ \t]*(Northwest|Northeast|Southwest|Southeast)[ \t]*:[ \t]*\w+[ \t\r\n]+\([ \t]*(-?\d+)[ \t]*,[ \t]*(-?\d+))",
    std::regex_constants::icase);

  for (std::wsregex_iterator it(exits.begin(), exits.end(), exitPattern), end; it != end; ++it)
  {
    int destinationX = 0;
    int destinationY = 0;
    if (!OrderParsingUtils::tryParseIntStrict((*it)[2].str(), destinationX) ||
        !OrderParsingUtils::tryParseIntStrict((*it)[3].str(), destinationY))
    {
      continue;
    }
    const std::wstring direction = normalizeHexDirection((*it)[1].str());
    const int dx = (direction == L"NE" || direction == L"SE") ? 1 : -1;
    const int dy = (direction == L"NE" || direction == L"NW") ? -1 : 1;
    const long long expectedX = static_cast<long long>(regionX) + dx;
    const long long width = std::abs(static_cast<long long>(destinationX) - expectedX);
    if (static_cast<long long>(destinationY) != static_cast<long long>(regionY) + dy ||
        width < 2 || width > std::numeric_limits<int>::max() || width % 2 != 0 ||
        (dx < 0 && destinationX <= regionX) || (dx > 0 && destinationX >= regionX))
    {
      continue;
    }
    const long long minX = (std::min)(regionX, destinationX);
    const long long maxX = minX + width - 1;
    if (maxX <= std::numeric_limits<int>::max())
    {
      return HorizontalWrap { static_cast<int>(minX), static_cast<int>(maxX) };
    }
  }
  return std::nullopt;
}

std::vector<int> wrappedVisualColumns(int regionX, int mapMinX, int mapMaxX,
                                      int leftPadding, int rightPadding,
                                      const std::optional<HorizontalWrap>& wrap)
{
  std::vector<int> columns;
  if (!wrap || wrap->minX > wrap->maxX)
  {
    return columns;
  }
  const long long width = static_cast<long long>(wrap->maxX) - wrap->minX + 1;
  const long long left = (std::max)(static_cast<long long>(mapMinX) - leftPadding,
                                    static_cast<long long>(std::numeric_limits<int>::min()));
  const long long right = (std::min)(static_cast<long long>(mapMaxX) + rightPadding,
                                     static_cast<long long>(std::numeric_limits<int>::max()));
  for (long long x = static_cast<long long>(regionX) - width; x >= left; x -= width)
  {
    if (x < mapMinX) columns.push_back(static_cast<int>(x));
  }
  for (long long x = static_cast<long long>(regionX) + width; x <= right; x += width)
  {
    if (x > mapMaxX) columns.push_back(static_cast<int>(x));
  }
  return columns;
}

std::vector<std::pair<std::size_t, std::size_t>> findMovePathVisualSegments(
  const std::vector<MapVisualCoordinate>& visuals,
  const std::pair<int, int>& start,
  const std::pair<int, int>& end,
  const std::optional<HorizontalWrap>& wrap)
{
  const int startX = wrap ? wrapMapXCoordinate(start.first, wrap->minX, wrap->maxX) : start.first;
  const int endX = wrap ? wrapMapXCoordinate(end.first, wrap->minX, wrap->maxX) : end.first;
  const long long deltaX = static_cast<long long>(end.first) - start.first;
  std::vector<std::pair<std::size_t, std::size_t>> segments;
  for (std::size_t startIndex = 0; startIndex < visuals.size(); ++startIndex)
  {
    const auto& startVisual = visuals[startIndex];
    if (startVisual.regionX != startX || startVisual.regionY != start.second)
    {
      continue;
    }
    for (std::size_t endIndex = 0; endIndex < visuals.size(); ++endIndex)
    {
      const auto& endVisual = visuals[endIndex];
      if (endVisual.regionX == endX && endVisual.regionY == end.second &&
          static_cast<long long>(endVisual.displayX) == startVisual.displayX + deltaX)
      {
        segments.emplace_back(startIndex, endIndex);
      }
    }
  }
  return segments;
}

std::wstring extractRoadDirectionFromStructure(const Structure& structure)
{
  return StructInfo::extractRoadDirectionFromStructureType(structure.getStructureType());
}

} // namespace MapUtils
