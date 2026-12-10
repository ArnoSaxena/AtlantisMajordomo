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
 * File: MainWindowWin.cpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#include "GUI/Win32/MainWindowWin.hpp"
#include "GUI/Common/UiProfilePolicy.hpp"

#include "Data/AppData.hpp"
#include "Data/Commands.hpp"
#include "Data/DataSerializer.hpp"
#include "Data/Faction.hpp"
#include "Data/ReportRepository.hpp"
#include "Data/Unit.hpp"
#include "GUI/Win32/EventsTabContent.hpp"
#include "GUI/Win32/BattlesTabContent.hpp"
#include "GUI/Win32/ControlIds.hpp"
#include "GUI/Win32/FactionsTabContent.hpp"
#include "GUI/Win32/ItemsTabContent.hpp"
#include "GUI/Win32/LocalEngineTabContent.hpp"
#include "GUI/Win32/MapTabContent.hpp"
#include "GUI/Win32/ResourceIds.hpp"
#include "GUI/Win32/ReportsTabContent.hpp"
#include "GUI/Win32/SkillsTabContent.hpp"
#include "GUI/Win32/SettingsDialog.hpp"
#include "GUI/Win32/TradeTaxTabContent.hpp"
#include "GUI/Win32/WinSizingUtils.hpp"
#include "Function/OrderWarningService.hpp"
#include "Function/StringUtils.hpp"
#include "GUI/Win32/WinTabView.hpp"
#include "Function/StartupAutoLoadUtils.hpp"
#include "Function/TabRefreshUtils.hpp"
#include "Function/UnitSearchUtils.hpp"
#include "Function/OrderBusinessLogic.hpp"
#include "Function/OrderParsingUtils.hpp"
#include "Function/CommandSimulationService.hpp"
#include "Function/MainFactionExportUtils.hpp"

#include <commctrl.h>
#include <commdlg.h>
#include <shlwapi.h>
#include <dwmapi.h>

#include <filesystem>
#include <algorithm>
#include <array>
#include <cwctype>
#include <fstream>
#include <future>
#include <memory>
#include <sstream>
#include <thread>
#include <vector>

#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "dwmapi.lib")

// Menu command IDs
constexpr int IDM_FILE_NEW         = 1001;
constexpr int IDM_FILE_OPEN        = 1002;
constexpr int IDM_FILE_SAVE        = 1003;
constexpr int IDM_FILE_LOAD_REPORT = 1004;
constexpr int IDM_FILE_IMPORT_DATA = 1006;
constexpr int IDM_FILE_EXPORT_ORDERS = 1007;
constexpr int IDM_FILE_IMPORT_ORDERS = 1008;
constexpr int IDM_FILE_EXIT        = 1005;
constexpr int IDM_SETTINGS_OPTIONS = 2001;
constexpr int IDM_HELP_ABOUT       = 9001;
constexpr int IDM_HELP_DESCRIPTION = 9002;
constexpr int IDM_TAB_CTX_LOAD_REPORT = 4001;

constexpr UINT WM_APP_AUTOLOAD = WM_APP + 1;
constexpr UINT WM_APP_INIT     = WM_APP + 2;
constexpr UINT WM_APP_CLOSE_STARTUP_SPLASH = WM_APP + 3;

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

static constexpr wchar_t kClassName[] = L"WindowsAppMainWnd";

enum class InternalTabId
{
  Reports,
  Map,
  Events,
  Items,
  Skills,
  Factions,
  Battles,
  TradeTax,
  LocalEngine,
};

struct TabDefinition
{
  InternalTabId id;
  int order;
  const wchar_t* label;
};

constexpr std::array<TabDefinition, 9> kTabDefinitions = {{
  { InternalTabId::Reports, 10, L"Loaded Reports" },
  { InternalTabId::Map,     20, L"Map" },
  { InternalTabId::Events,  30, L"Events" },
  { InternalTabId::Items,   40, L"Items" },
  { InternalTabId::Skills,  50, L"Skills" },
  { InternalTabId::Factions, 60, L"Factions" },
  { InternalTabId::Battles, 70, L"Battles" },
  { InternalTabId::TradeTax, 75, L"Trade/Tax" },
  { InternalTabId::LocalEngine, 80, L"Local Engine" },
}};

static RECT getTabDisplayRect(HWND tabControl, const RECT& tabBounds)
{
  RECT displayRc = tabBounds;
  TabCtrl_AdjustRect(tabControl, FALSE, &displayRc);
  return displayRc;
}

namespace
{
  constexpr int kDefaultMainWindowWidth {1700};
  constexpr int kDefaultMainWindowHeight {1100};
  constexpr int kMinMainWindowTrackWidth {1500};
  constexpr int kMinMainWindowTrackHeight {1000};

  SIZE resolveMinimumMainWindowTrackSize(const UiSizeProfile::Metrics& metrics)
  {
    SIZE minTrackSize {};
    minTrackSize.cx = WinSizingUtils::scalePx(kMinMainWindowTrackWidth, metrics);
    minTrackSize.cy = WinSizingUtils::scalePx(kMinMainWindowTrackHeight, metrics);
    return minTrackSize;
  }

  RECT resolveWorkAreaForStartup()
  {
    RECT workArea { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };

    POINT cursorPos {};
    if (GetCursorPos(&cursorPos))
    {
      HMONITOR monitor = MonitorFromPoint(cursorPos, MONITOR_DEFAULTTONEAREST);
      if (monitor != nullptr)
      {
        MONITORINFO monitorInfo {};
        monitorInfo.cbSize = sizeof(monitorInfo);
        if (GetMonitorInfoW(monitor, &monitorInfo))
        {
          return monitorInfo.rcWork;
        }
      }
    }

    RECT systemWorkArea {};
    if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &systemWorkArea, 0))
    {
      return systemWorkArea;
    }

    return workArea;
  }

  struct StartupWindowPlacement
  {
    int x { CW_USEDEFAULT };
    int y { CW_USEDEFAULT };
    int width { kDefaultMainWindowWidth };
    int height { kDefaultMainWindowHeight };
  };

  StartupWindowPlacement resolveStartupWindowPlacement(const AppConfig& appConfig,
                                                       const UiSizeProfile::Metrics& metrics)
  {
    const RECT workArea = resolveWorkAreaForStartup();
    const int rawWorkWidth = static_cast<int>(workArea.right - workArea.left);
    const int rawWorkHeight = static_cast<int>(workArea.bottom - workArea.top);
    const int workWidth = rawWorkWidth > 480 ? rawWorkWidth : 480;
    const int workHeight = rawWorkHeight > 360 ? rawWorkHeight : 360;

    int desiredWidth = appConfig.getMainWindowWidth();
    int desiredHeight = appConfig.getMainWindowHeight();

    const bool usingDefaultConfigSize =
      desiredWidth == kDefaultMainWindowWidth
      && desiredHeight == kDefaultMainWindowHeight;
    if (usingDefaultConfigSize)
    {
      desiredWidth = static_cast<int>(
        static_cast<double>(desiredWidth) * (metrics.dialogWidthScale > 0.0 ? metrics.dialogWidthScale : 1.0));
      desiredHeight = static_cast<int>(
        static_cast<double>(desiredHeight) * (metrics.dialogHeightScale > 0.0 ? metrics.dialogHeightScale : 1.0));
    }

    const SIZE minTrackSize = resolveMinimumMainWindowTrackSize(metrics);
    const int minWidth = minTrackSize.cx;
    const int minHeight = minTrackSize.cy;
    int clampedWidth = desiredWidth;
    if (clampedWidth < minWidth)
    {
      clampedWidth = minWidth;
    }
    if (clampedWidth > workWidth)
    {
      clampedWidth = workWidth;
    }

    int clampedHeight = desiredHeight;
    if (clampedHeight < minHeight)
    {
      clampedHeight = minHeight;
    }
    if (clampedHeight > workHeight)
    {
      clampedHeight = workHeight;
    }

    StartupWindowPlacement placement {};
    placement.width = clampedWidth;
    placement.height = clampedHeight;
    placement.x = workArea.left + (workWidth - clampedWidth) / 2;
    placement.y = workArea.top + (workHeight - clampedHeight) / 2;
    return placement;
  }

  struct FontApplyContext
  {
    HFONT normalFont { nullptr };
    HFONT smallFont { nullptr };
    const UiSizeProfile::Metrics* metrics { nullptr };
  };

  bool areMetricsEqual(const UiSizeProfile::Metrics& lhs, const UiSizeProfile::Metrics& rhs)
  {
    return lhs.baseFontPx == rhs.baseFontPx
      && lhs.smallFontPx == rhs.smallFontPx
      && lhs.buttonHeight == rhs.buttonHeight
      && lhs.buttonMinWidth == rhs.buttonMinWidth
      && lhs.rowHeight == rhs.rowHeight
      && lhs.headerHeight == rhs.headerHeight
      && lhs.spacing == rhs.spacing
      && lhs.margin == rhs.margin
      && lhs.dialogWidthScale == rhs.dialogWidthScale
      && lhs.dialogHeightScale == rhs.dialogHeightScale;
  }

  HFONT fontForWindow(HWND hwnd, const FontApplyContext& context)
  {
    wchar_t className[64] = {};
    GetClassNameW(hwnd, className, static_cast<int>(std::size(className)));
    if (context.smallFont != nullptr && _wcsicmp(className, STATUSCLASSNAMEW) == 0)
    {
      return context.smallFont;
    }
    return context.normalFont;
  }

  BOOL CALLBACK applyFontToChildProc(HWND childHwnd, LPARAM lp)
  {
    const auto* context = reinterpret_cast<const FontApplyContext*>(lp);
    if (context == nullptr)
    {
      return TRUE;
    }

    HFONT font = fontForWindow(childHwnd, *context);
    if (font != nullptr)
    {
      WinSizingUtils::applyControlFont(childHwnd, font);
    }

    if (context->metrics != nullptr)
    {
      wchar_t className[64] = {};
      GetClassNameW(childHwnd, className, static_cast<int>(std::size(className)));
      if (_wcsicmp(className, WC_LISTVIEWW) == 0)
      {
        WinSizingUtils::listViewApplyDensity(childHwnd,
                                             *context->metrics,
                                             context->normalFont,
                                             context->smallFont);
      }
      else if (_wcsicmp(className, WC_COMBOBOXW) == 0)
      {
        WinSizingUtils::comboApplyHeight(childHwnd, *context->metrics);
      }
      else if (_wcsicmp(className, L"EDIT") == 0)
      {
        WinSizingUtils::editApplyHeight(childHwnd, *context->metrics);
      }
    }

    return TRUE;
  }

  struct OwnedWindowApplyContext
  {
    HWND ownerHwnd { nullptr };
    FontApplyContext fonts {};
  };

  BOOL CALLBACK applyFontToOwnedWindowProc(HWND candidateHwnd, LPARAM lp)
  {
    const auto* context = reinterpret_cast<const OwnedWindowApplyContext*>(lp);
    if (context == nullptr || context->ownerHwnd == nullptr || candidateHwnd == context->ownerHwnd)
    {
      return TRUE;
    }

    const HWND owner = GetWindow(candidateHwnd, GW_OWNER);
    if (owner != context->ownerHwnd)
    {
      return TRUE;
    }

    HFONT font = fontForWindow(candidateHwnd, context->fonts);
    if (font != nullptr)
    {
      WinSizingUtils::applyControlFont(candidateHwnd, font);
    }
    EnumChildWindows(candidateHwnd, applyFontToChildProc, reinterpret_cast<LPARAM>(&context->fonts));
    InvalidateRect(candidateHwnd, nullptr, TRUE);
    return TRUE;
  }

  // Returns the number of units updated on success, or -1 on error.
  // Parses a .ord file and updates the order fields for matching units.
  int importOrdersFromContent(AppData& appData, const std::wstring& fileContent, std::wstring& errorMessage)
  {
    errorMessage.clear();
    int unitsUpdated = 0;

    // Split content into lines
    std::vector<std::wstring> lines;
    {
      std::wistringstream iss(fileContent);
      std::wstring line;
      while (std::getline(iss, line))
      {
        // Remove trailing whitespace
        while (!line.empty() && (line.back() == L'\r' || line.back() == L' ' || line.back() == L'\t'))
        {
          line.pop_back();
        }
        lines.push_back(line);
      }
    }

    // Parse the file
    int currentUnitNumber = -1;
    std::vector<std::wstring> currentOrders;

    for (const auto& line : lines)
    {
      // Skip empty lines and comments
      if (line.empty() || line[0] == L'#')
      {
        continue;
      }

      // Trim leading whitespace
      std::size_t startPos = 0;
      while (startPos < line.size() && (line[startPos] == L' ' || line[startPos] == L'\t'))
      {
        ++startPos;
      }

      std::wstring trimmedLine = line.substr(startPos);

      // Check for "unit <number>" directive
      if (trimmedLine.size() > 5 && trimmedLine.substr(0, 5) == L"unit ")
      {
        // Save previous unit's orders if any
        if (currentUnitNumber != -1 && !currentOrders.empty())
        {
          Unit* unit = appData.unitRepository().findByNumber(currentUnitNumber);
          if (unit)
          {
            unit->setOrders(currentOrders);
            ++unitsUpdated;

            // Synchronize the order repository from the saved Unit (but defer global recompute)
            OrderBusinessLogic::syncOrderRepositoryForSavedUnit(appData, currentUnitNumber, false);

            // Rebuild UnitNew snapshots originating from this unit based on FORM blocks
            appData.unitNewRepository().removeByOriginUnit(currentUnitNumber);
            const std::vector<int> formUnitNumbers =
              OrderParsingUtils::extractFormNewUnitNumbers(currentOrders);
            for (int formUnitNumber : formUnitNumbers)
            {
              const int x = unit->getXCoordinate();
              const int y = unit->getYCoordinate();
              const int z = unit->getZCoordinate();
              const std::wstring formUnitName = L"New Unit";

              appData.unitNewRepository().add(
                formUnitNumber,
                formUnitName,
                unit->getStructureId(),
                x, y, z,
                unit->getFlags(),
                std::map<std::wstring, int>(),
                0, 0, 0, 0, 0,
                std::map<std::wstring, int>(),
                unit->getMonth(),
                unit->getYear(),
                currentUnitNumber
              );
            }
          }
        }

        // Parse new unit number
        try
        {
          currentUnitNumber = std::stoi(trimmedLine.substr(5));
          currentOrders.clear();
        }
        catch (const std::exception&)
        {
          errorMessage = L"Invalid unit number format in file.";
          return -1;
        }
      }
      else if (currentUnitNumber != -1)
      {
        // This is an order line for the current unit
        currentOrders.push_back(trimmedLine);
      }
    }

    // Save the last unit's orders if any (same handling as above)
    if (currentUnitNumber != -1 && !currentOrders.empty())
    {
      Unit* unit = appData.unitRepository().findByNumber(currentUnitNumber);
      if (unit)
      {
        unit->setOrders(currentOrders);
        ++unitsUpdated;

        OrderBusinessLogic::syncOrderRepositoryForSavedUnit(appData, currentUnitNumber, false);

        appData.unitNewRepository().removeByOriginUnit(currentUnitNumber);
        const std::vector<int> formUnitNumbers =
          OrderParsingUtils::extractFormNewUnitNumbers(currentOrders);
        for (int formUnitNumber : formUnitNumbers)
        {
          const int x = unit->getXCoordinate();
          const int y = unit->getYCoordinate();
          const int z = unit->getZCoordinate();
          const std::wstring formUnitName = L"New Unit";

          appData.unitNewRepository().add(
            formUnitNumber,
            formUnitName,
            unit->getStructureId(),
            x, y, z,
            unit->getFlags(),
            std::map<std::wstring, int>(),
            0, 0, 0, 0, 0,
            std::map<std::wstring, int>(),
            unit->getMonth(),
            unit->getYear(),
            currentUnitNumber
          );
        }
      }
    }

    // One global recompute after all imports
    CommandSimulationService::recalculateAfterOrdersValues(appData);
    OrderWarningService::runForMainFaction(appData);

    return unitsUpdated;
  }

  std::wstring buildOrdersExportContent(const AppData& appData,
                                        int mainFactionNumber,
                                        const std::wstring& factionPassword,
                                        int currentMonth,
                                        int currentYear)
  {
    std::vector<const Unit*> mainFactionUnits;
    const auto& unitRepository = appData.unitRepository();
    for (std::size_t index = 0; index < unitRepository.size(); ++index)
    {
      const Unit& unit = unitRepository.at(index);
        if (unit.getFactionNumber() == mainFactionNumber
          && unit.getMonth() == currentMonth
          && unit.getYear() == currentYear)
      {
        mainFactionUnits.push_back(&unit);
      }
    }

    std::sort(mainFactionUnits.begin(),
              mainFactionUnits.end(),
              [](const Unit* lhs, const Unit* rhs)
              {
                return lhs->getUnitNumber() < rhs->getUnitNumber();
              });

    std::wostringstream output;
    output << L"#atlantis " << mainFactionNumber << L" \"" << factionPassword << L"\"\n";

    for (const Unit* unit : mainFactionUnits)
    {
      output << L"\n";
      output << L"unit " << unit->getUnitNumber() << L"\n";
      for (const std::wstring& orderLine : unit->getOrders())
      {
        output << orderLine << L"\n";
      }
    }

    output << L"\n";
    output << L"#end\n";
    return output.str();
  }

  static constexpr wchar_t kMapHelpDescriptionText[] =
    L"Map View Legend:\r\n"
    L"- Settlement marker in the center of the region:\r\n"
    L"  - City: big black dot .\r\n"
    L"  - Town: black ring with small black dot in center.\r\n"
    L"  - Village: black ring.\r\n"
    L"- Hex fill color: the region terrain type.\r\n"
    L"- Grey line from hex centre to border: road connection in the respective direction.\r\n"
    L"- Gray dot at top left: indicates a structure in the region.\r\n"
    L"- Orange dot at top left: one of the present structures is a caravanserai.\r\n"
    L"- Black outline on the top left dot: one of the present structures is a shaft.\r\n"
    L"- Light blue dot at bottom left: a or more ships are present in the region.\r\n"
    L"- Black outline on the ship dot: one or more of the present ships are airborne.\r\n"
    L"- Red x on at the bottom: a battle has taken place in the region in the last turn.\r\n"
    L"\r\n"
    L"Unit List Legend:\r\n"
    L"- Green background of unit number and name: the unit on guard.\r\n"
    L"- Green structure name: the unit is owner of the structure.\r\n";

  LRESULT CALLBACK mapDescriptionWindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
  {
    switch (msg)
    {
      case WM_CREATE:
      {
        RECT clientRect;
        GetClientRect(hwnd, &clientRect);
        const int editMargin = 10;
        const int okHeight = 28;
        const int okWidth = 80;
        const int editHeight = clientRect.bottom - clientRect.top - okHeight - (editMargin * 3);
        const int editWidth = clientRect.right - clientRect.left - (editMargin * 2);
        CreateWindowExW(
          WS_EX_CLIENTEDGE,
          L"EDIT",
          kMapHelpDescriptionText,
          WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_READONLY | ES_MULTILINE | ES_AUTOVSCROLL | WS_BORDER,
          editMargin,
          editMargin,
          editWidth,
          editHeight,
          hwnd,
          reinterpret_cast<HMENU>(1001),
          reinterpret_cast<LPCREATESTRUCT>(lp)->hInstance,
          nullptr);

        HWND okButton = CreateWindowExW(
          0,
          L"BUTTON",
          L"OK",
          WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
          (clientRect.right - clientRect.left - okWidth) / 2,
          clientRect.bottom - okHeight - editMargin,
          okWidth,
          okHeight,
          hwnd,
          reinterpret_cast<HMENU>(IDOK),
          reinterpret_cast<LPCREATESTRUCT>(lp)->hInstance,
          nullptr);

        if (okButton)
        {
          SetFocus(okButton);
        }
        return 0;
      }

      case WM_COMMAND:
        if (LOWORD(wp) == IDOK)
        {
          DestroyWindow(hwnd);
        }
        return 0;

      case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

      case WM_DESTROY:
      {
        HWND parent = reinterpret_cast<HWND>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
        if (parent)
        {
          EnableWindow(parent, TRUE);
          SetActiveWindow(parent);
        }
        return 0;
      }
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
  }

  bool registerMapDescriptionDialogClass(HINSTANCE instance)
  {
    static bool registered = false;
    if (registered)
    {
      return true;
    }

    WNDCLASSW wc{};
    wc.lpfnWndProc = mapDescriptionWindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"WindowsAppMapDescriptionDialog";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);

    const ATOM result = RegisterClassW(&wc);
    if (result == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
      return false;
    }

    registered = true;
    return true;
  }

  void showMapDescriptionDialog(HWND parent)
  {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!registerMapDescriptionDialogClass(instance))
    {
      MessageBoxW(parent, L"Unable to open the map description window.", L"Description", MB_OK | MB_ICONERROR);
      return;
    }

    const int width = 540;
    const int height = 420;
    RECT parentRect;
    GetWindowRect(parent, &parentRect);
    const int x = parentRect.left + ((parentRect.right - parentRect.left) - width) / 2;
    const int y = parentRect.top + ((parentRect.bottom - parentRect.top) - height) / 2;

    HWND dialog = CreateWindowExW(
      0,
      L"WindowsAppMapDescriptionDialog",
      L"Description",
      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
      x,
      y,
      width,
      height,
      parent,
      nullptr,
      instance,
      nullptr);

    if (!dialog)
    {
      MessageBoxW(parent, L"Unable to open the map description window.", L"Description", MB_OK | MB_ICONERROR);
      return;
    }

    SetWindowLongPtr(dialog, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(parent));
    EnableWindow(parent, FALSE);
    ShowWindow(dialog, SW_SHOW);
    UpdateWindow(dialog);

    MSG msg;
    while (IsWindow(dialog) && GetMessageW(&msg, nullptr, 0, 0))
    {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }

    if (IsWindow(parent))
    {
      EnableWindow(parent, TRUE);
      SetActiveWindow(parent);
    }
  }

  std::wstring buildAboutDialogText()
  {
    return std::wstring(MainWindow::kAboutAppName)
           + L"\r\n\r\n"
           + MainWindow::kAboutDescription
           + L"\r\n\r\nVersion "
           + MainWindow::kAboutVersion;
  }

  LRESULT CALLBACK aboutWindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
  {
    const bool isStartupSplash = (GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_POPUP) != 0;
    switch (msg)
    {
      case WM_CREATE:
      {
        auto* createStruct = reinterpret_cast<LPCREATESTRUCTW>(lp);

        RECT clientRect {};
        GetClientRect(hwnd, &clientRect);

        const int margin = 16;
        const int buttonWidth = 90;
        const int buttonHeight = 28;
        const int iconSize = std::max(32, GetSystemMetrics(SM_CXICON) * 2);
        const int iconY = margin;
        const int iconX = margin;
        const int textX = iconX + iconSize + 16;
        const int textY = margin + 2;
        const int textWidth = clientRect.right - textX - margin;
        const int textHeight = isStartupSplash
          ? clientRect.bottom - textY - margin
          : clientRect.bottom - textY - buttonHeight - (margin * 2);

        HICON largeIcon = reinterpret_cast<HICON>(
          LoadImageW(createStruct->hInstance,
                     MAKEINTRESOURCEW(IDI_APP_ICON),
                     IMAGE_ICON,
                     iconSize,
                     iconSize,
                     LR_DEFAULTCOLOR | LR_SHARED));
        if (largeIcon == nullptr)
        {
          largeIcon = LoadIconW(nullptr, IDI_APPLICATION);
        }
        HWND iconControl = CreateWindowExW(
          0,
          L"STATIC",
          nullptr,
          WS_CHILD | WS_VISIBLE | SS_ICON,
          iconX,
          iconY,
          iconSize,
          iconSize,
          hwnd,
          nullptr,
          createStruct->hInstance,
          nullptr);
        if (iconControl != nullptr)
        {
          SendMessageW(iconControl, STM_SETIMAGE, IMAGE_ICON, reinterpret_cast<LPARAM>(largeIcon));
        }

        const std::wstring aboutText = buildAboutDialogText()
          + (isStartupSplash ? L"\r\n\r\nStarting up and loading reports..." : L"");
        HWND textControl = CreateWindowExW(
          0,
          L"STATIC",
          aboutText.c_str(),
          WS_CHILD | WS_VISIBLE | SS_LEFT,
          textX,
          textY,
          textWidth,
          textHeight,
          hwnd,
          nullptr,
          createStruct->hInstance,
          nullptr);

        HWND okButton = nullptr;
        if (!isStartupSplash)
        {
          okButton = CreateWindowExW(
            0,
            L"BUTTON",
            L"OK",
            WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
            (clientRect.right - buttonWidth) / 2,
            clientRect.bottom - margin - buttonHeight,
            buttonWidth,
            buttonHeight,
            hwnd,
            reinterpret_cast<HMENU>(IDOK),
            createStruct->hInstance,
            nullptr);
        }

        HFONT guiFont = reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        if (textControl != nullptr)
        {
          SendMessageW(textControl, WM_SETFONT, reinterpret_cast<WPARAM>(guiFont), TRUE);
        }
        if (okButton != nullptr)
        {
          SendMessageW(okButton, WM_SETFONT, reinterpret_cast<WPARAM>(guiFont), TRUE);
          SetFocus(okButton);
        }

        return 0;
      }

      case WM_COMMAND:
        if (LOWORD(wp) == IDOK && !isStartupSplash)
        {
          DestroyWindow(hwnd);
        }
        return 0;

      case WM_CLOSE:
        if (!isStartupSplash)
        {
          DestroyWindow(hwnd);
        }
        return 0;

      case WM_APP_CLOSE_STARTUP_SPLASH:
        if (isStartupSplash)
        {
          DestroyWindow(hwnd);
        }
        return 0;

      case WM_DESTROY:
        if (isStartupSplash)
        {
          PostQuitMessage(0);
        }
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
  }

  bool registerAboutDialogClass(HINSTANCE instance)
  {
    static bool registered = false;
    if (registered)
    {
      return true;
    }

    WNDCLASSEXW wc {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = aboutWindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"WindowsAppAboutDialog";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    //wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hIconSm = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));

    const ATOM result = RegisterClassExW(&wc);
    if (result == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
      return false;
    }

    registered = true;
    return true;
  }

  HWND createAboutWindow(HWND parent, HINSTANCE instance, bool startupSplash)
  {
    if (!registerAboutDialogClass(instance))
    {
      return nullptr;
    }

    const int width = 640;
    const int height = 280;
    RECT parentRect {};
    GetWindowRect(parent != nullptr ? parent : GetDesktopWindow(), &parentRect);
    const int x = parentRect.left + ((parentRect.right - parentRect.left) - width) / 2;
    const int y = parentRect.top + ((parentRect.bottom - parentRect.top) - height) / 2;

    return CreateWindowExW(
      WS_EX_DLGMODALFRAME | (startupSplash ? WS_EX_TOOLWINDOW : 0),
      L"WindowsAppAboutDialog",
      startupSplash ? MainWindow::kAboutAppName : L"About",
      startupSplash ? WS_POPUP | WS_CAPTION : WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
      x,
      y,
      width,
      height,
      parent,
      nullptr,
      instance,
      nullptr);
  }

  void showAboutDialog(HWND parent, HINSTANCE instance)
  {
    HWND dialog = createAboutWindow(parent, instance, false);
    if (dialog == nullptr)
    {
      MessageBoxW(parent, L"Unable to open the About window.", L"About", MB_OK | MB_ICONERROR);
      return;
    }

    EnableWindow(parent, FALSE);
    ShowWindow(dialog, SW_SHOW);
    UpdateWindow(dialog);

    MSG msg {};
    while (IsWindow(dialog) && GetMessageW(&msg, nullptr, 0, 0))
    {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }

    if (IsWindow(parent))
    {
      EnableWindow(parent, TRUE);
      SetActiveWindow(parent);
    }
  }

  bool saveTextFile(const std::wstring& filePath,
                    const std::wstring& content,
                    std::wstring& errorMessage)
  {
    std::wofstream file(filePath);
    if (!file.is_open())
    {
      errorMessage = L"Failed to open file for writing: " + filePath;
      return false;
    }

    file << content;
    if (!file.good())
    {
      errorMessage = L"Failed while writing file: " + filePath;
      return false;
    }

    errorMessage.clear();
    return true;
  }

  bool readTextFile(const std::wstring& filePath,
                    std::wstring& content,
                    std::wstring& errorMessage)
  {
    std::wifstream file(filePath);
    if (!file.is_open())
    {
      errorMessage = L"Failed to open file for reading: " + filePath;
      return false;
    }

    std::wstring line;
    std::wostringstream buffer;
    while (std::getline(file, line))
    {
      buffer << line << L"\n";
    }

    if (!file.good() && !file.eof())
    {
      errorMessage = L"Failed while reading file: " + filePath;
      return false;
    }

    content = buffer.str();
    errorMessage.clear();
    return true;
  }

  std::wstring directoryFromFilePath(const std::wstring& filePath)
  {
    if (filePath.empty())
    {
      wchar_t currentDir[MAX_PATH] = {};
      GetCurrentDirectoryW(MAX_PATH, currentDir);
      return currentDir;
    }

    std::error_code ec;
    if (std::filesystem::is_directory(filePath, ec))
    {
      return filePath;
    }

    const std::filesystem::path path(filePath);
    if (path.has_parent_path())
    {
      return path.parent_path().wstring();
    }

    wchar_t currentDir[MAX_PATH] = {};
    GetCurrentDirectoryW(MAX_PATH, currentDir);
    return currentDir;
  }

  std::wstring getFileDialogPath(HWND hwnd,
                                bool isSaveDialog,
                                const std::wstring& configuredSaveFilePath,
                                const wchar_t* defaultExtension = L"dat",
                                const wchar_t* filterString = nullptr)
  {
    wchar_t szFile[MAX_PATH] = {};
    wchar_t szDir[MAX_PATH] = {};

    std::error_code isDirEc;
    const bool configuredPathIsDirectory = !configuredSaveFilePath.empty()
      && std::filesystem::is_directory(configuredSaveFilePath, isDirEc);

    if (!configuredSaveFilePath.empty() && !configuredPathIsDirectory)
    {
      wcsncpy_s(szFile,
                sizeof(szFile) / sizeof(szFile[0]),
                configuredSaveFilePath.c_str(),
                _TRUNCATE);
    }

    const std::wstring initialDir = directoryFromFilePath(configuredSaveFilePath);
    wcsncpy_s(szDir,
              sizeof(szDir) / sizeof(szDir[0]),
              initialDir.c_str(),
              _TRUNCATE);

    OPENFILENAMEW ofn {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile) / sizeof(szFile[0]);
    ofn.lpstrInitialDir = szDir;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;

    const wchar_t defaultFilterString[] = L"Data Files (*.dat)\0*.dat\0All Files (*)\0*.*\0";
    ofn.lpstrFilter = (filterString != nullptr) ? filterString : defaultFilterString;
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = defaultExtension;

    std::wstring result;
    if (isSaveDialog)
    {
      ofn.Flags |= OFN_OVERWRITEPROMPT;
      if (GetSaveFileNameW(&ofn))
      {
        result = szFile;
      }
    }
    else
    {
      ofn.Flags |= OFN_FILEMUSTEXIST;
      if (GetOpenFileNameW(&ofn))
      {
        result = szFile;
      }
    }

    return result;
  }
}

struct StartupSplashScreen::State
{
  HWND hwnd { nullptr };
  std::thread thread;

  ~State()
  {
    close();
  }

  void close()
  {
    if (!thread.joinable())
    {
      return;
    }
    if (hwnd != nullptr && IsWindow(hwnd))
    {
      if (!PostMessageW(hwnd, WM_APP_CLOSE_STARTUP_SPLASH, 0, 0))
      {
        OutputDebugStringW(L"Unable to queue startup splash closure; closing synchronously.\n");
        SendMessageW(hwnd, WM_APP_CLOSE_STARTUP_SPLASH, 0, 0);
      }
    }
    thread.join();
    hwnd = nullptr;
  }
};

StartupSplashScreen::StartupSplashScreen(HINSTANCE instance)
  : state_(std::make_unique<State>())
{
  std::promise<HWND> ready;
  auto firstPaint = ready.get_future();
  state_->thread = std::thread([instance, ready = std::move(ready)]() mutable
  {
    HWND hwnd = nullptr;
    try
    {
      hwnd = createAboutWindow(nullptr, instance, true);
      if (hwnd == nullptr)
      {
        MessageBoxW(nullptr, L"Unable to display the startup splash screen. Startup will continue.",
                    L"Startup", MB_OK | MB_ICONWARNING);
        ready.set_value(nullptr);
        return;
      }
      ShowWindow(hwnd, SW_SHOWNORMAL);
      RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);

      // Finish the first desktop frame before allowing application initialization to start.
      const HRESULT frameResult = DwmFlush();
      if (FAILED(frameResult) && frameResult != DWM_E_COMPOSITIONDISABLED)
      {
        OutputDebugStringW(L"Startup splash: desktop frame synchronization failed.\n");
      }
      ready.set_value(hwnd);
    }
    catch (...)
    {
      if (hwnd != nullptr)
      {
        DestroyWindow(hwnd);
      }
      ready.set_exception(std::current_exception());
      return;
    }

    MSG msg {};
    BOOL messageResult;
    while ((messageResult = GetMessageW(&msg, nullptr, 0, 0)) > 0)
    {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    if (messageResult == -1)
    {
      MessageBoxW(hwnd, L"The startup splash screen could not process Windows messages.",
                  L"Startup", MB_OK | MB_ICONERROR);
    }
    if (IsWindow(hwnd))
    {
      DestroyWindow(hwnd);
    }
  });
  state_->hwnd = firstPaint.get();
}

StartupSplashScreen::~StartupSplashScreen() = default;

void StartupSplashScreen::close()
{
  state_->close();
}

bool MainWindow::create(HINSTANCE instance, AppData& appData, StartupSplashScreen& startupSplash)
{
  instance_ = instance;
  startupSplash_ = &startupSplash;
  appData_  = &appData;
  tabView_  = std::make_unique<WinTabView>();

  // Load (or create) a config file next to the executable.
  appConfig_.load();
  appData_->setFlyingShipsCsv(appConfig_.getFlyingShipsCsv());
  appData_->setMagicSkillTriggersCsv(appConfig_.getMagicSkillTriggersCsv());
  appData_->setOnlyLeaderCanTeach(appConfig_.getOnlyLeaderCanTeach());
  appData_->setLeaderMages(appConfig_.getLeaderMages());
  appData_->setTaxPerMan(appConfig_.getTaxPerMan());
  appData_->setAppConfig(appConfig_);
  uiScaleManager_.setProfileOverride(StringUtils::parseUiSizeProfileMode<UiSizeProfile::Profile>(appConfig_.getUiSizeMode()));
  const UiSizeProfile::DisplayInfo startupDisplay = UiSizeProfile::queryDisplayInfoForWindow(GetDesktopWindow());
  const UiSizeProfile::Profile startupProfile = UiProfilePolicy::resolveProfile(
    StringUtils::parseUiSizeProfileMode<UiSizeProfile::Profile>(appConfig_.getUiSizeMode()),
    startupDisplay);
  const UiSizeProfile::Metrics startupMetrics = UiSizeProfile::getMetrics(startupProfile);
  const StartupWindowPlacement startupPlacement = resolveStartupWindowPlacement(appConfig_, startupMetrics);
  Commands::setFullMonthOrderKeywordsCsv(appConfig_.getFullMonthOrdersCsv());

  INITCOMMONCONTROLSEX icc {};
  icc.dwSize = sizeof(icc);
  icc.dwICC  = ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_TAB_CLASSES;
  InitCommonControlsEx(&icc);

  WNDCLASSEXW wc {};
  wc.cbSize        = sizeof(wc);
  wc.style         = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc   = wndProc;
  wc.hInstance     = instance;
  wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpszClassName = kClassName;
  HICON appIcon = LoadIconW(instance_, MAKEINTRESOURCEW(IDI_APP_ICON));
  if (appIcon == nullptr)
  {
    appIcon = LoadIconW(nullptr, IDI_APPLICATION);
  }
  wc.hIcon         = appIcon;
  wc.hIconSm       = appIcon;

  if (!RegisterClassExW(&wc))
  {
    closeStartupSplash();
    return false;
  }

  hwnd_ = CreateWindowExW(
    0,
    kClassName,
    L"Atlantis Majordomo",
    WS_OVERLAPPEDWINDOW,
    startupPlacement.x,
    startupPlacement.y,
    startupPlacement.width,
    startupPlacement.height,
    nullptr, nullptr, instance, this
  );

  if (!hwnd_)
  {
    closeStartupSplash();
    return false;
  }
  return true;
}

int MainWindow::run(int showCmd)
{
  startupShowCmd_ = showCmd;

  MSG msg {};
  while (GetMessageW(&msg, nullptr, 0, 0) > 0)
  {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  return static_cast<int>(msg.wParam);
}

WinTabView& MainWindow::getTabView()
{
  return *tabView_;
}

LRESULT CALLBACK MainWindow::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
  if (msg == WM_NCCREATE)
  {
    auto* cs   = reinterpret_cast<CREATESTRUCTW*>(lp);
    auto* self = static_cast<MainWindow*>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    self->hwnd_ = hwnd;
  }

  auto* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (self)
  {
    return self->handleMessage(msg, wp, lp);
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT MainWindow::handleMessage(UINT msg, WPARAM wp, LPARAM lp)
{
  switch (msg)
  {
    case WM_CREATE:
    {
      createMenu();
      tabView_->create(hwnd_, GUI::ControlIds::kMainTabView);
      initializeTabs();
      refreshUiScaleFromWindow(true);

      // Keep the splash visible while the message loop initializes the hidden main window.
      PostMessageW(hwnd_, WM_APP_INIT, 0, 0);

      return 0;
    }

    case WM_APP_INIT:
    {
      reportsTabContent_ = std::make_unique<ReportsTabContent>();
      itemsTabContent_ = std::make_unique<ItemsTabContent>();
      skillsTabContent_ = std::make_unique<SkillsTabContent>();
      eventsTabContent_ = std::make_unique<EventsTabContent>();
      mapTabContent_ = std::make_unique<MapTabContent>();
      factionsTabContent_ = std::make_unique<FactionsTabContent>();
      battlesTabContent_ = std::make_unique<BattlesTabContent>();
      localEngineTabContent_ = std::make_unique<LocalEngineTabContent>();
      tradeTaxTabContent_ = std::make_unique<TradeTaxTabContent>();

      if (!reportsTabContent_->create(hwnd_, instance_, *appData_, appConfig_)
        || !mapTabContent_->create(hwnd_, instance_, *appData_, appConfig_)
          || !itemsTabContent_->create(hwnd_, instance_, *appData_)
          || !skillsTabContent_->create(hwnd_, instance_, *appData_)
        || !eventsTabContent_->create(hwnd_, instance_, *appData_)
        || !factionsTabContent_->create(hwnd_, instance_, *appData_)
        || !battlesTabContent_->create(hwnd_, instance_, *appData_)
        || !tradeTaxTabContent_->create(
          tradeTaxTabIndex_ >= 0 ? tabView_->getPanel(tradeTaxTabIndex_) : nullptr,
          instance_,
          *appData_, appConfig_)
        || !localEngineTabContent_->create(
          hwnd_,
          instance_,
          localEngineTabIndex_ >= 0 ? tabView_->getPanel(localEngineTabIndex_) : nullptr,
          *appData_,
          appConfig_,
          LocalEngineTabContent::Callbacks{
            [this]() { refreshAllTabContents(); },
            [this]()
            {
              HWND tabControl = tabView_ ? tabView_->getTabControl() : nullptr;
              if (tabControl && mapTabIndex_ >= 0)
              {
                TabCtrl_SetCurSel(tabControl, mapTabIndex_);
                tabView_->onSelectionChange();
                updateReportsTabVisibility();
              }
            }
          }))
      {
        closeStartupSplash();
        MessageBoxW(hwnd_,
                    L"Failed to create one or more tab panels. The application will close.",
                    L"Initialization Error",
                    MB_ICONERROR | MB_OK);
        PostMessageW(hwnd_, WM_CLOSE, 0, 0);
        return 0;
      }

      eventsTabContent_->setUnitNavigationCallback(
        [this](const UnitSearchUtils::UnitSelectionTarget& target)
        {
          focusMapUnit(target);
        });

      // Wire the map → battles navigation callback.
      mapTabContent_->setNavigationCallback(
        [this](const MapTabContent::NavigationRequest& request)
        {
          switch (request.target)
          {
            case MapTabContent::NavigationTarget::Battles:
            {
              HWND tabCtrl = tabView_->getTabControl();
              if (tabCtrl && battlesTabIndex_ >= 0)
              {
                TabCtrl_SetCurSel(tabCtrl, battlesTabIndex_);
                tabView_->onSelectionChange();
                updateReportsTabVisibility();
              }
              if (battlesTabContent_)
              {
                const auto& p = std::get<MapTabContent::BattleNavigationPayload>(request.payload);
                battlesTabContent_->focusBattleByRegion(p.x, p.y, p.z, p.month, p.year);
              }
              break;
            }
            case MapTabContent::NavigationTarget::Skills:
            {
              HWND tabCtrl = tabView_->getTabControl();
              if (tabCtrl && skillsTabIndex_ >= 0)
              {
                TabCtrl_SetCurSel(tabCtrl, skillsTabIndex_);
                tabView_->onSelectionChange();
                updateReportsTabVisibility();
              }
              if (skillsTabContent_)
              {
                const auto& p = std::get<MapTabContent::SkillNavigationPayload>(request.payload);
                skillsTabContent_->focusSkillByToken(p.skillToken);
              }
              break;
            }
            case MapTabContent::NavigationTarget::Items:
            {
              HWND tabCtrl = tabView_->getTabControl();
              if (tabCtrl && itemsTabIndex_ >= 0)
              {
                TabCtrl_SetCurSel(tabCtrl, itemsTabIndex_);
                tabView_->onSelectionChange();
                updateReportsTabVisibility();
              }
              if (itemsTabContent_)
              {
                const auto& p = std::get<MapTabContent::ItemNavigationPayload>(request.payload);
                itemsTabContent_->focusItemByToken(p.itemToken);
              }
              break;
            }
          }
        });

      battlesTabContent_->setMapNavigationCallback(
        [this](int x, int y, int z)
        {
          HWND tabCtrl = tabView_->getTabControl();
          if (tabCtrl && mapTabIndex_ >= 0)
          {
            TabCtrl_SetCurSel(tabCtrl, mapTabIndex_);
            tabView_->onSelectionChange();
            updateReportsTabVisibility();
          }
          if (mapTabContent_)
          {
            mapTabContent_->focusRegion(x, y, z);
          }
        }
      );

      tradeTaxTabContent_->setMapNavigationCallback(
        [this](int x, int y, int z)
        {
          HWND tabCtrl = tabView_->getTabControl();
          if (tabCtrl && mapTabIndex_ >= 0)
          {
            TabCtrl_SetCurSel(tabCtrl, mapTabIndex_);
            tabView_->onSelectionChange();
            updateReportsTabVisibility();
          }
          if (mapTabContent_)
          {
            mapTabContent_->focusRegion(x, y, z);
          }
        }
      );
      tradeTaxTabContent_->setUnitNavigationCallback(
        [this](const UnitSearchUtils::UnitSelectionTarget& target)
        {
          focusMapUnit(target);
        });

      mapTabContent_->setOrdersChangedCallback(
        [this]()
        {
          if (eventsTabContent_)
          {
            eventsTabContent_->refresh();
          }
          if (tradeTaxTabContent_)
          {
            tradeTaxTabContent_->refresh();
          }
        });

      // Force a layout pass so all newly created child panels are sized correctly.
      refreshUiScaleFromWindow(true);
      SendMessageW(hwnd_, WM_SIZE, SIZE_RESTORED, 0);

      // Ensure non-selected tab controls are hidden before startup autoload
      // begins, preventing transient control bleed-through.
      updateReportsTabVisibility();

      PostMessageW(hwnd_, WM_APP_AUTOLOAD, 0, 0);

      return 0;
    }

    case WM_DPICHANGED:
    {
      const RECT* suggestedRect = reinterpret_cast<const RECT*>(lp);
      if (suggestedRect != nullptr)
      {
        SetWindowPos(hwnd_,
                    nullptr,
                    suggestedRect->left,
                    suggestedRect->top,
                    suggestedRect->right - suggestedRect->left,
                    suggestedRect->bottom - suggestedRect->top,
                    SWP_NOZORDER | SWP_NOACTIVATE);
      }

      refreshUiScaleFromWindow(true);
      SendMessageW(hwnd_, WM_SIZE, SIZE_RESTORED, 0);
      return 0;
    }

    case WM_DISPLAYCHANGE:
    {
      if (refreshUiScaleFromWindow(false))
      {
        SendMessageW(hwnd_, WM_SIZE, SIZE_RESTORED, 0);
      }
      return 0;
    }

    case SettingsDialog::kUiSizingChangedMessage:
    {
      uiScaleManager_.setProfileOverride(StringUtils::parseUiSizeProfileMode<UiSizeProfile::Profile>(appConfig_.getUiSizeMode()));
      refreshUiScaleFromWindow(true);
      SendMessageW(hwnd_, WM_SIZE, SIZE_RESTORED, 0);
      return 0;
    }

    case LocalEngineTabContent::kProcessOutputMessage:
    {
      std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(lp));
      if (text && localEngineTabContent_)
      {
        localEngineTabContent_->appendProcessOutput(*text);
      }
      return 0;
    }

    case LocalEngineTabContent::kProcessExitedMessage:
    {
      if (localEngineTabContent_)
      {
        localEngineTabContent_->handleProcessExited();
      }
      return 0;
    }

    case WM_APP_AUTOLOAD:
    {
      StartupAutoLoadUtils::AutoLoadResult autoLoadResult =
        StartupAutoLoadUtils::runAutoLoad(*appData_, appConfig_);

      refreshAllTabContents();
      ShowWindow(hwnd_, startupShowCmd_);
      UpdateWindow(hwnd_);
      closeStartupSplash();

      if (!autoLoadResult.dataFileError.empty())
      {
        MessageBoxW(hwnd_, autoLoadResult.dataFileError.c_str(), L"Startup Load Error", MB_OK | MB_ICONWARNING);
      }

      const std::wstring reportFolderError =
        StartupAutoLoadUtils::buildReportFolderErrorMessage(autoLoadResult.reportLoadErrors, 10);
      if (!reportFolderError.empty())
      {
        MessageBoxW(hwnd_, reportFolderError.c_str(), L"Startup Load Error", MB_OK | MB_ICONWARNING);
      }

      return 0;
    }

    case WM_SIZE:
    {
      refreshUiScaleFromWindow(false);

      if (wp != SIZE_MINIMIZED)
      {
        persistWindowSizeToConfig();
      }

      RECT rc {};
      GetClientRect(hwnd_, &rc);

      const int kMargin = WinSizingUtils::scalePx(uiScaleManager_.currentMetrics().margin,
                      uiScaleManager_.currentMetrics());
      rc.left   += kMargin;
      rc.top    += kMargin;
      rc.right  -= kMargin;
      rc.bottom -= kMargin;
      tabView_->resize(rc);

      RECT displayRc {};
      if (tryGetCurrentTabDisplayRect(displayRc))
      {
        resizeSelectedTabContent(displayRc);
      }
      return 0;
    }

    case WM_GETMINMAXINFO:
    {
      auto* minMaxInfo = reinterpret_cast<MINMAXINFO*>(lp);
      if (minMaxInfo)
      {
        const SIZE minTrackSize = resolveMinimumMainWindowTrackSize(uiScaleManager_.currentMetrics());
        minMaxInfo->ptMinTrackSize.x = minTrackSize.cx;
        minMaxInfo->ptMinTrackSize.y = minTrackSize.cy;
      }
      return 0;
    }

    case WM_NOTIFY:
    {
      const auto* hdr = reinterpret_cast<NMHDR*>(lp);
      if (hdr->code == TCN_SELCHANGE && hdr->idFrom == static_cast<UINT>(GUI::ControlIds::kMainTabView))
      {
        tabView_->onSelectionChange();
        updateReportsTabVisibility();
      }

      if (hdr->code == NM_RCLICK && hdr->idFrom == static_cast<UINT>(GUI::ControlIds::kMainTabView))
      {
        HWND tabCtrl = tabView_->getTabControl();
        if (tabCtrl)
        {
          POINT cursorPos {};
          GetCursorPos(&cursorPos);

          POINT clientPos = cursorPos;
          ScreenToClient(tabCtrl, &clientPos);

          TCHITTESTINFO hitInfo {};
          hitInfo.pt = clientPos;
          const int tabIndex = TabCtrl_HitTest(tabCtrl, &hitInfo);
          if (tabIndex == reportsTabIndex_ && (hitInfo.flags & TCHT_ONITEM))
          {
            showLoadedReportsTabContextMenu(cursorPos);
            return 0;
          }
          if (tabIndex == mapTabIndex_ && (hitInfo.flags & TCHT_ONITEM) && mapTabContent_)
          {
            mapTabContent_->showZSelectionContextMenu(hwnd_, cursorPos);
            return 0;
          }
        }
      }

      if (reportsTabContent_ && reportsTabContent_->handleNotify(hdr))
      {
        return 0;
      }

      if (eventsTabContent_ && eventsTabContent_->handleNotify(hdr))
      {
        return eventsTabContent_->getNotifyResult();
      }

      if (itemsTabContent_ && itemsTabContent_->handleNotify(hdr))
      {
        return itemsTabContent_->getNotifyResult();
      }

      if (skillsTabContent_ && skillsTabContent_->handleNotify(hdr))
      {
        return skillsTabContent_->getNotifyResult();
      }

      if (mapTabContent_ && mapTabContent_->handleNotify(hdr))
      {
        return mapTabContent_->getNotifyResult();
      }

      if (factionsTabContent_ && factionsTabContent_->handleNotify(hdr))
      {
        return factionsTabContent_->getNotifyResult();
      }

      if (battlesTabContent_ && battlesTabContent_->handleNotify(hdr))
      {
        return 0;
      }

      if (tradeTaxTabContent_ && tradeTaxTabContent_->handleNotify(hdr))
      {
        return tradeTaxTabContent_->getNotifyResult();
      }

      return 0;
    }

    case WM_VSCROLL:
    {
      if (itemsTabContent_ && itemsTabContent_->handleVScroll(wp, lp))
      {
        return 0;
      }

      if (skillsTabContent_ && skillsTabContent_->handleVScroll(wp, lp))
      {
        return 0;
      }

      if (factionsTabContent_ && factionsTabContent_->handleVScroll(wp, lp))
      {
        return 0;
      }

      break;
    }

    case WM_DRAWITEM:
    {
      const auto* drawItem = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
      if (mapTabContent_ && mapTabContent_->handleDrawItem(drawItem))
      {
        return TRUE;
      }
      if (tradeTaxTabContent_ && tradeTaxTabContent_->handleDrawItem(drawItem))
      {
        return TRUE;
      }
      break;
    }

    case WM_COMMAND:
    {
      const int id   = LOWORD(wp);
      const int code = static_cast<int>(HIWORD(wp));

      if (reportsTabContent_ && reportsTabContent_->handleCommand(id, code))
      {
        return 0;
      }

      if (eventsTabContent_ && eventsTabContent_->handleCommand(id, code))
      {
        return 0;
      }

      if (itemsTabContent_ && itemsTabContent_->handleCommand(id, code))
      {
        return 0;
      }

      if (skillsTabContent_ && skillsTabContent_->handleCommand(id, code))
      {
        return 0;
      }

      if (mapTabContent_ && mapTabContent_->handleCommand(id, code))
      {
        return 0;
      }

      if (factionsTabContent_ && factionsTabContent_->handleCommand(id, code))
      {
        return 0;
      }

      if (battlesTabContent_ && battlesTabContent_->handleCommand(id, code))
      {
        return 0;
      }

      if (tradeTaxTabContent_ && tradeTaxTabContent_->handleCommand(id, code))
      {
        return 0;
      }

      if (localEngineTabContent_ && localEngineTabContent_->handleCommand(id, code))
      {
        return 0;
      }

      switch (id)
      {
        case IDM_FILE_NEW:
          if (mapTabContent_)
          {
            mapTabContent_->commitPendingEdits();
          }
          appData_->clear();
          refreshAllTabContents();
          MessageBoxW(hwnd_, L"New report created (not yet implemented).", L"File", MB_ICONINFORMATION | MB_OK);
          return 0;

        case IDM_FILE_OPEN:
        {
          if (mapTabContent_)
          {
            mapTabContent_->commitPendingEdits();
          }
          std::wstring filePath = getFileDialogPath(hwnd_, false, appConfig_.getSaveFilePath());
          if (!filePath.empty())
          {
            appConfig_.setSaveFilePath(filePath);
            appConfig_.save();

            if (DataSerializer::loadFromFile(*appData_, filePath))
            {
              refreshAllTabContents();
              MessageBoxW(hwnd_, L"Dataset loaded successfully.", L"Success", MB_ICONINFORMATION | MB_OK);
            }
            else
            {
              std::wstring errorMsg = L"Failed to load dataset.\n" + DataSerializer::getLastError();
              MessageBoxW(hwnd_, errorMsg.c_str(), L"Error", MB_ICONERROR | MB_OK);
            }
          }
          return 0;
        }

        case IDM_FILE_SAVE:
        {
          if (mapTabContent_)
          {
            mapTabContent_->commitPendingEdits();
          }
          std::wstring filePath = getFileDialogPath(hwnd_, true, appConfig_.getSaveFilePath());
          if (!filePath.empty())
          {
            appConfig_.setSaveFilePath(filePath);
            appConfig_.save();

            if (DataSerializer::saveToFile(*appData_, filePath))
            {
              MessageBoxW(hwnd_, L"Dataset saved successfully.", L"Success", MB_ICONINFORMATION | MB_OK);
            }
            else
            {
              std::wstring errorMsg = L"Failed to save dataset.\n" + DataSerializer::getLastError();
              MessageBoxW(hwnd_, errorMsg.c_str(), L"Error", MB_ICONERROR | MB_OK);
            }
          }
          return 0;
        }

        case IDM_FILE_LOAD_REPORT:
          if (mapTabContent_)
          {
            mapTabContent_->commitPendingEdits();
          }
          if (reportsTabContent_)
          {
            reportsTabContent_->loadReport();
          }
          refreshAllTabContents();
          return 0;

        case IDM_FILE_IMPORT_DATA:
          if (mapTabContent_)
          {
            mapTabContent_->commitPendingEdits();
          }
          if (reportsTabContent_)
          {
            reportsTabContent_->loadReport(false, false, true);
          }
          refreshAllTabContents();
          return 0;

        case IDM_FILE_EXPORT_ORDERS:
        {
          if (mapTabContent_)
          {
            mapTabContent_->commitPendingEdits();
          }

          MainFactionExportUtils::ExportContext exportContext;
          std::wstring contextError;
          if (!MainFactionExportUtils::tryBuildContext(*appData_, exportContext, contextError))
          {
            MessageBoxW(hwnd_, contextError.c_str(), L"Export Orders", MB_ICONWARNING | MB_OK);
            return 0;
          }

          if (localEngineTabContent_)
          {
            localEngineTabContent_->setMainFactionNumber(exportContext.factionNumber);
          }

          std::wstring initialFolder = appConfig_.getExportOrdersFolder();
          if (initialFolder.empty())
          {
            initialFolder = directoryFromFilePath(appConfig_.getSaveFilePath());
          }

          std::filesystem::path initialFilePath(initialFolder);
          initialFilePath /= MainFactionExportUtils::buildSuggestedOrdersFilename(exportContext);

          static constexpr wchar_t kOrdersFilter[] = L"Order Files (*.ord)\0*.ord\0All Files (*)\0*.*\0";
          std::wstring outputFilePath = getFileDialogPath(hwnd_,
                                                          true,
                                                          initialFilePath.wstring(),
                                                          L"ord",
                                                          kOrdersFilter);
          if (outputFilePath.empty())
          {
            return 0;
          }

          appConfig_.setExportOrdersFolder(directoryFromFilePath(outputFilePath));
          appConfig_.save();

          const std::wstring content = buildOrdersExportContent(*appData_,
                                                                exportContext.factionNumber,
                                                                exportContext.password,
                                                                exportContext.currentMonth,
                                                                exportContext.currentYear);

          std::wstring saveError;
          if (!saveTextFile(outputFilePath, content, saveError))
          {
            MessageBoxW(hwnd_, saveError.c_str(), L"Export Orders", MB_ICONERROR | MB_OK);
            return 0;
          }

          std::wstring localEngineOrdersPath;
          if (localEngineTabContent_ && localEngineTabContent_->isLocalEnabled())
          {
            std::wstring copyError;
            if (!localEngineTabContent_->copyOrdersToLocalEngineFolder(
              outputFilePath,
              exportContext.factionNumber,
              localEngineOrdersPath,
              copyError))
            {
              MessageBoxW(hwnd_, copyError.c_str(), L"Export Orders", MB_ICONERROR | MB_OK);
              return 0;
            }
          }

          if (localEngineTabContent_)
          {
            const std::wstring& displayedPath = localEngineOrdersPath.empty()
              ? outputFilePath
              : localEngineOrdersPath;
            localEngineTabContent_->setOrdersPath(displayedPath);
          }

          MessageBoxW(hwnd_, L"Orders exported successfully.", L"Export Orders", MB_ICONINFORMATION | MB_OK);
          return 0;
        }

        case IDM_FILE_IMPORT_ORDERS:
        {
          if (mapTabContent_)
          {
            mapTabContent_->commitPendingEdits();
          }

          std::wstring initialFolder = appConfig_.getExportOrdersFolder();
          if (initialFolder.empty())
          {
            initialFolder = directoryFromFilePath(appConfig_.getSaveFilePath());
          }

          static constexpr wchar_t kOrdersFilter[] = L"Order Files (*.ord)\0*.ord\0All Files (*)\0*.*\0";
          std::wstring inputFilePath = getFileDialogPath(hwnd_,
                                                         false,
                                                         initialFolder,
                                                         L"ord",
                                                         kOrdersFilter);
          if (inputFilePath.empty())
          {
            return 0;
          }

          appConfig_.setExportOrdersFolder(directoryFromFilePath(inputFilePath));
          appConfig_.save();

          std::wstring fileContent;
          std::wstring readError;
          if (!readTextFile(inputFilePath, fileContent, readError))
          {
            MessageBoxW(hwnd_, readError.c_str(), L"Import Orders", MB_ICONERROR | MB_OK);
            return 0;
          }

          std::wstring importError;
          int unitsUpdated = importOrdersFromContent(*appData_, fileContent, importError);
          if (unitsUpdated < 0)
          {
            MessageBoxW(hwnd_, importError.c_str(), L"Import Orders", MB_ICONERROR | MB_OK);
            return 0;
          }

          // Recalculate warnings now that new orders are in place.
          OrderWarningService::runForMainFaction(*appData_);

          refreshAllTabContents();
          std::wstring successMessage = L"Orders imported successfully for " + std::to_wstring(unitsUpdated) + L" unit(s).";
          MessageBoxW(hwnd_, successMessage.c_str(), L"Import Orders", MB_ICONINFORMATION | MB_OK);
          return 0;
        }

        case IDM_FILE_EXIT:
          PostMessageW(hwnd_, WM_CLOSE, 0, 0);
          return 0;

        case IDM_SETTINGS_OPTIONS:
        {
          SettingsDialog settingsDialog;
          settingsDialog.showDialog(hwnd_, *appData_, appConfig_);
          refreshAllTabContents();
          uiScaleManager_.setProfileOverride(StringUtils::parseUiSizeProfileMode<UiSizeProfile::Profile>(appConfig_.getUiSizeMode()));
          refreshUiScaleFromWindow(true);
          SendMessageW(hwnd_, WM_SIZE, SIZE_RESTORED, 0);
          return 0;
        }

        case IDM_HELP_DESCRIPTION:
        {
          showMapDescriptionDialog(hwnd_);
          return 0;
        }

        case IDM_HELP_ABOUT:
        {
          showAboutDialog(hwnd_, instance_);
          return 0;
        }
      }

      return 0;
    }

    case WM_LBUTTONDOWN:
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
    case WM_CANCELMODE:
    {
      HWND tabCtrl = tabView_ ? tabView_->getTabControl() : nullptr;
      const int selectedTab = tabCtrl ? TabCtrl_GetCurSel(tabCtrl) : -1;

      if (selectedTab == reportsTabIndex_ && reportsTabContent_ && reportsTabContent_->handleMouseMessage(msg, wp, lp))
      {
        return 0;
      }

      if (selectedTab == mapTabIndex_ && mapTabContent_ && mapTabContent_->handleMouseMessage(msg, wp, lp))
      {
        return 0;
      }

      break;
    }

    case WM_SETCURSOR:
    {
      if (LOWORD(lp) == HTCLIENT)
      {
        HWND tabCtrl = tabView_ ? tabView_->getTabControl() : nullptr;
        const int selectedTab = tabCtrl ? TabCtrl_GetCurSel(tabCtrl) : -1;

        POINT cursorPos {};
        GetCursorPos(&cursorPos);
        ScreenToClient(hwnd_, &cursorPos);
        const LPARAM pointParam = MAKELPARAM(cursorPos.x, cursorPos.y);

        if (selectedTab == reportsTabIndex_ && reportsTabContent_ && reportsTabContent_->handleMouseMessage(WM_MOUSEMOVE, 0, pointParam))
        {
          return TRUE;
        }

        if (selectedTab == mapTabIndex_ && mapTabContent_ && mapTabContent_->handleMouseMessage(WM_MOUSEMOVE, 0, pointParam))
        {
          return TRUE;
        }
      }

      break;
    }

    case WM_DESTROY:
      closeStartupSplash();
      if (localEngineTabContent_)
      {
        localEngineTabContent_->stopProcess();
      }
      PostQuitMessage(0);
      return 0;
  }

  return DefWindowProcW(hwnd_, msg, wp, lp);
}

void MainWindow::initializeTabs()
{
  auto orderedTabs = kTabDefinitions;
  std::stable_sort(orderedTabs.begin(),
                  orderedTabs.end(),
                  [](const TabDefinition& lhs, const TabDefinition& rhs)
                  {
                    return lhs.order < rhs.order;
                  });

  reportsTabIndex_ = -1;
  mapTabIndex_ = -1;
  eventsTabIndex_ = -1;
  itemsTabIndex_ = -1;
  skillsTabIndex_ = -1;
  factionsTabIndex_ = -1;
  battlesTabIndex_ = -1;
  tradeTaxTabIndex_ = -1;
  localEngineTabIndex_ = -1;

  for (int index = 0; index < static_cast<int>(orderedTabs.size()); ++index)
  {
    const auto& tab = orderedTabs[static_cast<std::size_t>(index)];
    tabView_->addTab(tab.label);

    switch (tab.id)
    {
      case InternalTabId::Reports:
        reportsTabIndex_ = index;
        break;
      case InternalTabId::Map:
        mapTabIndex_ = index;
        break;
      case InternalTabId::Events:
        eventsTabIndex_ = index;
        break;
      case InternalTabId::Items:
        itemsTabIndex_ = index;
        break;
      case InternalTabId::Skills:
        skillsTabIndex_ = index;
        break;
      case InternalTabId::Factions:
        factionsTabIndex_ = index;
        break;
      case InternalTabId::Battles:
        battlesTabIndex_ = index;
        break;
      case InternalTabId::TradeTax:
        tradeTaxTabIndex_ = index;
        break;
      case InternalTabId::LocalEngine:
        localEngineTabIndex_ = index;
        break;
    }
  }
}

void MainWindow::createMenu()
{
  HMENU hMenuBar = CreateMenu();
  HMENU hFileMenu = CreateMenu();

  AppendMenuW(hFileMenu, MFT_STRING, IDM_FILE_NEW,         L"&New");
  AppendMenuW(hFileMenu, MFT_STRING, IDM_FILE_OPEN,        L"&Open...");
  AppendMenuW(hFileMenu, MFT_STRING, IDM_FILE_SAVE,        L"&Save");
  AppendMenuW(hFileMenu, MFT_SEPARATOR, 0,                 nullptr);
  AppendMenuW(hFileMenu, MFT_STRING, IDM_FILE_LOAD_REPORT, L"&Load Report");
  AppendMenuW(hFileMenu, MFT_STRING, IDM_FILE_IMPORT_DATA, L"&Import Data...");
  AppendMenuW(hFileMenu, MFT_STRING, IDM_FILE_EXPORT_ORDERS, L"E&xport Orders...");
  AppendMenuW(hFileMenu, MFT_STRING, IDM_FILE_IMPORT_ORDERS, L"&Import Orders...");
  AppendMenuW(hFileMenu, MFT_SEPARATOR, 0,                 nullptr);
  AppendMenuW(hFileMenu, MFT_STRING, IDM_FILE_EXIT,        L"E&xit");

  AppendMenuW(hMenuBar, MFT_STRING | MF_POPUP, reinterpret_cast<UINT_PTR>(hFileMenu), L"&File");

  HMENU hSettingsMenu = CreateMenu();
  AppendMenuW(hSettingsMenu, MFT_STRING, IDM_SETTINGS_OPTIONS, L"&Options");

  AppendMenuW(hMenuBar, MFT_STRING | MF_POPUP, reinterpret_cast<UINT_PTR>(hSettingsMenu), L"&Settings");

  HMENU hHelpMenu = CreateMenu();
  AppendMenuW(hHelpMenu, MFT_STRING, IDM_HELP_DESCRIPTION, L"&Description");
  AppendMenuW(hHelpMenu, MFT_STRING, IDM_HELP_ABOUT, L"&About");

  AppendMenuW(hMenuBar, MFT_STRING | MF_POPUP, reinterpret_cast<UINT_PTR>(hHelpMenu), L"&Help");

  SetMenu(hwnd_, hMenuBar);
}

void MainWindow::refreshAllTabContents()
{
  TabRefreshUtils::runRefreshContract(TabRefreshUtils::RefreshCallbacks{
    [this]() { if (reportsTabContent_) { reportsTabContent_->refresh(); } },
    [this]() { if (mapTabContent_) { mapTabContent_->refresh(); } },
    [this]() { if (eventsTabContent_) { eventsTabContent_->refresh(); } },
    [this]() { if (itemsTabContent_) { itemsTabContent_->refresh(); } },
    [this]() { if (skillsTabContent_) { skillsTabContent_->refresh(); } },
    [this]() { if (factionsTabContent_) { factionsTabContent_->refresh(); } },
    [this]() { if (battlesTabContent_) { battlesTabContent_->refresh(); } },
    [this]() { if (tradeTaxTabContent_) { tradeTaxTabContent_->refresh(); } },
    // Always re-apply visibility after bulk refresh to prevent controls from
    // non-selected tabs remaining visible.
    [this]() { updateReportsTabVisibility(); }
  });
}

void MainWindow::updateReportsTabVisibility()
{
  if (!tabView_ 
    || !reportsTabContent_ 
    || !mapTabContent_ 
    || !eventsTabContent_ 
    || !itemsTabContent_ 
    || !skillsTabContent_ 
    || !factionsTabContent_ 
    || !battlesTabContent_
    || !tradeTaxTabContent_)
  {
    return;
  }

  HWND tabCtrl = tabView_->getTabControl();
  if (!tabCtrl)
  {
    return;
  }

  const int selected = TabCtrl_GetCurSel(tabCtrl);
  reportsTabContent_->setVisible(selected == reportsTabIndex_);
  mapTabContent_->setVisible(selected == mapTabIndex_);
  eventsTabContent_->setVisible(selected == eventsTabIndex_);
  itemsTabContent_->setVisible(selected == itemsTabIndex_);
  skillsTabContent_->setVisible(selected == skillsTabIndex_);
  factionsTabContent_->setVisible(selected == factionsTabIndex_);
  battlesTabContent_->setVisible(selected == battlesTabIndex_);
  tradeTaxTabContent_->setVisible(selected == tradeTaxTabIndex_);

  RECT displayRect {};
  if (tryGetCurrentTabDisplayRect(displayRect))
  {
    resizeSelectedTabContent(displayRect);
  }
}

bool MainWindow::tryGetCurrentTabDisplayRect(RECT& displayRect) const
{
  if (!tabView_ || hwnd_ == nullptr)
  {
    return false;
  }

  HWND tabCtrl = tabView_->getTabControl();
  if (tabCtrl == nullptr)
  {
    return false;
  }

  RECT tabWndRect {};
  if (!GetWindowRect(tabCtrl, &tabWndRect))
  {
    return false;
  }

  MapWindowPoints(HWND_DESKTOP, hwnd_, reinterpret_cast<LPPOINT>(&tabWndRect), 2);
  displayRect = getTabDisplayRect(tabCtrl, tabWndRect);
  return true;
}

void MainWindow::resizeSelectedTabContent(const RECT& displayRect)
{
  if (!tabView_)
  {
    return;
  }

  HWND tabCtrl = tabView_->getTabControl();
  if (tabCtrl == nullptr)
  {
    return;
  }

  const int selected = TabCtrl_GetCurSel(tabCtrl);
  if (selected == reportsTabIndex_ && reportsTabContent_)
  {
    reportsTabContent_->resize(displayRect);
  }
  else if (selected == mapTabIndex_ && mapTabContent_)
  {
    mapTabContent_->resize(displayRect);
  }
  else if (selected == eventsTabIndex_ && eventsTabContent_)
  {
    eventsTabContent_->resize(displayRect);
  }
  else if (selected == itemsTabIndex_ && itemsTabContent_)
  {
    itemsTabContent_->resize(displayRect);
  }
  else if (selected == skillsTabIndex_ && skillsTabContent_)
  {
    skillsTabContent_->resize(displayRect);
  }
  else if (selected == factionsTabIndex_ && factionsTabContent_)
  {
    factionsTabContent_->resize(displayRect);
  }
  else if (selected == battlesTabIndex_ && battlesTabContent_)
  {
    battlesTabContent_->resize(displayRect);
  }
  else if (selected == tradeTaxTabIndex_ && tradeTaxTabContent_)
  {
    tradeTaxTabContent_->resize(displayRect);
  }
  else if (selected == localEngineTabIndex_ && localEngineTabContent_)
  {
    localEngineTabContent_->resize(displayRect);
  }
}

void MainWindow::showLoadedReportsTabContextMenu(POINT screenPoint)
{
  HMENU menu = CreatePopupMenu();
  if (!menu)
  {
    return;
  }

  AppendMenuW(menu, MFT_STRING, IDM_TAB_CTX_LOAD_REPORT, L"Load Report");

  const UINT cmd = TrackPopupMenu(
    menu,
    TPM_RETURNCMD | TPM_RIGHTBUTTON,
    screenPoint.x,
    screenPoint.y,
    0,
    hwnd_,
    nullptr
  );

  DestroyMenu(menu);

  if (cmd == IDM_TAB_CTX_LOAD_REPORT && reportsTabContent_)
  {
    reportsTabContent_->loadReport();
    refreshAllTabContents();
  }
}

void MainWindow::focusMapUnit(const UnitSearchUtils::UnitSelectionTarget& target)
{
  UnitSearchUtils::UnitSelectionContext context {};
  if (!UnitSearchUtils::tryBuildUnitSelectionContext(*appData_, target, context))
  {
    MessageBoxW(hwnd_, L"The target unit does not exist.", L"Unit Not Found", MB_OK | MB_ICONINFORMATION);
    return;
  }
  HWND tabControl = tabView_->getTabControl();
  TabCtrl_SetCurSel(tabControl, mapTabIndex_);
  tabView_->onSelectionChange();
  updateReportsTabVisibility();
  mapTabContent_->focusUnit(target.isNewUnit ? -target.unitNumber : target.unitNumber, context);
}

MainWindow::MainWindow() = default;
MainWindow::~MainWindow()
{
  closeStartupSplash();
}

void MainWindow::closeStartupSplash()
{
  if (startupSplash_)
  {
    startupSplash_->close();
    startupSplash_ = nullptr;
  }
}

void MainWindow::persistWindowSizeToConfig()
{
  if (!hwnd_)
  {
    return;
  }

  RECT windowRect {};
  if (!GetWindowRect(hwnd_, &windowRect))
  {
    return;
  }

  const int width = windowRect.right - windowRect.left;
  const int height = windowRect.bottom - windowRect.top;
  if (width <= 0 || height <= 0)
  {
    return;
  }

  appConfig_.setMainWindowWidth(width);
  appConfig_.setMainWindowHeight(height);
  appConfig_.save();
}

bool MainWindow::refreshUiScaleFromWindow(bool forceApply)
{
  const UiSizeProfile::Profile previousProfile = uiScaleManager_.currentProfile();
  const UiSizeProfile::Metrics previousMetrics = uiScaleManager_.currentMetrics();

  uiScaleManager_.refreshFromWindow(hwnd_);
  const UiSizeProfile::Profile nextProfile = uiScaleManager_.currentProfile();
  const UiSizeProfile::Metrics nextMetrics = uiScaleManager_.currentMetrics();

  const bool profileOrMetricChanged =
    (previousProfile != nextProfile)
    || !areMetricsEqual(previousMetrics, nextMetrics);
  const bool shouldApply = forceApply || !hasAppliedUiScale_ || profileOrMetricChanged;
  if (!shouldApply)
  {
    return false;
  }

  uiScaleManager_.createUiFontHandles();
  applyCurrentUiScale();
  hasAppliedUiScale_ = true;
  return true;
}

void MainWindow::applyCurrentUiScale()
{
  if (hwnd_ == nullptr)
  {
    return;
  }

  const FontApplyContext fonts {
    .normalFont = uiScaleManager_.normalFont(),
    .smallFont = uiScaleManager_.smallFont(),
    .metrics = &uiScaleManager_.currentMetrics(),
  };

  if (fonts.normalFont == nullptr)
  {
    return;
  }

  WinSizingUtils::applyControlFont(hwnd_, fonts.normalFont);
  EnumChildWindows(hwnd_, applyFontToChildProc, reinterpret_cast<LPARAM>(&fonts));

  const OwnedWindowApplyContext ownedContext {
    .ownerHwnd = hwnd_,
    .fonts = fonts,
  };
  EnumThreadWindows(GetCurrentThreadId(), applyFontToOwnedWindowProc, reinterpret_cast<LPARAM>(&ownedContext));

  InvalidateRect(hwnd_, nullptr, TRUE);
}
