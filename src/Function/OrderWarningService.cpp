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
 * File: OrderWarningService.cpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#include "Function/OrderWarningService.hpp"

#include "Data/AppData.hpp"
#include "Data/Commands.hpp"
#include "Data/Faction.hpp"
#include "Data/Item.hpp"
#include "Data/Region.hpp"
#include "Data/Skill.hpp"
#include "Data/Structure.hpp"
#include "Data/Unit.hpp"
#include "Data/UnitNew.hpp"
#include "Function/CommandSimulationService.hpp"
#include "Function/MapUtils.hpp"
#include "Function/OrderParsingUtils.hpp"
#include "Function/OrderBusinessLogic.hpp"
#include "Function/StringUtils.hpp"
#include "Function/UnitCapacityUtils.hpp"

#include <algorithm>
#include <cmath>
#include <cwctype>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
using OrderParsingUtils::isMonthLongOrderLine;
using OrderParsingUtils::extractFormNewUnitBlock;
using OrderParsingUtils::extractFormNewUnitNumbers;
using OrderParsingUtils::filterOrdersIgnoringFormBlocks;
using OrderParsingUtils::tokenizeOrderLine;
using OrderParsingUtils::tryExtractOrderKeywordUpper;
using OrderParsingUtils::tryParseGiveTakeOrder;
using OrderParsingUtils::tryParseIntStrict;
using OrderParsingUtils::tryResolveItemTokenForWarning;
using WarningGiveMode = OrderParsingUtils::WarningGiveMode;
using WarningGiveTakeOrder = OrderParsingUtils::WarningGiveTakeOrder;

using WarningTransportOrder = OrderParsingUtils::TransportOrder;


const Item* findItemByTokenNormalizedForWarning(const AppData& appData, const std::wstring& itemToken)
{
  const std::wstring normalizedToken = StringUtils::normalizeToken(itemToken);
  if (normalizedToken.empty())
  {
    return nullptr;
  }

  if (const Item* exact = appData.itemRepository().findByIdentifierToken(normalizedToken))
  {
    return exact;
  }

  for (std::size_t index = 0; index < appData.itemRepository().size(); ++index)
  {
    const Item& candidate = appData.itemRepository().at(index);
    if (StringUtils::normalizeToken(candidate.getIdentifierToken()) == normalizedToken)
    {
      return &candidate;
    }
  }

  return nullptr;
}

const StructInfo* findStructInfoForStructure(const AppData& appData, const Structure& structure)
{
  return appData.structInfoRepository().findByType(structure.getStructureType());
}

bool tryExtractStructureIdFromOrder(const std::wstring& orderLine,
                                    int& structureId)
{
  std::vector<std::wstring> tokens;
  std::vector<bool> tokenWasQuoted;
  if (!tokenizeOrderLine(orderLine, tokens, tokenWasQuoted) || tokens.empty())
  {
    return false;
  }

  const std::size_t firstArgument = tokens.front() == L"@" ? 2 : 1;
  for (std::size_t index = tokens.size(); index > firstArgument; --index)
  {
    int parsedId = 0;
    if (tryParseIntStrict(tokens[index - 1], parsedId) && parsedId > 0)
    {
      structureId = parsedId;
      return true;
    }
  }

  return false;
}

int getManItemSkillLimitForWarning(const Item& item, const std::wstring& skillToken)
{
  const std::wstring normalizedSkillToken = StringUtils::normalizeToken(skillToken);
  for (const auto& [limitedSkillToken, levelLimit] : item.getSkillsMax())
  {
    if (StringUtils::normalizeToken(limitedSkillToken) == normalizedSkillToken)
    {
      return levelLimit > 0 ? levelLimit : 2;
    }
  }

  const int defaultLimit = item.getDefaultSkillMax();
  return defaultLimit > 0 ? defaultLimit : 2;
}

std::optional<int> resolveUnitSkillLevelLimitForWarning(const AppData& appData,
                                                        const std::map<std::wstring, int>& itemCounts,
                                                        const std::wstring& skillToken)
{
  std::optional<int> lowestLimit;

  for (const auto& [itemToken, amount] : itemCounts)
  {
    if (amount <= 0)
    {
      continue;
    }

    const Item* item = findItemByTokenNormalizedForWarning(appData, itemToken);
    if (!item || !item->isMan())
    {
      continue;
    }

    const int itemLimit = getManItemSkillLimitForWarning(*item, skillToken);
    if (!lowestLimit.has_value())
    {
      lowestLimit = itemLimit;
    }
    else
    {
      lowestLimit = (std::min)(*lowestLimit, itemLimit);
    }
  }

  return lowestLimit;
}

int maxTrainingDaysForLevelLimitForWarning(int level)
{
  if (level <= 0)
  {
    return 0;
  }

  const int clampedLevel = (std::min)(level, Skill::kMaxLevel);
  int maxDaysAtLimit = 0;
  for (int rank = 1; rank <= clampedLevel; ++rank)
  {
    maxDaysAtLimit += rank * 30;
  }

  return maxDaysAtLimit;
}

bool checkStudyPrerequisitesForWarning(const Unit& unit,
                                      const Skill& studiedSkill,
                                      std::vector<SkillPrerequisite>& failedPrerequisites)
{
  failedPrerequisites.clear();

  for (const SkillPrerequisite& prerequisite : studiedSkill.getPrerequisites())
  {
    if (prerequisite.token.empty() || prerequisite.requiredLevel <= 0)
    {
      continue;
    }

    const int knownLevel = Skill::trainingDaysToLevel(unit.getSkillDays(prerequisite.token));
    if (knownLevel < prerequisite.requiredLevel)
    {
      failedPrerequisites.push_back(prerequisite);
    }
  }

  return failedPrerequisites.empty();
}

int countManItemsByTokenForWarning(const AppData& appData,
                                   const std::map<std::wstring, int>& itemCounts,
                                   const std::wstring& requiredToken,
                                   int& totalManCount)
{
  totalManCount = 0;
  int matchingTokenCount = 0;
  const std::wstring normalizedRequiredToken = StringUtils::normalizeToken(requiredToken);

  for (const auto& [itemToken, count] : itemCounts)
  {
    if (count <= 0)
    {
      continue;
    }

    const Item* item = findItemByTokenNormalizedForWarning(appData, itemToken);
    if (!item || !item->isMan())
    {
      continue;
    }

    totalManCount += count;
    if (StringUtils::normalizeToken(item->getIdentifierToken()) == normalizedRequiredToken)
    {
      matchingTokenCount += count;
    }
  }

  return matchingTokenCount;
}

int resolveMageStudyAboveLevel2CapacityForWarning(const AppData& appData, const Unit& unit)
{
  if (unit.getStructureId() == 0)
  {
    return 0;
  }

  const Structure* locationStructure = appData.structureRepository().findByIdAndCoordinates(
    unit.getStructureId(),
    unit.getXCoordinate(),
    unit.getYCoordinate(),
    unit.getZCoordinate());

  if (locationStructure)
  {
    if (const StructInfo* info = findStructInfoForStructure(appData, *locationStructure))
    {
      return info->getMagesCapacity();
    }
  }

  if (!locationStructure)
  {
    return 0;
  }

  const std::wstring normalizedType = StringUtils::normalizeToken(locationStructure->getStructureType());
  int maxCapacity = 0;
  for (std::size_t index = 0; index < appData.structInfoRepository().size(); ++index)
  {
    const StructInfo& candidate = appData.structInfoRepository().at(index);
    if (StringUtils::normalizeToken(candidate.getStructureType()) != normalizedType)
    {
      continue;
    }

    maxCapacity = std::max(maxCapacity, candidate.getMagesCapacity());
  }

  return maxCapacity;
}

bool tryParseStudyOrder(const std::wstring& orderLine, std::wstring& skillOperand)
{
  std::vector<std::wstring> tokens;
  std::vector<bool> tokenWasQuoted;
  if (!tokenizeOrderLine(orderLine, tokens, tokenWasQuoted) || tokens.empty())
  {
    return false;
  }

  std::size_t tokenIndex = 0;
  if (!tokens.front().empty() && tokens.front().front() == L'@')
  {
    if (tokens.front().size() == 1)
    {
      tokenIndex = 1;
    }
    else
    {
      tokens.front().erase(tokens.front().begin());
    }
  }

  if (tokenIndex >= tokens.size() || StringUtils::toUpper(tokens[tokenIndex]) != L"STUDY")
  {
    return false;
  }

  ++tokenIndex;
  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  skillOperand = StringUtils::trimWhitespace(tokens[tokenIndex]);
  return !skillOperand.empty();
}

bool tryParseProduceOrderForWarningImpl(const std::wstring& orderLine,
                                        std::wstring& itemOperand,
                                        bool& hasRequestedAmount,
                                        int& requestedAmount)
{
  itemOperand.clear();
  hasRequestedAmount = false;
  requestedAmount = 0;

  std::vector<std::wstring> tokens;
  std::vector<bool> tokenWasQuoted;
  if (!tokenizeOrderLine(orderLine, tokens, tokenWasQuoted) || tokens.empty())
  {
    return false;
  }

  std::size_t tokenIndex = 0;
  if (!tokens.front().empty() && tokens.front().front() == L'@')
  {
    if (tokens.front().size() == 1)
    {
      tokenIndex = 1;
    }
    else
    {
      tokens.front().erase(tokens.front().begin());
    }
  }

  if (tokenIndex >= tokens.size() || StringUtils::toUpper(tokens[tokenIndex]) != L"PRODUCE")
  {
    return false;
  }

  ++tokenIndex;
  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  int parsedAmount = 0;
  if (tryParseIntStrict(tokens[tokenIndex], parsedAmount) && parsedAmount > 0)
  {
    hasRequestedAmount = true;
    requestedAmount = parsedAmount;
    ++tokenIndex;
  }

  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  itemOperand = StringUtils::trimWhitespace(tokens[tokenIndex]);
  return !itemOperand.empty();
}

template<typename SourceUnit, typename TargetUnit>
bool isWithinTransportRangeForWarning(const SourceUnit& sourceUnit, const TargetUnit& targetUnit,
                                       const std::optional<MapUtils::HorizontalWrap>& wrap)
{
  if (sourceUnit.getZCoordinate() != targetUnit.getZCoordinate())
  {
    return false;
  }

  return MapUtils::hexDistance(sourceUnit.getXCoordinate(),
                              sourceUnit.getYCoordinate(),
                              targetUnit.getXCoordinate(),
                              targetUnit.getYCoordinate(), wrap) <= 2;
}

} // anonymous namespace

// External wrapper with external linkage forwarding to internal implementation.
bool tryParseProduceOrderForWarning(const std::wstring& orderLine,
                                    std::wstring& itemOperand,
                                    bool& hasRequestedAmount,
                                    int& requestedAmount)
{
  return tryParseProduceOrderForWarningImpl(orderLine, itemOperand, hasRequestedAmount, requestedAmount);
}

bool isKnownCastSpell(const AppData& appData,
                      const std::wstring& spellOperand,
                      bool spellOperandWasQuoted)
{
  const std::wstring trimmedOperand = StringUtils::trimWhitespace(spellOperand);
  if (trimmedOperand.empty())
  {
    return false;
  }

  if (!spellOperandWasQuoted)
  {
    return appData.skillRepository().findByIdentifier(trimmedOperand) != nullptr;
  }

  const std::wstring normalizedName = StringUtils::toUpper(trimmedOperand);
  for (std::size_t index = 0; index < appData.skillRepository().size(); ++index)
  {
    const Skill& skill = appData.skillRepository().at(index);
    if (StringUtils::toUpper(StringUtils::trimWhitespace(skill.getName())) == normalizedName)
    {
      return true;
    }
  }

  return false;
}

template <typename UnitType>
void checkCastWarnings(const AppData& appData, UnitType& unit, const std::vector<std::wstring>& orders)
{
  for (const std::wstring& orderLine : orders)
  {
    std::vector<std::wstring> tokens;
    std::vector<bool> tokenWasQuoted;
    if (!tokenizeOrderLine(orderLine, tokens, tokenWasQuoted) || tokens.empty())
    {
      continue;
    }

    std::size_t tokenIndex = 0;
    if (!tokens[tokenIndex].empty() && tokens[tokenIndex][0] == L'@')
    {
      if (tokens[tokenIndex].size() == 1)
      {
        ++tokenIndex;
      }
      else
      {
        tokens[tokenIndex].erase(tokens[tokenIndex].begin());
      }
    }

    if (tokenIndex >= tokens.size() || StringUtils::toUpper(tokens[tokenIndex]) != L"CAST")
    {
      continue;
    }

    ++tokenIndex;
    if (tokenIndex >= tokens.size())
    {
      unit.addWarning(L"CAST: unknown spell");
      continue;
    }

    if (!isKnownCastSpell(appData, tokens[tokenIndex], tokenWasQuoted[tokenIndex]))
    {
      unit.addWarning(L"CAST: unknown spell: " + tokens[tokenIndex]);
    }
  }
}

void checkCastWarningsForMainFaction(AppData& appData, int mainFactionNumber)
{
  auto& unitRepository = appData.unitRepository();
  auto& unitNewRepository = appData.unitNewRepository();

  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    checkCastWarnings(appData, *unit, filterOrdersIgnoringFormBlocks(unit->getOrders()));

    for (const int formUnitNumber : extractFormNewUnitNumbers(unit->getOrders()))
    {
      for (std::size_t newIndex = 0; newIndex < unitNewRepository.size(); ++newIndex)
      {
        const UnitNew& newView = unitNewRepository.at(newIndex);
        if (newView.getOriginUnit() != unit->getUnitNumber() || newView.getUnitNumber() != formUnitNumber)
        {
          continue;
        }

        UnitNew* formUnit = unitNewRepository.findByNumberAndCoordinates(
          newView.getUnitNumber(), newView.getXCoordinate(), newView.getYCoordinate(), newView.getZCoordinate());
        if (formUnit)
        {
          checkCastWarnings(appData, *formUnit, extractFormNewUnitBlock(unit->getOrders(), formUnitNumber));
        }
        break;
      }
    }
  }
}

bool unitHasSkillToken(const Unit& unit, const std::wstring& token)
{
  for (const auto& [unitToken, days] : unit.getSkills())
  {
    if (days > 0 && StringUtils::normalizeToken(unitToken) == token)
    {
      return true;
    }
  }
  return false;
}

void checkCombatWarningsForMainFaction(AppData& appData, int mainFactionNumber)
{
  auto& unitRepository = appData.unitRepository();
  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    for (const std::wstring& orderLine : filterOrdersIgnoringFormBlocks(unit->getOrders()))
    {
      std::wstring skillOperand;
      if (!OrderParsingUtils::tryParseCombatOrder(orderLine, skillOperand))
      {
        continue;
      }

      if (skillOperand.empty())
      {
        unit->addWarning(L"COMBAT: expected one skill token");
        continue;
      }

      const std::wstring skillToken = StringUtils::normalizeToken(skillOperand);
      const Skill* skill = appData.skillRepository().findByIdentifier(skillToken);
      if (!skill)
      {
        unit->addWarning(L"COMBAT: unknown skill " + skillOperand);
        continue;
      }

      if (!unitHasSkillToken(*unit, skillToken))
      {
        unit->addWarning(L"COMBAT: unit does not know skill " + skill->getIdentifierToken());
        continue;
      }

      if (!skill->isMagic())
      {
        unit->addWarning(L"COMBAT: " + skill->getIdentifierToken() + L" is not a magic skill");
      }
    }
  }
}

int resolveBestQualifiedProductionSkillLevelForWarning(const Unit& unit, const Item& producedItem)
{
  int bestLevel = 0;

  for (const auto& [requiredSkillToken, requiredLevel] : producedItem.getProductionSkill())
  {
    const int unitSkillLevel = Skill::trainingDaysToLevel(unit.getSkillDays(requiredSkillToken));
    if (unitSkillLevel >= requiredLevel)
    {
      bestLevel = std::max(bestLevel, unitSkillLevel);
    }
  }

  return bestLevel;
}

int getRegionResourceAmountForWarning(const Region* region, const std::wstring& itemToken)
{
  if (!region)
  {
    return 0;
  }

  const std::wstring normalizedItemToken = StringUtils::normalizeToken(itemToken);
  if (normalizedItemToken.empty())
  {
    return 0;
  }

  int totalAmount = 0;
  for (const auto& [resourceToken, amount] : region->getResources())
  {
    if (amount <= 0)
    {
      continue;
    }

    if (StringUtils::normalizeToken(resourceToken) == normalizedItemToken)
    {
      totalAmount += amount;
    }
  }

  return totalAmount;
}

bool tryResolveRegionalProduceDemandForWarning(const AppData& appData,
                                               const Unit& unit,
                                               const std::wstring& orderLine,
                                               std::wstring& producedItemToken,
                                               int& demandAmount)
{
  producedItemToken.clear();
  demandAmount = 0;

  std::wstring itemOperand;
  bool hasRequestedAmount = false;
  int requestedAmount = 0;
  if (!tryParseProduceOrderForWarning(orderLine, itemOperand, hasRequestedAmount, requestedAmount))
  {
    return false;
  }

  std::wstring resolvedToken;
  if (!tryResolveItemTokenForWarning(appData, itemOperand, false, resolvedToken))
  {
    return false;
  }

  const Item* producedItem = findItemByTokenNormalizedForWarning(appData, resolvedToken);
  if (!producedItem)
  {
    return false;
  }

  if (!producedItem->isResource())
  {
    return false;
  }

  const std::wstring producedTokenNormalized = StringUtils::normalizeToken(producedItem->getIdentifierToken());
  if (producedTokenNormalized.empty())
  {
    return false;
  }

  const auto& productionRequirements = producedItem->getResources();
  bool hasOnlySelfRequirement = !productionRequirements.empty();
  for (const auto& [requirementToken, requirementAmount] : productionRequirements)
  {
    if (requirementAmount <= 0)
    {
      continue;
    }

    if (StringUtils::normalizeToken(requirementToken) != producedTokenNormalized)
    {
      hasOnlySelfRequirement = false;
      break;
    }
  }

  const bool usesUnitIngredients = !productionRequirements.empty() && !hasOnlySelfRequirement;
  if (usesUnitIngredients)
  {
    return false;
  }

  const int manCount = appData.itemRepository().calculateManItemCount(unit.getItems());
  if (manCount <= 0)
  {
    return false;
  }

  const int productionSkillLevel = resolveBestQualifiedProductionSkillLevelForWarning(unit, *producedItem);
  if (productionSkillLevel <= 0)
  {
    return false;
  }

  int estimatedDemand = manCount * productionSkillLevel;

  for (const auto& [helperToken, helperCount] : unit.getItems())
  {
    if (helperCount <= 0)
    {
      continue;
    }

    const Item* helperItem = findItemByTokenNormalizedForWarning(appData, helperToken);
    if (!helperItem)
    {
      continue;
    }

    for (const auto& [helpToken, helpAmount] : helperItem->getProductionHelp())
    {
      if (StringUtils::normalizeToken(helpToken) == producedTokenNormalized)
      {
        const int cappedHelperCount = std::min(manCount, helperCount);
        estimatedDemand += cappedHelperCount * helpAmount;
        break;
      }
    }
  }

  if (hasRequestedAmount)
  {
    estimatedDemand = std::min(estimatedDemand, requestedAmount);
  }

  if (estimatedDemand <= 0)
  {
    return false;
  }

  producedItemToken = producedTokenNormalized;
  demandAmount = estimatedDemand;
  return true;
}

void checkProduceOverproductionWarnings(AppData& appData, int mainFactionNumber)
{
  struct OverproductionBucket
  {
    int resourceAvailable { 0 };
    int demandedAmount { 0 };
    std::set<int> contributingUnitNumbers;
  };

  std::map<std::tuple<int, int, int, std::wstring>, OverproductionBucket> buckets;
  auto& unitRepository = appData.unitRepository();

  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    for (const std::wstring& orderLine : filterOrdersIgnoringFormBlocks(unit->getOrders()))
    {
      std::wstring producedItemToken;
      int demandAmount = 0;
      if (!tryResolveRegionalProduceDemandForWarning(appData,
                                                     *unit,
                                                     orderLine,
                                                     producedItemToken,
                                                     demandAmount))
      {
        continue;
      }

      const auto bucketKey = std::make_tuple(unit->getXCoordinate(),
                                             unit->getYCoordinate(),
                                             unit->getZCoordinate(),
                                             producedItemToken);

      auto bucketIter = buckets.find(bucketKey);
      if (bucketIter == buckets.end())
      {
        OverproductionBucket bucket;
        const Region* region = appData.regionRepository().findByCoordinates(
          unit->getXCoordinate(),
          unit->getYCoordinate(),
          unit->getZCoordinate());
        if (!region)
        {
          region = appData.regionRepository().findByCoordinates(
            unit->getXCoordinate(),
            unit->getYCoordinate());
        }

        bucket.resourceAvailable = getRegionResourceAmountForWarning(region, producedItemToken);
        bucketIter = buckets.emplace(bucketKey, std::move(bucket)).first;
      }

      bucketIter->second.demandedAmount += demandAmount;
      bucketIter->second.contributingUnitNumbers.insert(unit->getUnitNumber());
    }
  }

  for (const auto& [bucketKey, bucket] : buckets)
  {
    (void)bucketKey;
    if (bucket.demandedAmount <= bucket.resourceAvailable)
    {
      continue;
    }

    if (bucket.contributingUnitNumbers.size() <= 1)
    {
      continue;
    }

    for (const int unitNumber : bucket.contributingUnitNumbers)
    {
      Unit* unit = unitRepository.findByNumber(unitNumber);
      if (!unit)
      {
        continue;
      }

      unit->addWarning(L"PRODUCE: contributes to regional overproduction");
    }
  }
}

void checkGiveMenRecipientWarnings(const AppData& appData,
                                   Unit& issuer,
                                   const std::map<std::wstring, int>& recipientItems,
                                   const std::map<std::wstring, int>& recipientSkills,
                                   const std::wstring& itemToken,
                                   int transferredAmount,
                                   const std::wstring& recipientName,
                                   const std::wstring& orderLine)
{
  const Item* item = findItemByTokenNormalizedForWarning(appData, itemToken);
  if (!item || !item->isMan())
  {
    return;
  }

  int totalMen = 0;
  const int leaders = countManItemsByTokenForWarning(appData, recipientItems, L"LEAD", totalMen);
  if (leaders == 1 && totalMen == 1)
  {
    for (const auto& [token, days] : recipientSkills)
    {
      const Skill* skill = appData.skillRepository().findByIdentifier(StringUtils::normalizeToken(token));
      if (days > 0 && skill && skill->isMagic())
      {
        issuer.addWarning(L"GIVE: cannot give men to mage " + recipientName + L": " + orderLine);
        break;
      }
    }
  }
  if (leaders > 0 && itemToken != L"LEAD")
  {
    issuer.addWarning(L"GIVE: cannot give non-LEAD men to LEAD " + recipientName + L": " + orderLine);
  }

  constexpr long long daysPerManItem = 30;
  long long combatDays = 0;
  for (const auto& [token, days] : recipientSkills)
  {
    const std::wstring normalizedToken = StringUtils::normalizeToken(token);
    if (normalizedToken == L"COMB" || normalizedToken == L"COMBAT")
    {
      combatDays = days;
      break;
    }
  }

  if (totalMen <= 0 || combatDays < static_cast<long long>(totalMen) * daysPerManItem)
  {
    return;
  }

  const long long resultingManCount = static_cast<long long>(totalMen) + transferredAmount;
  if (combatDays < resultingManCount * daysPerManItem)
  {
    issuer.addWarning(L"GIVE: COMB would fall below level 1 in " + recipientName
                      + L" (30 days per man item): " + orderLine);
  }
}

bool hasItemsWithoutMen(const AppData& appData, const std::map<std::wstring, int>& counts)
{
  return appData.itemRepository().calculateManItemCount(counts) <= 0
    && std::any_of(counts.begin(), counts.end(), [](const auto& entry) { return entry.second > 0; });
}

using FleetOwnerKey = std::tuple<bool, int, int, int, int>;
using FleetShipCounts = std::map<std::wstring, long long>;

template<typename UnitLike>
FleetShipCounts ownedFleetShips(const AppData& appData, const UnitLike& unit, bool isNew)
{
  FleetShipCounts counts;
  if (isNew)
    return counts;
  const Structure* fleet = appData.structureRepository().findByIdAndCoordinates(
    unit.getStructureId(), unit.getXCoordinate(), unit.getYCoordinate(), unit.getZCoordinate());
  if (!fleet || fleet->getOwnerUnitId() != unit.getUnitNumber())
    return counts;
  for (const auto& [token, count] : fleet->getFleetItems())
    if (count > 0)
      counts[StringUtils::normalizeToken(token)] += count;
  if (!fleet->getFleetItems().empty())
    return counts;
  const StructInfo* info = appData.structInfoRepository().findByType(fleet->getStructureType());
  if (!info || !info->isShip())
    return counts;
  const Item* item = info->getItemIdentifierToken().empty()
    ? appData.itemRepository().findByItemName(fleet->getStructureName())
    : appData.itemRepository().findByIdentifierToken(info->getItemIdentifierToken());
  if (item)
    counts[StringUtils::normalizeToken(item->getIdentifierToken())] = 1;
  return counts;
}

template<typename UnitLike>
bool checkGiveShipWarning(const AppData& appData, UnitLike& issuer, bool issuerIsNew,
                         const Unit* target, const UnitNew* targetNew,
                         const WarningGiveTakeOrder& order, const std::wstring& token,
                         const std::wstring& orderLine,
                         std::map<FleetOwnerKey, FleetShipCounts>& fleets)
{
  const Item* ship = appData.itemRepository().findByIdentifierToken(token);
  // Older datasets may contain ship metadata inferred from a man's or mount's capacity.
  if (ship && (ship->isMan() || ship->isMount()))
    return false;

  const auto keyFor = [](const auto& unit, bool isNew)
  {
    return FleetOwnerKey { isNew, unit.getUnitNumber(), unit.getXCoordinate(),
                          unit.getYCoordinate(), unit.getZCoordinate() };
  };
  const auto sourceKey = keyFor(issuer, issuerIsNew);
  auto source = fleets.find(sourceKey);
  if (source == fleets.end())
    source = fleets.emplace(sourceKey, ownedFleetShips(appData, issuer, issuerIsNew)).first;
  bool isShip = source->second.count(token) > 0 ||
                (ship && (ship->getShipSpeedHexesPerMonth() > 0 || ship->getShipSailingSkillRequired() > 0));
  const auto& definitions = appData.structInfoRepository();
  for (std::size_t index = 0; !isShip && index < definitions.size(); ++index)
  {
    const StructInfo& info = definitions.at(index);
    isShip = info.isShip() && StringUtils::normalizeToken(info.getItemIdentifierToken()) == token;
  }
  if (!isShip)
    return false;
  if (!target && !targetNew)
  {
    if (order.otherUnitIsNew)
      targetNew = appData.unitNewRepository().findByNumberAndCoordinates(
        order.otherUnitNumber, issuer.getXCoordinate(), issuer.getYCoordinate(), issuer.getZCoordinate());
    else
      target = appData.unitRepository().findByNumber(order.otherUnitNumber);
    if ((!target && !targetNew) ||
        (target && (target->getXCoordinate() != issuer.getXCoordinate() ||
                    target->getYCoordinate() != issuer.getYCoordinate() ||
                    target->getZCoordinate() != issuer.getZCoordinate())))
    {
      issuer.addWarning(L"GIVE: fleet recipient not found in the same region: " + orderLine);
      return true;
    }
  }
  const auto targetKey = targetNew ? keyFor(*targetNew, true) : keyFor(*target, false);
  if (targetKey == sourceKey)
    return true;

  const long long available = source->second.count(token) ? source->second.at(token) : 0;
  const long long amount = order.mode == WarningGiveMode::Quantity ? order.quantity
    : order.mode == WarningGiveMode::All ? available
    : (std::max)(0LL, available - order.exceptQuantity);
  if (amount > available)
  {
    issuer.addWarning(L"GIVE: not enough " + token + L" in owned fleet: " + orderLine);
    return true;
  }
  if (amount <= 0)
    return true;

  auto destination = fleets.find(targetKey);
  if (destination == fleets.end())
    destination = fleets.emplace(targetKey, targetNew ? ownedFleetShips(appData, *targetNew, true)
                                                     : ownedFleetShips(appData, *target, false)).first;
  bool hasFlying = ship && ship->getFlyCapacity() > 0;
  bool hasNonFlying = ship && ship->getFlyCapacity() <= 0;
  for (const auto& [existingToken, count] : destination->second)
  {
    const Item* existing = appData.itemRepository().findByIdentifierToken(existingToken);
    if (count <= 0 || !existing)
      continue;
    hasFlying = hasFlying || existing->getFlyCapacity() > 0;
    hasNonFlying = hasNonFlying || existing->getFlyCapacity() <= 0;
  }
  if (hasFlying && hasNonFlying)
    issuer.addWarning(L"GIVE: cannot mix flying and non-flying ships in one fleet: " + orderLine);
  source->second[token] -= amount;
  destination->second[token] += amount;
  return true;
}

void checkGiveTakeWarningsForMainFaction(AppData& appData, int mainFactionNumber)
{
  std::map<FleetOwnerKey, FleetShipCounts> fleets;
  std::map<int, Unit*> mainUnits;
  std::map<int, std::map<std::wstring, int>> availableByUnit;
  std::map<std::tuple<bool, int, int, int, int>, std::map<std::wstring, int>> otherRecipientCounts;

  auto& unitRepository = appData.unitRepository();
  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    mainUnits[unit->getUnitNumber()] = unit;

    std::map<std::wstring, int> normalizedCounts;
    for (const auto& [token, amount] : unit->getItems())
    {
      if (amount <= 0)
      {
        continue;
      }

      const std::wstring normalizedToken = StringUtils::normalizeToken(token);
      if (!normalizedToken.empty())
      {
        normalizedCounts[normalizedToken] += amount;
      }
    }

    availableByUnit[unit->getUnitNumber()] = std::move(normalizedCounts);
  }

  for (const auto& [unitNumber, unit] : mainUnits)
  {
    if (!unit)
    {
      continue;
    }

    for (const std::wstring& orderLine : filterOrdersIgnoringFormBlocks(unit->getOrders()))
    {
      WarningGiveTakeOrder parsedOrder;
      OrderParsingUtils::GiveTakeParseError parseError;
      if (!tryParseGiveTakeOrder(orderLine, parsedOrder, &parseError))
      {
        if (!parsedOrder.isTake && parseError == OrderParsingUtils::GiveTakeParseError::MissingItem)
        {
          unit->addWarning(L"GIVE: missing item after quantity or ALL: " + orderLine);
        }
        continue;
      }

      const Unit* targetUnit = nullptr;
      const UnitNew* targetNewUnit = nullptr;
      if (!parsedOrder.isTake)
      {
        if (parsedOrder.otherUnitIsNew)
        {
          targetNewUnit = appData.unitNewRepository().findByNumberAndCoordinates(
            parsedOrder.otherUnitNumber,
            unit->getXCoordinate(),
            unit->getYCoordinate(),
            unit->getZCoordinate());
          if (!targetNewUnit)
          {
            unit->addWarning(L"GIVE: target NEW unit " + std::to_wstring(parsedOrder.otherUnitNumber)
                             + L" not found in the same region: " + orderLine);
            continue;
          }
        }
        else
        {
          targetUnit = unitRepository.findByNumber(parsedOrder.otherUnitNumber);
          if (!targetUnit)
          {
            unit->addWarning(L"GIVE: target unit " + std::to_wstring(parsedOrder.otherUnitNumber)
                             + L" not found in the report: " + orderLine);
            continue;
          }
          if (targetUnit->getXCoordinate() != unit->getXCoordinate()
              || targetUnit->getYCoordinate() != unit->getYCoordinate()
              || targetUnit->getZCoordinate() != unit->getZCoordinate())
          {
            unit->addWarning(L"GIVE: target unit " + std::to_wstring(parsedOrder.otherUnitNumber)
                             + L" is not in the same region: " + orderLine);
            continue;
          }
        }
      }

      std::wstring resolvedToken;
      if (!tryResolveItemTokenForWarning(appData,
                                         parsedOrder.itemOperand,
                                         parsedOrder.itemOperandWasQuoted,
                                         resolvedToken))
      {
        continue;
      }

      if (!parsedOrder.isTake && checkGiveShipWarning(
            appData, *unit, false, targetUnit, targetNewUnit, parsedOrder, resolvedToken, orderLine, fleets))
        continue;

      int sourceUnitNumber = unitNumber;
      int destinationUnitNumber = parsedOrder.otherUnitNumber;
      if (parsedOrder.isTake)
      {
        sourceUnitNumber = parsedOrder.otherUnitNumber;
        destinationUnitNumber = unitNumber;
      }

      auto sourceIt = parsedOrder.isTake && parsedOrder.otherUnitIsNew
        ? availableByUnit.end() : availableByUnit.find(sourceUnitNumber);
      if (sourceIt == availableByUnit.end())
      {
        const std::wstring sourceName = (parsedOrder.otherUnitIsNew ? L"NEW unit " : L"unit ")
          + std::to_wstring(sourceUnitNumber);
        const Unit* sourceUnit = parsedOrder.otherUnitIsNew ? nullptr : unitRepository.findByNumber(sourceUnitNumber);
        if (parsedOrder.otherUnitIsNew && !appData.unitNewRepository().findByNumberAndCoordinates(
              parsedOrder.otherUnitNumber, unit->getXCoordinate(), unit->getYCoordinate(), unit->getZCoordinate()))
        {
          unit->addWarning(L"TAKE: source " + sourceName + L" not found in the same region: " + orderLine);
        }
        else if (!parsedOrder.otherUnitIsNew && !sourceUnit)
        {
          unit->addWarning(L"TAKE: source " + sourceName + L" not found in the report: " + orderLine);
        }
        else if (sourceUnit && sourceUnit->getFactionNumber() != mainFactionNumber)
        {
          unit->addWarning(L"TAKE: source " + sourceName + L" is not in the main faction: " + orderLine);
        }
        else
        {
          unit->addWarning(L"TAKE: inventory of source " + sourceName + L" is unavailable for checking: " + orderLine);
        }
        continue;
      }

      std::map<std::wstring, int>& sourceCounts = sourceIt->second;
      const int availableAmount = sourceCounts.count(resolvedToken) > 0 ? sourceCounts[resolvedToken] : 0;

      int transferAmount = 0;
      bool invalidAmount = false;
      switch (parsedOrder.mode)
      {
        case WarningGiveMode::Quantity:
          transferAmount = parsedOrder.quantity;
          invalidAmount = availableAmount < transferAmount;
          break;
        case WarningGiveMode::All:
          transferAmount = availableAmount;
          break;
        case WarningGiveMode::AllExcept:
          transferAmount = (std::max)(0, availableAmount - parsedOrder.exceptQuantity);
          break;
      }

      if (invalidAmount)
      {
        const std::wstring description = parsedOrder.isTake
          ? L"TAKE: not enough " + resolvedToken + L" in unit " + std::to_wstring(sourceUnitNumber)
          : L"not enough " + resolvedToken + L" to give to "
              + (parsedOrder.otherUnitIsNew ? L"NEW unit " : L"unit ")
              + std::to_wstring(destinationUnitNumber);
        unit->addWarning(description + L" (requested " + std::to_wstring(transferAmount)
                         + L", available " + std::to_wstring(availableAmount) + L")"
                         + (parsedOrder.isTake ? L": " + orderLine : L""));
        continue;
      }

      if (transferAmount <= 0)
      {
        continue;
      }

      auto destinationIt = !parsedOrder.isTake && parsedOrder.otherUnitIsNew
        ? availableByUnit.end() : availableByUnit.find(destinationUnitNumber);
      std::map<std::wstring, int>* destinationCounts =
        destinationIt != availableByUnit.end() ? &destinationIt->second : nullptr;
      if (!parsedOrder.isTake && !destinationCounts)
      {
        const auto key = std::make_tuple(parsedOrder.otherUnitIsNew, destinationUnitNumber,
                                        unit->getXCoordinate(), unit->getYCoordinate(), unit->getZCoordinate());
        const auto& reportedItems = targetNewUnit ? targetNewUnit->getItems() : targetUnit->getItems();
        destinationCounts = &otherRecipientCounts.try_emplace(key, reportedItems).first->second;
      }

      if (!parsedOrder.isTake && (targetNewUnit || destinationUnitNumber != unitNumber))
      {
        const auto& recipientSkills = targetNewUnit ? targetNewUnit->getSkills() : targetUnit->getSkills();
        const std::wstring recipientName = (targetNewUnit ? L"NEW unit " : L"unit ")
          + std::to_wstring(destinationUnitNumber);
        checkGiveMenRecipientWarnings(appData, *unit, *destinationCounts, recipientSkills,
                                      resolvedToken, transferAmount, recipientName, orderLine);
      }

      const int remainingAmount = availableAmount - transferAmount;
      if (remainingAmount > 0)
      {
        sourceCounts[resolvedToken] = remainingAmount;
      }
      else
      {
        sourceCounts.erase(resolvedToken);
      }

      if (destinationCounts)
      {
        (*destinationCounts)[resolvedToken] += transferAmount;
      }
    }
  }

  for (const auto& entry : mainUnits)
  {
    Unit* unit = entry.second;
    if (hasItemsWithoutMen(appData, Commands::calculateAfterCommandItemCountsForUnit(appData, *unit)))
    {
      unit->addWarning(L"unit has items but no men");
    }
  }

  auto& newUnitRepository = appData.unitNewRepository();
  for (std::size_t index = 0; index < newUnitRepository.size(); ++index)
  {
    const UnitNew& view = newUnitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }
    UnitNew* newUnit = newUnitRepository.findByNumberAndCoordinates(
      view.getUnitNumber(), view.getXCoordinate(), view.getYCoordinate(), view.getZCoordinate());
    const Unit* origin = unitRepository.findByNumber(view.getOriginUnit());
    if (newUnit && origin)
    {
      for (const auto& orderLine : extractFormNewUnitBlock(origin->getOrders(), view.getUnitNumber()))
      {
        WarningGiveTakeOrder parsed;
        std::wstring token;
        if (tryParseGiveTakeOrder(orderLine, parsed) && !parsed.isTake &&
            tryResolveItemTokenForWarning(appData, parsed.itemOperand, parsed.itemOperandWasQuoted, token))
          checkGiveShipWarning(appData, *newUnit, true, nullptr, nullptr, parsed, token, orderLine, fleets);
      }
    }
    if (newUnit && hasItemsWithoutMen(
          appData, Commands::calculateAfterCommandItemCountsForUnitNew(appData, *newUnit)))
    {
      newUnit->addWarning(L"unit has items but no men");
    }
  }
}

void checkTransportWarningsForMainFaction(AppData& appData, int mainFactionNumber)
{
  auto& unitRepository = appData.unitRepository();
  auto& unitNewRepository = appData.unitNewRepository();
  std::map<int, std::optional<MapUtils::HorizontalWrap>> wraps;

  const auto checkOrders = [&](auto& unit, bool isNewUnit, const std::vector<std::wstring>& orders)
  {
    for (const std::wstring& orderLine : orders)
    {
      WarningTransportOrder parsedOrder;
      if (!OrderParsingUtils::tryParseTransportOrder(orderLine, parsedOrder))
      {
        continue;
      }

      const std::wstring prefix = parsedOrder.isDistribute ? L"DISTRIBUTE: " : L"TRANSPORT: ";
      const bool sourceIsQuartermaster =
        !isNewUnit && OrderBusinessLogic::isQualifiedQuartermaster(appData, unit.getUnitNumber());
      if (parsedOrder.isDistribute && !sourceIsQuartermaster)
      {
        unit.addWarning(prefix + L"issuing unit is not a quartermaster");
      }

      const int z = unit.getZCoordinate();
      auto wrap = wraps.find(z);
      if (wrap == wraps.end())
      {
        wrap = wraps.emplace(z, MapUtils::findHorizontalWrap(appData.regionRepository(), z)).first;
      }

      if (parsedOrder.targetIsNewUnit)
      {
        std::vector<const UnitNew*> candidateTargets;
        for (std::size_t newIndex = 0; newIndex < unitNewRepository.size(); ++newIndex)
        {
          const UnitNew& candidate = unitNewRepository.at(newIndex);
          if (candidate.getUnitNumber() != parsedOrder.targetUnitNumber)
          {
            continue;
          }

          candidateTargets.push_back(&candidate);
        }

        if (candidateTargets.empty())
        {
          unit.addWarning(prefix + L"target NEW unit does not exist");
          continue;
        }

        if (!parsedOrder.isDistribute)
        {
          unit.addWarning(prefix + L"target NEW unit is not a quartermaster");
        }

        bool anyTargetInRange = false;
        for (const UnitNew* candidate : candidateTargets)
        {
          if (candidate && isWithinTransportRangeForWarning(unit, *candidate, wrap->second))
          {
            anyTargetInRange = true;
            break;
          }
        }

        if (!anyTargetInRange)
        {
          unit.addWarning(prefix + L"target NEW unit is out of range");
        }

        continue;
      }

      const Unit* targetUnit = unitRepository.findByNumber(parsedOrder.targetUnitNumber);
      if (!targetUnit)
      {
        unit.addWarning(prefix + L"target unit does not exist");
        continue;
      }

      const bool targetIsQuartermaster =
        OrderBusinessLogic::isQualifiedQuartermaster(appData, targetUnit->getUnitNumber());
      if (!parsedOrder.isDistribute && !targetIsQuartermaster)
      {
        unit.addWarning(prefix + L"target unit is not a quartermaster");
      }
      else if (parsedOrder.isDistribute && targetIsQuartermaster)
      {
        unit.addWarning(prefix + L"target unit is a quartermaster; use TRANSPORT");
      }

      if (!isWithinTransportRangeForWarning(unit, *targetUnit, wrap->second))
      {
        unit.addWarning(prefix + L"target unit is out of range");
      }
    }
  };

  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (unit)
    {
      checkOrders(*unit, false, filterOrdersIgnoringFormBlocks(unit->getOrders()));
    }
  }

  for (std::size_t index = 0; index < unitNewRepository.size(); ++index)
  {
    const UnitNew& view = unitNewRepository.at(index);
    const Unit* origin = unitRepository.findByNumber(view.getOriginUnit());
    const int faction = view.getFactionNumber() > 0
      ? view.getFactionNumber()
      : origin ? origin->getFactionNumber() : 0;
    if (!origin || faction != mainFactionNumber)
    {
      continue;
    }

    UnitNew* unit = unitNewRepository.findByNumberAndCoordinates(
      view.getUnitNumber(), view.getXCoordinate(), view.getYCoordinate(), view.getZCoordinate());
    if (unit)
    {
      checkOrders(*unit, true, extractFormNewUnitBlock(origin->getOrders(), view.getUnitNumber()));
    }
  }
}

void checkStudyWarningsForMainFaction(AppData& appData, int mainFactionNumber)
{
  auto& unitRepository = appData.unitRepository();
  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    std::map<std::wstring, int> estimatedCounts =
      Commands::calculateAfterCommandItemCountsForUnitExcludingStudy(appData, *unit);

    int estimatedSilver = 0;
    const auto estimatedSilverIt = estimatedCounts.find(L"SILV");
    if (estimatedSilverIt != estimatedCounts.end())
    {
      estimatedSilver = estimatedSilverIt->second;
    }

    int manCount = appData.itemRepository().calculateManItemCount(estimatedCounts);
    if (manCount <= 0)
    {
      // Keep warning behavior aligned with simulation when man metadata is incomplete.
      if (!estimatedCounts.empty())
      {
        manCount = 1;
      }
      else
      {
        continue;
      }
    }

    std::map<std::wstring, int> estimatedSkillDays = unit->getSkills();

    for (const std::wstring& orderLine : filterOrdersIgnoringFormBlocks(unit->getOrders()))
    {
      std::wstring skillOperand;
      if (!tryParseStudyOrder(orderLine, skillOperand))
      {
        continue;
      }

      OrderParsingUtils::StudySkill studySkill;
      if (!OrderParsingUtils::tryResolveStudySkill(appData, skillOperand, studySkill))
      {
        unit->addWarning(L"STUDY: syntax error: expected an exact skill token, got " + skillOperand);
        continue;
      }

      const std::wstring& resolvedSkillToken = studySkill.token;
      const Skill* skillObj = studySkill.definition;

      std::vector<SkillPrerequisite> failedPrerequisites;
      if (skillObj && !checkStudyPrerequisitesForWarning(*unit,
                                            *skillObj,
                                            failedPrerequisites))
      {
        std::wstring failedPrerequisitesText;
        for (std::size_t prerequisiteIndex = 0; prerequisiteIndex < failedPrerequisites.size(); ++prerequisiteIndex)
        {
          if (prerequisiteIndex > 0)
          {
            failedPrerequisitesText += L", ";
          }

          failedPrerequisitesText += failedPrerequisites[prerequisiteIndex].token +
                                     L" " +
                                     std::to_wstring(failedPrerequisites[prerequisiteIndex].requiredLevel);
        }

        unit->addWarning(L"prerequisites not met for STUDY " + resolvedSkillToken + L": " + failedPrerequisitesText);
        continue;
      }

      const int currentDays = estimatedSkillDays.count(resolvedSkillToken) > 0 ? estimatedSkillDays[resolvedSkillToken] : 0;
      const int proposedDays = currentDays + 30;
      const int proposedLevel = Skill::trainingDaysToLevel(proposedDays);

      if (skillObj && skillObj->isMagic())
      {
        int totalManCount = 0;
        const int leadManCount = countManItemsByTokenForWarning(appData, estimatedCounts, L"LEAD", totalManCount);

        if (appData.getLeaderMages())
        {
          if (!(totalManCount == 1 && leadManCount == 1))
          {
            unit->addWarning(L"magic STUDY requires a single LEAD mage");
          }
        }
        else
        {
          if (totalManCount > 1)
          {
            unit->addWarning(L"magic STUDY requires a single mage item");
          }
        }

        if (proposedLevel > 2)
        {
          const int buildingMageCapacity = resolveMageStudyAboveLevel2CapacityForWarning(appData, *unit);
          if (buildingMageCapacity <= 0)
          {
            unit->addWarning(L"magic STUDY above level 2 requires a structure with mage-study capacity");
          }
        }
      }

      const int studyCost = studySkill.studyCost;
      if (studyCost <= 0)
      {
        continue;
      }

      const int totalStudyCost = manCount * studyCost;
      const int silverAfterStudy = estimatedSilver - totalStudyCost;
      if (silverAfterStudy < 0)
      {
        unit->addWarning(L"not enough silver for STUDY " + resolvedSkillToken);
        estimatedSilver = 0;
      }
      else
      {
        estimatedSilver = silverAfterStudy;
      }

      const std::optional<int> unitLevelLimit = resolveUnitSkillLevelLimitForWarning(appData,
                                                                                      estimatedCounts,
                                                                                      resolvedSkillToken);

      if (unitLevelLimit.has_value())
      {
        const int cappedDays = maxTrainingDaysForLevelLimitForWarning(*unitLevelLimit);
        if (proposedDays > cappedDays)
        {
          if (currentDays >= cappedDays)
          {
            unit->addWarning(L"skill limit exceeded for STUDY " + resolvedSkillToken);
          }
          estimatedSkillDays[resolvedSkillToken] = (std::max)(currentDays, (std::min)(proposedDays, cappedDays));
        }
        else
        {
          estimatedSkillDays[resolvedSkillToken] = proposedDays;
        }
      }
      else
      {
        estimatedSkillDays[resolvedSkillToken] = proposedDays;
      }
    }
  }

  auto& unitNewRepository = appData.unitNewRepository();
  for (std::size_t index = 0; index < unitNewRepository.size(); ++index)
  {
    const UnitNew& unitNewView = unitNewRepository.at(index);
    UnitNew* unitNew = unitNewRepository.findByNumberAndCoordinates(
      unitNewView.getUnitNumber(),
      unitNewView.getXCoordinate(),
      unitNewView.getYCoordinate(),
      unitNewView.getZCoordinate());
    if (!unitNew)
    {
      continue;
    }

    if (unitNew->getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    const std::map<std::wstring, int> estimatedCounts =
      Commands::calculateAfterCommandItemCountsForUnitNewExcludingStudy(appData, *unitNew);

    int estimatedSilver = 0;
    const auto estimatedSilverIt = estimatedCounts.find(L"SILV");
    if (estimatedSilverIt != estimatedCounts.end())
    {
      estimatedSilver = estimatedSilverIt->second;
    }

    int manCount = appData.itemRepository().calculateManItemCount(estimatedCounts);
    if (manCount <= 0)
    {
      if (!estimatedCounts.empty())
      {
        manCount = 1;
      }
      else
      {
        continue;
      }
    }

    const std::vector<Order>* orders =
      appData.orderRepository().getOrdersForUnit(unitNew->getUnitNumber(), true);
    if (!orders)
    {
      continue;
    }

    for (const Order& order : *orders)
    {
      if (order.getXCoordinate() != unitNew->getXCoordinate()
          || order.getYCoordinate() != unitNew->getYCoordinate()
          || order.getZCoordinate() != unitNew->getZCoordinate())
      {
        continue;
      }

      std::wstring skillOperand;
      if (!tryParseStudyOrder(order.getFullOrderText(), skillOperand))
      {
        continue;
      }

      OrderParsingUtils::StudySkill studySkill;
      if (!OrderParsingUtils::tryResolveStudySkill(appData, skillOperand, studySkill))
      {
        unitNew->addWarning(L"STUDY: syntax error: expected an exact skill token, got " + skillOperand);
        continue;
      }

      const std::wstring& resolvedSkillToken = studySkill.token;
      const int studyCost = studySkill.studyCost;
      if (studyCost <= 0)
      {
        continue;
      }

      const int totalStudyCost = manCount * studyCost;
      const int silverAfterStudy = estimatedSilver - totalStudyCost;
      if (silverAfterStudy < 0)
      {
        unitNew->addWarning(L"not enough silver for STUDY " + resolvedSkillToken);
        estimatedSilver = 0;
      }
      else
      {
        estimatedSilver = silverAfterStudy;
      }
    }
  }
}

void checkTeachWarningsForMainFaction(AppData& appData, int mainFactionNumber)
{
  auto& unitRepository = appData.unitRepository();
  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    // Check for TEACH commands
    for (const std::wstring& orderLine : filterOrdersIgnoringFormBlocks(unit->getOrders()))
    {
      std::vector<std::wstring> tokens;
      std::vector<bool> tokenWasQuoted;
      if (!tokenizeOrderLine(orderLine, tokens, tokenWasQuoted) || tokens.empty())
      {
        continue;
      }

      std::wstring keyword;
      if (!tryExtractOrderKeywordUpper(orderLine, keyword) || keyword != L"TEACH")
      {
        continue;
      }

      std::vector<std::pair<int, bool>> studentUnitNumbers;
      if (!OrderParsingUtils::tryParseTeachOrder(orderLine, studentUnitNumbers))
      {
        const bool noOperands = tokens.size() == 1 || (tokens.size() == 2 && tokens.front() == L"@");
        unit->addWarning(noOperands ? L"TEACH: no student units specified"
                                    : L"TEACH: no valid student unit numbers specified");
        continue;
      }

      // Get teacher's items
      std::map<std::wstring, int> teacherEstimatedCounts =
        Commands::calculateAfterCommandItemCountsForUnit(appData, *unit);

      int teacherManCount = appData.itemRepository().calculateManItemCount(teacherEstimatedCounts);
      if (teacherManCount <= 0)
      {
        if (!teacherEstimatedCounts.empty())
        {
          teacherManCount = 1;
        }
        else
        {
          unit->addWarning(L"TEACH: unit has no items to teach with");
          continue;
        }
      }

      // Check onlyLeaderCanTeach setting
      if (appData.getOnlyLeaderCanTeach())
      {
        bool hasLeadItem = false;
        for (const auto& [itemToken, amount] : teacherEstimatedCounts)
        {
          if (amount > 0)
          {
            const std::wstring normalizedToken = StringUtils::normalizeToken(itemToken);
            const Item* itemDef = appData.itemRepository().findByIdentifierToken(normalizedToken);
            if (!itemDef)
            {
              // Search by normalized name
              for (std::size_t i = 0; i < appData.itemRepository().size(); ++i)
              {
                const Item& candidate = appData.itemRepository().at(i);
                if (StringUtils::normalizeToken(candidate.getIdentifierToken()) == normalizedToken)
                {
                  itemDef = &candidate;
                  break;
                }
              }
            }
            if (itemDef && itemDef->isMan() && normalizedToken == L"LEAD")
            {
              hasLeadItem = true;
              break;
            }
          }
        }
        if (!hasLeadItem)
        {
          unit->addWarning(L"TEACH: unit does not have LEAD items, cannot teach");
          continue;
        }
      }

      int totalStudentManCount = 0;
      std::set<std::pair<int, bool>> seenStudents;
      for (const auto& [studentNumber, studentIsNew] : studentUnitNumbers)
      {
        if (!seenStudents.emplace(studentNumber, studentIsNew).second)
        {
          continue;
        }
        const Unit* studentUnit = studentIsNew ? nullptr : unitRepository.findByNumber(studentNumber);
        const UnitNew* studentNew = studentIsNew
          ? appData.unitNewRepository().findByNumberAndCoordinates(
              studentNumber, unit->getXCoordinate(), unit->getYCoordinate(), unit->getZCoordinate())
          : nullptr;
        if ((!studentUnit && !studentNew) ||
            (studentUnit && (studentUnit->getXCoordinate() != unit->getXCoordinate() ||
                             studentUnit->getYCoordinate() != unit->getYCoordinate() ||
                             studentUnit->getZCoordinate() != unit->getZCoordinate())))
        {
          const std::wstring studentName = (studentIsNew ? L"NEW " : L"") + std::to_wstring(studentNumber);
          unit->addWarning(L"TEACH: student unit " + studentName + L" not found");
          continue;
        }

        std::vector<std::wstring> studentOrders;
        if (studentUnit)
        {
          studentOrders = filterOrdersIgnoringFormBlocks(studentUnit->getOrders());
        }
        else
        {
          const Unit* origin = unitRepository.findByNumber(studentNew->getOriginUnit());
          if (origin)
          {
            studentOrders = extractFormNewUnitBlock(origin->getOrders(), studentNumber);
          }
        }
        bool studentIsStudying = false;
        for (const std::wstring& studentOrder : studentOrders)
        {
          std::wstring skillOperand;
          OrderParsingUtils::StudySkill studySkill;
          if (tryParseStudyOrder(studentOrder, skillOperand) &&
              OrderParsingUtils::tryResolveStudySkill(appData, skillOperand, studySkill))
          {
            studentIsStudying = true;
            break;
          }
        }

        if (!studentIsStudying)
        {
          const std::wstring studentName = (studentIsNew ? L"NEW " : L"") + std::to_wstring(studentNumber);
          unit->addWarning(L"TEACH: student unit " + studentName + L" is not studying");
        }
        else
        {
          // Count student's man for teaching capacity
          std::map<std::wstring, int> studentEstimatedCounts = studentUnit
            ? Commands::calculateAfterCommandItemCountsForUnit(appData, *studentUnit)
            : Commands::calculateAfterCommandItemCountsForUnitNew(appData, *studentNew);
          int studentManCount = appData.itemRepository().calculateManItemCount(studentEstimatedCounts);
          if (studentManCount <= 0 && !studentEstimatedCounts.empty())
          {
            studentManCount = 1;
          }
          totalStudentManCount += studentManCount;
        }
      }

      // Check teaching capacity
      const int teachingCapacity = teacherManCount * 10;
      if (totalStudentManCount > teachingCapacity)
      {
        unit->addWarning(L"TEACH: capacity exceeded for unit " + std::to_wstring(unit->getUnitNumber()));
      }
    }
  }
}

template <typename UnitLike>
void checkUnknownMovementCosts(AppData& appData, UnitLike& unit,
                               const std::vector<std::wstring>& originOrders,
                               int newUnitNumber, const std::optional<MapUtils::HorizontalWrap>& wrap)
{
  const auto path = MapUtils::calculateUnitMovePath(
    originOrders, newUnitNumber, unit.getXCoordinate(), unit.getYCoordinate());
  if (path.coordinates.size() < 2)
    return;
  const bool canSwim = !path.isSail && !unit.getItemsAfterOrders().empty() &&
                      UnitCapacityUtils::getUnitCapacities(unit, appData).hasSwimSource;
  const auto normalizeX = [&](int x)
  {
    return wrap ? MapUtils::wrapMapXCoordinate(x, wrap->minX, wrap->maxX) : x;
  };
  std::set<std::wstring> warnedTypes;
  std::set<std::pair<int, int>> warnedRegions;
  const auto warnMissingRegion = [&](int x, int y)
  {
    if (warnedRegions.insert({ x, y }).second)
      unit.addWarning(L"Unknown region at " +
                      MapUtils::formatCoordinates(x, y, unit.getZCoordinate(), false) +
                      L"; add region information.");
  };
  if (path.isSail)
  {
    const auto& start = path.coordinates.front();
    const int x = normalizeX(start.first);
    if (!appData.regionRepository().findByCoordinates(x, start.second, unit.getZCoordinate()))
      warnMissingRegion(x, start.second);
  }
  for (std::size_t index = 1; index < path.coordinates.size(); ++index)
  {
    const int x = normalizeX(path.coordinates[index].first);
    const int y = path.coordinates[index].second;
    const Region* destination = appData.regionRepository().findByCoordinates(x, y, unit.getZCoordinate());
    if (!destination)
    {
      warnMissingRegion(x, y);
      continue;
    }
    if (path.isSail)
      continue;

    if (!canSwim && destination->isWater() && warnedRegions.insert({ x, y }).second)
    {
      unit.addWarning(L"Cannot MOVE/ADVANCE into water at " +
                      MapUtils::formatCoordinates(x, y, unit.getZCoordinate(), false) +
                      L": unit has no swimming capacity.");
    }

    const auto& [originX, originY] = path.coordinates[index - 1];
    const Region* origin = appData.regionRepository().findByCoordinates(normalizeX(originX), originY, unit.getZCoordinate());
    const int cost = origin
      ? destination->getMovementCost(*origin, appData.appConfig(), appData.structureRepository(), path.isSail,
                                    wrap ? static_cast<long long>(wrap->maxX) - wrap->minX + 1 : 0)
      : destination->getMovementCost(appData.appConfig(), path.isSail);
    if (cost != -1)
    {
      continue;
    }

    appData.appConfig().registerRegionType(destination->getRegionType());
    const auto terrain = StringUtils::toLower(destination->getRegionType());
    if (warnedTypes.insert(terrain).second)
    {
      unit.addWarning(L"Unknown movement cost for region type '" + terrain +
                      L"'; update Settings > Region movement costs.");
    }
  }
}

void checkMovementCostWarningsForMainFaction(AppData& appData, int mainFactionNumber)
{
  std::map<int, std::optional<MapUtils::HorizontalWrap>> wraps;
  const auto wrapForLevel = [&](int z) -> const std::optional<MapUtils::HorizontalWrap>&
  {
    auto found = wraps.find(z);
    if (found == wraps.end())
    {
      std::vector<const Region*> regions;
      const auto& repository = appData.regionRepository();
      for (std::size_t index = 0; index < repository.size(); ++index)
      {
        const Region& region = repository.at(index);
        if (region.getZCoordinate() == z)
          regions.push_back(&region);
      }
      found = wraps.emplace(z, MapUtils::findHorizontalWrap(regions)).first;
    }
    return found->second;
  };
  auto& units = appData.unitRepository();
  for (std::size_t index = 0; index < units.size(); ++index)
  {
    const Unit& view = units.at(index);
    if (view.getFactionNumber() == mainFactionNumber)
    {
      if (Unit* unit = units.findByNumber(view.getUnitNumber()))
      {
        checkUnknownMovementCosts(appData, *unit, unit->getOrders(), 0, wrapForLevel(unit->getZCoordinate()));
      }
    }
  }

  auto& newUnits = appData.unitNewRepository();
  for (std::size_t index = 0; index < newUnits.size(); ++index)
  {
    const UnitNew& view = newUnits.at(index);
    const Unit* origin = units.findByNumber(view.getOriginUnit());
    if (!origin || origin->getFactionNumber() != mainFactionNumber)
    {
      continue;
    }
    if (UnitNew* unit = newUnits.findByNumberAndCoordinates(
          view.getUnitNumber(), view.getXCoordinate(), view.getYCoordinate(), view.getZCoordinate()))
    {
      checkUnknownMovementCosts(appData, *unit, origin->getOrders(), view.getUnitNumber(),
                                wrapForLevel(unit->getZCoordinate()));
    }
  }
}

void checkMoveCapacityWarningsForMainFaction(AppData& appData, int mainFactionNumber)
{
  auto& unitRepository = appData.unitRepository();
  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    bool hasMoveOrder = false;
    bool hasSailOrder = false;
    for (const std::wstring& orderLine : filterOrdersIgnoringFormBlocks(unit->getOrders()))
    {
      std::wstring keyword;
      if (!tryExtractOrderKeywordUpper(orderLine, keyword))
      {
        continue;
      }

      if (keyword == L"MOVE" || keyword == L"ADVANCE")
      {
        hasMoveOrder = true;
      }
      else if (keyword == L"SAIL")
      {
        hasSailOrder = true;
      }
    }

    if (!hasMoveOrder && !hasSailOrder)
    {
      continue;
    }

    const UnitCapacityUtils::UnitCapacities caps =
      UnitCapacityUtils::getUnitCapacities(*unit, appData);
    bool overloaded = hasMoveOrder && caps.walkCapacity < 0;

    if (!overloaded && hasSailOrder)
    {
      const UnitCapacityUtils::ShipCapacities ship =
        UnitCapacityUtils::getShipCapacities(*unit, appData);
      if (ship.hasCapacityValues)
      {
        overloaded = ship.shipFreeCapacity < 0;
      }
    }

    if (overloaded)
    {
      unit->addWarning(L"overloaded");
    }
  }
}

struct FutureStructureLocation
{
  int structureId;
  int x;
  int y;
  int z;

  bool operator==(const FutureStructureLocation&) const = default;
};

// Templated on Unit/UnitNew, both of which expose matching structure/warning accessors.
template <typename UnitLike>
FutureStructureLocation applyFutureStructureIdFromOrders(
  AppData& appData, UnitLike& unit, const std::vector<std::wstring>& orderLines)
{
  FutureStructureLocation location {
    unit.getStructureId(), unit.getXCoordinate(), unit.getYCoordinate(), unit.getZCoordinate()
  };

  for (const std::wstring& orderLine : orderLines)
  {
    std::wstring keyword;
    if (!tryExtractOrderKeywordUpper(orderLine, keyword))
    {
      continue;
    }

    if (keyword == L"MOVE" || keyword == L"ADVANCE")
    {
      const auto path = MapUtils::calculateUnitMovePath({orderLine}, 0, location.x, location.y);
      if (!path.coordinates.empty())
      {
        location.x = path.coordinates.back().first;
        location.y = path.coordinates.back().second;
        if (const auto wrap = MapUtils::findHorizontalWrap(appData.regionRepository(), location.z))
        {
          location.x = MapUtils::wrapMapXCoordinate(location.x, wrap->minX, wrap->maxX);
        }
        location.structureId = 0;
      }

      int structureId = 0;
      if (tryExtractStructureIdFromOrder(orderLine, structureId))
      {
        if (appData.structureRepository().findByIdAndCoordinates(
              structureId, location.x, location.y, location.z))
        {
          location.structureId = structureId;
        }
        else
        {
          unit.addWarning(
            keyword + L": target structure " + std::to_wstring(structureId) + L" not found in destination region");
        }
      }
    }
    else if (keyword == L"LEAVE")
    {
      location.structureId = 0;
    }
    else if (keyword == L"ENTER")
    {
      int structureId = 0;
      if (tryExtractStructureIdFromOrder(orderLine, structureId))
      {
        const Structure* structure = appData.structureRepository().findByIdAndCoordinates(
          structureId,
          location.x,
          location.y,
          location.z);
        if (structure)
        {
          location.structureId = structureId;
        }
        else
        {
          unit.addWarning(
            keyword + L": target structure " + std::to_wstring(structureId) + L" not found in current region");
        }
      }
    }
  }
  unit.setFutureStructureId(location.structureId);
  return location;
}

std::map<int, FutureStructureLocation> updateFutureStructureIdsForMainFaction(AppData& appData, int mainFactionNumber)
{
  std::map<int, FutureStructureLocation> locations;
  auto& unitRepository = appData.unitRepository();
  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    locations.emplace(unit->getUnitNumber(),
      applyFutureStructureIdFromOrders(appData, *unit, filterOrdersIgnoringFormBlocks(unit->getOrders())));
  }

  // UnitNew entries have no orders of their own; their commands live in the
  // origin unit's FORM ... END block, so ENTER/MOVE need the same handling here.
  auto& unitNewRepository = appData.unitNewRepository();
  for (std::size_t index = 0; index < unitNewRepository.size(); ++index)
  {
    const UnitNew& view = unitNewRepository.at(index);

    int unitNewFactionNumber = view.getFactionNumber();
    if (unitNewFactionNumber <= 0)
    {
      const Unit* originUnitForFaction = unitRepository.findByNumber(view.getOriginUnit());
      if (originUnitForFaction)
      {
        unitNewFactionNumber = originUnitForFaction->getFactionNumber();
      }
    }

    if (unitNewFactionNumber != mainFactionNumber)
    {
      continue;
    }

    UnitNew* unitNew = unitNewRepository.findByNumberAndCoordinates(
      view.getUnitNumber(), view.getXCoordinate(), view.getYCoordinate(), view.getZCoordinate());
    if (!unitNew)
    {
      continue;
    }

    const Unit* originUnit = unitRepository.findByNumber(unitNew->getOriginUnit());
    if (!originUnit)
    {
      unitNew->setFutureStructureId(unitNew->getStructureId());
      continue;
    }

    const std::vector<std::wstring> formBlockOrders =
      OrderParsingUtils::extractFormNewUnitBlock(originUnit->getOrders(), unitNew->getUnitNumber());
    applyFutureStructureIdFromOrders(appData, *unitNew, formBlockOrders);
  }
  return locations;
}

void checkPromoteWarningsForMainFaction(AppData& appData, int mainFactionNumber,
                                       const std::map<int, FutureStructureLocation>& locations)
{
  const auto locationFor = [&](const Unit& unit)
  {
    const auto found = locations.find(unit.getUnitNumber());
    return found != locations.end() ? found->second : FutureStructureLocation {
      unit.getStructureId(), unit.getXCoordinate(), unit.getYCoordinate(), unit.getZCoordinate()
    };
  };
  auto& unitRepository = appData.unitRepository();
  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    for (const std::wstring& orderLine : filterOrdersIgnoringFormBlocks(unit->getOrders()))
    {
      std::vector<std::wstring> tokens;
      std::vector<bool> tokenWasQuoted;
      if (!tokenizeOrderLine(orderLine, tokens, tokenWasQuoted) || tokens.empty())
      {
        continue;
      }

      std::size_t tokenIndex = 0;
      if (!tokens.front().empty() && tokens.front().front() == L'@')
      {
        if (tokens.front().size() == 1)
        {
          tokenIndex = 1;
        }
        else
        {
          tokens.front().erase(tokens.front().begin());
        }
      }

      if (tokenIndex >= tokens.size() || StringUtils::toUpper(tokens[tokenIndex]) != L"PROMOTE")
      {
        continue;
      }

      ++tokenIndex;
      int promotedUnitNumber = 0;
      if (tokenIndex >= tokens.size() ||
          !tryParseIntStrict(tokens[tokenIndex], promotedUnitNumber) ||
          promotedUnitNumber <= 0)
      {
        continue;
      }

      const Unit* promotedUnit = unitRepository.findByNumber(promotedUnitNumber);
      const auto issuerLocation = locationFor(*unit);
      const bool sameStructure = promotedUnit &&
        issuerLocation.structureId > 0 &&
        locationFor(*promotedUnit) == issuerLocation;
      if (!sameStructure)
      {
        unit->addWarning(
          L"PROMOTE: target unit " + std::to_wstring(promotedUnitNumber) +
          L" is not in the same structure");
      }
    }
  }
}

void checkShipCapacityWarningsForMainFaction(AppData& appData, int mainFactionNumber)
{
  const auto& structureRepository = appData.structureRepository();
  auto& unitRepository = appData.unitRepository();

  std::map<std::tuple<int, int, int>, std::vector<const Unit*>> unitsByRegion;
  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    const Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    const auto regionKey = std::make_tuple(unit->getXCoordinate(), unit->getYCoordinate(), unit->getZCoordinate());
    unitsByRegion[regionKey].push_back(unit);
  }

  for (const auto& [regionKey, unitsInRegion] : unitsByRegion)
  {
    const auto [regionX, regionY, regionZ] = regionKey;

    for (std::size_t strIndex = 0; strIndex < structureRepository.size(); ++strIndex)
    {
      const Structure& view = structureRepository.at(strIndex);
      if (view.getXCoordinate() != regionX ||
          view.getYCoordinate() != regionY ||
          view.getZCoordinate() != regionZ)
      {
        continue;
      }

      const Structure* structure = structureRepository.findByIdAndCoordinates(view.getStructureId(), regionX, regionY, regionZ);
      if (!structure)
      {
        continue;
      }

      const StructInfo* structInfo = findStructInfoForStructure(appData, *structure);
      if (!structInfo || !structInfo->isShip())
      {
        continue;
      }

      int totalManCount = 0;
      for (const Unit* unit : unitsInRegion)
      {
        const int unitFutureStructureId = unit->getFutureStructureId();

        bool willBeInStructure = false;
        if (unitFutureStructureId == structure->getStructureId())
        {
          willBeInStructure = true;
        }
        else if (unitFutureStructureId == 0 && unit->getStructureId() == structure->getStructureId())
        {
          willBeInStructure = false;
        }
        else if (unitFutureStructureId == -1 && unit->getStructureId() == structure->getStructureId())
        {
          willBeInStructure = true;
        }

        if (unit->getFutureStructureId() == -2 && unit->getStructureId() == structure->getStructureId())
        {
          willBeInStructure = true;
        }

        if (willBeInStructure)
        {
          const ItemRepository& itemRepo = appData.itemRepository();
          for (const auto& [itemToken, count] : unit->getItems())
          {
            if (count <= 0)
            {
              continue;
            }

            const Item* item = itemRepo.findByIdentifierToken(itemToken);
            if (item && item->isMan())
            {
              totalManCount += count;
            }
          }
        }
      }

      const int shipCapacity = structInfo->getNeeds();
      if (totalManCount > shipCapacity)
      {
        Unit* ownerUnit = nullptr;
        const int ownerUnitNumber = structure->getOwnerUnitId();
        if (ownerUnitNumber > 0)
        {
          ownerUnit = const_cast<Unit*>(unitRepository.findByNumber(ownerUnitNumber));
        }

        if (ownerUnit && ownerUnit->getFactionNumber() == mainFactionNumber)
        {
          const std::wstring warning =
            L"Ship '" + structure->getStructureName() + L"' exceeds capacity.";
          ownerUnit->addWarning(warning);
        }
      }
    }
  }
}

void checkDuplicateFormNumbersForMainFaction(AppData& appData, int mainFactionNumber)
{
  int month = 0;
  int year = 0;
  if (!appData.reportRepository().getLatestPeriod(month, year))
  {
    return;
  }

  using FormKey = std::tuple<int, int, int, int>;
  std::map<FormKey, std::vector<int>> originsByForm;
  auto& units = appData.unitRepository();
  for (std::size_t index = 0; index < units.size(); ++index)
  {
    const Unit& unit = units.at(index);
    if (unit.getFactionNumber() != mainFactionNumber ||
        unit.getMonth() != month || unit.getYear() != year)
    {
      continue;
    }

    for (const std::wstring& line : unit.getOrders())
    {
      int number = 0;
      if (OrderParsingUtils::tryParseFormNewUnitLine(line, number))
      {
        originsByForm[{unit.getXCoordinate(), unit.getYCoordinate(),
                       unit.getZCoordinate(), number}].push_back(unit.getUnitNumber());
      }
    }
  }

  for (const auto& [key, origins] : originsByForm)
  {
    if (origins.size() < 2)
    {
      continue;
    }

    const std::wstring warning = L"Duplicate FORM " + std::to_wstring(std::get<3>(key));
    const std::set<int> uniqueOrigins(origins.begin(), origins.end());
    for (int origin : uniqueOrigins)
    {
      if (Unit* unit = units.findByNumber(origin))
      {
        std::wstring otherOrigins;
        for (int otherOrigin : uniqueOrigins)
        {
          if (otherOrigin == origin)
          {
            continue;
          }
          if (!otherOrigins.empty())
          {
            otherOrigins += L", ";
          }
          otherOrigins += std::to_wstring(otherOrigin);
        }
        unit->addWarning(otherOrigins.empty() ? warning :
          warning + L" (by " + otherOrigins + L")");
      }
    }
  }
}

void checkMonthLongOrderWarningsForMainFaction(AppData& appData, int mainFactionNumber)
{
  auto& unitRepository = appData.unitRepository();
  auto& unitNewRepository = appData.unitNewRepository();

  const auto countMonthLongOrders = [](const std::vector<std::wstring>& orders)
  {
    int monthLongOrderCount = 0;
    for (const std::wstring& orderLine : orders)
    {
      if (isMonthLongOrderLine(orderLine))
      {
        ++monthLongOrderCount;
      }
    }

    return monthLongOrderCount;
  };

  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    const Unit& view = unitRepository.at(index);
    if (view.getFactionNumber() != mainFactionNumber)
    {
      continue;
    }

    Unit* unit = unitRepository.findByNumber(view.getUnitNumber());
    if (!unit)
    {
      continue;
    }

    const std::vector<std::wstring> nonFormOrders =
      filterOrdersIgnoringFormBlocks(unit->getOrders());
    const int monthLongOrderCount = countMonthLongOrders(nonFormOrders);

    if (monthLongOrderCount == 0)
    {
      unit->addWarning(L"month long order missing");
    }
    else if (monthLongOrderCount >= 2)
    {
      unit->addWarning(L"multiple month long orders");
    }

    const std::vector<int> formUnitNumbers = extractFormNewUnitNumbers(unit->getOrders());
    for (int formUnitNumber : formUnitNumbers)
    {
      UnitNew* formUnit = nullptr;
      for (std::size_t newIndex = 0; newIndex < unitNewRepository.size(); ++newIndex)
      {
        const UnitNew& newView = unitNewRepository.at(newIndex);
        if (newView.getOriginUnit() != unit->getUnitNumber()
            || newView.getUnitNumber() != formUnitNumber)
        {
          continue;
        }

        formUnit = unitNewRepository.findByNumberAndCoordinates(
          newView.getUnitNumber(),
          newView.getXCoordinate(),
          newView.getYCoordinate(),
          newView.getZCoordinate());
        if (formUnit != nullptr)
        {
          break;
        }
      }

      if (formUnit == nullptr)
      {
        continue;
      }

      const std::vector<std::wstring> formBlockOrders =
        extractFormNewUnitBlock(unit->getOrders(), formUnitNumber);
      const int formMonthLongOrderCount = countMonthLongOrders(formBlockOrders);

      if (formMonthLongOrderCount == 0)
      {
        formUnit->addWarning(L"month long order missing");
      }
      else if (formMonthLongOrderCount >= 2)
      {
        formUnit->addWarning(L"multiple month long orders");
      }
    }
  }
  }

void OrderWarningService::runForMainFaction(AppData& appData)
{
  auto& unitRepository = appData.unitRepository();
  for (std::size_t index = 0; index < unitRepository.size(); ++index)
  {
    Unit* unit = unitRepository.findByNumber(unitRepository.at(index).getUnitNumber());
    if (unit)
    {
      unit->clearWarnings();
    }
  }

  auto& unitNewRepository = appData.unitNewRepository();
  for (std::size_t index = 0; index < unitNewRepository.size(); ++index)
  {
    const UnitNew& view = unitNewRepository.at(index);
    UnitNew* unitNew = unitNewRepository.findByNumberAndCoordinates(
      view.getUnitNumber(),
      view.getXCoordinate(),
      view.getYCoordinate(),
      view.getZCoordinate());
    if (unitNew)
    {
      unitNew->clearWarnings();
    }
  }

  const auto& factionRepository = appData.factionRepository();
  int mainFactionCount = 0;
  int mainFactionNumber = 0;
  const Faction* mainFaction = nullptr;
  for (std::size_t index = 0; index < factionRepository.size(); ++index)
  {
    const Faction& faction = factionRepository.at(index);
    if (faction.isMainFaction())
    {
      ++mainFactionCount;
      mainFactionNumber = faction.getFactionNumber();
      mainFaction = &faction;
    }
  }

  if (mainFactionCount != 1)
  {
    return;
  }

  const auto factionOrder = OrderBusinessLogic::getFactionTypeOrderState(unitRepository, *mainFaction);
  if (!factionOrder.order.empty())
  {
    Unit* commandUnit = unitRepository.findByNumber(mainFaction->resolveCommandUnitNumber(unitRepository));
    if (commandUnit)
    {
      if (!factionOrder.error.empty())
        commandUnit->addWarning(factionOrder.error);
      std::map<std::wstring, int> points;
      if (OrderBusinessLogic::parseFactionTypeOrder(factionOrder.order, points))
      {
        long long total = 0;
        for (const auto& [name, value] : points)
          total += value;
        const int maximum = appData.appConfig().getMaxFactionTypePoints();
        if (total > maximum)
          commandUnit->addWarning(L"FACTION: total faction type points " + std::to_wstring(total)
            + L" exceeds maximum " + std::to_wstring(maximum) + L".");
      }
    }
  }

  checkDuplicateFormNumbersForMainFaction(appData, mainFactionNumber);
  checkMonthLongOrderWarningsForMainFaction(appData, mainFactionNumber);

  checkGiveTakeWarningsForMainFaction(appData, mainFactionNumber);
  checkTransportWarningsForMainFaction(appData, mainFactionNumber);
  checkProduceOverproductionWarnings(appData, mainFactionNumber);
  checkCombatWarningsForMainFaction(appData, mainFactionNumber);
  checkCastWarningsForMainFaction(appData, mainFactionNumber);
  CommandSimulationService::processMainFactionClaimEffects(appData);
  checkStudyWarningsForMainFaction(appData, mainFactionNumber);
  checkTeachWarningsForMainFaction(appData, mainFactionNumber);
  checkMoveCapacityWarningsForMainFaction(appData, mainFactionNumber);
  checkMovementCostWarningsForMainFaction(appData, mainFactionNumber);
  const auto futureLocations = updateFutureStructureIdsForMainFaction(appData, mainFactionNumber);
  checkPromoteWarningsForMainFaction(appData, mainFactionNumber, futureLocations);
  checkShipCapacityWarningsForMainFaction(appData, mainFactionNumber);
}

