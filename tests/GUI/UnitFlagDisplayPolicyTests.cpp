/*
 * Copyright (C) 2026 Arno Saxena
 *
 * Atlantis Majordomo - Unit Tests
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
 * File: UnitFlagDisplayPolicyTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "GUI/Common/UnitFlagDisplayPolicy.hpp"

TEST_CASE("Unchanged unit flags are black", "[UnitFlagDisplayPolicy]")
{
  const std::array<int, 3> expected { 0, 0, 0 };
  CHECK(UnitFlagDisplayPolicy::color(false, false) == expected);
}

TEST_CASE("Added unit flags are green", "[UnitFlagDisplayPolicy]")
{
  const std::array<int, 3> expected { 0, 140, 0 };
  CHECK(UnitFlagDisplayPolicy::color(true, false) == expected);
}

TEST_CASE("Removed unit flags are red", "[UnitFlagDisplayPolicy]")
{
  const std::array<int, 3> expected { 200, 0, 0 };
  CHECK(UnitFlagDisplayPolicy::color(true, true) == expected);
}
