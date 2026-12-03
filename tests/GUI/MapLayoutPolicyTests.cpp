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
 * File: MapLayoutPolicyTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "GUI/Common/MapLayoutPolicy.hpp"

TEST_CASE("MapLayoutPolicy does not mirror a single-column map into itself", "[MapLayoutPolicy]")
{
  const bool shouldMirror =
    MapLayoutPolicy::shouldMirrorRightEdgeRegions(4, 4, 3);

  CHECK_FALSE(shouldMirror);
}

TEST_CASE("MapLayoutPolicy mirrors a multi-column map when left padding is available", "[MapLayoutPolicy]")
{
  const bool shouldMirror =
    MapLayoutPolicy::shouldMirrorRightEdgeRegions(4, 5, 3);

  CHECK(shouldMirror);
}

TEST_CASE("MapLayoutPolicy does not mirror a map without left padding", "[MapLayoutPolicy]")
{
  const bool shouldMirror =
    MapLayoutPolicy::shouldMirrorRightEdgeRegions(4, 5, 0);

  CHECK_FALSE(shouldMirror);
}

TEST_CASE("MapLayoutPolicy preserves section heights when they fit the sidebar", "[MapLayoutPolicy]")
{
  const std::array<int, 3> preferred { 100, 150, 50 };
  const std::array<int, 3> minimum { 20, 30, 10 };

  const auto heights = MapLayoutPolicy::fitSectionHeights(300, preferred, minimum);

  CHECK(heights == preferred);
}

TEST_CASE("MapLayoutPolicy scales section space above minimum heights when the sidebar grows", "[MapLayoutPolicy]")
{
  const std::array<int, 3> preferred { 100, 150, 50 };
  const std::array<int, 3> minimum { 20, 30, 10 };
  const std::array<int, 3> expected { 180, 270, 90 };

  const auto heights = MapLayoutPolicy::fitSectionHeights(540, preferred, minimum);

  CHECK(heights == expected);
}

TEST_CASE("MapLayoutPolicy preserves two warning lines when preferred warning height is too small", "[MapLayoutPolicy]")
{
  const std::array<int, 2> preferred { 10, 100 };
  const std::array<int, 2> minimum { 40, 20 };
  const std::array<int, 2> expected { 40, 60 };

  const auto heights = MapLayoutPolicy::fitSectionHeights(100, preferred, minimum);

  CHECK(heights == expected);
}

TEST_CASE("MapLayoutPolicy fits sections into a sidebar smaller than their combined minimums", "[MapLayoutPolicy]")
{
  const std::array<int, 3> preferred { 100, 150, 50 };
  const std::array<int, 3> minimum { 20, 30, 10 };
  const std::array<int, 3> expected { 10, 15, 5 };

  const auto heights = MapLayoutPolicy::fitSectionHeights(30, preferred, minimum);

  CHECK(heights == expected);
}

TEST_CASE("MapLayoutPolicy allocates rounding remainders without losing sidebar space", "[MapLayoutPolicy]")
{
  const std::array<int, 3> preferred { 3, 3, 4 };
  const std::array<int, 3> minimum { 1, 1, 1 };
  const std::array<int, 3> expected { 3, 3, 5 };

  const auto heights = MapLayoutPolicy::fitSectionHeights(11, preferred, minimum);

  CHECK(heights == expected);
}

TEST_CASE("MapLayoutPolicy dragging a section boundary transfers height to its neighbor", "[MapLayoutPolicy]")
{
  const std::array<int, 2> expected { 130, 120 };

  const auto heights = MapLayoutPolicy::resizeSectionPair(100, 150, 20, 30, 30);

  CHECK(heights == expected);
}

TEST_CASE("MapLayoutPolicy dragging upward stops at the first section minimum", "[MapLayoutPolicy]")
{
  const std::array<int, 2> expected { 40, 160 };

  const auto heights = MapLayoutPolicy::resizeSectionPair(80, 120, 40, 30, -100);

  CHECK(heights == expected);
}

TEST_CASE("MapLayoutPolicy dragging downward stops at the second section minimum", "[MapLayoutPolicy]")
{
  const std::array<int, 2> expected { 170, 30 };

  const auto heights = MapLayoutPolicy::resizeSectionPair(80, 120, 40, 30, 100);

  CHECK(heights == expected);
}

TEST_CASE("MapLayoutPolicy retains a resized weight field without moving other sidebar sections", "[MapLayoutPolicy]")
{
  const MapLayoutPolicy::SidebarMetrics metrics { 16, 20, 8, 60, 100, 64, 48 };
  const auto sizing = MapLayoutPolicy::unitSidebarSizing(800, 550, metrics);
  const int available = 800 - 7 * metrics.splitterThickness;
  const auto initial = MapLayoutPolicy::fitSectionHeights(
    available, sizing.preferredHeights, sizing.minimumHeights);
  const auto pair = MapLayoutPolicy::resizeSectionPair(
    initial[4], initial[5], sizing.minimumHeights[4], sizing.minimumHeights[5], 30);
  auto preferred = initial;
  preferred[4] = pair[0];
  preferred[5] = pair[1];
  auto expected = initial;
  expected[4] += 30;
  expected[5] -= 30;

  const auto resized = MapLayoutPolicy::fitSectionHeights(available, preferred, sizing.minimumHeights);

  CHECK(resized == expected);
}

TEST_CASE("MapLayoutPolicy keeps the warning section at two lines when resizing its neighbor", "[MapLayoutPolicy]")
{
  const MapLayoutPolicy::SidebarMetrics metrics { 16, 20, 8, 60, 100, 64, 48 };
  const auto sizing = MapLayoutPolicy::unitSidebarSizing(800, 550, metrics);
  const int available = 800 - 7 * metrics.splitterThickness;
  auto preferred = MapLayoutPolicy::fitSectionHeights(
    available, sizing.preferredHeights, sizing.minimumHeights);
  const auto pair = MapLayoutPolicy::resizeSectionPair(
    preferred[2], preferred[3], sizing.minimumHeights[2], sizing.minimumHeights[3], -100);
  preferred[2] = pair[0];
  preferred[3] = pair[1];

  const auto resized = MapLayoutPolicy::fitSectionHeights(available, preferred, sizing.minimumHeights);

  const int warningHeight = resized[2];
  CHECK(warningHeight == 2 * metrics.lineHeight);
}
