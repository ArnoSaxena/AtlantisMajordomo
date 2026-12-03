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
 * File: SkillFormattingUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "Data/AppData.hpp"
#include "Data/Skill.hpp"
#include "Function/SkillFormattingUtils.hpp"

#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{

template<typename Repository>
class EmptyRepositoryMock : public Repository
{
};

class SkillRepositoryMock : public SkillRepository
{
public:
  Skill& addSkill(std::wstring identifierToken, std::wstring name)
  {
    skills.emplace_back(std::move(identifierToken), std::move(name));
    return skills.back();
  }

  const Skill* findByIdentifier(const std::wstring& identifierToken) const override
  {
    for (const Skill& skill : skills)
    {
      if (skill.getIdentifierToken() == identifierToken)
      {
        return &skill;
      }
    }
    return nullptr;
  }

private:
  std::vector<Skill> skills;
};

struct SkillFormattingUtilsFixture
{
  EmptyRepositoryMock<ReportRepository> reports;
  EmptyRepositoryMock<FactionRepository> factions;
  EmptyRepositoryMock<ItemRepository> items;
  SkillRepositoryMock skills;
  EmptyRepositoryMock<RegionRepository> regions;
  EmptyRepositoryMock<UnitRepository> units;
  EmptyRepositoryMock<UnitNewRepository> newUnits;
  EmptyRepositoryMock<BattleRepository> battles;
  EmptyRepositoryMock<EventRepository> events;
  EmptyRepositoryMock<StructureRepository> structures;
  EmptyRepositoryMock<StructInfoRepository> structureInfo;
  EmptyRepositoryMock<OrderRepository> orders;

  AppData appData{
    AppData::Repositories{
      reports,
      factions,
      items,
      skills,
      regions,
      units,
      newUnits,
      battles,
      events,
      structures,
      structureInfo,
      orders
    }
  };
};

} // namespace

TEST_CASE("SkillFormattingUtils formats an empty skill list", "[SkillFormattingUtils]")
{
  const std::map<std::wstring, int> skills;

  const std::wstring result = SkillFormattingUtils::formatSkills(skills);

  CHECK(result.empty());
}

TEST_CASE("SkillFormattingUtils formats a skill with its level and training days", "[SkillFormattingUtils]")
{
  const std::map<std::wstring, int> skills{ { L"MELE", 90 } };

  const std::wstring result = SkillFormattingUtils::formatSkills(skills);

  CHECK(result == L"MELE [MELE] 2 (90)");
}

TEST_CASE("SkillFormattingUtils formats skills in map order separated by commas", "[SkillFormattingUtils]")
{
  const std::map<std::wstring, int> skills{
    { L"RIDE", 30 },
    { L"MELE", 180 }
  };

  const std::wstring result = SkillFormattingUtils::formatSkills(skills);

  CHECK(result == L"MELE [MELE] 3 (180), RIDE [RIDE] 1 (30)");
}

TEST_CASE("SkillFormattingUtils formats an empty prerequisite list", "[SkillFormattingUtils]")
{
  const std::vector<SkillPrerequisite> prerequisites;

  const std::wstring result = SkillFormattingUtils::formatPrerequisites(prerequisites);

  CHECK(result.empty());
}

TEST_CASE("SkillFormattingUtils formats prerequisite lines with CRLF separators", "[SkillFormattingUtils]")
{
  const std::vector<SkillPrerequisite> prerequisites{
    { L"MELE", 2 },
    { L"RIDE", 1 }
  };

  const std::wstring result = SkillFormattingUtils::formatPrerequisites(prerequisites);

  CHECK(result == L"MELE:2\r\nRIDE:1");
}

TEST_CASE("SkillFormattingUtils parses valid prerequisite lines and ignores blanks", "[SkillFormattingUtils]")
{
  const std::vector<SkillPrerequisite> prerequisites =
    SkillFormattingUtils::parsePrerequisites(L" MELE : 2 \r\n\r\nRIDE:1\nMAGI:5");

  REQUIRE(prerequisites.size() == 3);
  const SkillPrerequisite first = prerequisites.at(0);
  const SkillPrerequisite second = prerequisites.at(1);
  const SkillPrerequisite third = prerequisites.at(2);
  CHECK(first.token == L"MELE");
  CHECK(first.requiredLevel == 2);
  CHECK(second.token == L"RIDE");
  CHECK(second.requiredLevel == 1);
  CHECK(third.token == L"MAGI");
  CHECK(third.requiredLevel == 5);
}

TEST_CASE("SkillFormattingUtils parses an empty prerequisite description", "[SkillFormattingUtils]")
{
  const std::vector<SkillPrerequisite> prerequisites =
    SkillFormattingUtils::parsePrerequisites(L"");

  CHECK(prerequisites.empty());
}

TEST_CASE("SkillFormattingUtils rejects prerequisite tokens shorter than three characters", "[SkillFormattingUtils]")
{
  const std::vector<SkillPrerequisite> prerequisites =
    SkillFormattingUtils::parsePrerequisites(L"AB:1");

  CHECK(prerequisites.empty());
}

TEST_CASE("SkillFormattingUtils rejects zero prerequisite levels", "[SkillFormattingUtils]")
{
  const std::vector<SkillPrerequisite> prerequisites =
    SkillFormattingUtils::parsePrerequisites(L"MELE:0");

  CHECK(prerequisites.empty());
}

TEST_CASE("SkillFormattingUtils rejects negative prerequisite levels", "[SkillFormattingUtils]")
{
  const std::vector<SkillPrerequisite> prerequisites =
    SkillFormattingUtils::parsePrerequisites(L"MELE:-1");

  CHECK(prerequisites.empty());
}

TEST_CASE("SkillFormattingUtils rejects malformed prerequisite lines", "[SkillFormattingUtils]")
{
  const std::vector<SkillPrerequisite> prerequisites =
    SkillFormattingUtils::parsePrerequisites(L"ME LE:2");

  CHECK(prerequisites.empty());
}

TEST_CASE("SkillFormattingUtils rejects prerequisite levels that overflow int", "[SkillFormattingUtils]")
{
  const std::vector<SkillPrerequisite> prerequisites =
    SkillFormattingUtils::parsePrerequisites(L"MELE:999999999999999999999999");

  CHECK(prerequisites.empty());
}

TEST_CASE_METHOD(SkillFormattingUtilsFixture, "SkillFormattingUtils returns empty content for an empty skill token", "[SkillFormattingUtils]")
{
  const SkillFormattingUtils::SkillDescriptionContent content =
    SkillFormattingUtils::buildSkillDescriptionContent(appData, L"");

  CHECK_FALSE(content.found);
  CHECK(content.title.empty());
  CHECK(content.description.empty());
  CHECK(content.notFoundMessage.empty());
}

TEST_CASE_METHOD(SkillFormattingUtilsFixture, "SkillFormattingUtils reports a missing skill description", "[SkillFormattingUtils]")
{
  const SkillFormattingUtils::SkillDescriptionContent content =
    SkillFormattingUtils::buildSkillDescriptionContent(appData, L"MELE");

  CHECK_FALSE(content.found);
  CHECK(content.title.empty());
  CHECK(content.description.empty());
  CHECK(content.notFoundMessage == L"No description found for skill 'MELE'.");
}

TEST_CASE_METHOD(SkillFormattingUtilsFixture, "SkillFormattingUtils builds titled content from all available skill levels", "[SkillFormattingUtils]")
{
  Skill& skill = skills.addSkill(L"MELE", L"Melee Combat");
  skill.setLevelData(1, {}, L"First-level description");
  skill.setLevelData(3, {}, L"Third-level description");

  const SkillFormattingUtils::SkillDescriptionContent content =
    SkillFormattingUtils::buildSkillDescriptionContent(appData, L"MELE");

  CHECK(content.found);
  CHECK(content.title == L"Skill Description Melee Combat [MELE]");
  CHECK(content.description == L"First-level description\n\nThird-level description");
  CHECK(content.notFoundMessage.empty());
}

TEST_CASE_METHOD(SkillFormattingUtilsFixture, "SkillFormattingUtils supplies a fallback for an empty skill description", "[SkillFormattingUtils]")
{
  Skill& skill = skills.addSkill(L"MELE", L"Melee Combat");
  skill.setLevelData(1, {}, L"");

  const SkillFormattingUtils::SkillDescriptionContent content =
    SkillFormattingUtils::buildSkillDescriptionContent(appData, L"MELE");

  CHECK(content.found);
  CHECK(content.description == L"No description available.");
}
