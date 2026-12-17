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
 * File: OrderParsingUtils.hpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once

#include "Data/UnitFlags.hpp"

#include <string>
#include <utility>
#include <vector>

class AppData;
class Skill;

namespace OrderParsingUtils
{
struct StudySkill
{
  std::wstring token;
  const Skill* definition { nullptr };
  int studyCost { 10 };
};

// Unknown four-letter tokens are valid; their study cost is estimated at 10.
bool tryResolveStudySkill(const AppData& appData, const std::wstring& operand, StudySkill& result);

enum class WarningGiveMode
{
  Quantity,
  All,
  AllExcept
};

enum class GiveTakeParseError
{
  None,
  MissingItem
};

struct WarningGiveTakeOrder
{
  bool isTake { false };
  bool isUnitTransfer { false };
  int otherUnitNumber { 0 };
  bool otherUnitIsNew { false };
  WarningGiveMode mode { WarningGiveMode::Quantity };
  int quantity { 0 };
  int exceptQuantity { 0 };
  std::wstring itemOperand;
  bool itemOperandWasQuoted { false };
};

struct TransportOrder
{
  bool isDistribute { false };
  int targetUnitNumber { 0 };
  bool targetIsNewUnit { false };
  WarningGiveMode mode { WarningGiveMode::Quantity };
  int quantity { 0 };
  int exceptQuantity { 0 };
  std::wstring itemOperand;
  bool itemOperandWasQuoted { false };
};

bool tryParseIntStrict(const std::wstring& value, int& parsed);

bool tokenizeOrderLine(const std::wstring& line,
                       std::vector<std::wstring>& tokens,
                       std::vector<bool>& tokenWasQuoted);

bool tryExtractOrderKeywordUpper(const std::wstring& orderLine, std::wstring& keyword);
bool applyUnitFlagOrder(const std::wstring& orderLine, UnitFlags& flags);
bool tryParseCombatOrder(const std::wstring& orderLine, std::wstring& skillOperand);
bool tryParseTeachOrder(const std::wstring& orderLine, std::vector<std::pair<int, bool>>& students);
bool isMonthLongOrderLine(const std::wstring& orderLine);
std::wstring findMonthLongOrderText(const std::vector<std::wstring>& orders);

/**
 * GIVE accepts unit quantity item, unit ALL operand, unit ALL item EXCEPT quantity,
 * or unit UNIT. ALL operands can name an item or an item class; class expansion
 * is not performed here. A single leading @ is a repeat marker, never a comment.
 * TAKE requires FROM before the unit and accepts the item-transfer forms only.
 */
bool tryParseGiveTakeOrder(const std::wstring& orderLine, WarningGiveTakeOrder& parsedOrder,
                          GiveTakeParseError* error = nullptr);

/**
 * TRANSPORT accepts unit quantity item, unit ALL item, or unit ALL item EXCEPT amount.
 * DISTRIBUTE retains the same grammar. A leading @ and NEW unit references are supported.
 * The command kind is preserved: TRANSPORT requires a quartermaster destination;
 * DISTRIBUTE requires a quartermaster source and a non-quartermaster destination.
 */
bool tryParseTransportOrder(const std::wstring& orderLine, TransportOrder& parsedOrder);

bool tryResolveItemTokenForWarning(const AppData& appData,
                                   const std::wstring& operand,
                                   bool operandWasQuoted,
                                   std::wstring& resolvedToken);

bool tryParseFormNewUnitLine(const std::wstring& orderLine, int& newUnitNumber);
std::vector<int> extractFormNewUnitNumbers(const std::vector<std::wstring>& orders);
std::vector<std::wstring> filterOrdersIgnoringFormBlocks(const std::vector<std::wstring>& orders);
std::vector<std::wstring> extractFormNewUnitBlock(const std::vector<std::wstring>& orders,
                                                  int formUnitNumber);

// Appends a quoted NAME UNIT order to the origin unit or a completed FORM block.
bool appendNameUnitOrder(std::vector<std::wstring>& orders, int formUnitNumber,
                         const std::wstring& name);
}
