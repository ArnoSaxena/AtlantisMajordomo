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
 * File: FactionAttitudeUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>

#include "Data/Faction.hpp"
#include "Function/FactionAttitudeUtils.hpp"

TEST_CASE("FactionAttitudeUtils attitudeToText Hostile")
{
  CHECK(FactionAttitudeUtils::attitudeToText(Faction::Attitude::Hostile) == std::wstring(L"Hostile"));
}

TEST_CASE("FactionAttitudeUtils attitudeToText Unfriendly")
{
  CHECK(FactionAttitudeUtils::attitudeToText(Faction::Attitude::Unfriendly) == std::wstring(L"Unfriendly"));
}

TEST_CASE("FactionAttitudeUtils attitudeToText Neutral")
{
  CHECK(FactionAttitudeUtils::attitudeToText(Faction::Attitude::Neutral) == std::wstring(L"Neutral"));
}

TEST_CASE("FactionAttitudeUtils attitudeToText Friendly")
{
  CHECK(FactionAttitudeUtils::attitudeToText(Faction::Attitude::Friendly) == std::wstring(L"Friendly"));
}

TEST_CASE("FactionAttitudeUtils attitudeToText Ally")
{
  CHECK(FactionAttitudeUtils::attitudeToText(Faction::Attitude::Ally) == std::wstring(L"Ally"));
}

TEST_CASE("FactionAttitudeUtils textToAttitude hostile lowercase")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"hostile") == Faction::Attitude::Hostile);
}

TEST_CASE("FactionAttitudeUtils textToAttitude hostile uppercase")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"HOSTILE") == Faction::Attitude::Hostile);
}

TEST_CASE("FactionAttitudeUtils textToAttitude hostile mixed case")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"Hostile") == Faction::Attitude::Hostile);
}

TEST_CASE("FactionAttitudeUtils textToAttitude unfriendly lowercase")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"unfriendly") == Faction::Attitude::Unfriendly);
}

TEST_CASE("FactionAttitudeUtils textToAttitude unfriendly uppercase")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"UNFRIENDLY") == Faction::Attitude::Unfriendly);
}

TEST_CASE("FactionAttitudeUtils textToAttitude unfriendly mixed case")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"Unfriendly") == Faction::Attitude::Unfriendly);
}

TEST_CASE("FactionAttitudeUtils textToAttitude friendly lowercase")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"friendly") == Faction::Attitude::Friendly);
}

TEST_CASE("FactionAttitudeUtils textToAttitude friendly uppercase")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"FRIENDLY") == Faction::Attitude::Friendly);
}

TEST_CASE("FactionAttitudeUtils textToAttitude friendly mixed case")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"Friendly") == Faction::Attitude::Friendly);
}

TEST_CASE("FactionAttitudeUtils textToAttitude ally lowercase")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"ally") == Faction::Attitude::Ally);
}

TEST_CASE("FactionAttitudeUtils textToAttitude ally uppercase")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"ALLY") == Faction::Attitude::Ally);
}

TEST_CASE("FactionAttitudeUtils textToAttitude ally mixed case")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"Ally") == Faction::Attitude::Ally);
}

TEST_CASE("FactionAttitudeUtils textToAttitude neutral lowercase")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"neutral") == Faction::Attitude::Neutral);
}

TEST_CASE("FactionAttitudeUtils textToAttitude neutral uppercase")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"NEUTRAL") == Faction::Attitude::Neutral);
}

TEST_CASE("FactionAttitudeUtils textToAttitude neutral mixed case")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"Neutral") == Faction::Attitude::Neutral);
}

TEST_CASE("FactionAttitudeUtils textToAttitude default to neutral")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"invalid") == Faction::Attitude::Neutral);
  CHECK(FactionAttitudeUtils::textToAttitude(L"") == Faction::Attitude::Neutral);
  CHECK(FactionAttitudeUtils::textToAttitude(L"unknown") == Faction::Attitude::Neutral);
}

TEST_CASE("FactionAttitudeUtils textToAttitude with leading whitespace")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"  hostile") == Faction::Attitude::Hostile);
  CHECK(FactionAttitudeUtils::textToAttitude(L"  friendly") == Faction::Attitude::Friendly);
}

TEST_CASE("FactionAttitudeUtils textToAttitude with trailing whitespace")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"hostile  ") == Faction::Attitude::Hostile);
  CHECK(FactionAttitudeUtils::textToAttitude(L"ally  ") == Faction::Attitude::Ally);
}

TEST_CASE("FactionAttitudeUtils textToAttitude with both leading and trailing whitespace")
{
  CHECK(FactionAttitudeUtils::textToAttitude(L"  unfriendly  ") == Faction::Attitude::Unfriendly);
  CHECK(FactionAttitudeUtils::textToAttitude(L"  neutral  ") == Faction::Attitude::Neutral);
}

TEST_CASE("FactionAttitudeUtils normalizeAttitudeText hostile")
{
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"hostile") == std::wstring(L"Hostile"));
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"HOSTILE") == std::wstring(L"Hostile"));
}

TEST_CASE("FactionAttitudeUtils normalizeAttitudeText unfriendly")
{
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"unfriendly") == std::wstring(L"Unfriendly"));
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"UNFRIENDLY") == std::wstring(L"Unfriendly"));
}

TEST_CASE("FactionAttitudeUtils normalizeAttitudeText neutral")
{
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"neutral") == std::wstring(L"Neutral"));
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"NEUTRAL") == std::wstring(L"Neutral"));
}

TEST_CASE("FactionAttitudeUtils normalizeAttitudeText friendly")
{
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"friendly") == std::wstring(L"Friendly"));
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"FRIENDLY") == std::wstring(L"Friendly"));
}

TEST_CASE("FactionAttitudeUtils normalizeAttitudeText ally")
{
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"ally") == std::wstring(L"Ally"));
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"ALLY") == std::wstring(L"Ally"));
}

TEST_CASE("FactionAttitudeUtils normalizeAttitudeText with whitespace")
{
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"  hostile  ") == std::wstring(L"Hostile"));
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"  FRIENDLY  ") == std::wstring(L"Friendly"));
}

TEST_CASE("FactionAttitudeUtils normalizeAttitudeText invalid defaults to neutral")
{
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"invalid") == std::wstring(L"Neutral"));
  CHECK(FactionAttitudeUtils::normalizeAttitudeText(L"") == std::wstring(L"Neutral"));
}

TEST_CASE("FactionAttitudeUtils round-trip attitude conversion hostile")
{
  const auto attitude = Faction::Attitude::Hostile;
  const auto text = FactionAttitudeUtils::attitudeToText(attitude);
  const auto converted = FactionAttitudeUtils::textToAttitude(text);
  CHECK(converted == attitude);
}

TEST_CASE("FactionAttitudeUtils round-trip attitude conversion unfriendly")
{
  const auto attitude = Faction::Attitude::Unfriendly;
  const auto text = FactionAttitudeUtils::attitudeToText(attitude);
  const auto converted = FactionAttitudeUtils::textToAttitude(text);
  CHECK(converted == attitude);
}

TEST_CASE("FactionAttitudeUtils round-trip attitude conversion neutral")
{
  const auto attitude = Faction::Attitude::Neutral;
  const auto text = FactionAttitudeUtils::attitudeToText(attitude);
  const auto converted = FactionAttitudeUtils::textToAttitude(text);
  CHECK(converted == attitude);
}

TEST_CASE("FactionAttitudeUtils round-trip attitude conversion friendly")
{
  const auto attitude = Faction::Attitude::Friendly;
  const auto text = FactionAttitudeUtils::attitudeToText(attitude);
  const auto converted = FactionAttitudeUtils::textToAttitude(text);
  CHECK(converted == attitude);
}

TEST_CASE("FactionAttitudeUtils round-trip attitude conversion ally")
{
  const auto attitude = Faction::Attitude::Ally;
  const auto text = FactionAttitudeUtils::attitudeToText(attitude);
  const auto converted = FactionAttitudeUtils::textToAttitude(text);
  CHECK(converted == attitude);
}
