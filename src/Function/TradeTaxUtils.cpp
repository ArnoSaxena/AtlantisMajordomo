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
 * File: TradeTaxUtils.cpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#include "Function/TradeTaxUtils.hpp"

#include "Data/AppData.hpp"
#include "Data/Faction.hpp"
#include "Data/Item.hpp"
#include "Data/Region.hpp"
#include "Data/Report.hpp"
#include "Data/Unit.hpp"
#include "Data/UnitNew.hpp"
#include "Function/MapUtils.hpp"
#include "Function/OrderParsingUtils.hpp"
#include "Function/StringUtils.hpp"
#include "Function/UnitCapacityUtils.hpp"

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>

namespace
{
struct RegionKey
{
  int x { 0 };
  int y { 0 };
  int z { 0 };

  bool operator<(const RegionKey& other) const
  {
    if (z != other.z) return z < other.z;
    if (x != other.x) return x < other.x;
    return y < other.y;
  }
};

class MaintenanceMovementProjection
{
public:
  explicit MaintenanceMovementProjection(const AppData& appData) : appData_(appData) {}

  template<typename UnitLike>
  RegionKey destination(const UnitLike& unit, const std::vector<std::wstring>& originOrders,
                        int newUnitNumber)
  {
    const int structureId = effectiveStructureId(unit);
    if (structureId > 0)
    {
      const auto* structure = appData_.structureRepository().findByIdAndCoordinates(
        structureId, unit.getXCoordinate(), unit.getYCoordinate(), unit.getZCoordinate());
      const Unit* owner = structure ? appData_.unitRepository().findByNumber(structure->getOwnerUnitId()) : nullptr;
      if (owner && effectiveStructureId(*owner) == structureId &&
          owner->getXCoordinate() == unit.getXCoordinate() &&
          owner->getYCoordinate() == unit.getYCoordinate() &&
          owner->getZCoordinate() == unit.getZCoordinate())
      {
        const auto path = MapUtils::calculateUnitMovePath(
          owner->getOrders(), 0, owner->getXCoordinate(), owner->getYCoordinate());
        if (path.isSail)
        {
          const auto key = std::make_tuple(structureId, unit.getXCoordinate(),
                                           unit.getYCoordinate(), unit.getZCoordinate());
          auto found = fleets_.find(key);
          if (found == fleets_.end())
            found = fleets_.emplace(key, followPath(*owner, path)).first;
          return found->second;
        }
      }
    }
    return followPath(unit, MapUtils::calculateUnitMovePath(
      originOrders, newUnitNumber, unit.getXCoordinate(), unit.getYCoordinate()));
  }

private:
  template<typename UnitLike>
  static int effectiveStructureId(const UnitLike& unit)
  {
    return unit.getFutureStructureId() < 0 ? unit.getStructureId() : unit.getFutureStructureId();
  }

  const std::optional<MapUtils::HorizontalWrap>& wrapForLevel(int z)
  {
    auto found = wraps_.find(z);
    if (found == wraps_.end())
    {
      std::vector<const Region*> regions;
      const auto& repository = appData_.regionRepository();
      for (std::size_t index = 0; index < repository.size(); ++index)
      {
        const Region& region = repository.at(index);
        if (region.getZCoordinate() == z)
          regions.push_back(&region);
      }
      found = wraps_.emplace(z, MapUtils::findHorizontalWrap(regions)).first;
    }
    return found->second;
  }

  template<typename UnitLike>
  RegionKey followPath(const UnitLike& unit, const MapUtils::UnitMovePath& path)
  {
    RegionKey result { unit.getXCoordinate(), unit.getYCoordinate(), unit.getZCoordinate() };
    if (path.coordinates.size() < 2)
      return result;

    bool blocked = false;
    bool canSwim = false;
    bool flyingShip = false;
    if (path.isSail)
    {
      const auto ship = UnitCapacityUtils::getShipCapacities(unit, appData_);
      blocked = !ship.hasCapacityValues || !ship.hasOwnerSkillValues ||
                ship.shipFreeCapacity < 0 || ship.ownerSailContrib < ship.shipSkillNeed;
      flyingShip = ship.isFlying;
    }
    else
    {
      const auto capacities = UnitCapacityUtils::getUnitCapacities(unit, appData_);
      blocked = capacities.walkCapacity < 0;
      canSwim = !unit.getItemsAfterOrders().empty() && capacities.hasSwimSource;
    }
    const auto& wrap = wrapForLevel(result.z);
    const auto states = MapUtils::evaluateMovePath(
      path, result.z, unit.getMoves(appData_), canSwim, appData_, wrap, blocked, flyingShip,
      MapUtils::UnknownMovementPolicy::EstimateCostOne);
    for (std::size_t index = 0; index < states.size(); ++index)
    {
      if (states[index] != MapUtils::MoveStepState::Reachable)
        break;
      result.x = path.coordinates[index + 1].first;
      result.y = path.coordinates[index + 1].second;
    }
    if (wrap)
      result.x = MapUtils::wrapMapXCoordinate(result.x, wrap->minX, wrap->maxX);
    return result;
  }

  const AppData& appData_;
  std::map<int, std::optional<MapUtils::HorizontalWrap>> wraps_;
  std::map<std::tuple<int, int, int, int>, RegionKey> fleets_;
};

int resolveMainFactionNumber(const AppData& appData)
{
  return appData.factionRepository().getMainFactionNumber();
}

bool latestReportPeriod(const AppData& appData, int& latestMonth, int& latestYear)
{
  latestMonth = 0;
  latestYear = 0;
  const auto& reports = appData.reportRepository();
  for (std::size_t index = 0; index < reports.size(); ++index)
  {
    const Report& report = reports.at(index);
    const int month = report.getMonth();
    const int year = report.getYear();
    if (month < 1 || month > 12 || year <= 0)
    {
      continue;
    }

    if (year > latestYear || (year == latestYear && month > latestMonth))
    {
      latestMonth = month;
      latestYear = year;
    }
  }

  return latestMonth >= 1 && latestMonth <= 12 && latestYear > 0;
}

bool isCurrentPeriod(int month, int year, bool hasLatestPeriod, int latestMonth, int latestYear)
{
  return !hasLatestPeriod || (month == latestMonth && year == latestYear);
}

std::wstring extractKeywordUpper(const std::wstring& orderLine)
{
  std::wstring keyword;
  if (!OrderParsingUtils::tryExtractOrderKeywordUpper(orderLine, keyword))
  {
    return L"";
  }
  return keyword;
}

std::wstring extractProduceOperand(const std::wstring& orderLine)
{
  std::vector<std::wstring> tokens;
  std::vector<bool> tokenWasQuoted;
  if (!OrderParsingUtils::tokenizeOrderLine(orderLine, tokens, tokenWasQuoted) || tokens.empty())
  {
    return L"";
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
    return L"";
  }

  ++tokenIndex;
  if (tokenIndex >= tokens.size())
  {
    return L"";
  }

  int ignoredAmount = 0;
  if (OrderParsingUtils::tryParseIntStrict(tokens[tokenIndex], ignoredAmount))
  {
    ++tokenIndex;
  }

  if (tokenIndex >= tokens.size())
  {
    return L"";
  }

  return tokens[tokenIndex];
}

std::wstring resolveResourceToken(const AppData& appData, const Region* region, const std::wstring& operand)
{
  if (operand.empty())
  {
    return L"";
  }

  const std::wstring normalizedOperand = StringUtils::normalizeToken(operand);
  const Item* item = appData.itemRepository().findByIdentifierToken(normalizedOperand);
  if (!item)
  {
    item = appData.itemRepository().findByItemName(operand);
  }
  if (item && item->isResource())
  {
    return StringUtils::normalizeToken(item->getIdentifierToken());
  }

  if (region)
  {
    for (const auto& [resourceToken, amount] : region->getResources())
    {
      if (amount <= 0)
      {
        continue;
      }

      const std::wstring normalizedResourceToken = StringUtils::normalizeToken(resourceToken);
      if (normalizedResourceToken == normalizedOperand)
      {
        return normalizedResourceToken;
      }
    }
  }

  return L"";
}

void collectOrders(const AppData& appData,
                   int mainFactionNumber,
                   bool hasLatestPeriod,
                   int latestMonth,
                   int latestYear,
                   std::set<RegionKey>& taxingRegions,
                   std::map<RegionKey, std::set<std::wstring>>& producedResources)
{
  const auto& units = appData.unitRepository();
  for (std::size_t index = 0; index < units.size(); ++index)
  {
    const Unit& unit = units.at(index);
    if (unit.getFactionNumber() != mainFactionNumber ||
        !isCurrentPeriod(unit.getMonth(), unit.getYear(), hasLatestPeriod, latestMonth, latestYear))
    {
      continue;
    }

    const RegionKey key { unit.getXCoordinate(), unit.getYCoordinate(), unit.getZCoordinate() };
    const Region* region = appData.regionRepository().findByCoordinates(key.x, key.y, key.z);
    if (!region)
    {
      region = appData.regionRepository().findByCoordinates(key.x, key.y);
    }
    const std::vector<std::wstring> ownOrders = OrderParsingUtils::filterOrdersIgnoringFormBlocks(unit.getOrders());
    for (const std::wstring& order : ownOrders)
    {
      const std::wstring keyword = extractKeywordUpper(order);
      if (keyword == L"TAX")
      {
        taxingRegions.insert(key);
      }
      else if (keyword == L"PRODUCE")
      {
        const std::wstring resourceToken = resolveResourceToken(appData, region, extractProduceOperand(order));
        if (!resourceToken.empty())
        {
          producedResources[key].insert(resourceToken);
        }
      }
    }
  }

  const auto& unitNews = appData.unitNewRepository();
  for (std::size_t index = 0; index < unitNews.size(); ++index)
  {
    const UnitNew& unitNew = unitNews.at(index);
    if (!isCurrentPeriod(unitNew.getMonth(), unitNew.getYear(), hasLatestPeriod, latestMonth, latestYear))
    {
      continue;
    }

    int unitNewFactionNumber = unitNew.getFactionNumber();
    const Unit* originUnit = appData.unitRepository().findByNumber(unitNew.getOriginUnit());
    if (unitNewFactionNumber <= 0 && originUnit)
    {
      unitNewFactionNumber = originUnit->getFactionNumber();
    }
    if (unitNewFactionNumber != mainFactionNumber || !originUnit)
    {
      continue;
    }

    const RegionKey key { unitNew.getXCoordinate(), unitNew.getYCoordinate(), unitNew.getZCoordinate() };
    const Region* region = appData.regionRepository().findByCoordinates(key.x, key.y, key.z);
    if (!region)
    {
      region = appData.regionRepository().findByCoordinates(key.x, key.y);
    }
    const std::vector<std::wstring> formOrders = OrderParsingUtils::extractFormNewUnitBlock(
      originUnit->getOrders(),
      unitNew.getUnitNumber());
    for (const std::wstring& order : formOrders)
    {
      const std::wstring keyword = extractKeywordUpper(order);
      if (keyword == L"TAX")
      {
        taxingRegions.insert(key);
      }
      else if (keyword == L"PRODUCE")
      {
        const std::wstring resourceToken = resolveResourceToken(appData, region, extractProduceOperand(order));
        if (!resourceToken.empty())
        {
          producedResources[key].insert(resourceToken);
        }
      }
    }
  }
}

TradeTaxUtils::RowSeverity taxSeverity(int untaxed, int taxPerMan)
{
  if (untaxed <= 0)
  {
    return TradeTaxUtils::RowSeverity::Green;
  }
  if (untaxed < taxPerMan)
  {
    return TradeTaxUtils::RowSeverity::Yellow;
  }
  return TradeTaxUtils::RowSeverity::Red;
}

int potentialTaxers(int untaxed, int taxPerMan)
{
  if (untaxed <= 0)
  {
    return 0;
  }
  return untaxed / taxPerMan + (untaxed % taxPerMan != 0 ? 1 : 0);
}

int resolveResourceAmount(const std::map<std::wstring, int>& resources,
                          const std::wstring& token,
                          int fallback)
{
  const std::wstring normalizedToken = StringUtils::normalizeToken(token);
  int amount = 0;
  bool found = false;
  for (const auto& [resourceToken, resourceAmount] : resources)
  {
    if (StringUtils::normalizeToken(resourceToken) == normalizedToken)
    {
      amount += resourceAmount;
      found = true;
    }
  }

  return found ? amount : fallback;
}
}

namespace TradeTaxUtils
{
std::vector<TradeRow> buildTradeRows(const AppData& appData)
{
  struct WantedOffer
  {
    const Region* region;
    int amount;
    int price;
  };
  std::map<std::wstring, std::vector<WantedOffer>> wantedByToken;
  const auto& regions = appData.regionRepository();
  for (std::size_t index = 0; index < regions.size(); ++index)
  {
    const Region& region = regions.at(index);
    if (!region.getContainsSettlement())
      continue;

    for (const auto& [token, market] : region.getWanted())
      wantedByToken[StringUtils::normalizeToken(token)].push_back({&region, market.first, market.second});
  }

  std::vector<TradeRow> rows;
  for (std::size_t index = 0; index < regions.size(); ++index)
  {
    const Region& seller = regions.at(index);
    if (!seller.getContainsSettlement())
      continue;

    for (const auto& [token, market] : seller.getForSale())
    {
      const auto itemToken = StringUtils::normalizeToken(token);
      const auto wanted = wantedByToken.find(itemToken);
      if (wanted == wantedByToken.end())
        continue;

      for (const auto& offer : wanted->second)
      {
        const Region& buyer = *offer.region;
        rows.push_back({
          itemToken,
          seller.getSettlementName(),
          MapUtils::formatCoordinates(seller.getXCoordinate(), seller.getYCoordinate(), seller.getZCoordinate()),
          market.first, market.second,
          buyer.getSettlementName(),
          MapUtils::formatCoordinates(buyer.getXCoordinate(), buyer.getYCoordinate(), buyer.getZCoordinate()),
          offer.amount, offer.price
        });
      }
    }
  }
  std::sort(rows.begin(), rows.end(), [](const TradeRow& left, const TradeRow& right)
  {
    return std::tie(left.itemToken, left.saleCoordinates, left.wantedCoordinates) <
           std::tie(right.itemToken, right.saleCoordinates, right.wantedCoordinates);
  });
  return rows;
}

std::vector<MaintenanceRow> buildMaintenanceRows(const AppData& appData,
                                                int maintenancePerMan,
                                                int maintenancePerLeader)
{
  if (maintenancePerMan <= 0 || maintenancePerLeader <= 0)
  {
    throw std::invalid_argument("Maintenance rates must be positive integers.");
  }
  const int mainFactionNumber = resolveMainFactionNumber(appData);
  if (mainFactionNumber <= 0)
  {
    return {};
  }

  int latestMonth = 0;
  int latestYear = 0;
  bool hasLatestPeriod = appData.reportRepository().getLatestPeriod(latestMonth, latestYear);
  if (!hasLatestPeriod)
  {
    hasLatestPeriod = latestReportPeriod(appData, latestMonth, latestYear);
  }

  std::map<RegionKey, MaintenanceRow> totals;
  std::map<RegionKey, std::int64_t> reportedSilver;
  MaintenanceMovementProjection movement(appData);
  const auto addUnit = [&](const auto& unit, const std::vector<std::wstring>& originOrders, int newUnitNumber)
  {
    const RegionKey key = movement.destination(unit, originOrders, newUnitNumber);
    auto& row = totals[key];
    for (const auto& [token, count] : unit.getItemsAfterOrders())
    {
      const auto normalizedToken = StringUtils::normalizeToken(token);
      if (normalizedToken == L"SILV")
      {
        row.availableSilver += count;
      }
      if (count <= 0)
      {
        continue;
      }
      const Item* item = appData.itemRepository().findByIdentifierToken(normalizedToken);
      if (item && item->isMan())
      {
        const int rate = normalizedToken == L"LEAD" ? maintenancePerLeader : maintenancePerMan;
        row.requiredSilver += static_cast<std::int64_t>(count) * rate;
      }
    }
  };

  const auto& units = appData.unitRepository();
  for (std::size_t index = 0; index < units.size(); ++index)
  {
    const Unit& unit = units.at(index);
    if (unit.getFactionNumber() == mainFactionNumber &&
        isCurrentPeriod(unit.getMonth(), unit.getYear(), hasLatestPeriod, latestMonth, latestYear))
    {
      const RegionKey reportedRegion {
        unit.getXCoordinate(), unit.getYCoordinate(), unit.getZCoordinate()
      };
      for (const auto& [token, count] : unit.getItems())
      {
        if (StringUtils::normalizeToken(token) == L"SILV")
          reportedSilver[reportedRegion] += count;
      }
      addUnit(unit, unit.getOrders(), 0);
    }
  }
  const auto& newUnits = appData.unitNewRepository();
  for (std::size_t index = 0; index < newUnits.size(); ++index)
  {
    const UnitNew& unit = newUnits.at(index);
    const Unit* origin = units.findByNumber(unit.getOriginUnit());
    if (origin && origin->getFactionNumber() == mainFactionNumber &&
        isCurrentPeriod(unit.getMonth(), unit.getYear(), hasLatestPeriod, latestMonth, latestYear))
    {
      addUnit(unit, origin->getOrders(), unit.getUnitNumber());
    }
  }

  std::vector<MaintenanceRow> rows;
  for (auto& [key, row] : totals)
  {
    row.coordinates = MapUtils::formatCoordinates(key.x, key.y, key.z);
    row.silverChange = row.availableSilver - row.requiredSilver - reportedSilver[key];
    row.severity = row.availableSilver > row.requiredSilver ? RowSeverity::Green : RowSeverity::Red;
    rows.push_back(std::move(row));
  }
  return rows;
}

TaxReport buildTaxReport(const AppData& appData, const Region& region)
{
  int latestMonth = 0;
  int latestYear = 0;
  const bool hasLatestPeriod = latestReportPeriod(appData, latestMonth, latestYear);
  const int mainFactionNumber = resolveMainFactionNumber(appData);
  const auto isInRegion = [&region, hasLatestPeriod, latestMonth, latestYear](const auto& unit)
  {
    return unit.getXCoordinate() == region.getXCoordinate() &&
           unit.getYCoordinate() == region.getYCoordinate() &&
           unit.getZCoordinate() == region.getZCoordinate() &&
           isCurrentPeriod(unit.getMonth(), unit.getYear(), hasLatestPeriod, latestMonth, latestYear);
  };
  const auto hasTaxOrder = [](const std::vector<std::wstring>& orders)
  {
    return std::any_of(orders.begin(), orders.end(), [](const std::wstring& order)
    {
      return extractKeywordUpper(order) == L"TAX";
    });
  };

  std::set<int> guardingFactions;
  TaxReport report;
  long long currentTaxers = 0;
  const auto addTaxingUnit = [&](const auto& unit, bool isNewUnit, int factionNumber)
  {
    const int men = std::max(0, appData.itemRepository().calculateManItemCount(unit.getItemsAfterOrders()));
    currentTaxers += men;
    const Faction* faction = appData.factionRepository().findByNumber(factionNumber);
    report.taxingUnits.push_back(TaxingUnitRow{
      men,
      { unit.getUnitNumber(), isNewUnit, unit.getXCoordinate(), unit.getYCoordinate(), unit.getZCoordinate() },
      unit.getUnitName(),
      factionNumber,
      faction ? faction->getName() : L"Unknown"
    });
  };

  const auto& units = appData.unitRepository();
  for (std::size_t index = 0; index < units.size(); ++index)
  {
    const Unit& unit = units.at(index);
    if (!isInRegion(unit))
    {
      continue;
    }
    if (unit.getFlagsAfterOrders().guard && unit.getFactionNumber() > 0)
    {
      guardingFactions.insert(unit.getFactionNumber());
    }
    if (mainFactionNumber > 0 && unit.getFactionNumber() == mainFactionNumber &&
        hasTaxOrder(OrderParsingUtils::filterOrdersIgnoringFormBlocks(unit.getOrders())))
    {
      addTaxingUnit(unit, false, unit.getFactionNumber());
    }
  }

  const auto& newUnits = appData.unitNewRepository();
  for (std::size_t index = 0; index < newUnits.size(); ++index)
  {
    const UnitNew& unit = newUnits.at(index);
    if (!isInRegion(unit) || mainFactionNumber <= 0)
    {
      continue;
    }
    const Unit* origin = units.findByNumber(unit.getOriginUnit());
    if (!origin ||
        !isCurrentPeriod(origin->getMonth(), origin->getYear(), hasLatestPeriod, latestMonth, latestYear))
    {
      continue;
    }
    const int factionNumber = unit.getFactionNumber() > 0 ? unit.getFactionNumber() : origin->getFactionNumber();
    if (factionNumber == mainFactionNumber &&
        hasTaxOrder(OrderParsingUtils::extractFormNewUnitBlock(origin->getOrders(), unit.getUnitNumber())))
    {
      addTaxingUnit(unit, true, factionNumber);
    }
  }

  const int taxPerMan = appData.getTaxPerMan();
  const int maximumTaxers = potentialTaxers(region.getTaxableIncome(), taxPerMan);
  const long long additionalTaxers = std::max(0LL, static_cast<long long>(maximumTaxers) - currentTaxers);
  std::wostringstream text;
  text << L"Guarding faction: ";
  if (guardingFactions.empty())
  {
    text << L"none";
  }
  else
  {
    bool first = true;
    for (int faction : guardingFactions)
    {
      text << (first ? L"" : L", ") << faction;
      first = false;
    }
  }
  text << L"\r\nRegion taxes: " << region.getTaxableIncome()
       << L"\r\nTax per man: " << taxPerMan
       << L"\r\nCurrent taxers: " << currentTaxers
       << L"\r\nMaximum possible taxers: " << maximumTaxers
       << L"\r\nAdditional taxers needed: " << additionalTaxers;
  report.summaryText = text.str();
  return report;
}

std::wstring buildTaxReportText(const AppData& appData, const Region& region)
{
  const TaxReport report = buildTaxReport(appData, region);
  std::wstring text = report.summaryText + L"\r\n\r\nTaxing units:";
  if (report.taxingUnits.empty())
  {
    text += L"\r\nnone";
  }
  for (const TaxingUnitRow& row : report.taxingUnits)
  {
    text += L"\r\n";
    if (row.target.isNewUnit)
    {
      text += L"NEW ";
    }
    text += std::to_wstring(row.target.unitNumber);
  }
  return text;
}

std::vector<TaxRow> buildTaxRows(const AppData& appData)
{
  const int mainFactionNumber = resolveMainFactionNumber(appData);
  if (mainFactionNumber <= 0)
  {
    return {};
  }

  int latestMonth = 0;
  int latestYear = 0;
  const bool hasLatestPeriod = latestReportPeriod(appData, latestMonth, latestYear);

  std::set<RegionKey> taxingRegions;
  std::map<RegionKey, std::set<std::wstring>> producedResources;
  collectOrders(appData, mainFactionNumber, hasLatestPeriod, latestMonth, latestYear, taxingRegions, producedResources);

  std::vector<TaxRow> rows;
  for (const RegionKey& key : taxingRegions)
  {
    const Region* region = appData.regionRepository().findByCoordinates(key.x, key.y, key.z);
    if (!region || !isCurrentPeriod(region->getMonth(), region->getYear(), hasLatestPeriod, latestMonth, latestYear))
    {
      continue;
    }

    const int untaxed = region->getTaxableIncomeAfterOrders();
    rows.push_back(TaxRow{
      MapUtils::formatCoordinates(key.x, key.y, key.z),
      region->getTaxableIncome(),
      untaxed,
      potentialTaxers(untaxed, appData.getTaxPerMan()),
      taxSeverity(untaxed, appData.getTaxPerMan())
    });
  }

  return rows;
}

std::vector<ResourceRow> buildResourceRows(const AppData& appData)
{
  const int mainFactionNumber = resolveMainFactionNumber(appData);
  if (mainFactionNumber <= 0)
  {
    return {};
  }

  int latestMonth = 0;
  int latestYear = 0;
  const bool hasLatestPeriod = latestReportPeriod(appData, latestMonth, latestYear);

  std::set<RegionKey> taxingRegions;
  std::map<RegionKey, std::set<std::wstring>> producedResources;
  collectOrders(appData, mainFactionNumber, hasLatestPeriod, latestMonth, latestYear, taxingRegions, producedResources);

  std::vector<ResourceRow> rows;
  for (const auto& [key, tokens] : producedResources)
  {
    const Region* region = appData.regionRepository().findByCoordinates(key.x, key.y, key.z);
    if (!region || !isCurrentPeriod(region->getMonth(), region->getYear(), hasLatestPeriod, latestMonth, latestYear))
    {
      continue;
    }

    std::map<std::wstring, std::wstring> resourcesToDisplay;
    for (const auto& [resourceToken, amount] : region->getResources())
    {
      (void)amount;
      const std::wstring normalizedToken = StringUtils::normalizeToken(resourceToken);
      if (!normalizedToken.empty())
      {
        resourcesToDisplay.emplace(normalizedToken, resourceToken);
      }
    }

    for (const std::wstring& resourceToken : tokens)
    {
      const std::wstring normalizedToken = StringUtils::normalizeToken(resourceToken);
      if (!normalizedToken.empty())
      {
        resourcesToDisplay.emplace(normalizedToken, resourceToken);
      }
    }

    for (const auto& [normalizedToken, resourceToken] : resourcesToDisplay)
    {
      const int maxAmount = resolveResourceAmount(region->getResources(), normalizedToken, 0);
      const int afterCommandsAmount = resolveResourceAmount(region->getResourcesAfterOrders(), resourceToken, 0);
      rows.push_back(ResourceRow{
        MapUtils::formatCoordinates(key.x, key.y, key.z),
        resourceToken,
        maxAmount,
        afterCommandsAmount,
        afterCommandsAmount <= 0
          ? RowSeverity::Green
          : afterCommandsAmount == maxAmount ? RowSeverity::Red : RowSeverity::Yellow
      });
    }
  }

  return rows;
}
}

