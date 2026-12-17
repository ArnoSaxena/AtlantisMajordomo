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
 * File: SettingsDialog.cpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#include "GUI/Win32/SettingsDialog.hpp"
#include "GUI/Common/UiProfilePolicy.hpp"
#include "GUI/Win32/UiSizeProfile.hpp"
#include "GUI/Win32/WinSizingUtils.hpp"

#include "AppConfig.hpp"
#include "Data/AppData.hpp"
#include "Data/Commands.hpp"
#include "Function/OrderParsingUtils.hpp"
#include "Function/StringUtils.hpp"
#include "Function/OrderWarningService.hpp"

#include <algorithm>
#include <array>
#include <commdlg.h>
#include <commctrl.h>
#include <shlobj.h>
#include <cwchar>
#include <cwctype>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

namespace
{
RECT resolveWorkAreaForDialog(HWND referenceWindow)
{
  HMONITOR monitor = MonitorFromWindow(referenceWindow != nullptr ? referenceWindow : GetDesktopWindow(),
                                       MONITOR_DEFAULTTONEAREST);
  if (monitor != nullptr)
  {
    MONITORINFO monitorInfo {};
    monitorInfo.cbSize = sizeof(monitorInfo);
    if (GetMonitorInfoW(monitor, &monitorInfo))
    {
      return monitorInfo.rcWork;
    }
  }

  RECT systemWorkArea {};
  if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &systemWorkArea, 0))
  {
    return systemWorkArea;
  }

  return RECT { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
}

UiSizeProfile::Profile profileFromUiSizeMode(const std::wstring& mode)
{
  std::wstring normalized = mode;
  for (wchar_t& ch : normalized)
  {
    ch = static_cast<wchar_t>(std::towlower(ch));
  }

  if (normalized == L"compact")
  {
    return UiSizeProfile::Profile::Compact;
  }
  if (normalized == L"standard")
  {
    return UiSizeProfile::Profile::Standard;
  }
  if (normalized == L"large")
  {
    return UiSizeProfile::Profile::Large;
  }

  return UiSizeProfile::Profile::Auto;
}

int findComboItemByTextInsensitive(HWND comboHandle, const wchar_t* text)
{
  if (comboHandle == nullptr || text == nullptr)
  {
    return -1;
  }

  const int itemCount = static_cast<int>(SendMessageW(comboHandle, CB_GETCOUNT, 0, 0));
  for (int index = 0; index < itemCount; ++index)
  {
    wchar_t itemText[64] = {};
    SendMessageW(comboHandle, CB_GETLBTEXT, static_cast<WPARAM>(index), reinterpret_cast<LPARAM>(itemText));
    if (_wcsicmp(itemText, text) == 0)
    {
      return index;
    }
  }

  return -1;
}

void loadListFromCsv(HWND listHandle, const std::wstring& csv)
{
  if (!listHandle)
  {
    return;
  }

  SendMessageW(listHandle, LB_RESETCONTENT, 0, 0);
  const std::vector<std::wstring> values = StringUtils::splitByComma(csv);
  for (const std::wstring& value : values)
  {
    SendMessageW(listHandle, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value.c_str()));
  }
}

std::wstring buildCsvFromList(HWND listHandle)
{
  if (!listHandle)
  {
    return L"";
  }

  const LRESULT count = SendMessageW(listHandle, LB_GETCOUNT, 0, 0);
  if (count <= 0)
  {
    return L"";
  }

  std::wstring csv;
  for (int index = 0; index < static_cast<int>(count); ++index)
  {
    const LRESULT length = SendMessageW(listHandle, LB_GETTEXTLEN, static_cast<WPARAM>(index), 0);
    if (length <= 0)
    {
      continue;
    }

    std::wstring text(static_cast<std::size_t>(length), L'\0');
    SendMessageW(listHandle, LB_GETTEXT, static_cast<WPARAM>(index), reinterpret_cast<LPARAM>(text.data()));

    if (!csv.empty())
    {
      csv += L", ";
    }
    csv += text;
  }

  return csv;
}

bool listContainsItem(HWND listHandle, const std::wstring& item)
{
  if (!listHandle || item.empty())
  {
    return false;
  }

  const LRESULT count = SendMessageW(listHandle, LB_GETCOUNT, 0, 0);
  for (int index = 0; index < static_cast<int>(count); ++index)
  {
    const LRESULT length = SendMessageW(listHandle, LB_GETTEXTLEN, static_cast<WPARAM>(index), 0);
    if (length <= 0)
    {
      continue;
    }

    std::wstring existing(static_cast<std::size_t>(length), L'\0');
    SendMessageW(listHandle, LB_GETTEXT, static_cast<WPARAM>(index), reinterpret_cast<LPARAM>(existing.data()));

    if (_wcsicmp(existing.c_str(), item.c_str()) == 0)
    {
      return true;
    }
  }

  return false;
}

std::wstring getOpenDataFilePath(HWND hwnd, const std::wstring& initialFilePath)
{
  wchar_t szFile[MAX_PATH] = {};
  if (!initialFilePath.empty())
  {
    wcsncpy_s(szFile, sizeof(szFile) / sizeof(szFile[0]), initialFilePath.c_str(), _TRUNCATE);
  }

  std::filesystem::path initialPath(initialFilePath);
  std::wstring initialDir;
  if (initialPath.has_parent_path())
  {
    initialDir = initialPath.parent_path().wstring();
  }

  OPENFILENAMEW ofn {};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = hwnd;
  ofn.lpstrFile = szFile;
  ofn.nMaxFile = sizeof(szFile) / sizeof(szFile[0]);
  ofn.lpstrInitialDir = initialDir.empty() ? nullptr : initialDir.c_str();
  ofn.lpstrFilter = L"Data Files (*.txt;*.dat)\0*.txt;*.dat\0All Files (*.*)\0*.*\0";
  ofn.nFilterIndex = 1;
  ofn.lpstrDefExt = L"txt";
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;

  if (GetOpenFileNameW(&ofn))
  {
    return szFile;
  }

  return L"";
}

std::wstring getReportFolderPath(HWND hwnd)
{
  wchar_t selectedFolder[MAX_PATH] = {};
  BROWSEINFOW browseInfo{};
  browseInfo.hwndOwner = hwnd;
  browseInfo.lpszTitle = L"Select report folder";
  browseInfo.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;

  PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&browseInfo);
  if (!pidl)
  {
    return L"";
  }

  std::wstring folder;
  if (SHGetPathFromIDListW(pidl, selectedFolder))
  {
    folder = selectedFolder;
  }

  CoTaskMemFree(pidl);
  return folder;
}

} // namespace

SettingsDialog::SettingsDialog() = default;

SettingsDialog::~SettingsDialog()
{
  if (hwnd_ && IsWindow(hwnd_))
  {
    DestroyWindow(hwnd_);
  }
  if (controlFont_)
  {
    DeleteObject(controlFont_);
  }
}

void SettingsDialog::initializeLayout()
{
  const auto scale = [this](int value) { return WinSizingUtils::scalePx(value, metrics_); };
  controlPlacements_.clear();
  contentWidth_ = 0;
  contentHeight_ = 0;
  for (HWND control = GetWindow(hwnd_, GW_CHILD); control; control = GetWindow(control, GW_HWNDNEXT))
  {
    RECT bounds{};
    GetWindowRect(control, &bounds);
    MapWindowPoints(HWND_DESKTOP, hwnd_, reinterpret_cast<POINT*>(&bounds), 2);
    // Reserve a separate row for creature faction, above the path fields.
    if (bounds.top >= scale(46) && control != creatureFactionNumberEdit_
        && control != creatureFactionNumberLabel_)
    {
      OffsetRect(&bounds, 0, scale(34));
    }
    controlPlacements_.push_back({ control, bounds });
    contentWidth_ = (std::max)(contentWidth_, static_cast<int>(bounds.right) + scale(20));
    contentHeight_ = (std::max)(contentHeight_, static_cast<int>(bounds.bottom) + scale(20));
    WinSizingUtils::applyControlFont(control, controlFont_);
  }
  layoutControls();
}

void SettingsDialog::layoutControls()
{
  if (layingOut_ || controlPlacements_.empty())
  {
    return;
  }
  layingOut_ = true;
  const auto scale = [this](int value) { return WinSizingUtils::scalePx(value, metrics_); };
  RECT client{};
  GetClientRect(hwnd_, &client);
  const LONG_PTR style = GetWindowLongPtrW(hwnd_, GWL_STYLE);
  const int fullWidth = client.right + ((style & WS_VSCROLL) ? GetSystemMetrics(SM_CXVSCROLL) : 0);
  const int fullHeight = client.bottom + ((style & WS_HSCROLL) ? GetSystemMetrics(SM_CYHSCROLL) : 0);
  bool horizontal = contentWidth_ > fullWidth;
  bool vertical = contentHeight_ > fullHeight - (horizontal ? GetSystemMetrics(SM_CYHSCROLL) : 0);
  horizontal = contentWidth_ > fullWidth - (vertical ? GetSystemMetrics(SM_CXVSCROLL) : 0);
  vertical = contentHeight_ > fullHeight - (horizontal ? GetSystemMetrics(SM_CYHSCROLL) : 0);
  ShowScrollBar(hwnd_, SB_HORZ, horizontal);
  ShowScrollBar(hwnd_, SB_VERT, vertical);
  GetClientRect(hwnd_, &client);
  const int width = (std::max)(contentWidth_, static_cast<int>(client.right));
  const int height = (std::max)(contentHeight_, static_cast<int>(client.bottom));
  const int extraWidth = width - contentWidth_;
  const int extraHeight = height - contentHeight_;
  scrollX_ = (std::clamp)(scrollX_, 0, width - static_cast<int>(client.right));
  scrollY_ = (std::clamp)(scrollY_, 0, height - static_cast<int>(client.bottom));
  SCROLLINFO info{};
  info.cbSize = sizeof(info);
  info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
  info.nMax = width - 1;
  info.nPage = static_cast<UINT>(client.right);
  info.nPos = scrollX_;
  SetScrollInfo(hwnd_, SB_HORZ, &info, TRUE);
  info.nMax = height - 1;
  info.nPage = static_cast<UINT>(client.bottom);
  info.nPos = scrollY_;
  SetScrollInfo(hwnd_, SB_VERT, &info, TRUE);

  for (const auto& placement : controlPlacements_)
  {
    const HWND control = placement.control;
    const int id = GetDlgCtrlID(control);
    RECT bounds = placement.bounds;
    if (id == IDC_SAVE || id == IDC_OK || id == IDC_CANCEL)
    {
      OffsetRect(&bounds, extraWidth, extraHeight);
    }
    else if (control == maxFactionTypePointsLabel_ || control == maxFactionTypePointsEdit_)
    {
      OffsetRect(&bounds, 0, extraHeight);
    }
    else if (bounds.top >= scale(248) + scale(34))
    {
      const int column = bounds.left >= scale(510) ? 2 : (bounds.left >= scale(265) ? 1 : 0);
      OffsetRect(&bounds, extraWidth * column / 3, 0);
      if (bounds.right - bounds.left >= scale(180))
      {
        bounds.right += extraWidth * (column + 1) / 3 - extraWidth * column / 3;
      }
      if (control == fullMonthOrdersList_ || control == magicTriggersList_ || control == movementCostsTable_)
      {
        bounds.bottom += extraHeight;
      }
      else if (bounds.top >= scale(452) + scale(34))
      {
        OffsetRect(&bounds, 0, extraHeight);
      }
    }
    else if (control == dataFilePathEdit_ || control == reportFolderPathEdit_)
    {
      bounds.right += extraWidth;
    }
    else if (id == IDC_DATA_FILE_PATH_BROWSE || id == IDC_REPORT_FOLDER_PATH_BROWSE)
    {
      OffsetRect(&bounds, extraWidth, 0);
    }
    else if (bounds.left >= scale(320) && bounds.top >= scale(110) + scale(34))
    {
      OffsetRect(&bounds, extraWidth / 2, 0);
      if (control == mainFactionUnitColorEdit_ || control == otherFactionUnitColorEdit_
          || control == alternateUnitRowBackgroundColorEdit_ || control == guardedRegionBorderColorEdit_)
      {
        bounds.right += extraWidth - extraWidth / 2;
      }
    }
    int controlHeight = bounds.bottom - bounds.top;
    if (control == uiSizeModeCombo_ || control == mapHexSizeModeCombo_)
    {
      controlHeight += scale(100);
    }
    SetWindowPos(control, nullptr, bounds.left - scrollX_, bounds.top - scrollY_,
                 bounds.right - bounds.left, controlHeight, SWP_NOZORDER | SWP_NOACTIVATE);
  }
  if (movementCostsTable_)
  {
    RECT tableClient{};
    GetClientRect(movementCostsTable_, &tableClient);
    ListView_SetColumnWidth(movementCostsTable_, 1, (std::max)(scale(120),
      static_cast<int>(tableClient.right) - ListView_GetColumnWidth(movementCostsTable_, 0)));
  }
  InvalidateRect(hwnd_, nullptr, TRUE);
  layingOut_ = false;
}

void SettingsDialog::scrollControls(int scrollBar, int request)
{
  SCROLLINFO info{};
  info.cbSize = sizeof(info);
  info.fMask = SIF_ALL;
  GetScrollInfo(hwnd_, scrollBar, &info);
  int& position = scrollBar == SB_HORZ ? scrollX_ : scrollY_;
  const int line = WinSizingUtils::scalePx(24, metrics_);
  switch (request)
  {
    case SB_LINEUP: position -= line; break;
    case SB_LINEDOWN: position += line; break;
    case SB_PAGEUP: position -= static_cast<int>(info.nPage); break;
    case SB_PAGEDOWN: position += static_cast<int>(info.nPage); break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION: position = info.nTrackPos; break;
    case SB_TOP: position = 0; break;
    case SB_BOTTOM: position = info.nMax; break;
    default: return;
  }
  layoutControls();
}

LRESULT CALLBACK SettingsDialog::windowProcedureStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
  if (msg == WM_CREATE)
  {
    CREATESTRUCTW* pCreate = reinterpret_cast<CREATESTRUCTW*>(lp);
    SettingsDialog* pThis = reinterpret_cast<SettingsDialog*>(pCreate->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pThis));
    return 0;
  }

  SettingsDialog* pThis = reinterpret_cast<SettingsDialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (pThis)
  {
    return pThis->windowProcedure(hwnd, msg, wp, lp);
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

bool SettingsDialog::applySettingsFromControls(HWND hwnd, bool closeOnSuccess)
{
  if (!appData_)
  {
    result_ = IDCANCEL;
    if (closeOnSuccess)
    {
      DestroyWindow(hwnd);
    }
    return false;
  }

  wchar_t thresholdBuffer[64] = {};
  GetWindowTextW(shipThresholdEdit_, thresholdBuffer, static_cast<int>(std::size(thresholdBuffer)));

  int shipThreshold = 0;
  try
  {
    shipThreshold = std::stoi(std::wstring(thresholdBuffer));
  }
  catch (const std::exception&)
  {
    MessageBoxW(hwnd,
                L"Ship threshold must be a valid integer.",
                L"Invalid Settings",
                MB_ICONERROR | MB_OK);
    return false;
  }

  wchar_t creatureFactionBuffer[64] = {};
  GetWindowTextW(creatureFactionNumberEdit_, creatureFactionBuffer,
                 static_cast<int>(std::size(creatureFactionBuffer)));
  int creatureFactionNumber = 0;
  try
  {
    creatureFactionNumber = std::stoi(std::wstring(creatureFactionBuffer));
  }
  catch (const std::exception&)
  {
    MessageBoxW(hwnd,
                L"Creature faction must be a valid positive integer.",
                L"Invalid Settings",
                MB_ICONERROR | MB_OK);
    return false;
  }
  if (creatureFactionNumber <= 0)
  {
    MessageBoxW(hwnd,
                L"Creature faction must be a valid positive integer.",
                L"Invalid Settings",
                MB_ICONERROR | MB_OK);
    return false;
  }

  wchar_t maintenanceBuffer[64] = {};
  GetWindowTextW(maintenancePerManEdit_, maintenanceBuffer, static_cast<int>(std::size(maintenanceBuffer)));
  int maintenancePerMan = 0;
  if (!OrderParsingUtils::tryParseIntStrict(StringUtils::trimWhitespace(maintenanceBuffer), maintenancePerMan)
      || maintenancePerMan <= 0)
  {
    MessageBoxW(hwnd, L"Man maintenance must be a positive integer (silver per month).",
                L"Invalid Settings", MB_ICONERROR | MB_OK);
    SetFocus(maintenancePerManEdit_);
    return false;
  }
  GetWindowTextW(maintenancePerLeaderEdit_, maintenanceBuffer, static_cast<int>(std::size(maintenanceBuffer)));
  int maintenancePerLeader = 0;
  if (!OrderParsingUtils::tryParseIntStrict(StringUtils::trimWhitespace(maintenanceBuffer), maintenancePerLeader)
      || maintenancePerLeader <= 0)
  {
    MessageBoxW(hwnd, L"LEAD maintenance must be a positive integer (silver per month).",
                L"Invalid Settings", MB_ICONERROR | MB_OK);
    SetFocus(maintenancePerLeaderEdit_);
    return false;
  }

  wchar_t factionPointsBuffer[64] = {};
  GetWindowTextW(maxFactionTypePointsEdit_, factionPointsBuffer, static_cast<int>(std::size(factionPointsBuffer)));
  int maxFactionTypePoints = 0;
  if (!OrderParsingUtils::tryParseIntStrict(StringUtils::trimWhitespace(factionPointsBuffer), maxFactionTypePoints)
      || maxFactionTypePoints < 0)
  {
    MessageBoxW(hwnd, L"Max faction type points must be a nonnegative integer.",
                L"Invalid Settings", MB_ICONERROR | MB_OK);
    SetFocus(maxFactionTypePointsEdit_);
    return false;
  }

  //const std::wstring flyingShipsCsv = buildCsvFromList(flyingShipsList_);
  const std::wstring fullMonthOrdersCsv = buildCsvFromList(fullMonthOrdersList_);
  const std::wstring magicTriggersCsv = buildCsvFromList(magicTriggersList_);

  appData_->setShipStructureIdThreshold(shipThreshold);
  //appData_->setFlyingShipsCsv(flyingShipsCsv);
  appData_->setMagicSkillTriggersCsv(magicTriggersCsv);
  appData_->setOnlyLeaderCanTeach(SendMessageW(onlyLeaderCanTeachCheck_, BM_GETCHECK, 0, 0) == BST_CHECKED);
  appData_->setLeaderMages(SendMessageW(leaderMagesCheck_, BM_GETCHECK, 0, 0) == BST_CHECKED);
  Commands::setFullMonthOrderKeywordsCsv(fullMonthOrdersCsv);

  std::wstring dataFilePath;
  if (dataFilePathEdit_)
  {
    wchar_t dataPathBuffer[MAX_PATH] = {};
    GetWindowTextW(dataFilePathEdit_, dataPathBuffer, static_cast<int>(std::size(dataPathBuffer)));
    dataFilePath = StringUtils::trimWhitespace(dataPathBuffer);
  }

  std::wstring reportFolderPath;
  if (reportFolderPathEdit_)
  {
    wchar_t folderPathBuffer[MAX_PATH] = {};
    GetWindowTextW(reportFolderPathEdit_, folderPathBuffer, static_cast<int>(std::size(folderPathBuffer)));
    reportFolderPath = StringUtils::trimWhitespace(folderPathBuffer);
  }

  std::array<int, 3> mainFactionUnitTextColor { 0, 0, 0 };
  if (mainFactionUnitColorEdit_)
  {
    wchar_t colorBuffer[64] = {};
    GetWindowTextW(mainFactionUnitColorEdit_, colorBuffer, static_cast<int>(std::size(colorBuffer)));
    if (!StringUtils::tryParseRgbColor(colorBuffer, mainFactionUnitTextColor))
    {
      MessageBoxW(hwnd,
                  L"Main faction unit text color must be in format R, G, B with values from 0 to 255.",
                  L"Invalid Settings",
                  MB_ICONERROR | MB_OK);
      return false;
    }
  }

  std::array<int, 3> otherFactionUnitTextColor { 128, 128, 128 };
  if (otherFactionUnitColorEdit_)
  {
    wchar_t colorBuffer[64] = {};
    GetWindowTextW(otherFactionUnitColorEdit_, colorBuffer, static_cast<int>(std::size(colorBuffer)));
    if (!StringUtils::tryParseRgbColor(colorBuffer, otherFactionUnitTextColor))
    {
      MessageBoxW(hwnd,
                  L"Other faction unit text color must be in format R, G, B with values from 0 to 255.",
                  L"Invalid Settings",
                  MB_ICONERROR | MB_OK);
      return false;
    }
  }

  std::array<int, 3> alternateUnitRowBackgroundColor { 245, 245, 245 };
  if (alternateUnitRowBackgroundColorEdit_)
  {
    wchar_t colorBuffer[64] = {};
    GetWindowTextW(alternateUnitRowBackgroundColorEdit_, colorBuffer, static_cast<int>(std::size(colorBuffer)));
    if (!StringUtils::tryParseRgbColor(colorBuffer, alternateUnitRowBackgroundColor))
    {
      MessageBoxW(hwnd,
                  L"Alternate unit row background color must be in format R, G, B with values from 0 to 255.",
                  L"Invalid Settings",
                  MB_ICONERROR | MB_OK);
      return false;
    }
  }

  std::array<int, 3> guardedRegionBorderColor { 80, 0, 120 };
  if (guardedRegionBorderColorEdit_)
  {
    wchar_t colorBuffer[64] = {};
    GetWindowTextW(guardedRegionBorderColorEdit_, colorBuffer, static_cast<int>(std::size(colorBuffer)));
    if (!StringUtils::tryParseRgbColor(colorBuffer, guardedRegionBorderColor))
    {
      MessageBoxW(hwnd, L"Guarded region border color must be in format R, G, B with values from 0 to 255.", L"Invalid Settings", MB_ICONERROR | MB_OK);
      return false;
    }
  }

  if (appConfig_)
  {
    std::map<std::wstring, int> movementCosts;
    for (int row = 0; row < ListView_GetItemCount(movementCostsTable_); ++row)
    {
      wchar_t costText[64] = {};
      wchar_t terrainText[256] = {};
      ListView_GetItemText(movementCostsTable_, row, 0, costText, 64);
      ListView_GetItemText(movementCostsTable_, row, 1, terrainText, 256);
      int cost = 0;
      if (!OrderParsingUtils::tryParseIntStrict(StringUtils::trimWhitespace(costText), cost)
          || (cost != -1 && cost <= 0))
      {
        MessageBoxW(hwnd, L"Region movement costs must be positive integers or -1 (unknown).",
                    L"Invalid Settings", MB_ICONERROR | MB_OK);
        return false;
      }
      movementCosts.emplace(terrainText, cost);
    }
    const LRESULT onlyLeaderChecked = SendMessageW(onlyLeaderCanTeachCheck_, BM_GETCHECK, 0, 0);
    const LRESULT leaderMagesChecked = SendMessageW(leaderMagesCheck_, BM_GETCHECK, 0, 0);
    appConfig_->setOnlyLeaderCanTeach(onlyLeaderChecked == BST_CHECKED);
    appConfig_->setLeaderMages(leaderMagesChecked == BST_CHECKED);
    //appConfig_->setFlyingShipsCsv(flyingShipsCsv);
    appConfig_->setFullMonthOrdersCsv(fullMonthOrdersCsv);
    appConfig_->setMagicSkillTriggersCsv(magicTriggersCsv);
    appConfig_->setCreatureFactionNumber(creatureFactionNumber);
    appConfig_->setMaintenancePerMan(maintenancePerMan);
    appConfig_->setMaintenancePerLeader(maintenancePerLeader);
    appConfig_->setMaxFactionTypePoints(maxFactionTypePoints);
    for (const auto& [terrain, cost] : movementCosts)
    {
      appConfig_->setRegionMovementCost(terrain, cost);
    }
    appConfig_->setDataFilePath(dataFilePath);
    appConfig_->setReportImportFolder(reportFolderPath);
    appConfig_->setMainFactionUnitTextColor(mainFactionUnitTextColor);
    appConfig_->setOtherFactionUnitTextColor(otherFactionUnitTextColor);
    appConfig_->setAlternateUnitRowBackgroundColor(alternateUnitRowBackgroundColor);
    appConfig_->setGuardedRegionBorderColor(guardedRegionBorderColor);

    if (uiSizeModeCombo_)
    {
      wchar_t selectedMode[32] = {};
      const int selectedIndex = static_cast<int>(SendMessageW(uiSizeModeCombo_, CB_GETCURSEL, 0, 0));
      if (selectedIndex >= 0)
      {
        SendMessageW(uiSizeModeCombo_, CB_GETLBTEXT, static_cast<WPARAM>(selectedIndex), reinterpret_cast<LPARAM>(selectedMode));
        appConfig_->setUiSizeMode(selectedMode);
      }
    }

    if (mapHexSizeModeCombo_)
    {
      wchar_t selectedMode[32] = {};
      const int selectedIndex = static_cast<int>(SendMessageW(mapHexSizeModeCombo_, CB_GETCURSEL, 0, 0));
      if (selectedIndex >= 0)
      {
        SendMessageW(mapHexSizeModeCombo_, CB_GETLBTEXT, static_cast<WPARAM>(selectedIndex), reinterpret_cast<LPARAM>(selectedMode));
        appConfig_->setMapHexSizeMode(selectedMode);
      }
    }

    if (!appConfig_->save())
    {
      MessageBoxW(hwnd, L"Failed to save settings.", L"Settings", MB_ICONERROR | MB_OK);
      return false;
    }
    OrderWarningService::runForMainFaction(*appData_);

    const HWND owner = GetWindow(hwnd, GW_OWNER);
    if (owner && IsWindow(owner))
    {
      PostMessageW(owner, SettingsDialog::kUiSizingChangedMessage, 0, 0);
    }
  }

  if (closeOnSuccess)
  {
    result_ = IDOK;
    DestroyWindow(hwnd);
  }

  return true;
}

void SettingsDialog::addListItem(HWND listHandle, HWND inputHandle, const wchar_t* listNameForWarning)
{
  if (!listHandle || !inputHandle)
  {
    return;
  }

  wchar_t buffer[512] = {};
  GetWindowTextW(inputHandle, buffer, static_cast<int>(std::size(buffer)));
  const std::wstring item = StringUtils::trimWhitespace(buffer);
  if (item.empty())
  {
    return;
  }

  if (listContainsItem(listHandle, item))
  {
    std::wstring message = L"This entry already exists";
    if (listNameForWarning && *listNameForWarning)
    {
      message += L" in ";
      message += listNameForWarning;
    }
    message += L".";

    MessageBoxW(
      hwnd_,
      message.c_str(),
      L"Duplicate Entry",
      MB_OK | MB_ICONWARNING
    );
    return;
  }

  SendMessageW(listHandle, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
  SetWindowTextW(inputHandle, L"");
}

void SettingsDialog::removeSelectedListItem(HWND listHandle)
{
  if (!listHandle)
  {
    return;
  }

  const LRESULT selectedIndex = SendMessageW(listHandle, LB_GETCURSEL, 0, 0);
  if (selectedIndex == LB_ERR)
  {
    return;
  }

  SendMessageW(listHandle, LB_DELETESTRING, static_cast<WPARAM>(selectedIndex), 0);
}

LRESULT SettingsDialog::windowProcedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
  switch (msg)
  {
    case WM_SIZE:
      if (wp != SIZE_MINIMIZED)
      {
        layoutControls();
      }
      return 0;

    case WM_GETMINMAXINFO:
    {
      auto* sizing = reinterpret_cast<MINMAXINFO*>(lp);
      const RECT workArea = resolveWorkAreaForDialog(hwnd);
      sizing->ptMinTrackSize.x = (std::min)(360L, workArea.right - workArea.left);
      sizing->ptMinTrackSize.y = (std::min)(240L, workArea.bottom - workArea.top);
      return 0;
    }

    case WM_HSCROLL:
    case WM_VSCROLL:
      if (lp == 0)
      {
        scrollControls(msg == WM_HSCROLL ? SB_HORZ : SB_VERT, LOWORD(wp));
        return 0;
      }
      break;

    case WM_MOUSEWHEEL:
      wheelDelta_ += GET_WHEEL_DELTA_WPARAM(wp);
      while (wheelDelta_ >= WHEEL_DELTA || wheelDelta_ <= -WHEEL_DELTA)
      {
        const bool up = wheelDelta_ > 0;
        wheelDelta_ += up ? -WHEEL_DELTA : WHEEL_DELTA;
        scrollControls(SB_VERT, up ? SB_LINEUP : SB_LINEDOWN);
      }
      return 0;

    case WM_NOTIFY:
    {
      const auto* notification = reinterpret_cast<const NMHDR*>(lp);
      if (notification->hwndFrom != movementCostsTable_)
      {
        break;
      }
      if (notification->code == NM_DBLCLK)
      {
        const auto* activation = reinterpret_cast<const NMITEMACTIVATE*>(lp);
        if (activation->iItem >= 0)
        {
          ListView_EditLabel(movementCostsTable_, activation->iItem);
        }
        return 0;
      }
      if (notification->code == LVN_ENDLABELEDITW)
      {
        const auto* edited = reinterpret_cast<const NMLVDISPINFOW*>(lp);
        if (!edited->item.pszText)
        {
          return FALSE;
        }
        int cost = 0;
        if (!OrderParsingUtils::tryParseIntStrict(StringUtils::trimWhitespace(edited->item.pszText), cost)
            || (cost != -1 && cost <= 0))
        {
          MessageBoxW(hwnd, L"Movement cost must be a positive integer or -1 (unknown).",
                      L"Invalid Settings", MB_ICONERROR | MB_OK);
          return FALSE;
        }
        return TRUE;
      }
      break;
    }
    case WM_COMMAND:
    {
      const int controlId = LOWORD(wp);
      switch (controlId)
      {
        case IDC_OK:
          applySettingsFromControls(hwnd, true);
          return 0;

        case IDC_SAVE:
          applySettingsFromControls(hwnd, false);
          return 0;

        case IDC_CANCEL:
          result_ = IDCANCEL;
          DestroyWindow(hwnd);
          return 0;

        //case IDC_FLYING_SHIPS_ADD:
        //  addListItem(flyingShipsList_, flyingShipsInput_, L"Flying ships");
        //  return 0;

        //case IDC_FLYING_SHIPS_REMOVE:
        //  removeSelectedListItem(flyingShipsList_);
        //  return 0;

        case IDC_FULL_MONTH_ORDERS_ADD:
          addListItem(fullMonthOrdersList_, fullMonthOrdersInput_, L"Full-month orders");
          return 0;

        case IDC_FULL_MONTH_ORDERS_REMOVE:
          removeSelectedListItem(fullMonthOrdersList_);
          return 0;

        case IDC_MAGIC_TRIGGERS_ADD:
          addListItem(magicTriggersList_, magicTriggersInput_, L"Magic skill triggers");
          return 0;

        case IDC_MAGIC_TRIGGERS_REMOVE:
          removeSelectedListItem(magicTriggersList_);
          return 0;

        case IDC_DATA_FILE_PATH_BROWSE:
        {
          std::wstring currentPath;
          if (dataFilePathEdit_)
          {
            wchar_t pathBuffer[MAX_PATH] = {};
            GetWindowTextW(dataFilePathEdit_, pathBuffer, static_cast<int>(std::size(pathBuffer)));
            currentPath = StringUtils::trimWhitespace(pathBuffer);
          }

          const std::wstring selectedFile = getOpenDataFilePath(hwnd, currentPath);
          if (!selectedFile.empty() && dataFilePathEdit_)
          {
            SetWindowTextW(dataFilePathEdit_, selectedFile.c_str());
          }
          return 0;
        }

        case IDC_REPORT_FOLDER_PATH_BROWSE:
        {
          const std::wstring selectedFolder = getReportFolderPath(hwnd);
          if (!selectedFolder.empty() && reportFolderPathEdit_)
          {
            SetWindowTextW(reportFolderPathEdit_, selectedFolder.c_str());
          }
          return 0;
        }
      }
      break;
    }

    case WM_CLOSE:
      result_ = IDCANCEL;
      DestroyWindow(hwnd);
      return 0;
  }

  return DefWindowProcW(hwnd, msg, wp, lp);
}

int SettingsDialog::showDialog(HWND parentHwnd, AppData& appData, AppConfig& appConfig)
{
  appData_ = &appData;
  appConfig_ = &appConfig;

  const UiSizeProfile::DisplayInfo displayInfo = UiSizeProfile::queryDisplayInfoForWindow(
    parentHwnd != nullptr ? parentHwnd : GetDesktopWindow());
  const UiSizeProfile::Profile effectiveProfile = UiProfilePolicy::resolveProfile(
    profileFromUiSizeMode(appConfig.getUiSizeMode()),
    displayInfo);
  const UiSizeProfile::Metrics metrics = UiSizeProfile::getMetrics(effectiveProfile);
  metrics_ = metrics;
  scrollX_ = 0;
  scrollY_ = 0;
  wheelDelta_ = 0;
  // Scale design-time pixel values through the active Windows sizing profile.
  const auto sx = [&](int px)
  {
    return WinSizingUtils::scalePx(px, metrics);
  };

  WNDCLASSEXW wc {};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = windowProcedureStatic;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpszClassName = L"SettingsDialogClass";

  static bool classRegistered = false;
  if (!classRegistered)
  {
    if (!RegisterClassExW(&wc))
    {
      return -1;
    }
    classRegistered = true;
  }

  hwnd_ = CreateWindowExW(
    WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
    L"SettingsDialogClass",
    L"Settings",
    WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MAXIMIZEBOX
      | WS_HSCROLL | WS_VSCROLL | WS_CLIPCHILDREN,
    CW_USEDEFAULT,
    CW_USEDEFAULT,
    sx(900),
    sx(710),
    parentHwnd,
    nullptr,
    GetModuleHandleW(nullptr),
    this
  );

  if (!hwnd_)
  {
    return -1;
  }

  if (parentHwnd && IsWindow(parentHwnd))
  {
    RECT parentRc {};
    RECT dialogRc {};
    GetWindowRect(parentHwnd, &parentRc);
    GetWindowRect(hwnd_, &dialogRc);

    const RECT workArea = resolveWorkAreaForDialog(parentHwnd);
    const int workWidth = (std::max)(320, static_cast<int>(workArea.right - workArea.left));
    const int workHeight = (std::max)(240, static_cast<int>(workArea.bottom - workArea.top));

    int dialogWidth = dialogRc.right - dialogRc.left;
    int dialogHeight = dialogRc.bottom - dialogRc.top;
    dialogWidth = (std::min)(workWidth, (std::max)(WinSizingUtils::scalePx(500, metrics), dialogWidth));
    dialogHeight = (std::min)(workHeight, (std::max)(WinSizingUtils::scalePx(420, metrics), dialogHeight));

    const int parentWidth = parentRc.right - parentRc.left;
    const int parentHeight = parentRc.bottom - parentRc.top;

    int x = parentRc.left + (parentWidth - dialogWidth) / 2;
    int y = parentRc.top + (parentHeight - dialogHeight) / 2;

    x = (std::max)(static_cast<int>(workArea.left), (std::min)(x, static_cast<int>(workArea.right) - dialogWidth));
    y = (std::max)(static_cast<int>(workArea.top), (std::min)(y, static_cast<int>(workArea.bottom) - dialogHeight));

    SetWindowPos(hwnd_, nullptr, x, y, dialogWidth, dialogHeight, SWP_NOZORDER);
  }
  else
  {
    RECT dialogRc {};
    GetWindowRect(hwnd_, &dialogRc);
    const RECT workArea = resolveWorkAreaForDialog(hwnd_);
    const int workWidth = (std::max)(320, static_cast<int>(workArea.right - workArea.left));
    const int workHeight = (std::max)(240, static_cast<int>(workArea.bottom - workArea.top));

    int dialogWidth = dialogRc.right - dialogRc.left;
    int dialogHeight = dialogRc.bottom - dialogRc.top;
    dialogWidth = (std::min)(workWidth, (std::max)(WinSizingUtils::scalePx(500, metrics), dialogWidth));
    dialogHeight = (std::min)(workHeight, (std::max)(WinSizingUtils::scalePx(420, metrics), dialogHeight));

    const int x = workArea.left + (workWidth - dialogWidth) / 2;
    const int y = workArea.top + (workHeight - dialogHeight) / 2;
    SetWindowPos(hwnd_, nullptr, x, y, dialogWidth, dialogHeight, SWP_NOZORDER);
  }

  CreateWindowExW(
    0,
    L"STATIC",
    L"Ship ID threshold:",
    WS_CHILD | WS_VISIBLE,
    sx(20),
    sx(20),
    sx(140),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  shipThresholdEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(170),
    sx(16),
    sx(100),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_SHIP_THRESHOLD_EDIT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  creatureFactionNumberLabel_ = CreateWindowExW(
    0,
    L"STATIC",
    L"Creature faction:",
    WS_CHILD | WS_VISIBLE,
    sx(20),
    sx(46),
    sx(140),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  creatureFactionNumberEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(170),
    sx(42),
    sx(100),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_CREATURE_FACTION_NUMBER_EDIT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  onlyLeaderCanTeachCheck_ = CreateWindowExW(
    0,
    L"BUTTON",
    L"Only leader can teach",
    WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
    sx(300),
    sx(18),
    sx(220),
    (std::max)(metrics.rowHeight, sx(22)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_ONLY_LEADER_CAN_TEACH_CHECK)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  leaderMagesCheck_ = CreateWindowExW(
    0,
    L"BUTTON",
    L"Only leader Mages",
    WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
    sx(530),
    sx(18),
    sx(180),
    (std::max)(metrics.rowHeight, sx(22)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_LEADER_MAGES_CHECK)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"STATIC",
    L"Data file path:",
    WS_CHILD | WS_VISIBLE,
    sx(20),
    sx(50),
    sx(100),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  dataFilePathEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(130),
    sx(46),
    sx(510),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_DATA_FILE_PATH_INPUT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"BUTTON",
    L"Browse...",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
    sx(650),
    sx(46),
    sx(80),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_DATA_FILE_PATH_BROWSE)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"STATIC",
    L"Report folder:",
    WS_CHILD | WS_VISIBLE,
    sx(20),
    sx(84),
    sx(100),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  reportFolderPathEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(130),
    sx(80),
    sx(510),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_REPORT_FOLDER_PATH_INPUT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"BUTTON",
    L"Browse...",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
    sx(650),
    sx(80),
    sx(80),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_REPORT_FOLDER_PATH_BROWSE)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  // ===== UI SIZE MODE SECTION =====
  // Controls overall UI scaling: fonts, buttons, spacing, dialogs
  // Options: Auto, Compact, Standard, Large
  // Label positioned at (20, 114), combo at (130, 110)
  // Closed state: ~24px height; expanded dropdown: +100px

  CreateWindowExW(
    0,
    L"STATIC",
    L"UI size mode:",
    WS_CHILD | WS_VISIBLE,
    sx(20),
    sx(114),
    sx(100),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  uiSizeModeCombo_ = CreateWindowExW(
    0,
    L"COMBOBOX",
    L"",
    WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
    sx(130),
    sx(110),
    sx(160),
    (std::max)(metrics.buttonHeight, sx(24)) + sx(100),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_UI_SIZE_MODE_COMBO)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  if (uiSizeModeCombo_)
  {
    SendMessageW(uiSizeModeCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Auto"));
    SendMessageW(uiSizeModeCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Compact"));
    SendMessageW(uiSizeModeCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Standard"));
    SendMessageW(uiSizeModeCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Large"));
  }

  // ===== MAP HEX SIZE SECTION =====
  // Controls hexagon tile scaling independently from overall UI size
  // Allows combinations like "Compact UI with Large hex tiles"
  // Options: Small (0.95x), Medium (1.0x), Large (1.4x)
  // Label positioned at (20, 148), combo at (130, 144)
  // 5px padding between this combo and UI size combo above

  CreateWindowExW(
    0,
    L"STATIC",
    L"Map hex size:",
    WS_CHILD | WS_VISIBLE,
    sx(20),
    sx(148),
    sx(100),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  mapHexSizeModeCombo_ = CreateWindowExW(
    0,
    L"COMBOBOX",
    L"",
    WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
    sx(130),
    sx(144),
    sx(160),
    (std::max)(metrics.buttonHeight, sx(24)) + sx(100),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_MAP_HEX_SIZE_MODE_COMBO)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  if (mapHexSizeModeCombo_)
  {
    SendMessageW(mapHexSizeModeCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Small"));
    SendMessageW(mapHexSizeModeCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Medium"));
    SendMessageW(mapHexSizeModeCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Large"));
  }

  CreateWindowExW(
    0,
    L"STATIC",
    L"Man maintenance (silver/month):",
    WS_CHILD | WS_VISIBLE,
    sx(20),
    sx(182),
    sx(190),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  maintenancePerManEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(220),
    sx(178),
    sx(70),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_MAINTENANCE_PER_MAN_EDIT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"STATIC",
    L"LEAD maintenance (silver/month):",
    WS_CHILD | WS_VISIBLE,
    sx(20),
    sx(216),
    sx(190),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  maintenancePerLeaderEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(220),
    sx(212),
    sx(70),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_MAINTENANCE_PER_LEADER_EDIT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"STATIC",
    L"Main faction unit text color (R,G,B):",
    WS_CHILD | WS_VISIBLE,
    sx(320),
    sx(114),
    sx(220),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  mainFactionUnitColorEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(540),
    sx(110),
    sx(190),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_MAIN_FACTION_UNIT_COLOR_EDIT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"STATIC",
    L"Other faction unit text color (R,G,B):",
    WS_CHILD | WS_VISIBLE,
    sx(320),
    sx(148),
    sx(220),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  otherFactionUnitColorEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(540),
    sx(144),
    sx(190),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_OTHER_FACTION_UNIT_COLOR_EDIT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"STATIC",
    L"Alternate unit row background (R,G,B):",
    WS_CHILD | WS_VISIBLE,
    sx(320),
    sx(182),
    sx(220),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  alternateUnitRowBackgroundColorEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(540),
    sx(178),
    sx(190),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_ALTERNATE_UNIT_ROW_BACKGROUND_COLOR_EDIT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"STATIC",
    L"Guarded region border (R,G,B):",
    WS_CHILD | WS_VISIBLE,
    sx(320),
    sx(216),
    sx(220),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  guardedRegionBorderColorEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(540),
    sx(212),
    sx(190),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_GUARDED_REGION_BORDER_COLOR_EDIT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  /*
  CreateWindowExW(
    0,
    L"STATIC",
    L"Flying ship types",
    WS_CHILD | WS_VISIBLE,
    20,
    114,
    180,
    20,
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );
  */

  /*
  flyingShipsList_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"LISTBOX",
    L"",
    WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY,
    20,
    138,
    220,
    170,
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_FLYING_SHIPS_LIST)),
    GetModuleHandleW(nullptr),
    nullptr
  );
  */

  /*
  flyingShipsInput_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    20,
    318,
    220,
    24,
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_FLYING_SHIPS_INPUT)),
    GetModuleHandleW(nullptr),
    nullptr
  );
  */

  /*
  CreateWindowExW(
    0,
    L"BUTTON",
    L"Add",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      sx(650),
    348,
    70,
    24,
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_FLYING_SHIPS_ADD)),
    GetModuleHandleW(nullptr),
    nullptr
  );
  */

  /*
  CreateWindowExW(
    0,
    L"BUTTON",
    L"Remove",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
    100,
    348,
    80,
    24,
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_FLYING_SHIPS_REMOVE)),
    GetModuleHandleW(nullptr),
    nullptr
  );
  */

  CreateWindowExW(
    0,
    L"STATIC",
    L"Full-month orders",
    WS_CHILD | WS_VISIBLE,
    sx(265),
    sx(248),
    sx(180),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  fullMonthOrdersList_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"LISTBOX",
    L"",
    WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY,
    sx(265),
    sx(272),
    sx(220),
    sx(170),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_FULL_MONTH_ORDERS_LIST)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  fullMonthOrdersInput_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(265),
    sx(452),
    sx(220),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_FULL_MONTH_ORDERS_INPUT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"BUTTON",
    L"Add",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
    sx(265),
    sx(482),
    sx(70),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_FULL_MONTH_ORDERS_ADD)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"BUTTON",
    L"Remove",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
    sx(345),
    sx(482),
    sx(80),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_FULL_MONTH_ORDERS_REMOVE)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"STATIC",
    L"Magic skill triggers",
    WS_CHILD | WS_VISIBLE,
    sx(20),
    sx(248),
    sx(180),
    (std::max)(metrics.rowHeight, sx(20)),
    hwnd_,
    nullptr,
    GetModuleHandleW(nullptr),
    nullptr
  );

  magicTriggersList_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"LISTBOX",
    L"",
    WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY,
    sx(20),
    sx(272),
    sx(220),
    sx(170),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_MAGIC_TRIGGERS_LIST)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  magicTriggersInput_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"",
    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
    sx(20),
    sx(452),
    sx(220),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_MAGIC_TRIGGERS_INPUT)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"BUTTON",
    L"Add",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
    sx(20),
    sx(482),
    sx(70),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_MAGIC_TRIGGERS_ADD)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(
    0,
    L"BUTTON",
    L"Remove",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
    sx(100),
    sx(482),
    sx(80),
    (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_MAGIC_TRIGGERS_REMOVE)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  CreateWindowExW(0, L"STATIC", L"Region movement costs (-1 unknown)",
    WS_CHILD | WS_VISIBLE, sx(510), sx(248), sx(220), sx(20),
    hwnd_, nullptr, GetModuleHandleW(nullptr), nullptr);
  movementCostsTable_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
    WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_EDITLABELS,
    sx(510), sx(272), sx(220), sx(220), hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_MOVEMENT_COSTS_TABLE)),
    GetModuleHandleW(nullptr), nullptr);
  if (!movementCostsTable_)
  {
    MessageBoxW(hwnd_, L"Failed to create the region movement costs table.", L"Settings", MB_ICONERROR | MB_OK);
    DestroyWindow(hwnd_);
    return -1;
  }
  ListView_SetExtendedListViewStyle(movementCostsTable_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
  LVCOLUMNW costColumn{};
  costColumn.mask = LVCF_TEXT | LVCF_WIDTH;
  costColumn.pszText = const_cast<LPWSTR>(L"Cost (edit)");
  costColumn.cx = sx(80);
  ListView_InsertColumn(movementCostsTable_, 0, &costColumn);
  costColumn.pszText = const_cast<LPWSTR>(L"Region type");
  costColumn.cx = sx(120);
  ListView_InsertColumn(movementCostsTable_, 1, &costColumn);
  int terrainRow = 0;
  for (const auto& [terrain, cost] : appConfig_->getRegionMovementCosts())
  {
    auto text = std::to_wstring(cost);
    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = terrainRow;
    item.pszText = text.data();
    ListView_InsertItem(movementCostsTable_, &item);
    ListView_SetItemText(movementCostsTable_, terrainRow, 1, const_cast<LPWSTR>(terrain.c_str()));
    ++terrainRow;
  }

  maxFactionTypePointsLabel_ = CreateWindowExW(
    0, L"STATIC", L"Max faction type points:", WS_CHILD | WS_VISIBLE,
    sx(20), sx(516), sx(190), (std::max)(metrics.rowHeight, sx(20)),
    hwnd_, nullptr, GetModuleHandleW(nullptr), nullptr);
  maxFactionTypePointsEdit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
    sx(220), sx(512), sx(70), (std::max)(metrics.buttonHeight, sx(24)),
    hwnd_, reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_MAX_FACTION_TYPE_POINTS_EDIT)),
    GetModuleHandleW(nullptr), nullptr);
  if (!maxFactionTypePointsLabel_ || !maxFactionTypePointsEdit_)
  {
    MessageBoxW(hwnd_, L"Failed to create the max faction type points setting.", L"Settings", MB_ICONERROR | MB_OK);
    DestroyWindow(hwnd_);
    return -1;
  }

  // ===== ACTION BUTTONS SECTION =====
  // Three buttons for settings dialog actions
  // All positioned at y=550, 90px wide, spaced 100px apart
  // Save: Persist settings without closing dialog
  // OK: Persist settings and close dialog
  // Cancel: Discard changes and close dialog without saving

  CreateWindowExW(
    0,
    L"BUTTON",
    L"Save",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
    sx(350),
    sx(550),
    sx(90),
    (std::max)(metrics.buttonHeight, sx(28)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_SAVE)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  // OK button: persists settings and closes dialog

  CreateWindowExW(
    0,
    L"BUTTON",
    L"OK",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
    sx(450),
    sx(550),
    sx(90),
    (std::max)(metrics.buttonHeight, sx(28)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_OK)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  // Cancel button: discards changes and closes dialog without saving

  CreateWindowExW(
    0,
    L"BUTTON",
    L"Cancel",
    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
    sx(550),
    sx(550),
    sx(90),
    (std::max)(metrics.buttonHeight, sx(28)),
    hwnd_,
    reinterpret_cast<HMENU>(static_cast<intptr_t>(IDC_CANCEL)),
    GetModuleHandleW(nullptr),
    nullptr
  );

  if (shipThresholdEdit_)
  {
    SetWindowTextW(shipThresholdEdit_, std::to_wstring(appData_->getShipStructureIdThreshold()).c_str());
  }
  if (creatureFactionNumberEdit_)
  {
    SetWindowTextW(creatureFactionNumberEdit_,
                   std::to_wstring(appConfig_->getCreatureFactionNumber()).c_str());
  }
  if (maintenancePerManEdit_)
  {
    SetWindowTextW(maintenancePerManEdit_, std::to_wstring(appConfig_->getMaintenancePerMan()).c_str());
  }
  if (maintenancePerLeaderEdit_)
  {
    SetWindowTextW(maintenancePerLeaderEdit_, std::to_wstring(appConfig_->getMaintenancePerLeader()).c_str());
  }
  if (maxFactionTypePointsEdit_)
  {
    SetWindowTextW(maxFactionTypePointsEdit_, std::to_wstring(appConfig_->getMaxFactionTypePoints()).c_str());
  }
  if (onlyLeaderCanTeachCheck_)
  {
    SendMessageW(onlyLeaderCanTeachCheck_,
                 BM_SETCHECK,
                 appData_->getOnlyLeaderCanTeach() ? BST_CHECKED : BST_UNCHECKED,
                 0);
  }
  if (dataFilePathEdit_)
  {
    SetWindowTextW(dataFilePathEdit_, appConfig_->getDataFilePath().c_str());
  }
  if (reportFolderPathEdit_)
  {
    SetWindowTextW(reportFolderPathEdit_, appConfig_->getReportImportFolder().c_str());
  }
  if (uiSizeModeCombo_)
  {
    const int index = findComboItemByTextInsensitive(uiSizeModeCombo_, appConfig_->getUiSizeMode().c_str());
    SendMessageW(uiSizeModeCombo_, CB_SETCURSEL, static_cast<WPARAM>((index >= 0) ? index : 0), 0);
  }
  if (mapHexSizeModeCombo_)
  {
    const int index = findComboItemByTextInsensitive(mapHexSizeModeCombo_, appConfig_->getMapHexSizeMode().c_str());
    SendMessageW(mapHexSizeModeCombo_, CB_SETCURSEL, static_cast<WPARAM>((index >= 0) ? index : 1), 0);
  }
  if (mainFactionUnitColorEdit_)
  {
    const std::wstring value = StringUtils::formatRgbColor(appConfig_->getMainFactionUnitTextColor());
    SetWindowTextW(mainFactionUnitColorEdit_, value.c_str());
  }
  if (otherFactionUnitColorEdit_)
  {
    const std::wstring value = StringUtils::formatRgbColor(appConfig_->getOtherFactionUnitTextColor());
    SetWindowTextW(otherFactionUnitColorEdit_, value.c_str());
  }
  if (alternateUnitRowBackgroundColorEdit_)
  {
    const std::wstring value = StringUtils::formatRgbColor(appConfig_->getAlternateUnitRowBackgroundColor());
    SetWindowTextW(alternateUnitRowBackgroundColorEdit_, value.c_str());
  }
  if (guardedRegionBorderColorEdit_)
  {
    const std::wstring value = StringUtils::formatRgbColor(appConfig_->getGuardedRegionBorderColor());
    SetWindowTextW(guardedRegionBorderColorEdit_, value.c_str());
  }
  if (leaderMagesCheck_)
  {
    SendMessageW(leaderMagesCheck_,
                 BM_SETCHECK,
                 appData_->getLeaderMages() ? BST_CHECKED : BST_UNCHECKED,
                 0);
  }

  //loadListFromCsv(flyingShipsList_, appData_->getFlyingShipsCsv());
  loadListFromCsv(fullMonthOrdersList_, Commands::getFullMonthOrderKeywordsCsv());
  loadListFromCsv(magicTriggersList_, appData_->getMagicSkillTriggersCsv());

  controlFont_ = CreateFontW(-MulDiv(metrics.baseFontPx, 3, 4), 0, 0, 0, FW_NORMAL,
    FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
  if (!controlFont_)
  {
    MessageBoxW(hwnd_, L"Failed to create the settings font.", L"Settings", MB_ICONERROR | MB_OK);
    DestroyWindow(hwnd_);
    return -1;
  }
  initializeLayout();
  ShowWindow(hwnd_, SW_SHOW);
  UpdateWindow(hwnd_);

  MSG msg {};
  while (IsWindow(hwnd_) && GetMessageW(&msg, nullptr, 0, 0) > 0)
  {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  const int resultValue = result_;
  appData_ = nullptr;
  appConfig_ = nullptr;
  hwnd_ = nullptr;
  controlPlacements_.clear();
  DeleteObject(controlFont_);
  controlFont_ = nullptr;
  shipThresholdEdit_ = nullptr;
  creatureFactionNumberEdit_ = nullptr;
  creatureFactionNumberLabel_ = nullptr;
  maintenancePerManEdit_ = nullptr;
  maintenancePerLeaderEdit_ = nullptr;
  maxFactionTypePointsLabel_ = nullptr;
  maxFactionTypePointsEdit_ = nullptr;
  movementCostsTable_ = nullptr;
  dataFilePathEdit_ = nullptr;
  reportFolderPathEdit_ = nullptr;
  uiSizeModeCombo_ = nullptr;
  mapHexSizeModeCombo_ = nullptr;
  mainFactionUnitColorEdit_ = nullptr;
  otherFactionUnitColorEdit_ = nullptr;
  alternateUnitRowBackgroundColorEdit_ = nullptr;
  //flyingShipsList_ = nullptr;
  fullMonthOrdersList_ = nullptr;
  magicTriggersList_ = nullptr;
  //flyingShipsInput_ = nullptr;
  fullMonthOrdersInput_ = nullptr;
  magicTriggersInput_ = nullptr;
  onlyLeaderCanTeachCheck_ = nullptr;
  leaderMagesCheck_ = nullptr;
  result_ = -1;

  return resultValue;
}
