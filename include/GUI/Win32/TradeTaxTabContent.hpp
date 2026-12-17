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
 * File: TradeTaxTabContent.hpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include "Function/TradeTaxUtils.hpp"

#include <functional>
#include <vector>

class AppData;
class AppConfig;

class TradeTaxTabContent
{
public:
  TradeTaxTabContent() = default;
  ~TradeTaxTabContent() = default;

  TradeTaxTabContent(const TradeTaxTabContent&) = delete;
  TradeTaxTabContent& operator=(const TradeTaxTabContent&) = delete;
  TradeTaxTabContent(TradeTaxTabContent&&) = delete;
  TradeTaxTabContent& operator=(TradeTaxTabContent&&) = delete;

  bool create(HWND parentWindow, HINSTANCE instance, AppData& appData, const AppConfig& appConfig);
  void resize(const RECT& displayRect);
  void setVisible(bool visible);
  void refresh();
  bool handleCommand(int commandId, int notificationCode = 0);
  bool handleNotify(const NMHDR* hdr);
  bool handleDrawItem(const DRAWITEMSTRUCT* drawItem);
  LRESULT getNotifyResult() const;
  void setMapNavigationCallback(std::function<void(int, int, int)> callback);
  void setUnitNavigationCallback(std::function<void(const UnitSearchUtils::UnitSelectionTarget&)> callback);

private:
  enum class Mode
  {
    Tax,
    Resources,
    Maintenance,
    Trades,
  };

  AppData* appData_ { nullptr };
  const AppConfig* appConfig_ { nullptr };
  HWND panel_ { nullptr };
  HWND summaryLabel_ { nullptr };
  HWND taxButton_ { nullptr };
  HWND resourcesButton_ { nullptr };
  HWND maintenanceButton_ { nullptr };
  HWND tradesButton_ { nullptr };
  HWND list_ { nullptr };
  HWND reportSummary_ { nullptr };
  HWND reportUnitsLabel_ { nullptr };
  HWND reportUnitsList_ { nullptr };
  Mode mode_ { Mode::Tax };
  bool visible_ { false };
  bool updatingRows_ { false };
  LRESULT notifyResult_ { 0 };
  std::function<void(int, int, int)> mapNavigationCallback_;
  std::function<void(const UnitSearchUtils::UnitSelectionTarget&)> unitNavigationCallback_;
  std::vector<TradeTaxUtils::RowSeverity> rowSeverities_;
  std::vector<std::int64_t> rowSilverChanges_;
  std::vector<TradeTaxUtils::TaxingUnitRow> reportRows_;

  void updateButtonStates();
  void updateSummaryLabel();
  void updateListColumns();
  void updateListRows(bool preserveSelection = true);
  void updateTaxReport();
  void layout();
  void populateTaxRows();
  void populateResourceRows();
  void populateMaintenanceRows();
  void populateTradeRows();
  void setMode(Mode mode);
  bool drawModeButton(const DRAWITEMSTRUCT& drawItem) const;
  static LRESULT CALLBACK panelSubclassProc(HWND hwnd,
                                            UINT msg,
                                            WPARAM wp,
                                            LPARAM lp,
                                            UINT_PTR subclassId,
                                            DWORD_PTR refData);
};
