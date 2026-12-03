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
 * File: JsonUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include <array>
#include "Function/JsonUtils.hpp"

TEST_CASE("JsonUtils escapeJsonString escapes double quotes")
{
  const std::wstring result = JsonUtils::escapeJsonString(L"say \"hello\"");
  CHECK(result == L"say \\\"hello\\\"");
}

TEST_CASE("JsonUtils escapeJsonString escapes backslash")
{
  const std::wstring result = JsonUtils::escapeJsonString(L"path\\to\\file");
  CHECK(result == L"path\\\\to\\\\file");
}

TEST_CASE("JsonUtils escapeJsonString escapes newline")
{
  const std::wstring result = JsonUtils::escapeJsonString(L"line1\nline2");
  CHECK(result == L"line1\\nline2");
}

TEST_CASE("JsonUtils escapeJsonString escapes carriage return")
{
  const std::wstring result = JsonUtils::escapeJsonString(L"text\rmore");
  CHECK(result == L"text\\rmore");
}

TEST_CASE("JsonUtils escapeJsonString escapes tab")
{
  const std::wstring result = JsonUtils::escapeJsonString(L"a\tb");
  CHECK(result == L"a\\tb");
}

TEST_CASE("JsonUtils escapeJsonString escapes form feed")
{
  const std::wstring result = JsonUtils::escapeJsonString(L"a\fb");
  CHECK(result == L"a\\fb");
}

TEST_CASE("JsonUtils escapeJsonString escapes backspace")
{
  const std::wstring result = JsonUtils::escapeJsonString(L"a\bb");
  CHECK(result == L"a\\bb");
}

TEST_CASE("JsonUtils escapeJsonString escapes control characters")
{
  const std::wstring result = JsonUtils::escapeJsonString(L"a\x01b\x1Fc");
  CHECK(result.find(L"\\u00") != std::wstring::npos);
}

TEST_CASE("JsonUtils escapeJsonString leaves normal text unchanged")
{
  const std::wstring result = JsonUtils::escapeJsonString(L"hello world");
  CHECK(result == L"hello world");
}

TEST_CASE("JsonUtils escapeJsonString empty string")
{
  const std::wstring result = JsonUtils::escapeJsonString(L"");
  CHECK(result == L"");
}

TEST_CASE("JsonUtils unescapeJsonString unescapes double quote")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"say \\\"hello\\\"", result);
  CHECK(success);
  CHECK(result == L"say \"hello\"");
}

TEST_CASE("JsonUtils unescapeJsonString unescapes backslash")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"path\\\\to\\\\file", result);
  CHECK(success);
  CHECK(result == L"path\\to\\file");
}

TEST_CASE("JsonUtils unescapeJsonString unescapes newline")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"line1\\nline2", result);
  CHECK(success);
  CHECK(result == L"line1\nline2");
}

TEST_CASE("JsonUtils unescapeJsonString unescapes carriage return")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"text\\rmore", result);
  CHECK(success);
  CHECK(result == L"text\rmore");
}

TEST_CASE("JsonUtils unescapeJsonString unescapes tab")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"a\\tb", result);
  CHECK(success);
  CHECK(result == L"a\tb");
}

TEST_CASE("JsonUtils unescapeJsonString unescapes form feed")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"a\\fb", result);
  CHECK(success);
  CHECK(result == L"a\fb");
}

TEST_CASE("JsonUtils unescapeJsonString unescapes backspace")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"a\\bb", result);
  CHECK(success);
  CHECK(result == L"a\bb");
}

TEST_CASE("JsonUtils unescapeJsonString unescapes forward slash")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"a\\/b", result);
  CHECK(success);
  CHECK(result == L"a/b");
}

TEST_CASE("JsonUtils unescapeJsonString unescapes unicode escape")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"\\u0041", result);
  CHECK(success);
  CHECK(result == L"A");
}

TEST_CASE("JsonUtils unescapeJsonString unescapes lowercase hex unicode")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"\\u00e9", result);
  CHECK(success);
  CHECK(result.length() > 0);
}

TEST_CASE("JsonUtils unescapeJsonString leaves normal text unchanged")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"hello world", result);
  CHECK(success);
  CHECK(result == L"hello world");
}

TEST_CASE("JsonUtils unescapeJsonString empty string")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"", result);
  CHECK(success);
  CHECK(result == L"");
}

TEST_CASE("JsonUtils unescapeJsonString rejects invalid escape sequence")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"\\q", result);
  CHECK(!success);
}

TEST_CASE("JsonUtils unescapeJsonString rejects incomplete unicode escape")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"\\u004", result);
  CHECK(!success);
}

TEST_CASE("JsonUtils unescapeJsonString rejects unicode with non-hex digits")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"\\u004G", result);
  CHECK(!success);
}

TEST_CASE("JsonUtils unescapeJsonString rejects trailing backslash")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"text\\", result);
  CHECK(!success);
}

TEST_CASE("JsonUtils unescapeJsonString rejects control characters")
{
  std::wstring result;
  bool success = JsonUtils::unescapeJsonString(L"text\x01more", result);
  CHECK(!success);
}

TEST_CASE("JsonUtils tryParseHex4 parses valid hex digits")
{
  std::uint32_t value = 0;
  bool success = JsonUtils::tryParseHex4(L"0041", 0, value);
  CHECK(success);
  CHECK(value == 0x41);
}

TEST_CASE("JsonUtils tryParseHex4 parses lowercase hex")
{
  std::uint32_t value = 0;
  bool success = JsonUtils::tryParseHex4(L"00ab", 0, value);
  CHECK(success);
  CHECK(value == 0xAB);
}

TEST_CASE("JsonUtils tryParseHex4 parses uppercase hex")
{
  std::uint32_t value = 0;
  bool success = JsonUtils::tryParseHex4(L"00AB", 0, value);
  CHECK(success);
  CHECK(value == 0xAB);
}

TEST_CASE("JsonUtils tryParseHex4 parses maximum value")
{
  std::uint32_t value = 0;
  bool success = JsonUtils::tryParseHex4(L"FFFF", 0, value);
  CHECK(success);
  CHECK(value == 0xFFFF);
}

TEST_CASE("JsonUtils tryParseHex4 parses at offset")
{
  std::uint32_t value = 0;
  bool success = JsonUtils::tryParseHex4(L"xx0041yy", 2, value);
  CHECK(success);
  CHECK(value == 0x41);
}

TEST_CASE("JsonUtils tryParseHex4 rejects insufficient characters")
{
  std::uint32_t value = 0;
  bool success = JsonUtils::tryParseHex4(L"004", 0, value);
  CHECK(!success);
}

TEST_CASE("JsonUtils tryParseHex4 rejects offset too close to end")
{
  std::uint32_t value = 0;
  bool success = JsonUtils::tryParseHex4(L"0041", 2, value);
  CHECK(!success);
}

TEST_CASE("JsonUtils tryParseHex4 rejects non-hex characters")
{
  std::uint32_t value = 0;
  bool success = JsonUtils::tryParseHex4(L"00GH", 0, value);
  CHECK(!success);
}

TEST_CASE("JsonUtils extractJsonFieldValue finds simple string field")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonFieldValue(L"{\"name\":\"John\"}", L"name", value);
  CHECK(success);
  CHECK(value == L"\"John\"");
}

TEST_CASE("JsonUtils extractJsonFieldValue finds numeric field")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonFieldValue(L"{\"age\":30}", L"age", value);
  CHECK(success);
  CHECK(value == L"30");
}

TEST_CASE("JsonUtils extractJsonFieldValue finds object field")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonFieldValue(L"{\"data\":{\"x\":1}}", L"data", value);
  CHECK(success);
  CHECK(value == L"{\"x\":1}");
}

TEST_CASE("JsonUtils extractJsonFieldValue finds array field")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonFieldValue(L"{\"items\":[1,2,3]}", L"items", value);
  CHECK(success);
  CHECK(value == L"[1,2,3]");
}

TEST_CASE("JsonUtils extractJsonFieldValue handles whitespace around value")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonFieldValue(L"{\"name\" : \"John\"}", L"name", value);
  CHECK(success);
  CHECK(value == L"\"John\"");
}

TEST_CASE("JsonUtils extractJsonFieldValue finds field among multiple fields")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonFieldValue(L"{\"first\":1,\"second\":2,\"third\":3}", L"second", value);
  CHECK(success);
  CHECK(value == L"2");
}

TEST_CASE("JsonUtils extractJsonFieldValue rejects missing field")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonFieldValue(L"{\"name\":\"John\"}", L"age", value);
  CHECK(!success);
}

TEST_CASE("JsonUtils extractJsonFieldValue rejects empty JSON")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonFieldValue(L"", L"name", value);
  CHECK(!success);
}

TEST_CASE("JsonUtils extractJsonFieldValue rejects missing colon")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonFieldValue(L"{\"name\"\"John\"}", L"name", value);
  CHECK(!success);
}

TEST_CASE("JsonUtils extractJsonStringField extracts simple string")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonStringField(L"{\"name\":\"John\"}", L"name", value);
  CHECK(success);
  CHECK(value == L"John");
}

TEST_CASE("JsonUtils extractJsonStringField extracts string with spaces")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonStringField(L"{\"name\":\"John Doe\"}", L"name", value);
  CHECK(success);
  CHECK(value == L"John Doe");
}

TEST_CASE("JsonUtils extractJsonStringField extracts escaped string")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonStringField(L"{\"text\":\"say \\\"hello\\\"\"}", L"text", value);
  CHECK(success);
  CHECK(value == L"say \"hello\"");
}

TEST_CASE("JsonUtils extractJsonStringField rejects non-string field")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonStringField(L"{\"age\":30}", L"age", value);
  CHECK(!success);
}

TEST_CASE("JsonUtils extractJsonStringField rejects missing field")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonStringField(L"{\"name\":\"John\"}", L"age", value);
  CHECK(!success);
}

TEST_CASE("JsonUtils extractJsonObjectField extracts simple object")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonObjectField(L"{\"data\":{\"x\":1}}", L"data", value);
  CHECK(success);
  CHECK(value == L"\"x\":1");
}

TEST_CASE("JsonUtils extractJsonObjectField extracts nested object")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonObjectField(L"{\"outer\":{\"inner\":{\"val\":5}}}", L"outer", value);
  CHECK(success);
  CHECK(value.find(L"inner") != std::wstring::npos);
}

TEST_CASE("JsonUtils extractJsonObjectField rejects non-object field")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonObjectField(L"{\"name\":\"John\"}", L"name", value);
  CHECK(!success);
}

TEST_CASE("JsonUtils extractJsonObjectField rejects missing field")
{
  std::wstring value;
  bool success = JsonUtils::extractJsonObjectField(L"{\"data\":{}}", L"missing", value);
  CHECK(!success);
}

TEST_CASE("JsonUtils parseJsonInteger parses simple positive integer")
{
  int value = 0;
  bool success = JsonUtils::parseJsonInteger(L"42", value);
  CHECK(success);
  CHECK(value == 42);
}

TEST_CASE("JsonUtils parseJsonInteger parses negative integer")
{
  int value = 0;
  bool success = JsonUtils::parseJsonInteger(L"-42", value);
  CHECK(success);
  CHECK(value == -42);
}

TEST_CASE("JsonUtils parseJsonInteger parses zero")
{
  int value = 0;
  bool success = JsonUtils::parseJsonInteger(L"0", value);
  CHECK(success);
  CHECK(value == 0);
}

TEST_CASE("JsonUtils parseJsonInteger parses large integer")
{
  int value = 0;
  bool success = JsonUtils::parseJsonInteger(L"1000000", value);
  CHECK(success);
  CHECK(value == 1000000);
}

TEST_CASE("JsonUtils parseJsonInteger handles whitespace")
{
  int value = 0;
  bool success = JsonUtils::parseJsonInteger(L"  42  ", value);
  CHECK(success);
  CHECK(value == 42);
}

TEST_CASE("JsonUtils parseJsonInteger rejects non-numeric")
{
  int value = 0;
  bool success = JsonUtils::parseJsonInteger(L"abc", value);
  CHECK(!success);
}

TEST_CASE("JsonUtils parseJsonInteger rejects empty string")
{
  int value = 0;
  bool success = JsonUtils::parseJsonInteger(L"", value);
  CHECK(!success);
}

TEST_CASE("JsonUtils parseRgbColorArray parses valid RGB")
{
  std::array<int, 3> rgb = {0, 0, 0};
  bool success = JsonUtils::parseRgbColorArray(L"[255,128,64]", rgb);
  CHECK(success);
  CHECK(rgb[0] == 255);
  CHECK(rgb[1] == 128);
  CHECK(rgb[2] == 64);
}

TEST_CASE("JsonUtils parseRgbColorArray parses black")
{
  std::array<int, 3> rgb = {0, 0, 0};
  bool success = JsonUtils::parseRgbColorArray(L"[0,0,0]", rgb);
  CHECK(success);
  CHECK(rgb[0] == 0);
  CHECK(rgb[1] == 0);
  CHECK(rgb[2] == 0);
}

TEST_CASE("JsonUtils parseRgbColorArray parses white")
{
  std::array<int, 3> rgb = {0, 0, 0};
  bool success = JsonUtils::parseRgbColorArray(L"[255,255,255]", rgb);
  CHECK(success);
  CHECK(rgb[0] == 255);
  CHECK(rgb[1] == 255);
  CHECK(rgb[2] == 255);
}

TEST_CASE("JsonUtils parseRgbColorArray handles whitespace")
{
  std::array<int, 3> rgb = {0, 0, 0};
  bool success = JsonUtils::parseRgbColorArray(L"[ 255 , 128 , 64 ]", rgb);
  CHECK(success);
  CHECK(rgb[0] == 255);
  CHECK(rgb[1] == 128);
  CHECK(rgb[2] == 64);
}

TEST_CASE("JsonUtils parseRgbColorArray rejects too few values")
{
  std::array<int, 3> rgb = {0, 0, 0};
  bool success = JsonUtils::parseRgbColorArray(L"[255,128]", rgb);
  CHECK(!success);
}

TEST_CASE("JsonUtils parseRgbColorArray rejects non-numeric")
{
  std::array<int, 3> rgb = {0, 0, 0};
  bool success = JsonUtils::parseRgbColorArray(L"[255,abc,64]", rgb);
  CHECK(!success);
}

TEST_CASE("JsonUtils parseRgbColorArray rejects missing brackets")
{
  std::array<int, 3> rgb = {0, 0, 0};
  bool success = JsonUtils::parseRgbColorArray(L"255,128,64", rgb);
  CHECK(!success);
}

TEST_CASE("JsonUtils parseRgbColorArray rejects empty array")
{
  std::array<int, 3> rgb = {0, 0, 0};
  bool success = JsonUtils::parseRgbColorArray(L"[]", rgb);
  CHECK(!success);
}

TEST_CASE("JsonUtils parseRgbColorArray rejects empty field")
{
  std::array<int, 3> rgb = {0, 0, 0};
  bool success = JsonUtils::parseRgbColorArray(L"[255,,64]", rgb);
  CHECK(!success);
}

TEST_CASE("JsonUtils round-trip escape and unescape string")
{
  const std::wstring original = L"test\"with\\escapes\nand\ttabs";
  const std::wstring escaped = JsonUtils::escapeJsonString(original);
  
  std::wstring unescaped;
  bool success = JsonUtils::unescapeJsonString(escaped, unescaped);
  CHECK(success);
  CHECK(unescaped == original);
}

TEST_CASE("JsonUtils round-trip field extraction and formatting")
{
  const std::wstring json = L"{\"version\":\"1.0\",\"count\":42}";
  
  std::wstring version;
  bool versionSuccess = JsonUtils::extractJsonStringField(json, L"version", version);
  CHECK(versionSuccess);
  CHECK(version == L"1.0");
  
  std::wstring count;
  int countValue = 0;
  bool countSuccess = JsonUtils::extractJsonFieldValue(json, L"count", count);
  CHECK(countSuccess);
  bool parseSuccess = JsonUtils::parseJsonInteger(count, countValue);
  CHECK(parseSuccess);
  CHECK(countValue == 42);
}
