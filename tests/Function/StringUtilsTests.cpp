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
 * File: StringUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Data/Faction.hpp"
#include "Function/StringUtils.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace
{

enum class TestUiSizeProfile
{
  Auto,
  Compact,
  Standard,
  Large
};

} // namespace

TEST_CASE("StringUtils trims a leading byte order mark", "[StringUtils]")
{
  const std::wstring result = StringUtils::trimBom(L"\uFEFFreport");

  CHECK(result == L"report");
}

TEST_CASE("StringUtils leaves a string unchanged when it has no byte order mark", "[StringUtils]")
{
  const std::wstring result = StringUtils::trimBom(L"report");

  CHECK(result == L"report");
}

TEST_CASE("StringUtils trims leading and trailing whitespace", "[StringUtils]")
{
  const std::wstring result = StringUtils::trimWhitespace(L" \t report \r\n");

  CHECK(result == L"report");
}

TEST_CASE("StringUtils trims an all-whitespace string to empty", "[StringUtils]")
{
  const std::wstring result = StringUtils::trimWhitespace(L" \t\r\n ");

  CHECK(result.empty());
}

TEST_CASE("StringUtils trims only spaces tabs and carriage returns", "[StringUtils]")
{
  const std::wstring result = StringUtils::trimSpaceTabOrCR(L"\t \r report \r\t ");

  CHECK(result == L"report");
}

TEST_CASE("StringUtils preserves line feeds when trimming spaces tabs and carriage returns", "[StringUtils]")
{
  const std::wstring result = StringUtils::trimSpaceTabOrCR(L"\nreport\n");

  CHECK(result == L"\nreport\n");
}

TEST_CASE("StringUtils splits comma-separated values and skips empty entries", "[StringUtils]")
{
  const std::vector<std::wstring> values =
    StringUtils::splitByComma(L" SILV, , IRON ,, WOOD ");
  const std::vector<std::wstring> expected{ L"SILV", L"IRON", L"WOOD" };

  const bool matchesExpected = values == expected;
  CHECK(matchesExpected);
}

TEST_CASE("StringUtils returns no values when splitting an empty string", "[StringUtils]")
{
  const std::vector<std::wstring> values = StringUtils::splitByComma(L"");

  CHECK(values.empty());
}

TEST_CASE("StringUtils joins lines with the default CRLF separator", "[StringUtils]")
{
  const std::vector<std::wstring> lines{ L"first", L"second", L"third" };

  const std::wstring result = StringUtils::joinLines(lines);

  CHECK(result == L"first\r\nsecond\r\nthird");
}

TEST_CASE("StringUtils joins lines with a caller-provided separator", "[StringUtils]")
{
  const std::vector<std::wstring> lines{ L"first", L"second" };

  const std::wstring result = StringUtils::joinLines(lines, L" / ");

  CHECK(result == L"first / second");
}

TEST_CASE("StringUtils joins an empty line list to an empty string", "[StringUtils]")
{
  const std::vector<std::wstring> lines;

  const std::wstring result = StringUtils::joinLines(lines);

  CHECK(result.empty());
}

TEST_CASE("StringUtils lowercases a string", "[StringUtils]")
{
  const std::wstring result = StringUtils::toLower(L"MiXeD TEXT 123");

  CHECK(result == L"mixed text 123");
}

TEST_CASE("StringUtils uppercases a string", "[StringUtils]")
{
  const std::wstring result = StringUtils::toUpper(L"MiXeD text 123");

  CHECK(result == L"MIXED TEXT 123");
}

TEST_CASE("StringUtils splits lines and trims spaces tabs and CRLF", "[StringUtils]")
{
  const std::vector<std::wstring> lines =
    StringUtils::splitLines(L" first \r\n \t \nsecond\t\n third");
  const std::vector<std::wstring> expected{ L"first", L"second", L"third" };

  const bool matchesExpected = lines == expected;
  CHECK(matchesExpected);
}

TEST_CASE("StringUtils returns no lines for an empty string", "[StringUtils]")
{
  const std::vector<std::wstring> lines = StringUtils::splitLines(L"");

  CHECK(lines.empty());
}

TEST_CASE("StringUtils normalizes a token by trimming punctuation and uppercasing", "[StringUtils]")
{
  const std::wstring result = StringUtils::normalizeToken(L"  @@iron!!  ");

  CHECK(result == L"IRON");
}

TEST_CASE("StringUtils preserves internal punctuation when normalizing a token", "[StringUtils]")
{
  const std::wstring result = StringUtils::normalizeToken(L"  hard-wood! ");

  CHECK(result == L"HARD-WOOD");
}

TEST_CASE("StringUtils normalizes an all-punctuation token to empty", "[StringUtils]")
{
  const std::wstring result = StringUtils::normalizeToken(L" @#$! ");

  CHECK(result.empty());
}

TEST_CASE("StringUtils parses compact UI size mode without regard to case", "[StringUtils]")
{
  const TestUiSizeProfile result =
    StringUtils::parseUiSizeProfileMode<TestUiSizeProfile>(L"CoMpAcT");

  CHECK(result == TestUiSizeProfile::Compact);
}

TEST_CASE("StringUtils parses standard UI size mode", "[StringUtils]")
{
  const TestUiSizeProfile result =
    StringUtils::parseUiSizeProfileMode<TestUiSizeProfile>(L"standard");

  CHECK(result == TestUiSizeProfile::Standard);
}

TEST_CASE("StringUtils parses large UI size mode", "[StringUtils]")
{
  const TestUiSizeProfile result =
    StringUtils::parseUiSizeProfileMode<TestUiSizeProfile>(L"large");

  CHECK(result == TestUiSizeProfile::Large);
}

TEST_CASE("StringUtils falls back to auto for an unknown UI size mode", "[StringUtils]")
{
  const TestUiSizeProfile result =
    StringUtils::parseUiSizeProfileMode<TestUiSizeProfile>(L"unknown");

  CHECK(result == TestUiSizeProfile::Auto);
}

TEST_CASE("StringUtils falls back to auto for an empty UI size mode", "[StringUtils]")
{
  const TestUiSizeProfile result =
    StringUtils::parseUiSizeProfileMode<TestUiSizeProfile>(L"");

  CHECK(result == TestUiSizeProfile::Auto);
}

TEST_CASE("StringUtils formats a main faction label with its name and number", "[StringUtils]")
{
  const Faction faction(42, L"Test Faction", true);

  const std::wstring result = StringUtils::formatFactionListLabel(faction);

  CHECK(result == L"* Test Faction (42)");
}

TEST_CASE("StringUtils formats a non-main faction label without a marker", "[StringUtils]")
{
  const Faction faction(17, L"Other Faction", false);

  const std::wstring result = StringUtils::formatFactionListLabel(faction);

  CHECK(result == L"Other Faction (17)");
}

TEST_CASE("StringUtils formats an unnamed main faction using its number", "[StringUtils]")
{
  const Faction faction(17, L"", true);

  const std::wstring result = StringUtils::formatFactionListLabel(faction);

  CHECK(result == L"* 17");
}

TEST_CASE("StringUtils parses a trimmed integer", "[StringUtils]")
{
  const int result = StringUtils::parseIntSafe(L"  -42  ");

  CHECK(result == -42);
}

TEST_CASE("StringUtils returns zero when parsing an invalid integer", "[StringUtils]")
{
  const int result = StringUtils::parseIntSafe(L"not a number");

  CHECK(result == 0);
}

TEST_CASE("StringUtils returns zero when parsing an integer that overflows", "[StringUtils]")
{
  const int result = StringUtils::parseIntSafe(L"999999999999999999999");

  CHECK(result == 0);
}

TEST_CASE("StringUtils finds the first integer after a text prefix", "[StringUtils]")
{
  long long value = 0;

  const bool parsed = StringUtils::tryParseLeadingInteger(L"Unit 123 has 4 orders", value);

  CHECK(parsed);
  CHECK(value == 123);
}

TEST_CASE("StringUtils parses a negative integer after a text prefix", "[StringUtils]")
{
  long long value = 0;

  const bool parsed = StringUtils::tryParseLeadingInteger(L"Unit -12", value);

  CHECK(parsed);
  CHECK(value == -12);
}

TEST_CASE("StringUtils leaves the output unchanged when no integer is present", "[StringUtils]")
{
  long long value = 77;

  const bool parsed = StringUtils::tryParseLeadingInteger(L"no numbers", value);

  CHECK_FALSE(parsed);
  CHECK(value == 77);
}

TEST_CASE("StringUtils leaves the output unchanged when the first integer overflows", "[StringUtils]")
{
  long long value = 77;

  const bool parsed =
    StringUtils::tryParseLeadingInteger(L"unit 999999999999999999999999", value);

  CHECK_FALSE(parsed);
  CHECK(value == 77);
}

TEST_CASE("StringUtils formats an RGB color", "[StringUtils]")
{
  const std::array<int, 3> rgb{ 12, 34, 255 };

  const std::wstring result = StringUtils::formatRgbColor(rgb);

  CHECK(result == L"12, 34, 255");
}

TEST_CASE("StringUtils parses RGB components at the inclusive boundaries", "[StringUtils]")
{
  std::array<int, 3> rgb{};

  const bool parsed = StringUtils::tryParseRgbColor(L"0, 127, 255", rgb);
  const std::array<int, 3> expected{ 0, 127, 255 };
  const bool matchesExpected = rgb == expected;

  CHECK(parsed);
  CHECK(matchesExpected);
}

TEST_CASE("StringUtils parses RGB components with surrounding whitespace", "[StringUtils]")
{
  std::array<int, 3> rgb{};

  const bool parsed = StringUtils::tryParseRgbColor(L" 12 , 34, 56 ", rgb);
  const std::array<int, 3> expected{ 12, 34, 56 };
  const bool matchesExpected = rgb == expected;

  CHECK(parsed);
  CHECK(matchesExpected);
}

TEST_CASE("StringUtils rejects an RGB string with the wrong number of components", "[StringUtils]")
{
  std::array<int, 3> rgb{};

  const bool parsed = StringUtils::tryParseRgbColor(L"12, 34", rgb);

  CHECK_FALSE(parsed);
}

TEST_CASE("StringUtils rejects a non-numeric RGB component", "[StringUtils]")
{
  std::array<int, 3> rgb{};

  const bool parsed = StringUtils::tryParseRgbColor(L"12, red, 56", rgb);

  CHECK_FALSE(parsed);
}

TEST_CASE("StringUtils rejects an RGB component below zero", "[StringUtils]")
{
  std::array<int, 3> rgb{};

  const bool parsed = StringUtils::tryParseRgbColor(L"-1, 34, 56", rgb);

  CHECK_FALSE(parsed);
}

TEST_CASE("StringUtils rejects an RGB component above 255", "[StringUtils]")
{
  std::array<int, 3> rgb{};

  const bool parsed = StringUtils::tryParseRgbColor(L"12, 256, 56", rgb);

  CHECK_FALSE(parsed);
}

TEST_CASE("StringUtils converts lone line feeds to CRLF", "[StringUtils]")
{
  const std::wstring result = StringUtils::toCRLF(L"first\nsecond\n");

  CHECK(result == L"first\r\nsecond\r\n");
}

TEST_CASE("StringUtils preserves existing CRLF pairs", "[StringUtils]")
{
  const std::wstring result = StringUtils::toCRLF(L"first\r\nsecond");

  CHECK(result == L"first\r\nsecond");
}

TEST_CASE("StringUtils formats an empty string-integer map", "[StringUtils]")
{
  const std::map<std::wstring, int> values;

  const std::wstring result = StringUtils::formatStringIntMap(values);

  CHECK(result.empty());
}

TEST_CASE("StringUtils formats a string-integer map in key order", "[StringUtils]")
{
  const std::map<std::wstring, int> values{
    { L"WOOD", 20 },
    { L"IRON", 5 }
  };

  const std::wstring result = StringUtils::formatStringIntMap(values);

  CHECK(result == L"IRON:5\r\nWOOD:20");
}

TEST_CASE("StringUtils parses string-integer map entries and skips malformed lines", "[StringUtils]")
{
  const std::map<std::wstring, int> values =
    StringUtils::parseStringIntMap(L" SILV : 10 \r\ninvalid\n:5\nIRON:not-a-number\nGOLD:4");

  REQUIRE(values.size() == 2);
  CHECK(values.at(L"SILV") == 10);
  CHECK(values.at(L"GOLD") == 4);
}

TEST_CASE("StringUtils uses the last occurrence of a duplicate map token", "[StringUtils]")
{
  const std::map<std::wstring, int> values =
    StringUtils::parseStringIntMap(L"IRON:5\nIRON:8");

  REQUIRE(values.size() == 1);
  CHECK(values.at(L"IRON") == 8);
}

TEST_CASE("StringUtils parses an empty string-integer map", "[StringUtils]")
{
  const std::map<std::wstring, int> values = StringUtils::parseStringIntMap(L"");

  CHECK(values.empty());
}
