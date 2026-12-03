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
 * File: TabRefreshUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Function/TabRefreshUtils.hpp"

#include <string>
#include <vector>

TEST_CASE("TabRefreshUtils runs every refresh callback in contract order", "[TabRefreshUtils]")
{
  std::vector<std::wstring> calls;
  const TabRefreshUtils::RefreshCallbacks callbacks{
    [&] { calls.push_back(L"reports"); },
    [&] { calls.push_back(L"map"); },
    [&] { calls.push_back(L"events"); },
    [&] { calls.push_back(L"items"); },
    [&] { calls.push_back(L"skills"); },
    [&] { calls.push_back(L"factions"); },
    [&] { calls.push_back(L"battles"); },
    [&] { calls.push_back(L"trade tax"); },
    [&] { calls.push_back(L"after refresh"); }
  };

  TabRefreshUtils::runRefreshContract(callbacks);

  const std::vector<std::wstring> expectedCalls{
    L"reports",
    L"map",
    L"events",
    L"items",
    L"skills",
    L"factions",
    L"battles",
    L"trade tax",
    L"after refresh"
  };
  const bool callbacksRanInOrder = calls == expectedCalls;
  CHECK(callbacksRanInOrder);
}

TEST_CASE("TabRefreshUtils skips unset callbacks and still runs later callbacks", "[TabRefreshUtils]")
{
  std::vector<std::wstring> calls;
  const TabRefreshUtils::RefreshCallbacks callbacks{
    {},
    [&] { calls.push_back(L"map"); },
    {},
    [&] { calls.push_back(L"items"); },
    {},
    {},
    {},
    {},
    [&] { calls.push_back(L"after refresh"); }
  };

  TabRefreshUtils::runRefreshContract(callbacks);

  const std::vector<std::wstring> expectedCalls{ L"map", L"items", L"after refresh" };
  const bool callbacksRanInOrder = calls == expectedCalls;
  CHECK(callbacksRanInOrder);
}
