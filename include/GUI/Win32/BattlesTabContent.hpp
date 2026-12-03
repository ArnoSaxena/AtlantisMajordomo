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
 * File: BattlesTabContent.hpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include "GUI/Win32/ControlIds.hpp"

#include <functional>
#include <utility>
#include <vector>

class AppData;
class Battle;

class BattlesTabContent
{
public:
  static constexpr int kDateComboControlId = GUI::ControlIds::kBattlesDateCombo;
  static constexpr int kBattleListControlId = GUI::ControlIds::kBattlesList;

  BattlesTabContent() = default;
  ~BattlesTabContent() = default;

  BattlesTabContent(const BattlesTabContent&) = delete;
  BattlesTabContent& operator=(const BattlesTabContent&) = delete;
  BattlesTabContent(BattlesTabContent&&) = delete;
  BattlesTabContent& operator=(BattlesTabContent&&) = delete;

  bool create(HWND parentWindow, HINSTANCE instance, AppData& appData);
  void resize(const RECT& displayRect);
  void setVisible(bool visible);
  void refresh();

  /**
  * @brief Switches to the latest period that has a battle in the given region
  *        and selects the first matching battle in the list.
  *        Does nothing if no battle exists at those coordinates.
  */
  void focusBattleByRegion(int x, int y, int z, int month, int year);

  /** Sets the action invoked by double-clicking a battle or choosing Map from its context menu. */
  void setMapNavigationCallback(std::function<void(int, int, int)> callback);

  bool handleNotify(const NMHDR* hdr);
  bool handleCommand(int commandId, int notificationCode = 0);

private:
  AppData* appData_ { nullptr };
  HWND dateLabel_ { nullptr };
  HWND dateCombo_ { nullptr };
  HWND battlesList_ { nullptr };
  HWND summaryEdit_ { nullptr };
  HWND fullReportEdit_ { nullptr };

  std::vector<std::pair<int, int>> availablePeriods_;
  std::vector<const Battle*> visibleBattles_;
  int selectedMonth_ { 0 };
  int selectedYear_ { 0 };
  std::function<void(int, int, int)> mapNavigationCallback_;

  void updateDateSelector();
  void updateBattleList();
  void updateBattleDetailsFromSelection();
};
