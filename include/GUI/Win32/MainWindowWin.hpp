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
 * File: MainWindowWin.hpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "AppConfig.hpp"
#include "GUI/Win32/UiScaleManagerWin.hpp"

#include <windows.h>
#include <memory>

class AppData;
class EventsTabContent;
class ReportsTabContent;
class ItemsTabContent;
class SkillsTabContent;
class FactionsTabContent;
class BattlesTabContent;
class LocalEngineTabContent;
class MapTabContent;
class TradeTaxTabContent;
class WinTabView;

namespace UnitSearchUtils
{
struct UnitSelectionTarget;
}

class StartupSplashScreen
{
public:
  explicit StartupSplashScreen(HINSTANCE instance);
  ~StartupSplashScreen();

  StartupSplashScreen(const StartupSplashScreen&) = delete;
  StartupSplashScreen& operator=(const StartupSplashScreen&) = delete;

  void close();

private:
  struct State;
  std::unique_ptr<State> state_;
};

/**
* @brief Top-level application window.
*
* Owns the main HWND and a WinTabView. The application data model is provided
* externally so the GUI does not own domain objects directly.
*/
class MainWindow
{
public:
  MainWindow();
  ~MainWindow();

  MainWindow(const MainWindow&) = delete;
  MainWindow& operator=(const MainWindow&) = delete;
  MainWindow(MainWindow&&) = delete;
  MainWindow& operator=(MainWindow&&) = delete;

  static constexpr wchar_t kAboutAppName[] = L"Atlantis Majordomo";
  static constexpr wchar_t kAboutDescription[] =
    L"Yet another Atlantis Pbem player client.";
  // TODO: Need to create a more elaborate description.
  static constexpr wchar_t kAboutVersion[] = L"1.3.504";

  /**
  * @brief Creates the initially hidden main window while the startup splash is visible.
  * @param[in] instance  Application instance handle.
  * @param[in] appData   Root application data model.
  * @param[in] startupSplash  Already-visible splash, which must outlive this window.
  * @return true on success.
  */
  bool create(HINSTANCE instance, AppData& appData, StartupSplashScreen& startupSplash);

  /**
  * @brief Enters the message loop, replacing the splash with the main window after startup loading.
  * @param[in] showCmd  nCmdShow value from WinMain.
  * @return Exit code from the message loop.
  */
  int run(int showCmd);

  /**
  * @brief Returns the WinTabView so callers can add tabs or populate panels.
  * @return Reference to the owned WinTabView.
  */
  WinTabView& getTabView();

private:
  HWND                     hwnd_    { nullptr };
  StartupSplashScreen*     startupSplash_ { nullptr };
  int                      startupShowCmd_ { SW_SHOWNORMAL };
  HINSTANCE                instance_{ nullptr };
  AppData*                 appData_ { nullptr };
  AppConfig                appConfig_;
  std::unique_ptr<WinTabView> tabView_;
  std::unique_ptr<ReportsTabContent> reportsTabContent_;
  std::unique_ptr<ItemsTabContent> itemsTabContent_;
  std::unique_ptr<SkillsTabContent> skillsTabContent_;
  std::unique_ptr<EventsTabContent> eventsTabContent_;
  std::unique_ptr<MapTabContent> mapTabContent_;
  std::unique_ptr<FactionsTabContent> factionsTabContent_;
  std::unique_ptr<BattlesTabContent> battlesTabContent_;
  std::unique_ptr<LocalEngineTabContent> localEngineTabContent_;
  std::unique_ptr<TradeTaxTabContent> tradeTaxTabContent_;
  UiScaleManagerWin uiScaleManager_;
  bool hasAppliedUiScale_ { false };
  int reportsTabIndex_ { -1 };
  int mapTabIndex_ { -1 };
  int eventsTabIndex_ { -1 };
  int itemsTabIndex_ { -1 };
  int skillsTabIndex_ { -1 };
  int factionsTabIndex_ { -1 };
  int battlesTabIndex_ { -1 };
  int tradeTaxTabIndex_ { -1 };
  int localEngineTabIndex_ { -1 };

  static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  LRESULT handleMessage(UINT msg, WPARAM wp, LPARAM lp);
  void initializeTabs();
  void createMenu();
  void refreshAllTabContents();
  void updateReportsTabVisibility();
  bool tryGetCurrentTabDisplayRect(RECT& displayRect) const;
  void resizeSelectedTabContent(const RECT& displayRect);
  void showLoadedReportsTabContextMenu(POINT screenPoint);
  void persistWindowSizeToConfig();
  bool refreshUiScaleFromWindow(bool forceApply);
  void applyCurrentUiScale();
  void closeStartupSplash();
  void focusMapUnit(const UnitSearchUtils::UnitSelectionTarget& target);
};
