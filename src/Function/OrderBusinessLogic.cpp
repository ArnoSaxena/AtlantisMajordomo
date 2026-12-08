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
 * File: OrderBusinessLogic.cpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#include "Function/OrderBusinessLogic.hpp"

#include "Data/AppData.hpp"
#include "Data/Faction.hpp"
#include "Data/Item.hpp"
#include "Data/OrderRepository.hpp"
#include "Data/Region.hpp"
#include "Data/Skill.hpp"
#include "Data/Unit.hpp"
#include "Data/UnitNew.hpp"
#include "Data/UnitRepository.hpp"
#include "Function/CommandSimulationService.hpp"
#include "Function/FactionAttitudeUtils.hpp"
#include "Function/OrderParsingUtils.hpp"
#include "Function/StringUtils.hpp"
#include "Function/OrderWarningService.hpp"
#include "AppConfig.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>

namespace {
// Helper to check if an order is a DECLARE DEFAULT order
bool isDeclareDefaultOrder(const std::wstring& order)
{
    std::wstring normalized = StringUtils::toUpper(StringUtils::trimWhitespace(order));
    return normalized.rfind(L"DECLARE DEFAULT", 0) == 0;
}

bool isDeclareOrder(const std::wstring& order)
{
    const std::wstring normalized = StringUtils::toUpper(StringUtils::trimWhitespace(order));
    return normalized.rfind(L"DECLARE", 0) == 0;
}

}

namespace OrderBusinessLogic {

std::wstring buildGiveCommand(AppData& appData,
                              int originUnitNumber,
                              int targetUnitNumber,
                              bool isNewRef,
                              const std::wstring& itemToken)
{
    const Unit* originUnit = appData.unitRepository().findByNumber(originUnitNumber);
    if (!originUnit || targetUnitNumber <= 0 || itemToken.empty())
    {
        return {};
    }

    const int originX = originUnit->getXCoordinate();
    const int originY = originUnit->getYCoordinate();
    const int originZ = originUnit->getZCoordinate();
    const std::wstring normalizedItemToken = StringUtils::toUpper(itemToken);
    int needed = 0;
    std::map<std::wstring, int> simulatedItems;

    if (isNewRef)
    {
        const UnitNew* unit = appData.unitNewRepository().findByNumberAndCoordinates(
            targetUnitNumber, originX, originY, originZ);
        if (unit)
        {
            simulatedItems = unit->getItems();
        }
    }
    else
    {
        const Unit* unit = appData.unitRepository().findByNumber(targetUnitNumber);
        if (unit)
        {
            simulatedItems = unit->getItems();
        }
    }

    const std::vector<Order>* receiverOrders =
        appData.orderRepository().getOrdersForUnit(targetUnitNumber, isNewRef);
    if (receiverOrders)
    {
        for (const Order& order : *receiverOrders)
        {
            if (isNewRef && (order.getXCoordinate() != originX ||
                             order.getYCoordinate() != originY ||
                             order.getZCoordinate() != originZ))
            {
                continue;
            }

            std::vector<std::wstring> tokens;
            std::vector<bool> quoted;
            if (!OrderParsingUtils::tokenizeOrderLine(order.getFullOrderText(), tokens, quoted) || tokens.empty())
            {
                continue;
            }

            std::size_t index = 0;
            if (!tokens.front().empty() && tokens.front().front() == L'@')
            {
                if (tokens.front().size() == 1) index = 1;
                else tokens.front().erase(tokens.front().begin());
            }
            if (index >= tokens.size()) continue;

            const std::wstring verb = StringUtils::toUpper(tokens[index]);
            if (verb == L"BUY")
            {
                ++index;
                if (index >= tokens.size()) continue;
                int quantity = 0;
                if (OrderParsingUtils::tryParseIntStrict(tokens[index], quantity) && quantity > 0)
                {
                    ++index;
                    if (index < tokens.size())
                    {
                        const std::wstring boughtItem =
                            StringUtils::toUpper(StringUtils::trimWhitespace(tokens[index]));
                        if (boughtItem == normalizedItemToken)
                        {
                            needed += quantity;
                        }
                        else
                        {
                            int price = 0;
                            const Region* region = appData.regionRepository().findByCoordinates(originX, originY, originZ);
                            if (region)
                            {
                                for (const auto& [saleToken, amountPrice] : region->getForSale())
                                {
                                    if (StringUtils::toUpper(StringUtils::trimWhitespace(saleToken)) == boughtItem)
                                    {
                                        price = (std::max)(0, amountPrice.second);
                                        break;
                                    }
                                }
                            }
                            needed += price > 0 ? quantity * price : 0;
                        }

                        const Item* boughtDefinition = appData.itemRepository().findByIdentifierToken(boughtItem);
                        if (boughtDefinition && boughtDefinition->isMan())
                        {
                            simulatedItems[boughtItem] += quantity;
                        }
                    }
                }
            }
            else if (verb == L"PRODUCE")
            {
                bool hasRequestedAmount = false;
                int requestedAmount = 0;
                std::wstring producedItem;
                if (tryParseProduceOrderForWarning(order.getFullOrderText(), producedItem,
                                                   hasRequestedAmount, requestedAmount) &&
                    hasRequestedAmount &&
                    StringUtils::toUpper(StringUtils::trimWhitespace(producedItem)) == normalizedItemToken)
                {
                    needed += requestedAmount;
                }
            }
            else if (verb == L"STUDY" && normalizedItemToken == L"SILV" && index + 1 < tokens.size())
            {
                const std::wstring skillToken = StringUtils::toUpper(
                    StringUtils::trimWhitespace(tokens[index + 1]));
                const Skill* skill = appData.skillRepository().findByIdentifier(skillToken);
                if (skill)
                {
                    const int studyCost = (std::max)(0, skill->getStudyCost());
                    if (studyCost > 0)
                    {
                        int manCount = appData.itemRepository().calculateManItemCount(simulatedItems);
                        if (manCount <= 0 && !simulatedItems.empty()) manCount = 1;
                        needed += manCount * studyCost;
                    }
                }
            }
        }
    }

    int available = 0;
    for (const auto& [availableToken, amount] : originUnit->getItems())
    {
        if (StringUtils::toUpper(availableToken) == normalizedItemToken)
        {
            available = amount;
            break;
        }
    }
    needed = (std::max)(0, (std::min)(needed, available));

    const std::wstring prefix = isNewRef ? L"GIVE NEW " : L"GIVE ";
    return prefix + std::to_wstring(targetUnitNumber) + L" " +
           std::to_wstring(needed) + L" " + itemToken;
}

bool updateDeclareDefaultOrder(AppData& appData, int commandUnitNumber, const std::wstring& attitudeText, bool addOrder)
{
    bool changed = false;
    auto& unitRepo = appData.unitRepository();
    // Remove all DECLARE DEFAULT orders from all units
    for (std::size_t i = 0; i < unitRepo.size(); ++i) {
        Unit* unit = unitRepo.findByNumber(unitRepo.at(i).getUnitNumber());
        if (!unit) continue;
        const auto& orders = unit->getOrders();
        std::vector<std::wstring> filtered;
        filtered.reserve(orders.size());
        for (const auto& order : orders) {
            if (!isDeclareDefaultOrder(order)) {
                filtered.push_back(order);
            } else {
                changed = true;
            }
        }
        if (filtered.size() != orders.size()) {
            unit->setOrders(std::move(filtered));
        }
    }
    // Add new DECLARE DEFAULT order to command unit if requested
    if (addOrder && commandUnitNumber > 0) {
        Unit* commandUnit = unitRepo.findByNumber(commandUnitNumber);
        if (commandUnit) {
            std::wstring order = L"DECLARE DEFAULT ";
            order += attitudeText;
            commandUnit->addOrder(std::move(order));
            changed = true;
        }
    }
    return changed;
}

CommandUnitResolution resolveFactionCommandUnit(AppData& appData,
                                                int sourceFactionNumber,
                                                int requestedCommandUnitNumber)
{
    CommandUnitResolution resolution;
    if (sourceFactionNumber <= 0) {
        return resolution;
    }

    const Unit* requestedUnit = nullptr;
    if (requestedCommandUnitNumber > 0) {
        requestedUnit = appData.unitRepository().findByNumber(requestedCommandUnitNumber);
    }

    if (requestedUnit && requestedUnit->getFactionNumber() == sourceFactionNumber) {
        resolution.commandUnitNumber = requestedCommandUnitNumber;
        return resolution;
    }

    resolution.commandUnitNumber = appData.unitRepository().findSmallestUnitNumberForFaction(sourceFactionNumber);
    resolution.usedFallback = (requestedCommandUnitNumber > 0);
    return resolution;
}

bool applyDeclaredAttitudeChanges(AppData& appData,
                                  int sourceFactionNumber,
                                  const std::vector<DeclaredAttitudeChange>& changes)
{
    if (changes.empty() || sourceFactionNumber <= 0) {
        return false;
    }

    Faction* sourceFaction = appData.factionRepository().findByNumber(sourceFactionNumber);
    if (!sourceFaction) {
        return false;
    }

    std::map<int, DeclaredAttitudeChange> collapsed;
    for (const DeclaredAttitudeChange& change : changes) {
        if (change.targetFactionNumber > 0 && change.targetFactionNumber != sourceFactionNumber) {
            collapsed[change.targetFactionNumber] = change;
        }
    }

    if (collapsed.empty()) {
        return false;
    }

    bool changed = false;

    for (const auto& [targetFactionNumber, change] : collapsed) {
        if (change.useDefault) {
            const auto& declared = sourceFaction->getDeclaredAttitudes();
            if (declared.find(targetFactionNumber) != declared.end()) {
                sourceFaction->removeDeclaredAttitude(targetFactionNumber);
                changed = true;
            }
        } else {
            const std::wstring normalizedAttitude = FactionAttitudeUtils::normalizeAttitudeText(change.attitudeText);
            const Faction::Attitude parsed = FactionAttitudeUtils::textToAttitude(normalizedAttitude);
            const auto& declared = sourceFaction->getDeclaredAttitudes();
            const auto existing = declared.find(targetFactionNumber);
            if (existing == declared.end() || existing->second != parsed) {
                sourceFaction->setDeclaredAttitude(targetFactionNumber, parsed);
                changed = true;
            }
        }
    }

    return changed;
}

bool rewriteFactionDeclareOrders(AppData& appData,
                                 int sourceFactionNumber,
                                 int commandUnitNumber,
                                 const std::wstring& originalDefaultAttitudeText,
                                 const std::map<int, std::wstring>& originalDeclaredAttitudesText)
{
    if (sourceFactionNumber <= 0 || commandUnitNumber <= 0) {
        return false;
    }

    Faction* sourceFaction = appData.factionRepository().findByNumber(sourceFactionNumber);
    Unit* commandUnit = appData.unitRepository().findByNumber(commandUnitNumber);
    if (!sourceFaction || !commandUnit || commandUnit->getFactionNumber() != sourceFactionNumber) {
        return false;
    }

    bool changed = false;

    auto& unitRepo = appData.unitRepository();
    for (std::size_t index = 0; index < unitRepo.size(); ++index) {
        const int unitNumber = unitRepo.at(index).getUnitNumber();
        Unit* unit = unitRepo.findByNumber(unitNumber);
        if (!unit || unit->getFactionNumber() != sourceFactionNumber) {
            continue;
        }

        std::vector<std::wstring> filteredOrders;
        filteredOrders.reserve(unit->getOrders().size());
        for (const std::wstring& order : unit->getOrders()) {
            if (isDeclareOrder(order)) {
                changed = true;
                continue;
            }

            filteredOrders.push_back(order);
        }

        if (filteredOrders.size() != unit->getOrders().size()) {
            unit->setOrders(std::move(filteredOrders));
        }
    }

    const Faction::Attitude originalDefault = FactionAttitudeUtils::textToAttitude(originalDefaultAttitudeText);
    if (sourceFaction->getDefaultAttitude() != originalDefault) {
        std::wstring defaultOrder = L"DECLARE DEFAULT ";
        defaultOrder += FactionAttitudeUtils::attitudeToText(sourceFaction->getDefaultAttitude());
        commandUnit->addOrder(std::move(defaultOrder));
        changed = true;
    }

    std::map<int, Faction::Attitude> originalDeclared;
    for (const auto& [factionNumber, attitudeText] : originalDeclaredAttitudesText) {
        if (factionNumber > 0 && factionNumber != sourceFactionNumber) {
            originalDeclared[factionNumber] = FactionAttitudeUtils::textToAttitude(attitudeText);
        }
    }

    std::map<int, Faction::Attitude> currentDeclared;
    for (const auto& [factionNumber, attitude] : sourceFaction->getDeclaredAttitudes()) {
        if (factionNumber > 0 && factionNumber != sourceFactionNumber) {
            currentDeclared[factionNumber] = attitude;
        }
    }

    std::map<int, bool> allTargets;
    for (const auto& [factionNumber, _] : originalDeclared) {
        allTargets[factionNumber] = true;
    }
    for (const auto& [factionNumber, _] : currentDeclared) {
        allTargets[factionNumber] = true;
    }

    for (const auto& [targetFactionNumber, _] : allTargets) {
        const auto oldIt = originalDeclared.find(targetFactionNumber);
        const auto newIt = currentDeclared.find(targetFactionNumber);
        const bool oldExplicit = oldIt != originalDeclared.end();
        const bool newExplicit = newIt != currentDeclared.end();

        if (oldExplicit == newExplicit) {
            if (!oldExplicit) {
                continue;
            }
            if (oldIt->second == newIt->second) {
                continue;
            }
        }

        std::wstring order = L"DECLARE " + std::to_wstring(targetFactionNumber);
        if (newExplicit) {
            order += L" ";
            order += FactionAttitudeUtils::attitudeToText(newIt->second);
        }

        commandUnit->addOrder(std::move(order));
        changed = true;
    }

    return changed;
}

static void appendUnitOrders(const Unit& originUnit, OrderRepository& orderRepository,
                             bool includeFormOrders)
{
    bool insideFormBlock = false;
    int currentFormUnitNumber = 0;

    for (const std::wstring& orderLine : originUnit.getOrders())
    {
        const std::wstring trimmedLine = StringUtils::trimWhitespace(orderLine);
        if (trimmedLine.empty())
        {
            continue;
        }

        if (trimmedLine.rfind(L";", 0) == 0 || trimmedLine.rfind(L"@;", 0) == 0)
        {
            continue;
        }

        int parsedFormUnitNumber = 0;
        if (!insideFormBlock && OrderParsingUtils::tryParseFormNewUnitLine(trimmedLine, parsedFormUnitNumber))
        {
            insideFormBlock = true;
            currentFormUnitNumber = parsedFormUnitNumber;
        }

        const int issuingUnitNumber = insideFormBlock ? currentFormUnitNumber : originUnit.getUnitNumber();
        const bool fromNewUnit = insideFormBlock;

        if (!fromNewUnit || includeFormOrders)
        {
            std::wstring orderToken;
            if (!OrderParsingUtils::tryExtractOrderKeywordUpper(trimmedLine, orderToken))
            {
                orderToken.clear();
            }

            orderRepository.addOrder(
                issuingUnitNumber,
                fromNewUnit,
                originUnit.getXCoordinate(),
                originUnit.getYCoordinate(),
                originUnit.getZCoordinate(),
                std::move(orderToken),
                trimmedLine
            );
        }

        if (insideFormBlock && StringUtils::toUpper(trimmedLine) == L"END")
        {
            insideFormBlock = false;
            currentFormUnitNumber = 0;
        }
    }
}

void syncOrderRepositoryForSavedUnit(AppData& appData,
                                     int originUnitNumber,
                                     bool recalculateAfterOrdersValues)
{
    if (originUnitNumber <= 0)
    {
        return;
    }

    Unit* originUnit = appData.unitRepository().findByNumber(originUnitNumber);
    if (!originUnit)
    {
        return;
    }

    auto& orderRepository = appData.orderRepository();
    orderRepository.removeOrdersForUnit(originUnitNumber, false);
    for (const UnitNew* unitNew : appData.unitNewRepository().findByOriginUnit(originUnitNumber))
    {
        if (unitNew)
        {
            orderRepository.removeNewUnitOrdersAtCoordinates(
                unitNew->getUnitNumber(),
                unitNew->getXCoordinate(),
                unitNew->getYCoordinate(),
                unitNew->getZCoordinate());
        }
    }
    appendUnitOrders(*originUnit, orderRepository, true);

    if (recalculateAfterOrdersValues)
    {
        CommandSimulationService::recalculateAfterOrdersValues(appData);
    }
}

bool addUnitRenameOrder(AppData& appData, int originUnitNumber, int formUnitNumber,
                        const std::wstring& name)
{
    Unit* unit = appData.unitRepository().findByNumber(originUnitNumber);
    if (!unit)
    {
        return false;
    }
    auto orders = unit->getOrders();
    if (!OrderParsingUtils::appendNameUnitOrder(orders, formUnitNumber, name))
    {
        return false;
    }
    unit->setOrders(std::move(orders));
    syncOrderRepositoryForSavedUnit(appData, originUnitNumber, false);
    CommandSimulationService::recalculateAfterOrdersValues(appData);
    OrderWarningService::runForMainFaction(appData);
    return true;
}

void rebuildOrderStateAfterLoad(AppData& appData)
{
    int month = 0;
    int year = 0;
    const bool hasPeriod = appData.reportRepository().getLatestPeriod(month, year);
    const UnitRepository& units = appData.unitRepository();
    if (!hasPeriod)
    {
        for (std::size_t index = 0; index < units.size(); ++index)
        {
            if (!OrderParsingUtils::extractFormNewUnitNumbers(units.at(index).getOrders()).empty())
            {
                throw std::runtime_error("Cannot rebuild formed units without a valid latest report period");
            }
        }
    }

    if (hasPeriod)
    {
        if (!rebuildUnitNewRepositoryFromOrders(units, appData.unitNewRepository(), month, year))
        {
            throw std::runtime_error("Cannot rebuild formed units: duplicate number and coordinates");
        }
    }
    else
    {
        appData.unitNewRepository().clear();
    }

    auto& orders = appData.orderRepository();
    orders.clear();
    for (std::size_t index = 0; index < units.size(); ++index)
    {
        const Unit& unit = units.at(index);
        if (unit.getUnitNumber() > 0)
        {
            const bool currentPeriod = hasPeriod && unit.getMonth() == month && unit.getYear() == year;
            appendUnitOrders(unit, orders, currentPeriod);
        }
    }
}

bool rebuildUnitNewRepositoryFromOrders(const UnitRepository& unitRepository,
                                         UnitNewRepository& unitNewRepository,
                                         int currentMonth,
                                         int currentYear)
{
    unitNewRepository.clear();
    for (std::size_t unitIndex = 0; unitIndex < unitRepository.size(); ++unitIndex)
    {
        const Unit& unit = unitRepository.at(unitIndex);
        if (unit.getMonth() != currentMonth || unit.getYear() != currentYear)
        {
            continue;
        }

        const std::vector<int> formUnitNumbers =
            OrderParsingUtils::extractFormNewUnitNumbers(unit.getOrders());
        for (int formUnitNumber : formUnitNumbers)
        {
            if (!unitNewRepository.add(
                formUnitNumber,
                L"New Unit",
                unit.getStructureId(),
                unit.getXCoordinate(),
                unit.getYCoordinate(),
                unit.getZCoordinate(),
                unit.getFlags(),
                std::map<std::wstring, int>(),
                0,
                0,
                0,
                0,
                0,
                std::map<std::wstring, int>(),
                unit.getMonth(),
                unit.getYear(),
                unit.getUnitNumber()))
            {
                return false;
            }
        }
    }
    return true;
}

int computeNextNewUnitNumber(AppData* appData, int x, int y, int z)
{
    if (!appData)
    {
        return 1;
    }
    int newNumber = 1;
    while (appData->unitNewRepository().hasUnitWithNumberAtCoordinates(newNumber, x, y, z))
    {
        ++newNumber;
    }
    return newNumber;
}

} // namespace OrderBusinessLogic
