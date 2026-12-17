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
 * File: OrderBusinessLogic.hpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once

#include "Data/Faction.hpp"

#include <string>
#include <vector>
#include <map>

class AppData;
class Unit;
class UnitNewRepository;
class UnitRepository;

namespace OrderBusinessLogic
{
// Transport eligibility requires QUAM level 1+ and ownership of a caravanserai.
bool isQualifiedQuartermaster(const AppData& appData, int unitNumber);

struct DeclaredAttitudeChange
{
	int targetFactionNumber { 0 };
	bool useDefault { false };
	std::wstring attitudeText;
};

struct CommandUnitResolution
{
	int commandUnitNumber { 0 };
	bool usedFallback { false };
};

struct FactionTypeOrderState
{
	std::map<std::wstring, int> values;
	std::wstring order;
	std::wstring error;
};

bool parseFactionTypeOrder(const std::wstring& order, std::map<std::wstring, int>& values);
std::wstring buildFactionTypeOrder(const std::map<std::wstring, int>& values);
FactionTypeOrderState getFactionTypeOrderState(const UnitRepository& units, const Faction& faction);
// An empty order resets the allocation. Nonempty orders are placed before any FORM blocks.
// Throws for an unavailable command unit, without modifying orders.
std::vector<int> rewriteFactionTypeOrder(UnitRepository& units, const Faction& faction,
                                         const std::wstring& order);
void setFactionTypeOrder(AppData& appData, const Faction& faction, const std::wstring& order);

// Updates DECLARE DEFAULT orders: removes all such orders from all units, and adds the correct one to the command unit if needed.
// Returns true if any changes were made.
bool updateDeclareDefaultOrder(AppData& appData, int commandUnitNumber, const std::wstring& attitudeText, bool addOrder);

// Resolves command unit selection for a faction, falling back to the faction default command unit when invalid.
CommandUnitResolution resolveFactionCommandUnit(AppData& appData,
												int sourceFactionNumber,
												int requestedCommandUnitNumber);

// Applies changed per-faction attitudes by updating faction data only.
bool applyDeclaredAttitudeChanges(AppData& appData,
								  int sourceFactionNumber,
								  const std::vector<DeclaredAttitudeChange>& changes);

// Rewrites all DECLARE-based faction commands for the given faction onto the selected command unit.
bool rewriteFactionDeclareOrders(AppData& appData,
								 int sourceFactionNumber,
								 int commandUnitNumber,
								 const std::wstring& originalDefaultAttitudeText,
								 const std::map<int, std::wstring>& originalDeclaredAttitudesText);

// Rebuilds OrderRepository entries for a saved origin unit.
// - Orders outside FORM/END blocks are stored under origin unit with fromNewUnit=false.
// - Orders inside each FORM/END block are stored under the FORM unit id with fromNewUnit=true.
void syncOrderRepositoryForSavedUnit(AppData& appData,
									 int originUnitNumber,
									 bool recalculateAfterOrdersValues = true);

// Adds a rename to an origin unit or its FORM block and reruns the order simulation.
bool addUnitRenameOrder(AppData& appData, int originUnitNumber, int formUnitNumber,
                        const std::wstring& name);

// Rebuilds tracked orders and current-period FORM previews after loading.
// Throws if FORM orders cannot be associated with a valid report period.
void rebuildOrderStateAfterLoad(AppData& appData);

// Rebuilds FORM NEW preview entries from current unit orders; false on a duplicate.
bool rebuildUnitNewRepositoryFromOrders(const UnitRepository& unitRepository,
                                        UnitNewRepository& unitNewRepository,
                                        int currentMonth,
                                        int currentYear);

// Returns the next available unit number for a FORM order at the given coordinates.
int computeNextNewUnitNumber(AppData* appData, int x, int y, int z);

// Builds a GIVE command using the receiving unit's orders and the origin unit's inventory.
std::wstring buildGiveCommand(AppData& appData,
							  int originUnitNumber,
							  int targetUnitNumber,
							  bool isNewRef,
							  const std::wstring& itemToken);

struct GiveAllItemsResult
{
	std::vector<std::wstring> orders;
	std::wstring error;
};

// Generates GIVE orders from reported inventory, or an error without any orders.
GiveAllItemsResult buildGiveAllItemsCommands(const Unit& origin, const Unit* target,
                                             const std::vector<std::wstring>& existingOrders);
}

namespace FactionAttitudeUtils
{
const wchar_t* attitudeToText(Faction::Attitude attitude);
Faction::Attitude textToAttitude(const std::wstring& text);
std::wstring normalizeAttitudeText(const std::wstring& text);
}
