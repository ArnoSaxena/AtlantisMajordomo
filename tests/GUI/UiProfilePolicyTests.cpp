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
 * File: UiProfilePolicyTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "GUI/Common/UiProfilePolicy.hpp"

TEST_CASE("UiProfilePolicy selects compact at the narrow-work-area boundary", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 1366, 1080, 96.0 };

  CHECK(UiProfilePolicy::detectAutoProfile(displayInfo) == UiProfilePolicy::Profile::Compact);
}

TEST_CASE("UiProfilePolicy prioritizes compact height over large width and DPI", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 2560, 768, 192.0 };

  CHECK(UiProfilePolicy::detectAutoProfile(displayInfo) == UiProfilePolicy::Profile::Compact);
}

TEST_CASE("UiProfilePolicy selects large at the wide-work-area boundary", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 2560, 1080, 96.0 };

  CHECK(UiProfilePolicy::detectAutoProfile(displayInfo) == UiProfilePolicy::Profile::Large);
}

TEST_CASE("UiProfilePolicy selects large at the tall-work-area boundary", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 1920, 1440, 96.0 };

  CHECK(UiProfilePolicy::detectAutoProfile(displayInfo) == UiProfilePolicy::Profile::Large);
}

TEST_CASE("UiProfilePolicy selects large at 168 DPI without large work-area dimensions", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 1600, 900, 168.0 };

  CHECK(UiProfilePolicy::detectAutoProfile(displayInfo) == UiProfilePolicy::Profile::Large);
}

TEST_CASE("UiProfilePolicy selects large at 144 DPI when the work area is wide enough", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 1920, 1080, 144.0 };

  CHECK(UiProfilePolicy::detectAutoProfile(displayInfo) == UiProfilePolicy::Profile::Large);
}

TEST_CASE("UiProfilePolicy selects large at 144 DPI when the work area is tall enough", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 1600, 1200, 144.0 };

  CHECK(UiProfilePolicy::detectAutoProfile(displayInfo) == UiProfilePolicy::Profile::Large);
}

TEST_CASE("UiProfilePolicy keeps 144 DPI displays standard when the work area is too small", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 1919, 1080, 144.0 };

  CHECK(UiProfilePolicy::detectAutoProfile(displayInfo) == UiProfilePolicy::Profile::Standard);
}

TEST_CASE("UiProfilePolicy selects standard for ordinary display dimensions", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 1920, 1080, 96.0 };

  CHECK(UiProfilePolicy::detectAutoProfile(displayInfo) == UiProfilePolicy::Profile::Standard);
}

TEST_CASE("UiProfilePolicy resolves automatic requests from display information", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 1366, 1080, 96.0 };

  CHECK(UiProfilePolicy::resolveProfile(UiProfilePolicy::Profile::Auto, displayInfo) ==
        UiProfilePolicy::Profile::Compact);
}

TEST_CASE("UiProfilePolicy preserves an explicitly requested profile", "[UiProfilePolicy]")
{
  const UiProfilePolicy::DisplayInfo displayInfo { 1366, 1080, 96.0 };

  CHECK(UiProfilePolicy::resolveProfile(UiProfilePolicy::Profile::Large, displayInfo) ==
        UiProfilePolicy::Profile::Large);
}

TEST_CASE("UiProfilePolicy scales compact UI metrics below standard", "[UiProfilePolicy]")
{
  CHECK(UiProfilePolicy::getUiScaleFactor(UiProfilePolicy::Profile::Compact) == 0.9);
}

TEST_CASE("UiProfilePolicy keeps standard UI metrics at the baseline scale", "[UiProfilePolicy]")
{
  CHECK(UiProfilePolicy::getUiScaleFactor(UiProfilePolicy::Profile::Standard) == 1.0);
}

TEST_CASE("UiProfilePolicy scales large UI metrics above standard", "[UiProfilePolicy]")
{
  CHECK(UiProfilePolicy::getUiScaleFactor(UiProfilePolicy::Profile::Large) == 1.2);
}

TEST_CASE("UiProfilePolicy scales small map hexes below medium", "[UiProfilePolicy]")
{
  CHECK(UiProfilePolicy::getMapHexScaleFactor(UiProfilePolicy::MapHexProfile::Small) == 1.2);
}

TEST_CASE("UiProfilePolicy keeps medium map hexes at the selected baseline", "[UiProfilePolicy]")
{
  CHECK(UiProfilePolicy::getMapHexScaleFactor(UiProfilePolicy::MapHexProfile::Medium) == 1.4);
}

TEST_CASE("UiProfilePolicy scales large map hexes above medium", "[UiProfilePolicy]")
{
  CHECK(UiProfilePolicy::getMapHexScaleFactor(UiProfilePolicy::MapHexProfile::Large) == 1.6);
}
