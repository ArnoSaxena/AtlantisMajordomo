/*
 * Copyright (C) 2026 Arno Saxena
 *
 * Atlantis Majordomo
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * File: MapLayoutPolicy.hpp
 */
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

namespace MapLayoutPolicy
{

constexpr bool shouldMirrorRightEdgeRegions(int minX,
                                            int maxX,
                                            int leftPaddingColumns) noexcept
{
  return leftPaddingColumns > 0 && minX < maxX;
}

struct SidebarMetrics
{
  int labelHeight;
  int lineHeight;
  int splitterThickness;
  int minimumListHeight;
  int minimumTabsHeight;
  int capacitiesHeight;
  int regionHeaderHeight;
};

template<std::size_t N>
struct SidebarSizing
{
  std::array<int, N> minimumHeights;
  std::array<int, N> preferredHeights;
};

inline SidebarSizing<4> regionSidebarSizing(int height, const SidebarMetrics& metrics)
{
  const int listHeader = metrics.labelHeight + 2;
  const int summary = height / 3;
  const int list = (std::max)(0, height - summary - 3 * metrics.splitterThickness) / 3;
  return {
    { metrics.regionHeaderHeight + metrics.labelHeight, listHeader + metrics.labelHeight,
      listHeader + metrics.labelHeight, listHeader + metrics.labelHeight },
    { summary, list, list, list }
  };
}

inline SidebarSizing<8> unitSidebarSizing(int height, int mapHeight, const SidebarMetrics& metrics)
{
  const int line = metrics.lineHeight;
  const int listHeader = metrics.labelHeight + 2;
  const int list = (std::max)(metrics.minimumListHeight, (mapHeight - 6 * line - metrics.capacitiesHeight) / 3);
  const int available = (std::max)(0, height - 7 * metrics.splitterThickness);
  const int tabs = (std::max)(0, available - 6 * line - metrics.capacitiesHeight - 2 * (listHeader + list));
  return {
    { line, line, 2 * line, listHeader + metrics.labelHeight,
      line, line, listHeader + metrics.labelHeight, metrics.minimumTabsHeight },
    { line, 2 * line, 2 * line, listHeader + list,
      line, metrics.capacitiesHeight, listHeader + list, tabs }
  };
}

// Preserve minimum sizes, sharing remaining space in proportion to each section's preferred extra height.
template<std::size_t N>
std::array<int, N> fitSectionHeights(int availableHeight,
                                    const std::array<int, N>& preferredHeights,
                                    const std::array<int, N>& minimumHeights)
{
  std::array<int, N> heights {};
  const int available = (std::max)(0, availableHeight);
  long long minimumTotal = 0;
  long long extraTotal = 0;
  for (std::size_t index = 0; index < N; ++index)
  {
    minimumTotal += minimumHeights[index];
    extraTotal += (std::max)(0, preferredHeights[index] - minimumHeights[index]);
  }

  long long cumulativeWeight = 0;
  int assignedHeight = 0;
  for (std::size_t index = 0; index < N; ++index)
  {
    if (available < minimumTotal)
    {
      cumulativeWeight += minimumHeights[index];
      const int cumulativeHeight = static_cast<int>(available * cumulativeWeight / minimumTotal);
      heights[index] = cumulativeHeight - assignedHeight;
      assignedHeight = cumulativeHeight;
    }
    else
    {
      cumulativeWeight += extraTotal > 0
        ? (std::max)(0, preferredHeights[index] - minimumHeights[index]) : 1;
      const long long totalWeight = extraTotal > 0 ? extraTotal : static_cast<long long>(N);
      const int cumulativeExtra = static_cast<int>((available - minimumTotal) * cumulativeWeight / totalWeight);
      heights[index] = minimumHeights[index] + cumulativeExtra - assignedHeight;
      assignedHeight = cumulativeExtra;
    }
  }
  return heights;
}

inline std::array<int, 2> resizeSectionPair(int firstHeight, int secondHeight,
                                           int minimumFirst, int minimumSecond, int delta)
{
  const int lowerBound = (std::min)(minimumFirst, firstHeight) - firstHeight;
  const int upperBound = secondHeight - (std::min)(minimumSecond, secondHeight);
  const int appliedDelta = (std::max)(lowerBound, (std::min)(delta, upperBound));
  return { firstHeight + appliedDelta, secondHeight - appliedDelta };
}

} // namespace MapLayoutPolicy
