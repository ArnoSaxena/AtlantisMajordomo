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
 * File: ItemRepository.hpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once

#include "Data/Item.hpp"

#include <cstddef>
#include <string>
#include <vector>

/**
* @brief Repository for item entities.
*
* Uses identifier token as the stable identifier and enforces uniqueness.
*/
class ItemRepository
{
public:
  ItemRepository() = default;
  virtual ~ItemRepository() = default;

  ItemRepository(const ItemRepository&) = default;
  ItemRepository& operator=(const ItemRepository&) = default;
  ItemRepository(ItemRepository&&) = default;
  ItemRepository& operator=(ItemRepository&&) = default;

  virtual bool add(std::wstring identifierToken,
          std::wstring itemName,
          int weight,
          bool meeleWeapon,
          bool rangedWeapon,
          bool armour,
          bool resource,
          bool mount,
          int moves,
          int walkCapacity,
          int rideCapacity,
          int swimCapacity,
          int flyCapacity,
          bool man);

  bool removeByIdentifierToken(const std::wstring& identifierToken);

  virtual Item* findByIdentifierToken(const std::wstring& identifierToken);
  virtual const Item* findByIdentifierToken(const std::wstring& identifierToken) const;

  virtual const Item* findByItemName(const std::wstring& itemName) const;

  /**
  * @brief Resolves a race name (possibly plural, e.g. "gnolls", "lizardmen") or
  *        an already-correct token (e.g. "GNOL") to the canonical item token.
  *
  * Lookup order:
  *   1. Exact token match via findByIdentifierToken.
  *   2. Exact name match via findByItemName.
  *   3. De-pluralized name: strips trailing 's', replaces "men"→"man",
  *      or replaces "ves"→"f" (handles "elves"→"elf", "dwarves"→"dwarf").
  *
  * @return The identifier token when a match is found, or @p nameOrToken unchanged.
  */
  virtual std::wstring resolveRaceNameToToken(const std::wstring& nameOrToken) const;

  virtual void clear();

  virtual std::size_t size() const;
  virtual const Item& at(std::size_t index) const;

  const std::wstring& getLastError() const;

  virtual int calculateTotalWeight(const std::map<std::wstring, int>& itemCounts) const;
  virtual int calculateManItemCount(const std::map<std::wstring, int>& itemCounts) const;
  // Best minimum move rate using one mount per man; 0 without known men.
  virtual int calculateMoves(const std::map<std::wstring, int>& itemCounts) const;

private:
  std::vector<Item> items_;
  std::wstring      lastError_;
};
