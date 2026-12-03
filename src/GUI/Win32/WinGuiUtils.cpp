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
* File: WinGuiUtils.cpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#include "GUI/Win32/WinGuiUtils.hpp"
#include "Function/TradeTaxUtils.hpp"

#include <algorithm>
#include <array>
#include <commctrl.h>

namespace WinGuiUtils
{

std::wstring getWindowText(HWND control)
{
  if (!control)
  {
    return L"";
  }

  const int length = GetWindowTextLengthW(control);
  if (length <= 0)
  {
    return L"";
  }

  std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
  GetWindowTextW(control, text.data(), length + 1);
  return text.c_str();
}

bool populateTaxReportList(HWND list, const std::vector<TradeTaxUtils::TaxingUnitRow>& rows)
{
  if (!list || !ListView_DeleteAllItems(list))
  {
    return false;
  }
  while (Header_GetItemCount(ListView_GetHeader(list)) > 0)
  {
    if (!ListView_DeleteColumn(list, 0))
    {
      return false;
    }
  }
  ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
  std::array<std::wstring, 5> headings {
    L"Men", L"Unit number", L"Unit name", L"Faction number", L"Faction name"
  };
  for (int columnIndex = 0; columnIndex < static_cast<int>(headings.size()); ++columnIndex)
  {
    LVCOLUMNW column {};
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
    column.pszText = headings.at(columnIndex).data();
    column.fmt = columnIndex == 0 || columnIndex == 1 || columnIndex == 3 ? LVCFMT_RIGHT : LVCFMT_LEFT;
    if (ListView_InsertColumn(list, columnIndex, &column) == -1)
    {
      return false;
    }
  }
  int rowIndex = 0;
  for (const TradeTaxUtils::TaxingUnitRow& row : rows)
  {
    std::array<std::wstring, 5> cells {
      std::to_wstring(row.men),
      (row.target.isNewUnit ? L"NEW " : std::wstring{}) + std::to_wstring(row.target.unitNumber),
      row.unitName,
      std::to_wstring(row.factionNumber),
      row.factionName
    };
    LVITEMW item {};
    item.mask = LVIF_TEXT;
    item.iItem = rowIndex;
    item.pszText = cells.at(0).data();
    if (ListView_InsertItem(list, &item) == -1)
    {
      return false;
    }
    for (int columnIndex = 1; columnIndex < static_cast<int>(cells.size()); ++columnIndex)
    {
      item.iSubItem = columnIndex;
      item.pszText = cells.at(columnIndex).data();
      if (!ListView_SetItem(list, &item))
      {
        return false;
      }
    }
    ++rowIndex;
  }
  for (int columnIndex = 0; columnIndex < static_cast<int>(headings.size()); ++columnIndex)
  {
    if (!ListView_SetColumnWidth(list, columnIndex, LVSCW_AUTOSIZE))
    {
      return false;
    }
    const int headerWidth = ListView_GetStringWidth(list, headings.at(columnIndex).c_str()) + 24;
    const int columnWidth = (std::max)(headerWidth, ListView_GetColumnWidth(list, columnIndex));
    if (!ListView_SetColumnWidth(list, columnIndex, columnWidth))
    {
      return false;
    }
  }
  return true;
}

} // namespace WinGuiUtils
