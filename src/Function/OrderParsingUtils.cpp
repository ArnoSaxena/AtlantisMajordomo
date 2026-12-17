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
 * File: OrderParsingUtils.cpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#include "Function/OrderParsingUtils.hpp"

#include "Data/AppData.hpp"
#include "Data/Commands.hpp"
#include "Data/Item.hpp"
#include "Data/Skill.hpp"
#include "Function/StringUtils.hpp"

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <set>
#include <utility>

namespace OrderParsingUtils
{
bool tryResolveStudySkill(const AppData& appData, const std::wstring& operand, StudySkill& result)
{
  result = {};
  const std::wstring token = StringUtils::toUpper(StringUtils::trimWhitespace(operand));
  const Skill* definition = appData.skillRepository().findByIdentifier(token);
  if (!definition &&
      (token.size() != 4 || !std::all_of(token.begin(), token.end(),
        [](wchar_t ch) { return ch >= L'A' && ch <= L'Z'; })))
  {
    return false;
  }
  result.token = definition ? definition->getIdentifierToken() : token;
  result.definition = definition;
  result.studyCost = definition ? definition->getStudyCost() : 10;
  return true;
}

bool tryParseIntStrict(const std::wstring& value, int& parsed)
{
  try
  {
    std::size_t consumed = 0;
    parsed = std::stoi(value, &consumed);
    return consumed == value.size();
  }
  catch (...)
  {
    return false;
  }
}

bool tokenizeOrderLine(const std::wstring& line,
                       std::vector<std::wstring>& tokens,
                       std::vector<bool>& tokenWasQuoted)
{
  tokens.clear();
  tokenWasQuoted.clear();

  std::wstring currentToken;
  bool currentWasQuoted = false;
  bool inQuotes = false;
  bool escapeNext = false;
  const std::wstring input = StringUtils::trimWhitespace(line);

  for (std::size_t index = 0; index < input.size(); ++index)
  {
    const wchar_t ch = input[index];
    if (escapeNext)
    {
      currentToken.push_back(ch);
      escapeNext = false;
      continue;
    }

    if (ch == L'\\')
    {
      if (inQuotes)
      {
        escapeNext = true;
      }
      else if (index + 1 >= input.size() || input[index + 1] != L'"')
      {
        currentToken.push_back(ch);
      }
      continue;
    }

    if (ch == L'"')
    {
      inQuotes = !inQuotes;
      currentWasQuoted = true;
      continue;
    }

    if (!inQuotes && ch == L';')
    {
      break;
    }

    if (!inQuotes && ch == L'@' && index != 0)
    {
      return false;
    }

    if (!inQuotes && iswspace(ch))
    {
      if (!currentToken.empty())
      {
        tokens.push_back(currentToken);
        tokenWasQuoted.push_back(currentWasQuoted);
        currentToken.clear();
        currentWasQuoted = false;
      }
      continue;
    }

    currentToken.push_back(ch);
  }

  if (escapeNext || inQuotes)
  {
    return false;
  }

  if (!currentToken.empty())
  {
    tokens.push_back(currentToken);
    tokenWasQuoted.push_back(currentWasQuoted);
  }

  return true;
}

bool tryExtractOrderKeywordUpper(const std::wstring& orderLine, std::wstring& keyword)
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

  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  keyword = StringUtils::toUpper(tokens[tokenIndex]);
  return !keyword.empty();
}

bool applyUnitFlagOrder(const std::wstring& orderLine, UnitFlags& flags)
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

  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  const std::wstring keyword = StringUtils::toUpper(tokens[tokenIndex]);
  const std::size_t operandCount = tokens.size() - tokenIndex - 1;
  const auto parseBoolean = [&tokens, tokenIndex](bool& value)
  {
    if (tokens.size() != tokenIndex + 2)
    {
      return false;
    }
    const std::wstring normalized = StringUtils::toUpper(tokens[tokenIndex + 1]);
    if (normalized == L"TRUE" || normalized == L"T" || normalized == L"ON" ||
        normalized == L"YES" || normalized == L"1")
    {
      value = true;
      return true;
    }
    if (normalized == L"FALSE" || normalized == L"F" || normalized == L"OFF" ||
        normalized == L"NO" || normalized == L"0")
    {
      value = false;
      return true;
    }
    return false;
  };

  bool value = false;
  if (keyword == L"AVOID")
  {
    if (!parseBoolean(value)) return false;
    flags.avoid = value;
    if (value) flags.guard = false;
    return true;
  }
  if (keyword == L"BEHIND")
  {
    if (!parseBoolean(flags.behind)) return false;
    return true;
  }
  if (keyword == L"GUARD")
  {
    if (!parseBoolean(value)) return false;
    flags.guard = value;
    if (value) flags.avoid = false;
    return true;
  }
  if (keyword == L"HOLD")
  {
    return parseBoolean(flags.hold);
  }
  if (keyword == L"NOAID")
  {
    return parseBoolean(flags.noaid);
  }
  if (keyword == L"NOCROSS")
  {
    return parseBoolean(flags.nocross);
  }
  if (keyword == L"SHARE")
  {
    return parseBoolean(flags.share);
  }
  if (keyword == L"REVEAL")
  {
    if (operandCount == 0)
    {
      flags.reveal = UnitFlags::Reveal::NoArgument;
      return true;
    }
    if (operandCount != 1) return false;
    const std::wstring argument = StringUtils::toUpper(tokens[tokenIndex + 1]);
    if (argument == L"UNIT")
    {
      flags.reveal = UnitFlags::Reveal::Unit;
      return true;
    }
    if (argument == L"FACTION")
    {
      flags.reveal = UnitFlags::Reveal::Faction;
      return true;
    }
    return false;
  }
  if (keyword == L"CONSUME")
  {
    if (operandCount == 0)
    {
      flags.consume = UnitFlags::Consume::NoArgument;
      return true;
    }
    if (operandCount != 1) return false;
    const std::wstring argument = StringUtils::toUpper(tokens[tokenIndex + 1]);
    if (argument == L"UNIT")
    {
      flags.consume = UnitFlags::Consume::Unit;
      return true;
    }
    if (argument == L"FACTION")
    {
      flags.consume = UnitFlags::Consume::Faction;
      return true;
    }
    return false;
  }
  if (keyword == L"SPOILS")
  {
    if (operandCount == 0)
    {
      flags.spoils = UnitFlags::Spoils::All;
      return true;
    }
    if (operandCount != 1) return false;
    const std::wstring argument = StringUtils::toUpper(tokens[tokenIndex + 1]);
    if (argument == L"NONE") flags.spoils = UnitFlags::Spoils::None;
    else if (argument == L"WALK") flags.spoils = UnitFlags::Spoils::Walk;
    else if (argument == L"RIDE") flags.spoils = UnitFlags::Spoils::Ride;
    else if (argument == L"FLY") flags.spoils = UnitFlags::Spoils::Fly;
    else if (argument == L"SWIM") flags.spoils = UnitFlags::Spoils::Swim;
    else if (argument == L"SAIL") flags.spoils = UnitFlags::Spoils::Sail;
    else if (argument == L"ALL") flags.spoils = UnitFlags::Spoils::All;
    else return false;
    return true;
  }

  return false;
}

bool tryParseCombatOrder(const std::wstring& orderLine, std::wstring& skillOperand)
{
  skillOperand.clear();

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

  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  if (StringUtils::toUpper(tokens[tokenIndex]) != L"COMBAT")
  {
    return false;
  }

  ++tokenIndex;
  if (tokens.size() == tokenIndex + 1)
  {
    skillOperand = tokens[tokenIndex];
  }

  return true;
}

bool tryParseTeachOrder(const std::wstring& orderLine, std::vector<std::pair<int, bool>>& students)
{
  students.clear();
  std::vector<std::wstring> tokens;
  std::vector<bool> quoted;
  if (!tokenizeOrderLine(orderLine, tokens, quoted) || tokens.empty())
  {
    return false;
  }
  std::size_t index = 0;
  if (!tokens.front().empty() && tokens.front().front() == L'@')
  {
    if (tokens.front().size() == 1)
      index = 1;
    else
      tokens.front().erase(tokens.front().begin());
  }
  if (index >= tokens.size() || StringUtils::toUpper(tokens[index]) != L"TEACH")
  {
    return false;
  }
  for (++index; index < tokens.size(); ++index)
  {
    const bool isNew = StringUtils::toUpper(tokens[index]) == L"NEW";
    if (isNew && ++index >= tokens.size())
    {
      break;
    }
    int number = 0;
    if (tryParseIntStrict(tokens[index], number) && number > 0)
    {
      students.emplace_back(number, isNew);
    }
  }
  return !students.empty();
}

bool tryParseFormNewUnitLine(const std::wstring& orderLine, int& newUnitNumber)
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

  if (tokenIndex >= tokens.size() || StringUtils::toUpper(tokens[tokenIndex]) != L"FORM")
  {
    return false;
  }

  ++tokenIndex;
  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  int parsedNumber = 0;
  if (!tryParseIntStrict(tokens[tokenIndex], parsedNumber) || parsedNumber <= 0)
  {
    return false;
  }

  newUnitNumber = parsedNumber;
  return true;
}

std::vector<int> extractFormNewUnitNumbers(const std::vector<std::wstring>& orders)
{
  std::vector<int> formUnitNumbers;
  std::set<int> seenUnitNumbers;
  bool insideFormBlock = false;
  int currentFormUnitNumber = 0;

  for (const std::wstring& order : orders)
  {
    if (!insideFormBlock)
    {
      int formUnitNumber = 0;
      if (tryParseFormNewUnitLine(order, formUnitNumber))
      {
        insideFormBlock = true;
        currentFormUnitNumber = formUnitNumber;
      }
      continue;
    }

    const std::wstring trimmed = StringUtils::trimWhitespace(order);
    if (StringUtils::toUpper(trimmed) == L"END")
    {
      if (currentFormUnitNumber > 0 && seenUnitNumbers.insert(currentFormUnitNumber).second)
      {
        formUnitNumbers.push_back(currentFormUnitNumber);
      }
      insideFormBlock = false;
      currentFormUnitNumber = 0;
    }
  }

  return formUnitNumbers;
}

std::vector<std::wstring> filterOrdersIgnoringFormBlocks(const std::vector<std::wstring>& orders)
{
  std::vector<std::wstring> filteredOrders;
  bool insideFormBlock = false;

  for (const std::wstring& order : orders)
  {
    if (!insideFormBlock)
    {
      int formUnitNumber = 0;
      if (tryParseFormNewUnitLine(order, formUnitNumber))
      {
        insideFormBlock = true;
        continue;
      }

      filteredOrders.push_back(order);
      continue;
    }

    const std::wstring trimmed = StringUtils::trimWhitespace(order);
    if (StringUtils::toUpper(trimmed) == L"END")
    {
      insideFormBlock = false;
    }
  }

  return filteredOrders;
}

std::vector<std::wstring> extractFormNewUnitBlock(const std::vector<std::wstring>& orders,
                                                  int formUnitNumber)
{
  std::vector<std::wstring> blockLines;
  bool insideFormBlock = false;

  for (const std::wstring& order : orders)
  {
    if (!insideFormBlock)
    {
      int parsedFormUnitNumber = 0;
      if (tryParseFormNewUnitLine(order, parsedFormUnitNumber) &&
          parsedFormUnitNumber == formUnitNumber)
      {
        insideFormBlock = true;
        blockLines.push_back(order);
      }
      continue;
    }

    blockLines.push_back(order);
    const std::wstring trimmed = StringUtils::trimWhitespace(order);
    if (StringUtils::toUpper(trimmed) == L"END")
    {
      break;
    }
  }

  return blockLines;
}

bool appendNameUnitOrder(std::vector<std::wstring>& orders, int formUnitNumber,
                         const std::wstring& name)
{
  if (formUnitNumber < 0 || StringUtils::trimWhitespace(name).empty() ||
      name.find_first_of(L"\r\n") != std::wstring::npos)
  {
    return false;
  }

  std::size_t insertionIndex = orders.size();
  bool insideForm = false;
  bool foundForm = false;
  int currentForm = 0;
  for (std::size_t index = 0; index < orders.size(); ++index)
  {
    if (!insideForm)
    {
      if (tryParseFormNewUnitLine(orders[index], currentForm))
      {
        insideForm = true;
      }
    }
    else if (StringUtils::toUpper(StringUtils::trimWhitespace(orders[index])) == L"END")
    {
      if (currentForm == formUnitNumber && formUnitNumber > 0 && !foundForm)
      {
        insertionIndex = index;
        foundForm = true;
      }
      insideForm = false;
    }
  }
  if (insideForm || (formUnitNumber > 0 && !foundForm))
  {
    return false;
  }

  std::wstring order = L"NAME UNIT \"";
  for (const wchar_t ch : name)
  {
    if (ch == L'\\' || ch == L'"')
    {
      order += L'\\';
    }
    order += ch;
  }
  order += L'"';
  orders.insert(orders.begin() + insertionIndex, std::move(order));
  return true;
}

bool isMonthLongOrderLine(const std::wstring& orderLine)
{
  std::wstring keyword;
  if (!tryExtractOrderKeywordUpper(orderLine, keyword))
  {
    return false;
  }

  const std::vector<std::wstring> monthLongOrders = Commands::getFullMonthOrderKeywords();
  return std::find(monthLongOrders.begin(), monthLongOrders.end(), keyword) != monthLongOrders.end();
}

std::wstring findMonthLongOrderText(const std::vector<std::wstring>& orders)
{
  for (const std::wstring& orderLine : orders)
  {
    if (isMonthLongOrderLine(orderLine))
    {
      return StringUtils::trimWhitespace(orderLine);
    }
  }

  return L"";
}

bool tryParseGiveTakeOrder(const std::wstring& orderLine, WarningGiveTakeOrder& parsedOrder,
                          GiveTakeParseError* error)
{
  parsedOrder = {};
  if (error)
  {
    *error = GiveTakeParseError::None;
  }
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

  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  const std::wstring commandToken = StringUtils::toUpper(tokens[tokenIndex]);
  if (commandToken == L"GIVE")
  {
    parsedOrder.isTake = false;
  }
  else if (commandToken == L"TAKE")
  {
    parsedOrder.isTake = true;
  }
  else
  {
    return false;
  }
  ++tokenIndex;

  if (parsedOrder.isTake)
  {
    if (tokenIndex >= tokens.size() || StringUtils::toUpper(tokens[tokenIndex]) != L"FROM")
    {
      return false;
    }
    ++tokenIndex;
  }

  parsedOrder.otherUnitIsNew = false;
  if (tokenIndex < tokens.size() && StringUtils::toUpper(tokens[tokenIndex]) == L"NEW")
  {
    parsedOrder.otherUnitIsNew = true;
    ++tokenIndex;
  }

  if (tokenIndex >= tokens.size() || !tryParseIntStrict(tokens[tokenIndex], parsedOrder.otherUnitNumber) || parsedOrder.otherUnitNumber <= 0)
  {
    return false;
  }
  ++tokenIndex;

  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  if (!parsedOrder.isTake && StringUtils::toUpper(tokens[tokenIndex]) == L"UNIT")
  {
    parsedOrder.isUnitTransfer = true;
    return tokenIndex + 1 == tokens.size();
  }

  const std::wstring amountToken = StringUtils::toUpper(tokens[tokenIndex]);
  if (amountToken == L"ALL")
  {
    parsedOrder.mode = WarningGiveMode::All;
    ++tokenIndex;
    if (tokenIndex >= tokens.size())
    {
      if (error)
      {
        *error = GiveTakeParseError::MissingItem;
      }
      return false;
    }

    parsedOrder.itemOperand = tokens[tokenIndex];
    parsedOrder.itemOperandWasQuoted = tokenWasQuoted[tokenIndex];
    ++tokenIndex;

    // Support optional trailing: ALL <item> EXCEPT <n>
    if (tokenIndex < tokens.size())
    {
      if (StringUtils::toUpper(tokens[tokenIndex]) != L"EXCEPT")
      {
        return false;
      }
      ++tokenIndex;

      if (tokenIndex >= tokens.size() || !tryParseIntStrict(tokens[tokenIndex], parsedOrder.exceptQuantity) || parsedOrder.exceptQuantity < 0)
      {
        return false;
      }
      parsedOrder.mode = WarningGiveMode::AllExcept;
      ++tokenIndex;
    }

    return tokenIndex == tokens.size();
  }

  parsedOrder.mode = WarningGiveMode::Quantity;
  if (!tryParseIntStrict(tokens[tokenIndex], parsedOrder.quantity) || parsedOrder.quantity <= 0)
  {
    return false;
  }
  ++tokenIndex;

  if (tokenIndex >= tokens.size())
  {
    if (error)
    {
      *error = GiveTakeParseError::MissingItem;
    }
    return false;
  }

  parsedOrder.itemOperand = tokens[tokenIndex];
  parsedOrder.itemOperandWasQuoted = tokenWasQuoted[tokenIndex];
  ++tokenIndex;

  return tokenIndex == tokens.size();
}

bool tryParseTransportOrder(const std::wstring& orderLine, TransportOrder& parsedOrder)
{
  parsedOrder = {};
  std::vector<std::wstring> tokens;
  std::vector<bool> tokenWasQuoted;
  if (!tokenizeOrderLine(orderLine, tokens, tokenWasQuoted) || tokens.empty())
  {
    return false;
  }

  std::size_t tokenIndex = 0;
  if (tokens.front().front() == L'@')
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

  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  const std::wstring keyword = StringUtils::toUpper(tokens[tokenIndex++]);
  if (keyword != L"TRANSPORT" && keyword != L"DISTRIBUTE")
  {
    return false;
  }
  parsedOrder.isDistribute = keyword == L"DISTRIBUTE";

  if (tokenIndex < tokens.size() && StringUtils::toUpper(tokens[tokenIndex]) == L"NEW")
  {
    parsedOrder.targetIsNewUnit = true;
    ++tokenIndex;
  }

  if (tokenIndex >= tokens.size() ||
      !tryParseIntStrict(tokens[tokenIndex], parsedOrder.targetUnitNumber) ||
      parsedOrder.targetUnitNumber <= 0)
  {
    return false;
  }
  ++tokenIndex;

  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  const std::wstring amountToken = StringUtils::toUpper(tokens[tokenIndex++]);
  if (amountToken == L"ALL")
  {
    parsedOrder.mode = WarningGiveMode::All;
  }
  else if (!tryParseIntStrict(amountToken, parsedOrder.quantity) || parsedOrder.quantity <= 0)
  {
    return false;
  }

  if (tokenIndex >= tokens.size())
  {
    return false;
  }

  parsedOrder.itemOperand = tokens[tokenIndex];
  parsedOrder.itemOperandWasQuoted = tokenWasQuoted[tokenIndex++];
  if (parsedOrder.mode == WarningGiveMode::All && tokenIndex < tokens.size())
  {
    if (StringUtils::toUpper(tokens[tokenIndex++]) != L"EXCEPT" ||
        tokenIndex >= tokens.size() ||
        !tryParseIntStrict(tokens[tokenIndex], parsedOrder.exceptQuantity) ||
        parsedOrder.exceptQuantity < 0)
    {
      return false;
    }
    parsedOrder.mode = WarningGiveMode::AllExcept;
    ++tokenIndex;
  }

  return tokenIndex == tokens.size();
}

bool tryResolveItemTokenForWarning(const AppData& appData,
                                   const std::wstring& operand,
                                   bool operandWasQuoted,
                                   std::wstring& resolvedToken)
{
  std::wstring normalized = StringUtils::normalizeToken(operand);
  if (!normalized.empty() && appData.itemRepository().findByIdentifierToken(normalized))
  {
    resolvedToken = normalized;
    return true;
  }

  std::wstring targetName = StringUtils::trimWhitespace(operand);
  bool treatAsQuotedName = operandWasQuoted;
  if (targetName.size() >= 2 && targetName.front() == L'"' && targetName.back() == L'"')
  {
    targetName = StringUtils::trimWhitespace(targetName.substr(1, targetName.size() - 2));
    treatAsQuotedName = true;
  }

  if (targetName.empty())
  {
    return false;
  }

  // Accept explicit quoted names and also unquoted names.
  (void)treatAsQuotedName;

  const std::wstring normalizedName = StringUtils::toUpper(targetName);
  for (std::size_t index = 0; index < appData.itemRepository().size(); ++index)
  {
    const Item& item = appData.itemRepository().at(index);
    if (StringUtils::toUpper(StringUtils::trimWhitespace(item.getItemName())) == normalizedName)
    {
      resolvedToken = StringUtils::normalizeToken(item.getIdentifierToken());
      return !resolvedToken.empty();
    }
  }

  return false;
}
}
