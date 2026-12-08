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
 * File: UnitFlagsTests.cpp
 */

#include <catch2/catch_all.hpp>
#include "Data/UnitFlags.hpp"
#include "Function/StringUtils.hpp"

TEST_CASE("UnitFlags boolean flags default to false", "[UnitFlags]")
{
  const UnitFlags flags;

  CHECK_FALSE(flags.avoid);
  CHECK_FALSE(flags.behind);
  CHECK_FALSE(flags.guard);
  CHECK_FALSE(flags.hold);
  CHECK_FALSE(flags.noaid);
  CHECK_FALSE(flags.nocross);
  CHECK_FALSE(flags.share);
}

TEST_CASE("UnitFlags enum flags default to unset", "[UnitFlags]")
{
  const UnitFlags flags;

  CHECK(flags.reveal == UnitFlags::Reveal::Unset);
  CHECK(flags.spoils == UnitFlags::Spoils::Unset);
  CHECK(flags.consume == UnitFlags::Consume::Unset);
}

TEST_CASE("Unit flag display is generated from active states", "[UnitFlags]")
{
  UnitFlags flags;
  flags.guard = true;
  flags.behind = true;
  flags.noaid = true;
  flags.reveal = UnitFlags::Reveal::Faction;
  flags.consume = UnitFlags::Consume::Unit;
  flags.spoils = UnitFlags::Spoils::Fly;
  CHECK(StringUtils::formatUnitFlags(flags) ==
        L"on guard, behind, receiving no aid, revealing faction, consuming unit's food, flying battle spoils");
}

TEST_CASE("Unit flag display entries mark changed active flags", "[UnitFlags]")
{
  UnitFlags reportedFlags;
  reportedFlags.guard = true;
  reportedFlags.noaid = true;
  reportedFlags.reveal = UnitFlags::Reveal::Unit;

  UnitFlags afterOrderFlags = reportedFlags;
  afterOrderFlags.avoid = true;
  afterOrderFlags.reveal = UnitFlags::Reveal::Faction;

  const auto entries = StringUtils::getUnitFlagDisplayEntries(afterOrderFlags, reportedFlags);
  REQUIRE(entries.size() == 4);
  const auto& guard = entries[0];
  const auto& avoid = entries[1];
  const auto& noaid = entries[2];
  const auto& reveal = entries[3];
  CHECK(guard.text == L"on guard");
  CHECK_FALSE(guard.changed);
  CHECK_FALSE(guard.removed);
  CHECK(avoid.text == L"avoiding");
  CHECK(avoid.changed);
  CHECK_FALSE(avoid.removed);
  CHECK(noaid.text == L"receiving no aid");
  CHECK_FALSE(noaid.changed);
  CHECK(reveal.text == L"revealing faction");
  CHECK(reveal.changed);
  CHECK_FALSE(reveal.removed);
}

TEST_CASE("Unit flag display retains disabled boolean flags as removed", "[UnitFlags]")
{
  UnitFlags reportedFlags;
  reportedFlags.guard = true;
  UnitFlags afterOrderFlags = reportedFlags;
  afterOrderFlags.guard = false;

  const auto entries = StringUtils::getUnitFlagDisplayEntries(afterOrderFlags, reportedFlags);
  REQUIRE(entries.size() == 1);
  const auto& guard = entries.front();
  CHECK(guard.text == L"on guard");
  CHECK(guard.changed);
  CHECK(guard.removed);
}

TEST_CASE("Unit flag display clears removal styling when reported flags are restored", "[UnitFlags]")
{
  UnitFlags reportedFlags;
  reportedFlags.behind = true;
  UnitFlags afterOrderFlags = reportedFlags;
  afterOrderFlags.behind = false;
  const auto disabledEntries = StringUtils::getUnitFlagDisplayEntries(afterOrderFlags, reportedFlags);
  REQUIRE(disabledEntries.size() == 1);
  const auto& disabledBehind = disabledEntries.front();
  REQUIRE(disabledBehind.removed);

  afterOrderFlags = reportedFlags;

  const auto entries = StringUtils::getUnitFlagDisplayEntries(afterOrderFlags, reportedFlags);
  REQUIRE(entries.size() == 1);
  const auto& behind = entries.front();
  CHECK(behind.text == L"behind");
  CHECK_FALSE(behind.changed);
  CHECK_FALSE(behind.removed);
}

TEST_CASE("Unit flag display omits unset and off states", "[UnitFlags]")
{
  UnitFlags flags;
  flags.reveal = UnitFlags::Reveal::NoArgument;
  flags.consume = UnitFlags::Consume::NoArgument;
  flags.spoils = UnitFlags::Spoils::All;
  CHECK(StringUtils::formatUnitFlags(flags).empty());
  CHECK(StringUtils::getUnitFlagDisplayEntries(flags, flags).empty());
}
