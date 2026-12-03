/*
 * Copyright (C) 2026 Arno Saxena
 *
 * Atlantis Majordomo
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 or later.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * File: UnitsListSortUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Function/UnitsListSortUtils.hpp"

TEST_CASE("UnitsListSortUtils compares leading integers numerically when ascending", "[UnitsListSortUtils]")
{
  const int comparison =
    UnitsListSortUtils::compareCellValues(L"Unit 2", L"Unit 10", true);

  CHECK(comparison < 0);
}

TEST_CASE("UnitsListSortUtils compares leading integers numerically when descending", "[UnitsListSortUtils]")
{
  const int comparison =
    UnitsListSortUtils::compareCellValues(L"Unit 2", L"Unit 10", false);

  CHECK(comparison > 0);
}

TEST_CASE("UnitsListSortUtils sorts empty values last in both directions", "[UnitsListSortUtils]")
{
  const int emptyBeforeTextAscending =
    UnitsListSortUtils::compareCellValues(L" ", L"Unit", true);
  const int emptyBeforeTextDescending =
    UnitsListSortUtils::compareCellValues(L"", L"Unit", false);
  const int emptyValues =
    UnitsListSortUtils::compareCellValues(L" \t", L"", true);

  CHECK(emptyBeforeTextAscending > 0);
  CHECK(emptyBeforeTextDescending > 0);
  CHECK(emptyValues == 0);
}

TEST_CASE("UnitsListSortUtils compares text case-insensitively", "[UnitsListSortUtils]")
{
  const int ascending =
    UnitsListSortUtils::compareCellValues(L"Alpha", L"beta", true);
  const int descending =
    UnitsListSortUtils::compareCellValues(L"Alpha", L"beta", false);

  CHECK(ascending < 0);
  CHECK(descending > 0);
}

TEST_CASE("UnitsListSortUtils compares trimmed case-insensitive matches equally", "[UnitsListSortUtils]")
{
  const int comparison =
    UnitsListSortUtils::compareCellValues(L"  Unit Name ", L"unit name", true);

  CHECK(comparison == 0);
}

TEST_CASE("UnitsListSortUtils uses text ordering when leading numbers are equal", "[UnitsListSortUtils]")
{
  const int comparison =
    UnitsListSortUtils::compareCellValues(L"10 apples", L"10 bananas", true);

  CHECK(comparison < 0);
}

TEST_CASE("UnitsListSortUtils falls back to text comparison when only one value has a number", "[UnitsListSortUtils]")
{
  const int comparison =
    UnitsListSortUtils::compareCellValues(L"2", L"apple", true);

  CHECK(comparison < 0);
}
