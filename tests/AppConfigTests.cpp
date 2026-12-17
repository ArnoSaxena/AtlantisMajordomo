#include "AppConfig.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <stdexcept>
#include <string>

TEST_CASE("Discovered terrain starts with an unknown movement cost", "[AppConfig][MovementCost]")
{
  AppConfig config(L"unused.config.json");

  CHECK(config.registerRegionType(L"crystal"));
  CHECK(config.getRegionMovementCost(L"crystal") == -1);
  CHECK(config.getRegionMovementCosts().count(L"crystal") == 1);
}

TEST_CASE("Rediscovering terrain preserves its configured movement cost", "[AppConfig][MovementCost]")
{
  AppConfig config(L"unused.config.json");
  config.setRegionMovementCost(L"crystal", 3);

  CHECK_FALSE(config.registerRegionType(L" CRYSTAL "));
  CHECK(config.getRegionMovementCost(L"crystal") == 3);
}

TEST_CASE("Terrain movement costs normalize case and whitespace", "[AppConfig][MovementCost]")
{
  AppConfig config(L"unused.config.json");
  config.setRegionMovementCost(L" FoReSt ", 5);

  CHECK(config.getRegionMovementCost(L"FOREST") == 5);
  CHECK_FALSE(config.registerRegionType(L"forest"));
}

TEST_CASE("Terrain movement cost rejects zero without losing its configured value", "[AppConfig][MovementCost]")
{
  AppConfig config(L"unused.config.json");
  config.setRegionMovementCost(L"forest", 3);

  CHECK_THROWS_AS(config.setRegionMovementCost(L"forest", 0), std::invalid_argument);
  CHECK(config.getRegionMovementCost(L"forest") == 3);
}

TEST_CASE("Terrain movement cost rejects negative values other than unknown", "[AppConfig][MovementCost]")
{
  AppConfig config(L"unused.config.json");

  CHECK_THROWS_AS(config.setRegionMovementCost(L"forest", -2), std::invalid_argument);
}

TEST_CASE("Terrain movement cost can be marked unknown", "[AppConfig][MovementCost]")
{
  AppConfig config(L"unused.config.json");
  config.setRegionMovementCost(L"forest", -1);

  CHECK(config.getRegionMovementCost(L"forest") == -1);
}

TEST_CASE("Creature faction setting defaults to faction 2")
{
  const std::filesystem::path path =
    std::filesystem::temp_directory_path() / L"AtlantisMajordomoCreatureFactionDefault.config.json";
  std::filesystem::remove(path);

  AppConfig config(path.wstring());

  CHECK(config.getCreatureFactionNumber() == 2);
  CHECK(config.save());
  std::filesystem::remove(path);
}

TEST_CASE("Creature faction setting round trips through config serialization")
{
  const std::filesystem::path path =
    std::filesystem::temp_directory_path() / L"AtlantisMajordomoCreatureFactionRoundTrip.config.json";
  std::filesystem::remove(path);

  AppConfig original(path.wstring());
  original.setCreatureFactionNumber(7);
  REQUIRE(original.save());

  AppConfig loaded(path.wstring());
  REQUIRE(loaded.load());
  CHECK(loaded.getCreatureFactionNumber() == 7);
  std::filesystem::remove(path);
}

TEST_CASE("Creature faction setting rejects nonpositive numbers")
{
  AppConfig config;

  CHECK_THROWS_AS(config.setCreatureFactionNumber(0), std::invalid_argument);
  CHECK_THROWS_AS(config.setCreatureFactionNumber(-3), std::invalid_argument);
}

TEST_CASE("Man maintenance rejects zero without changing the configured cost")
{
  AppConfig config(L"unused.config.json");
  config.setMaintenancePerMan(15);

  CHECK_THROWS_AS(config.setMaintenancePerMan(0), std::invalid_argument);
  CHECK(config.getMaintenancePerMan() == 15);
}

TEST_CASE("Man maintenance rejects negative costs")
{
  AppConfig config(L"unused.config.json");

  CHECK_THROWS_AS(config.setMaintenancePerMan(-1), std::invalid_argument);
}

TEST_CASE("Leader maintenance rejects zero without changing the configured cost")
{
  AppConfig config(L"unused.config.json");
  config.setMaintenancePerLeader(60);

  CHECK_THROWS_AS(config.setMaintenancePerLeader(0), std::invalid_argument);
  CHECK(config.getMaintenancePerLeader() == 60);
}

TEST_CASE("Leader maintenance rejects negative costs")
{
  AppConfig config(L"unused.config.json");

  CHECK_THROWS_AS(config.setMaintenancePerLeader(-1), std::invalid_argument);
}

TEST_CASE("Max faction type points defaults to five")
{
  AppConfig config(L"unused.config.json");

  CHECK(config.getMaxFactionTypePoints() == 5);
}

TEST_CASE("Max faction type points accepts zero")
{
  AppConfig config(L"unused.config.json");

  config.setMaxFactionTypePoints(0);

  CHECK(config.getMaxFactionTypePoints() == 0);
}

TEST_CASE("Max faction type points rejects negative values without changing the configured limit")
{
  AppConfig config(L"unused.config.json");
  config.setMaxFactionTypePoints(7);

  CHECK_THROWS_AS(config.setMaxFactionTypePoints(-1), std::invalid_argument);
  CHECK(config.getMaxFactionTypePoints() == 7);
}
