/* 
 * Copyright (C) 2026 Arno Saxena
 *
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
 * File: TradeTaxTabContent.cpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#include "GUI/Win32/TradeTaxTabContent.hpp"
#include "GUI/Common/UiProfilePolicy.hpp"

#include "Data/AppData.hpp"
#include "AppConfig.hpp"
#include "Function/MapUtils.hpp"
#include "GUI/Win32/UiSizeProfile.hpp"
#include "GUI/Win32/WinSizingUtils.hpp"
#include "GUI/Win32/WinGuiUtils.hpp"

#include <commctrl.h>

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <utility>

namespace
{
constexpr int kTaxButtonId = 12101;
constexpr int kResourcesButtonId = 12102;
constexpr int kListId = 12103;
constexpr int kReportUnitsListId = 12104;
constexpr int kMaintenanceButtonId = 12105;
constexpr int kTradesButtonId = 12106;
constexpr UINT_PTR kPanelSubclassId = 1;
constexpr int kToolbarHeight = 34;
constexpr int kGap = 6;

// Selected radio button background.
constexpr COLORREF kSelectedButtonBackgroundColor = RGB(0, 96, 32);
// Selected radio button text.
constexpr COLORREF kSelectedButtonTextColor = RGB(255, 255, 255);
// Satisfied tax/resource row, or maintenance with surplus silver.
constexpr COLORREF kSatisfiedRowColor = RGB(204, 255, 204);
// Tax row has less than one full potential taxer remaining.
constexpr COLORREF kPartialTaxRowColor = RGB(255, 245, 180);
// Row still needs attention.
constexpr COLORREF kAttentionRowColor = RGB(255, 210, 210);

UiSizeProfile::Metrics resolveUiMetrics(HWND referenceWindow)
{
  const UiSizeProfile::DisplayInfo displayInfo = UiSizeProfile::queryDisplayInfoForWindow(
    referenceWindow != nullptr ? referenceWindow : GetDesktopWindow());
  const UiSizeProfile::Profile effectiveProfile = UiProfilePolicy::resolveProfile(UiSizeProfile::Profile::Auto, displayInfo);
  return UiSizeProfile::getMetrics(effectiveProfile);
}

COLORREF colorForSeverity(TradeTaxUtils::RowSeverity severity)
{
  switch (severity)
  {
    case TradeTaxUtils::RowSeverity::Green:
      return kSatisfiedRowColor;
    case TradeTaxUtils::RowSeverity::Yellow:
      return kPartialTaxRowColor;
    case TradeTaxUtils::RowSeverity::Red:
    default:
      return kAttentionRowColor;
  }
}

std::wstring coordinatesAtRow(HWND list, int row, int column = 0)
{
  if (row < 0)
  {
    return {};
  }
  wchar_t coordinates[64] {};
  ListView_GetItemText(list, row, column, coordinates, static_cast<int>(std::size(coordinates)));
  return coordinates;
}
}

bool TradeTaxTabContent::create(HWND parentWindow, HINSTANCE instance, AppData& appData,
                                const AppConfig& appConfig)
{
  appData_ = &appData;
  appConfig_ = &appConfig;
  const UiSizeProfile::Metrics metrics = resolveUiMetrics(parentWindow);

  panel_ = CreateWindowExW(
    0,
    L"STATIC",
    nullptr,
    WS_CHILD | WS_CLIPSIBLINGS,
    0, 0, 100, 100,
    parentWindow,
    nullptr,
    instance,
    nullptr);

  if (!panel_)
  {
    return false;
  }
  SetWindowSubclass(panel_, &TradeTaxTabContent::panelSubclassProc, kPanelSubclassId, reinterpret_cast<DWORD_PTR>(this));

  summaryLabel_ = CreateWindowExW(
    0,
    L"STATIC",
    L"Tax Regions: 0, Trade Regions: 0",
    WS_CHILD | SS_LEFT | SS_NOPREFIX,
    0, 0, 300, WinSizingUtils::scalePx(22, metrics),
    panel_,
    nullptr,
    instance,
    nullptr);

  taxButton_ = CreateWindowExW(
    0,
    L"BUTTON",
    L"Tax",
    WS_CHILD | BS_OWNERDRAW,
    0, 0, 100, WinSizingUtils::scalePx(28, metrics),
    panel_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kTaxButtonId)),
    instance,
    nullptr);

  resourcesButton_ = CreateWindowExW(
    0,
    L"BUTTON",
    L"Resources",
    WS_CHILD | BS_OWNERDRAW,
    0, 0, 130, WinSizingUtils::scalePx(28, metrics),
    panel_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kResourcesButtonId)),
    instance,
    nullptr);

  maintenanceButton_ = CreateWindowExW(
    0,
    L"BUTTON",
    L"Maintenance",
    WS_CHILD | BS_OWNERDRAW,
    0, 0, 150, WinSizingUtils::scalePx(28, metrics),
    panel_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kMaintenanceButtonId)),
    instance,
    nullptr);

  tradesButton_ = CreateWindowExW(
    0, L"BUTTON", L"Trades", WS_CHILD | BS_OWNERDRAW,
    0, 0, 100, WinSizingUtils::scalePx(28, metrics), panel_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kTradesButtonId)), instance, nullptr);

  list_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    WC_LISTVIEWW,
    nullptr,
    WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
    0, 0, 100, 100,
    panel_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kListId)),
    instance,
    nullptr);

  reportSummary_ = CreateWindowExW(
    WS_EX_CLIENTEDGE, L"EDIT", nullptr,
    WS_CHILD | ES_MULTILINE | ES_READONLY | WS_VSCROLL,
    0, 0, 100, 100, panel_, nullptr, instance, nullptr);
  reportUnitsLabel_ = CreateWindowExW(
    0, L"STATIC", L"Taxing units", WS_CHILD | SS_LEFT | SS_NOPREFIX,
    0, 0, 100, 22, panel_, nullptr, instance, nullptr);
  reportUnitsList_ = CreateWindowExW(
    WS_EX_CLIENTEDGE, WC_LISTVIEWW, nullptr,
    WS_CHILD | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
    0, 0, 100, 100, panel_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kReportUnitsListId)), instance, nullptr);

  if (!summaryLabel_ || !taxButton_ || !resourcesButton_ || !maintenanceButton_ || !tradesButton_ || !list_ ||
      !reportSummary_ || !reportUnitsLabel_ || !reportUnitsList_)
  {
    return false;
  }

  ListView_SetExtendedListViewStyle(list_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
  WinSizingUtils::listViewApplyDensity(list_, metrics, nullptr, nullptr);
  const WPARAM font = reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT));
  SendMessageW(reportSummary_, WM_SETFONT, font, TRUE);
  SendMessageW(reportUnitsLabel_, WM_SETFONT, font, TRUE);
  SendMessageW(reportUnitsList_, WM_SETFONT, font, TRUE);

  updateButtonStates();
  updateSummaryLabel();
  updateListColumns();
  updateListRows();
  return true;
}

void TradeTaxTabContent::resize(const RECT& displayRect)
{
  if (!panel_)
  {
    return;
  }

  SetWindowPos(panel_, HWND_TOP,
               displayRect.left,
               displayRect.top,
               (std::max)(0L, displayRect.right - displayRect.left),
               (std::max)(0L, displayRect.bottom - displayRect.top),
               SWP_NOACTIVATE);

  layout();
}

void TradeTaxTabContent::layout()
{
  RECT panelRect {};
  GetClientRect(panel_, &panelRect);
  const UiSizeProfile::Metrics metrics = resolveUiMetrics(panel_);
  const int margin = WinSizingUtils::scalePx(8, metrics);
  const int gap = WinSizingUtils::scalePx(kGap, metrics);
  const int buttonHeight = WinSizingUtils::scalePx(28, metrics);
  const int taxWidth = WinSizingUtils::scalePx(86, metrics);
  const int resourcesWidth = WinSizingUtils::scalePx(120, metrics);
  const int maintenanceWidth = WinSizingUtils::scalePx(145, metrics);
  const int tradesWidth = WinSizingUtils::scalePx(100, metrics);
  const int summaryHeight = WinSizingUtils::scalePx(22, metrics);
  const int width = (std::max)(0, static_cast<int>(panelRect.right) - 2 * margin);
  const int height = (std::max)(0, static_cast<int>(panelRect.bottom) - 2 * margin);
  const int leftWidth = mode_ == Mode::Tax ? (std::max)(0, width - gap) / 2 : width;
  const bool wrapTradesButton = taxWidth + resourcesWidth + maintenanceWidth + tradesWidth + 3 * gap > leftWidth;
  const int toolbarHeight = WinSizingUtils::scalePx(kToolbarHeight, metrics)
    + (wrapTradesButton ? buttonHeight + gap : 0);

  SetWindowPos(summaryLabel_, HWND_TOP,
               margin,
               margin,
               leftWidth,
               summaryHeight,
               SWP_NOACTIVATE);
  SetWindowPos(taxButton_, HWND_TOP, margin, margin + summaryHeight + gap, taxWidth, buttonHeight, SWP_NOACTIVATE);
  SetWindowPos(resourcesButton_, HWND_TOP, margin + taxWidth + gap, margin + summaryHeight + gap, resourcesWidth, buttonHeight, SWP_NOACTIVATE);
  SetWindowPos(maintenanceButton_, HWND_TOP, margin + taxWidth + resourcesWidth + 2 * gap,
               margin + summaryHeight + gap, maintenanceWidth, buttonHeight, SWP_NOACTIVATE);
  SetWindowPos(tradesButton_, HWND_TOP,
               wrapTradesButton ? margin : margin + taxWidth + resourcesWidth + maintenanceWidth + 3 * gap,
               margin + summaryHeight + gap + (wrapTradesButton ? buttonHeight + gap : 0),
               tradesWidth, buttonHeight, SWP_NOACTIVATE);
  SetWindowPos(list_, HWND_TOP,
               margin,
               margin + summaryHeight + gap + toolbarHeight,
               leftWidth,
               (std::max)(0, static_cast<int>(panelRect.bottom - panelRect.top) - summaryHeight - gap - toolbarHeight - 2 * margin),
               SWP_NOACTIVATE);

  if (mode_ == Mode::Tax)
  {
    const int rightX = margin + leftWidth + gap;
    const int rightWidth = (std::max)(0, width - leftWidth - gap);
    const int reportHeight = (std::min)(height, WinSizingUtils::scalePx(110, metrics));
    const int unitsY = margin + reportHeight + gap + summaryHeight + gap;
    SetWindowPos(reportSummary_, HWND_TOP, rightX, margin, rightWidth, reportHeight, SWP_NOACTIVATE);
    SetWindowPos(reportUnitsLabel_, HWND_TOP, rightX, margin + reportHeight + gap,
                 rightWidth, summaryHeight, SWP_NOACTIVATE);
    SetWindowPos(reportUnitsList_, HWND_TOP, rightX, unitsY, rightWidth,
                 (std::max)(0, static_cast<int>(panelRect.bottom) - margin - unitsY), SWP_NOACTIVATE);
  }
}

void TradeTaxTabContent::setVisible(bool visible)
{
  visible_ = visible;
  const int showCommand = visible ? SW_SHOW : SW_HIDE;
  if (panel_)
  {
    ShowWindow(panel_, showCommand);
  }
  if (taxButton_)
  {
    ShowWindow(taxButton_, showCommand);
  }
  if (summaryLabel_)
  {
    ShowWindow(summaryLabel_, showCommand);
  }
  if (resourcesButton_)
  {
    ShowWindow(resourcesButton_, showCommand);
  }
  if (maintenanceButton_)
  {
    ShowWindow(maintenanceButton_, showCommand);
  }
  if (tradesButton_)
  {
    ShowWindow(tradesButton_, showCommand);
  }
  if (list_)
  {
    ShowWindow(list_, showCommand);
  }
  const int reportShow = visible && mode_ == Mode::Tax ? SW_SHOW : SW_HIDE;
  ShowWindow(reportSummary_, reportShow);
  ShowWindow(reportUnitsLabel_, reportShow);
  ShowWindow(reportUnitsList_, reportShow);
}

void TradeTaxTabContent::refresh()
{
  updateSummaryLabel();
  updateListRows();
}

bool TradeTaxTabContent::handleCommand(int commandId, int notificationCode)
{
  if (notificationCode != BN_CLICKED)
  {
    return false;
  }

  if (commandId == kTaxButtonId)
  {
    setMode(Mode::Tax);
    return true;
  }

  if (commandId == kResourcesButtonId)
  {
    setMode(Mode::Resources);
    return true;
  }

  if (commandId == kMaintenanceButtonId)
  {
    setMode(Mode::Maintenance);
    return true;
  }

  if (commandId == kTradesButtonId)
  {
    setMode(Mode::Trades);
    return true;
  }

  return false;
}

bool TradeTaxTabContent::handleNotify(const NMHDR* hdr)
{
  notifyResult_ = 0;
  if (!hdr)
  {
    return false;
  }

  if (hdr->hwndFrom == reportUnitsList_)
  {
    if (hdr->code == NM_DBLCLK)
    {
      const auto* activation = reinterpret_cast<const NMITEMACTIVATE*>(hdr);
      if (activation->iItem >= 0 &&
          static_cast<std::size_t>(activation->iItem) < reportRows_.size() && unitNavigationCallback_)
      {
        const auto target = reportRows_.at(static_cast<std::size_t>(activation->iItem)).target;
        unitNavigationCallback_(target);
      }
      return true;
    }
    return false;
  }
  if (hdr->hwndFrom != list_)
  {
    return false;
  }
  if (hdr->code == LVN_ITEMCHANGED)
  {
    const auto* change = reinterpret_cast<const NMLISTVIEW*>(hdr);
    if (!updatingRows_ && ((change->uOldState ^ change->uNewState) & LVIS_SELECTED) != 0)
    {
      updateTaxReport();
    }
    return true;
  }

  if (hdr->code == NM_DBLCLK)
  {
    const auto* itemActivate = reinterpret_cast<const NMITEMACTIVATE*>(hdr);
    if (itemActivate->iItem >= 0 && mapNavigationCallback_)
    {
      int x = 0;
      int y = 0;
      int z = 1;
      const int coordinateColumn = mode_ == Mode::Trades ? (itemActivate->iSubItem >= 5 ? 6 : 2) : 0;
      if (MapUtils::tryParseCoordinates(coordinatesAtRow(list_, itemActivate->iItem, coordinateColumn), x, y, z))
      {
        mapNavigationCallback_(x, y, z);
      }
    }
    return true;
  }

  if (hdr->code != NM_CUSTOMDRAW)
  {
    return false;
  }

  auto* customDraw = reinterpret_cast<NMLVCUSTOMDRAW*>(const_cast<NMHDR*>(hdr));
  if (customDraw->nmcd.dwDrawStage == CDDS_PREPAINT)
  {
    notifyResult_ = CDRF_NOTIFYITEMDRAW;
    return true;
  }

  if (customDraw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT)
  {
    const std::size_t row = static_cast<std::size_t>(customDraw->nmcd.dwItemSpec);
    if (row < rowSeverities_.size())
    {
      customDraw->clrTextBk = colorForSeverity(rowSeverities_[row]);
    }
    notifyResult_ = mode_ == Mode::Maintenance ? CDRF_NOTIFYSUBITEMDRAW : CDRF_DODEFAULT;
    return true;
  }

  if (mode_ == Mode::Maintenance &&
      customDraw->nmcd.dwDrawStage == (CDDS_ITEMPREPAINT | CDDS_SUBITEM))
  {
    const std::size_t row = static_cast<std::size_t>(customDraw->nmcd.dwItemSpec);
    if (row < rowSeverities_.size())
      customDraw->clrTextBk = colorForSeverity(rowSeverities_[row]);
    customDraw->clrText = GetSysColor(COLOR_WINDOWTEXT);
    if (customDraw->iSubItem == 3 && row < rowSilverChanges_.size())
      customDraw->clrText = rowSilverChanges_[row] < 0 ? RGB(255, 0, 0) : RGB(0, 0, 0);
    notifyResult_ = CDRF_DODEFAULT;
    return true;
  }

  return false;
}

bool TradeTaxTabContent::handleDrawItem(const DRAWITEMSTRUCT* drawItem)
{
  if (!drawItem || (drawItem->CtlID != kTaxButtonId && drawItem->CtlID != kResourcesButtonId &&
                    drawItem->CtlID != kMaintenanceButtonId && drawItem->CtlID != kTradesButtonId))
  {
    return false;
  }

  return drawModeButton(*drawItem);
}

LRESULT TradeTaxTabContent::getNotifyResult() const
{
  return notifyResult_;
}

void TradeTaxTabContent::setMapNavigationCallback(std::function<void(int, int, int)> callback)
{
  mapNavigationCallback_ = std::move(callback);
}

void TradeTaxTabContent::setUnitNavigationCallback(
  std::function<void(const UnitSearchUtils::UnitSelectionTarget&)> callback)
{
  unitNavigationCallback_ = std::move(callback);
}

void TradeTaxTabContent::updateButtonStates()
{
  if (taxButton_)
  {
    InvalidateRect(taxButton_, nullptr, TRUE);
  }
  if (resourcesButton_)
  {
    InvalidateRect(resourcesButton_, nullptr, TRUE);
  }
  if (maintenanceButton_)
  {
    InvalidateRect(maintenanceButton_, nullptr, TRUE);
  }
  if (tradesButton_)
  {
    InvalidateRect(tradesButton_, nullptr, TRUE);
  }
}

void TradeTaxTabContent::updateSummaryLabel()
{
  if (!summaryLabel_ || !appData_)
  {
    return;
  }

  if (mode_ == Mode::Maintenance)
  {
    SetWindowTextW(summaryLabel_, L"Maintenance: pooled silver after movement (unknown costs: 1)");
    return;
  }
  if (mode_ == Mode::Trades)
  {
    SetWindowTextW(summaryLabel_, L"Trades: matching reported settlement markets");
    return;
  }

  const std::size_t taxRegionCount = TradeTaxUtils::buildTaxRows(*appData_).size();
  const std::vector<TradeTaxUtils::ResourceRow> resourceRows = TradeTaxUtils::buildResourceRows(*appData_);
  std::set<std::wstring> tradeRegions;
  for (const TradeTaxUtils::ResourceRow& row : resourceRows)
  {
    tradeRegions.insert(row.coordinates);
  }
  const std::wstring label = L"Tax Regions: " + std::to_wstring(taxRegionCount)
    + L", Trade Regions: " + std::to_wstring(tradeRegions.size());
  SetWindowTextW(summaryLabel_, label.c_str());
}

void TradeTaxTabContent::updateListColumns()
{
  if (!list_)
  {
    return;
  }

  while (Header_GetItemCount(ListView_GetHeader(list_)) > 0)
  {
    ListView_DeleteColumn(list_, 0);
  }

  const UiSizeProfile::Metrics metrics = resolveUiMetrics(list_);
  struct Column
  {
    const wchar_t* title;
    int width;
  };

  const std::vector<Column> columns = mode_ == Mode::Tax
    ? std::vector<Column>{
        { L"coordinates", WinSizingUtils::scalePx(130, metrics) },
        { L"max tax", WinSizingUtils::scalePx(110, metrics) },
        { L"untaxed", WinSizingUtils::scalePx(110, metrics) },
        { L"potential taxers", WinSizingUtils::scalePx(150, metrics) }
      }
    : mode_ == Mode::Resources ? std::vector<Column>{
        { L"coordinates", WinSizingUtils::scalePx(130, metrics) },
        { L"resource", WinSizingUtils::scalePx(110, metrics) },
        { L"max amount", WinSizingUtils::scalePx(130, metrics) },
        { L"after com", WinSizingUtils::scalePx(130, metrics) }
      }
    : mode_ == Mode::Trades ? std::vector<Column>{
        { L"item", WinSizingUtils::scalePx(90, metrics) },
        { L"for sale settlement", WinSizingUtils::scalePx(180, metrics) },
        { L"for sale coordinates", WinSizingUtils::scalePx(150, metrics) },
        { L"for sale amount", WinSizingUtils::scalePx(120, metrics) },
        { L"for sale price", WinSizingUtils::scalePx(110, metrics) },
        { L"wanted settlement", WinSizingUtils::scalePx(180, metrics) },
        { L"wanted coordinates", WinSizingUtils::scalePx(150, metrics) },
        { L"wanted amount", WinSizingUtils::scalePx(120, metrics) },
        { L"wanted price", WinSizingUtils::scalePx(110, metrics) }
      }
    : std::vector<Column>{
        { L"coordinates", WinSizingUtils::scalePx(130, metrics) },
        { L"maintenance needed", WinSizingUtils::scalePx(170, metrics) },
        { L"available silver", WinSizingUtils::scalePx(150, metrics) },
        { L"silver change", WinSizingUtils::scalePx(150, metrics) }
      };

  for (int index = 0; index < static_cast<int>(columns.size()); ++index)
  {
    LVCOLUMNW column {};
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    column.pszText = const_cast<LPWSTR>(columns[static_cast<std::size_t>(index)].title);
    column.cx = columns[static_cast<std::size_t>(index)].width;
    column.iSubItem = index;
    ListView_InsertColumn(list_, index, &column);
  }
}

void TradeTaxTabContent::updateListRows(bool preserveSelection)
{
  if (!list_)
  {
    return;
  }

  const std::wstring selectedCoordinates = preserveSelection && mode_ == Mode::Tax
    ? coordinatesAtRow(list_, ListView_GetNextItem(list_, -1, LVNI_SELECTED)) : std::wstring{};
  updatingRows_ = true;
  SendMessageW(list_, LVM_DELETEALLITEMS, 0, 0);
  rowSeverities_.clear();
  rowSilverChanges_.clear();

  if (!appData_)
  {
    updatingRows_ = false;
    updateTaxReport();
    return;
  }

  if (mode_ == Mode::Tax)
  {
    populateTaxRows();
  }
  else if (mode_ == Mode::Resources)
  {
    populateResourceRows();
  }
  else if (mode_ == Mode::Trades)
  {
    populateTradeRows();
  }
  else
  {
    populateMaintenanceRows();
  }
  if (!selectedCoordinates.empty())
  {
    for (int row = 0; row < ListView_GetItemCount(list_); ++row)
    {
      if (coordinatesAtRow(list_, row) == selectedCoordinates)
      {
        ListView_SetItemState(list_, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list_, row, FALSE);
        break;
      }
    }
  }
  updatingRows_ = false;
  updateTaxReport();
}

void TradeTaxTabContent::updateTaxReport()
{
  reportRows_.clear();
  std::wstring summary = L"Select a tax region to view its tax report.";
  const int row = ListView_GetNextItem(list_, -1, LVNI_SELECTED);
  if (mode_ == Mode::Tax && appData_ && row >= 0)
  {
    int x = 0;
    int y = 0;
    int z = 1;
    if (!MapUtils::tryParseCoordinates(coordinatesAtRow(list_, row), x, y, z))
    {
      summary = L"The selected region coordinates are invalid.";
    }
    else
    {
      const Region* region = appData_->regionRepository().findByCoordinates(x, y, z);
      if (!region)
      {
        summary = L"The selected region does not exist.";
      }
      else
      {
        auto report = TradeTaxUtils::buildTaxReport(*appData_, *region);
        summary = std::move(report.summaryText);
        reportRows_ = std::move(report.taxingUnits);
      }
    }
  }
  SetWindowTextW(reportSummary_, summary.c_str());
  if (!WinGuiUtils::populateTaxReportList(reportUnitsList_, reportRows_))
  {
    reportRows_.clear();
    ListView_DeleteAllItems(reportUnitsList_);
    SetWindowTextW(reportSummary_, L"Unable to display the tax report.");
    MessageBoxW(panel_, L"Unable to display the taxing units list.", L"Tax Report", MB_OK | MB_ICONERROR);
  }
}

void TradeTaxTabContent::populateTaxRows()
{
  const std::vector<TradeTaxUtils::TaxRow> rows = TradeTaxUtils::buildTaxRows(*appData_);
  for (std::size_t index = 0; index < rows.size(); ++index)
  {
    const TradeTaxUtils::TaxRow& row = rows[index];
    const int itemIndex = static_cast<int>(index);

    LVITEMW item {};
    item.mask = LVIF_TEXT;
    item.iItem = itemIndex;
    item.iSubItem = 0;
    item.pszText = const_cast<LPWSTR>(row.coordinates.c_str());
    ListView_InsertItem(list_, &item);

    const std::wstring maxTax = std::to_wstring(row.maxTax);
    const std::wstring untaxed = std::to_wstring(row.untaxed);
    const std::wstring potentialTaxers = std::to_wstring(row.potentialTaxers);
    ListView_SetItemText(list_, itemIndex, 1, const_cast<LPWSTR>(maxTax.c_str()));
    ListView_SetItemText(list_, itemIndex, 2, const_cast<LPWSTR>(untaxed.c_str()));
    ListView_SetItemText(list_, itemIndex, 3, const_cast<LPWSTR>(potentialTaxers.c_str()));
    rowSeverities_.push_back(row.severity);
  }
}

void TradeTaxTabContent::populateResourceRows()
{
  const std::vector<TradeTaxUtils::ResourceRow> rows = TradeTaxUtils::buildResourceRows(*appData_);
  for (std::size_t index = 0; index < rows.size(); ++index)
  {
    const TradeTaxUtils::ResourceRow& row = rows[index];
    const int itemIndex = static_cast<int>(index);

    LVITEMW item {};
    item.mask = LVIF_TEXT;
    item.iItem = itemIndex;
    item.iSubItem = 0;
    item.pszText = const_cast<LPWSTR>(row.coordinates.c_str());
    ListView_InsertItem(list_, &item);

    const std::wstring maxAmount = std::to_wstring(row.maxAmount);
    const std::wstring afterCommandsAmount = std::to_wstring(row.afterCommandsAmount);
    ListView_SetItemText(list_, itemIndex, 1, const_cast<LPWSTR>(row.resourceToken.c_str()));
    ListView_SetItemText(list_, itemIndex, 2, const_cast<LPWSTR>(maxAmount.c_str()));
    ListView_SetItemText(list_, itemIndex, 3, const_cast<LPWSTR>(afterCommandsAmount.c_str()));
    rowSeverities_.push_back(row.severity);
  }
}

void TradeTaxTabContent::populateMaintenanceRows()
{
  const auto rows = TradeTaxUtils::buildMaintenanceRows(
    *appData_, appConfig_->getMaintenancePerMan(), appConfig_->getMaintenancePerLeader());
  for (std::size_t index = 0; index < rows.size(); ++index)
  {
    const auto& row = rows[index];
    const int itemIndex = static_cast<int>(index);
    LVITEMW item {};
    item.mask = LVIF_TEXT;
    item.iItem = itemIndex;
    item.pszText = const_cast<LPWSTR>(row.coordinates.c_str());
    ListView_InsertItem(list_, &item);

    const auto required = std::to_wstring(row.requiredSilver);
    const auto available = std::to_wstring(row.availableSilver);
    const auto change = std::to_wstring(row.silverChange);
    ListView_SetItemText(list_, itemIndex, 1, const_cast<LPWSTR>(required.c_str()));
    ListView_SetItemText(list_, itemIndex, 2, const_cast<LPWSTR>(available.c_str()));
    ListView_SetItemText(list_, itemIndex, 3, const_cast<LPWSTR>(change.c_str()));
    rowSeverities_.push_back(row.severity);
    rowSilverChanges_.push_back(row.silverChange);
  }
}

void TradeTaxTabContent::populateTradeRows()
{
  const auto rows = TradeTaxUtils::buildTradeRows(*appData_);
  for (const auto& row : rows)
  {
    const std::array<std::wstring, 9> cells {
      row.itemToken, row.saleSettlement, row.saleCoordinates,
      std::to_wstring(row.saleAmount), std::to_wstring(row.salePrice),
      row.wantedSettlement, row.wantedCoordinates,
      std::to_wstring(row.wantedAmount), std::to_wstring(row.wantedPrice)
    };
    LVITEMW item {};
    item.mask = LVIF_TEXT;
    item.iItem = ListView_GetItemCount(list_);
    item.pszText = const_cast<LPWSTR>(cells.front().c_str());
    item.iItem = ListView_InsertItem(list_, &item);
    bool displayed = item.iItem >= 0;
    for (int column = 1; displayed && column < static_cast<int>(cells.size()); ++column)
    {
      item.iSubItem = column;
      item.pszText = const_cast<LPWSTR>(cells.at(static_cast<std::size_t>(column)).c_str());
      displayed = ListView_SetItem(list_, &item) != FALSE;
    }
    if (!displayed)
    {
      ListView_DeleteAllItems(list_);
      MessageBoxW(panel_, L"Unable to display the trades list.", L"Trades", MB_OK | MB_ICONERROR);
      return;
    }
  }
}

void TradeTaxTabContent::setMode(Mode mode)
{
  if (mode_ == mode)
  {
    return;
  }

  mode_ = mode;
  updateButtonStates();
  updateSummaryLabel();
  updateListColumns();
  updateListRows(false);
  layout();
  setVisible(visible_);
}

bool TradeTaxTabContent::drawModeButton(const DRAWITEMSTRUCT& drawItem) const
{
  const bool selected = (drawItem.CtlID == kTaxButtonId && mode_ == Mode::Tax)
    || (drawItem.CtlID == kResourcesButtonId && mode_ == Mode::Resources)
    || (drawItem.CtlID == kMaintenanceButtonId && mode_ == Mode::Maintenance)
    || (drawItem.CtlID == kTradesButtonId && mode_ == Mode::Trades);

  const COLORREF backgroundColor = selected ? kSelectedButtonBackgroundColor : GetSysColor(COLOR_BTNFACE);
  const COLORREF textColor = selected ? kSelectedButtonTextColor : GetSysColor(COLOR_BTNTEXT);

  HBRUSH backgroundBrush = CreateSolidBrush(backgroundColor);
  FillRect(drawItem.hDC, &drawItem.rcItem, backgroundBrush);
  DeleteObject(backgroundBrush);

  DrawEdge(drawItem.hDC,
           const_cast<RECT*>(&drawItem.rcItem),
           (drawItem.itemState & ODS_SELECTED) ? BDR_SUNKENOUTER : BDR_RAISEDOUTER,
           BF_RECT);

  wchar_t text[64] = {};
  GetWindowTextW(drawItem.hwndItem, text, static_cast<int>(sizeof(text) / sizeof(text[0])));

  SetBkMode(drawItem.hDC, TRANSPARENT);
  const COLORREF oldTextColor = SetTextColor(drawItem.hDC, textColor);
  RECT textRect = drawItem.rcItem;
  const int buttonHeight = static_cast<int>(textRect.bottom - textRect.top);
  const int radioSize = (std::min)(buttonHeight - 8, 14);
  const int radioLeft = textRect.left + 8;
  const int radioTop = textRect.top + (buttonHeight - radioSize) / 2;
  HBRUSH radioBrush = CreateSolidBrush(selected ? textColor : GetSysColor(COLOR_WINDOW));
  HGDIOBJ oldBrush = SelectObject(drawItem.hDC, radioBrush);
  HPEN radioPen = CreatePen(PS_SOLID, 1, selected ? textColor : GetSysColor(COLOR_WINDOWTEXT));
  HGDIOBJ oldPen = SelectObject(drawItem.hDC, radioPen);
  Ellipse(drawItem.hDC, radioLeft, radioTop, radioLeft + radioSize, radioTop + radioSize);
  SelectObject(drawItem.hDC, oldPen);
  SelectObject(drawItem.hDC, oldBrush);
  DeleteObject(radioPen);
  DeleteObject(radioBrush);

  textRect.left += radioSize + 16;
  DrawTextW(drawItem.hDC, text, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  SetTextColor(drawItem.hDC, oldTextColor);

  if (drawItem.itemState & ODS_FOCUS)
  {
    RECT focusRect = drawItem.rcItem;
    InflateRect(&focusRect, -3, -3);
    DrawFocusRect(drawItem.hDC, &focusRect);
  }

  return true;
}

LRESULT CALLBACK TradeTaxTabContent::panelSubclassProc(HWND hwnd,
                                                       UINT msg,
                                                       WPARAM wp,
                                                       LPARAM lp,
                                                       UINT_PTR /*subclassId*/,
                                                       DWORD_PTR refData)
{
  auto* tabContent = reinterpret_cast<TradeTaxTabContent*>(refData);
  if (!tabContent)
  {
    return DefSubclassProc(hwnd, msg, wp, lp);
  }

  switch (msg)
  {
    case WM_COMMAND:
      if (tabContent->handleCommand(LOWORD(wp), static_cast<int>(HIWORD(wp))))
      {
        return 0;
      }
      break;

    case WM_DRAWITEM:
    {
      const auto* drawItem = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
      if (tabContent->handleDrawItem(drawItem))
      {
        return TRUE;
      }
      break;
    }

    case WM_NOTIFY:
    {
      const auto* hdr = reinterpret_cast<const NMHDR*>(lp);
      if (tabContent->handleNotify(hdr))
      {
        return tabContent->getNotifyResult();
      }
      break;
    }

    case WM_NCDESTROY:
      RemoveWindowSubclass(hwnd, &TradeTaxTabContent::panelSubclassProc, kPanelSubclassId);
      break;
  }

  return DefSubclassProc(hwnd, msg, wp, lp);
}

