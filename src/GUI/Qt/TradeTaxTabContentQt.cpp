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
 * File: TradeTaxTabContentQt.cpp
 */
 
// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65
#include "GUI/Qt/TradeTaxTabContentQt.hpp"

#include "Function/MapUtils.hpp"
#include "Data/AppData.hpp"
#include "AppConfig.hpp"
#include "GUI/Qt/TaxReportViewQt.hpp"

#include <QButtonGroup>
#include <QBrush>
#include <QColor>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <set>
#include <utility>

namespace
{
// Selected radio button background.
const QColor kSelectedButtonBackgroundColor(0, 96, 32);
// Selected radio button text.
const QColor kSelectedButtonTextColor(255, 255, 255);
// Satisfied tax/resource row, or maintenance with surplus silver.
const QColor kSatisfiedRowColor(204, 255, 204);
// Tax row has less than one full potential taxer remaining.
const QColor kPartialTaxRowColor(255, 245, 180);
// Row still needs attention.
const QColor kAttentionRowColor(255, 210, 210);

QString toQString(const std::wstring& value)
{
    return QString::fromStdWString(value);
}

QTableWidgetItem* makeItem(const QString& text)
{
    auto* item = new QTableWidgetItem(text);
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    return item;
}

QColor colorForSeverity(TradeTaxUtils::RowSeverity severity)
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
}

TradeTaxTabContentQt::TradeTaxTabContentQt(AppData& appData, const AppConfig& appConfig, QWidget* parent)
    : QWidget(parent)
    , appData_(&appData)
    , appConfig_(&appConfig)
{
    auto* left = new QWidget(this);
    summaryLabel_ = new QLabel("Tax Regions: 0, Trade Regions: 0", left);

    taxButton_ = new QPushButton("Tax", left);
    resourcesButton_ = new QPushButton("Resources", left);
    maintenanceButton_ = new QPushButton("Maintenance", left);
    tradesButton_ = new QPushButton("Trades", left);
    taxButton_->setCheckable(true);
    resourcesButton_->setCheckable(true);
    maintenanceButton_->setCheckable(true);
    tradesButton_->setCheckable(true);
    taxButton_->setChecked(true);

    const QString selectedStyle = QString(
        "QPushButton:checked { background-color: rgb(%1,%2,%3); color: rgb(%4,%5,%6); }")
        .arg(kSelectedButtonBackgroundColor.red())
        .arg(kSelectedButtonBackgroundColor.green())
        .arg(kSelectedButtonBackgroundColor.blue())
        .arg(kSelectedButtonTextColor.red())
        .arg(kSelectedButtonTextColor.green())
        .arg(kSelectedButtonTextColor.blue());
    taxButton_->setStyleSheet(selectedStyle);
    resourcesButton_->setStyleSheet(selectedStyle);
    maintenanceButton_->setStyleSheet(selectedStyle);
    tradesButton_->setStyleSheet(selectedStyle);

    buttonGroup_ = new QButtonGroup(this);
    buttonGroup_->setExclusive(true);
    buttonGroup_->addButton(taxButton_, 0);
    buttonGroup_->addButton(resourcesButton_, 1);
    buttonGroup_->addButton(maintenanceButton_, 2);
    buttonGroup_->addButton(tradesButton_, 3);

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->setContentsMargins(0, 0, 0, 0);
    buttonLayout->setSpacing(6);
    buttonLayout->addWidget(taxButton_);
    buttonLayout->addWidget(resourcesButton_);
    buttonLayout->addWidget(maintenanceButton_);
    buttonLayout->addWidget(tradesButton_);
    buttonLayout->addStretch(1);

    table_ = new QTableWidget(left);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->verticalHeader()->setVisible(false);
    table_->horizontalHeader()->setStretchLastSection(true);

    auto* leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(6);
    leftLayout->addWidget(summaryLabel_);
    leftLayout->addLayout(buttonLayout);
    leftLayout->addWidget(table_, 1);
    reportView_ = new TaxReportViewQt(this);
    reportView_->setSummaryHeight(110);
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);
    layout->addWidget(left, 1);
    layout->addWidget(reportView_, 1);
    setLayout(layout);

    reportView_->setRowActivatedCallback([this](std::size_t row)
    {
        if (row < reportRows_.size())
        {
            const auto target = reportRows_.at(row).target;
            emit navigateToUnit(target.unitNumber, target.isNewUnit,
                                target.xCoordinate, target.yCoordinate, target.zCoordinate);
        }
    });
    connect(table_, &QTableWidget::itemSelectionChanged, this, &TradeTaxTabContentQt::updateTaxReport);

    connect(buttonGroup_, &QButtonGroup::idClicked, this, [this](int id)
    {
        setMode(id == 0 ? Mode::Tax : id == 1 ? Mode::Resources : id == 2 ? Mode::Maintenance : Mode::Trades);
    });

    connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int row, int column)
    {
        const int coordinateColumn = mode_ == Mode::Trades ? (column >= 5 ? 6 : 2) : 0;
        const QTableWidgetItem* coordinateItem = table_->item(row, coordinateColumn);
        if (!coordinateItem)
        {
            return;
        }

        int x = 0;
        int y = 0;
        int z = 1;
        if (MapUtils::tryParseCoordinates(coordinateItem->text().toStdWString(), x, y, z))
        {
            emit navigateToRegion(x, y, z);
        }
    });

    updateRows();
}

void TradeTaxTabContentQt::refresh()
{
    updateSummaryLabel();
    updateRows();
}

void TradeTaxTabContentQt::setMode(Mode mode)
{
    if (mode_ == mode)
    {
        return;
    }

    mode_ = mode;
    reportView_->setVisible(mode_ == Mode::Tax);
    updateSummaryLabel();
    updateRows(false);
}

void TradeTaxTabContentQt::updateSummaryLabel()
{
    if (!appData_ || !summaryLabel_)
    {
        return;
    }

    if (mode_ == Mode::Maintenance)
    {
        summaryLabel_->setText("Maintenance: pooled silver after movement (unknown costs: 1)");
        return;
    }
    if (mode_ == Mode::Trades)
    {
        summaryLabel_->setText("Trades: matching reported settlement markets");
        return;
    }

    const std::vector<TradeTaxUtils::TaxRow> taxRows = TradeTaxUtils::buildTaxRows(*appData_);
    const std::vector<TradeTaxUtils::ResourceRow> resourceRows = TradeTaxUtils::buildResourceRows(*appData_);
    std::set<std::wstring> tradeRegions;
    for (const TradeTaxUtils::ResourceRow& row : resourceRows)
    {
        tradeRegions.insert(row.coordinates);
    }

    summaryLabel_->setText(QString("Tax Regions: %1, Trade Regions: %2")
        .arg(taxRows.size())
        .arg(tradeRegions.size()));
}

void TradeTaxTabContentQt::updateRows(bool preserveSelection)
{
    {
        const auto selection = table_->selectedItems();
        QString selectedCoordinates;
        if (preserveSelection && mode_ == Mode::Tax && !selection.isEmpty())
        {
            selectedCoordinates = table_->item(selection.first()->row(), 0)->text();
        }
        const QSignalBlocker blocker(table_);
        table_->clear();
        table_->setRowCount(0);
        table_->setColumnCount(mode_ == Mode::Trades ? 9 : 4);

        if (mode_ == Mode::Tax)
        {
            table_->setHorizontalHeaderLabels({ "coordinates", "max tax", "untaxed", "potential taxers" });
            populateTaxRows();
        }
        else if (mode_ == Mode::Resources)
        {
            table_->setHorizontalHeaderLabels({ "coordinates", "resource", "max amount", "after com" });
            populateResourceRows();
        }
        else if (mode_ == Mode::Trades)
        {
            table_->setHorizontalHeaderLabels({
                "item", "for sale settlement", "for sale coordinates", "for sale amount", "for sale price",
                "wanted settlement", "wanted coordinates", "wanted amount", "wanted price"
            });
            populateTradeRows();
        }
        else
        {
            table_->setHorizontalHeaderLabels({ "coordinates", "maintenance needed", "available silver", "silver change" });
            populateMaintenanceRows();
        }
        table_->resizeColumnsToContents();
        table_->horizontalHeader()->setStretchLastSection(true);
        if (!selectedCoordinates.isEmpty())
        {
            for (int row = 0; row < table_->rowCount(); ++row)
            {
                if (table_->item(row, 0)->text() == selectedCoordinates)
                {
                    table_->selectRow(row);
                    break;
                }
            }
        }
    }
    updateTaxReport();
}

void TradeTaxTabContentQt::updateTaxReport()
{
    reportRows_.clear();
    const auto selection = table_->selectedItems();
    if (mode_ != Mode::Tax || !appData_ || selection.isEmpty())
    {
        reportView_->clear(L"Select a tax region to view its tax report.");
        return;
    }
    const auto* coordinates = table_->item(selection.first()->row(), 0);
    int x = 0;
    int y = 0;
    int z = 1;
    if (!coordinates || !MapUtils::tryParseCoordinates(coordinates->text().toStdWString(), x, y, z))
    {
        reportView_->clear(L"The selected region coordinates are invalid.");
        return;
    }
    const Region* region = appData_->regionRepository().findByCoordinates(x, y, z);
    if (!region)
    {
        reportView_->clear(L"The selected region does not exist.");
        return;
    }
    auto report = TradeTaxUtils::buildTaxReport(*appData_, *region);
    reportView_->setReport(report);
    reportRows_ = std::move(report.taxingUnits);
}

void TradeTaxTabContentQt::populateTaxRows()
{
    if (!appData_)
    {
        return;
    }

    const std::vector<TradeTaxUtils::TaxRow> rows = TradeTaxUtils::buildTaxRows(*appData_);
    table_->setRowCount(static_cast<int>(rows.size()));
    for (int rowIndex = 0; rowIndex < static_cast<int>(rows.size()); ++rowIndex)
    {
        const TradeTaxUtils::TaxRow& row = rows[static_cast<std::size_t>(rowIndex)];
        table_->setItem(rowIndex, 0, makeItem(toQString(row.coordinates)));
        table_->setItem(rowIndex, 1, makeItem(QString::number(row.maxTax)));
        table_->setItem(rowIndex, 2, makeItem(QString::number(row.untaxed)));
        table_->setItem(rowIndex, 3, makeItem(QString::number(row.potentialTaxers)));
        setRowBackground(rowIndex, row.severity);
    }
}

void TradeTaxTabContentQt::populateResourceRows()
{
    if (!appData_)
    {
        return;
    }

    const std::vector<TradeTaxUtils::ResourceRow> rows = TradeTaxUtils::buildResourceRows(*appData_);
    table_->setRowCount(static_cast<int>(rows.size()));
    for (int rowIndex = 0; rowIndex < static_cast<int>(rows.size()); ++rowIndex)
    {
        const TradeTaxUtils::ResourceRow& row = rows[static_cast<std::size_t>(rowIndex)];
        table_->setItem(rowIndex, 0, makeItem(toQString(row.coordinates)));
        table_->setItem(rowIndex, 1, makeItem(toQString(row.resourceToken)));
        table_->setItem(rowIndex, 2, makeItem(QString::number(row.maxAmount)));
        table_->setItem(rowIndex, 3, makeItem(QString::number(row.afterCommandsAmount)));
        setRowBackground(rowIndex, row.severity);
    }
}

void TradeTaxTabContentQt::populateMaintenanceRows()
{
    const auto rows = TradeTaxUtils::buildMaintenanceRows(
        *appData_, appConfig_->getMaintenancePerMan(), appConfig_->getMaintenancePerLeader());
    table_->setRowCount(static_cast<int>(rows.size()));
    for (int rowIndex = 0; rowIndex < static_cast<int>(rows.size()); ++rowIndex)
    {
        const auto& row = rows[static_cast<std::size_t>(rowIndex)];
        table_->setItem(rowIndex, 0, makeItem(toQString(row.coordinates)));
        table_->setItem(rowIndex, 1, makeItem(QString::number(static_cast<qlonglong>(row.requiredSilver))));
        table_->setItem(rowIndex, 2, makeItem(QString::number(static_cast<qlonglong>(row.availableSilver))));
        auto* changeItem = makeItem(QString::number(static_cast<qlonglong>(row.silverChange)));
        changeItem->setForeground(QBrush(row.silverChange < 0 ? QColor(255, 0, 0) : QColor(0, 0, 0)));
        table_->setItem(rowIndex, 3, changeItem);
        setRowBackground(rowIndex, row.severity);
    }
}

void TradeTaxTabContentQt::populateTradeRows()
{
    const auto rows = TradeTaxUtils::buildTradeRows(*appData_);
    table_->setRowCount(static_cast<int>(rows.size()));
    for (int rowIndex = 0; rowIndex < static_cast<int>(rows.size()); ++rowIndex)
    {
        const auto& row = rows.at(static_cast<std::size_t>(rowIndex));
        table_->setItem(rowIndex, 0, makeItem(toQString(row.itemToken)));
        table_->setItem(rowIndex, 1, makeItem(toQString(row.saleSettlement)));
        table_->setItem(rowIndex, 2, makeItem(toQString(row.saleCoordinates)));
        table_->setItem(rowIndex, 3, makeItem(QString::number(row.saleAmount)));
        table_->setItem(rowIndex, 4, makeItem(QString::number(row.salePrice)));
        table_->setItem(rowIndex, 5, makeItem(toQString(row.wantedSettlement)));
        table_->setItem(rowIndex, 6, makeItem(toQString(row.wantedCoordinates)));
        table_->setItem(rowIndex, 7, makeItem(QString::number(row.wantedAmount)));
        table_->setItem(rowIndex, 8, makeItem(QString::number(row.wantedPrice)));
    }
}

void TradeTaxTabContentQt::setRowBackground(int row, TradeTaxUtils::RowSeverity severity)
{
    const QBrush brush(colorForSeverity(severity));
    for (int column = 0; column < table_->columnCount(); ++column)
    {
        QTableWidgetItem* item = table_->item(row, column);
        if (item)
        {
            item->setBackground(brush);
        }
    }
}

