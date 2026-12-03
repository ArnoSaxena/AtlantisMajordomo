/*
 * Copyright (C) 2026 Arno Saxena
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License, version 3 or later.
 */
#pragma once

#include "Function/TradeTaxUtils.hpp"

#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>
#include <utility>

class TaxReportViewQt : public QWidget
{
public:
    explicit TaxReportViewQt(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(6);
        summary_ = new QPlainTextEdit(this);
        summary_->setReadOnly(true);
        summary_->setLineWrapMode(QPlainTextEdit::WidgetWidth);
        summary_->setMinimumHeight(40);
        layout->addWidget(summary_, 1);
        layout->addWidget(new QLabel("Taxing units", this));
        table_ = new QTreeWidget(this);
        table_->setMinimumHeight(40);
        table_->setColumnCount(5);
        table_->setHeaderLabels({ "Men", "Unit number", "Unit name", "Faction number", "Faction name" });
        table_->setRootIsDecorated(false);
        table_->setSelectionMode(QAbstractItemView::SingleSelection);
        table_->header()->setStretchLastSection(false);
        table_->header()->setSectionResizeMode(QHeaderView::Interactive);
        table_->header()->setResizeContentsPrecision(-1);
        layout->addWidget(table_, 1);
        connect(table_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int)
        {
            const int index = table_->indexOfTopLevelItem(item);
            if (index >= 0 && rowActivated_)
            {
                rowActivated_(static_cast<std::size_t>(index));
            }
        });
    }

    void setReport(const TradeTaxUtils::TaxReport& report)
    {
        summary_->setPlainText(QString::fromStdWString(report.summaryText));
        table_->clear();
        for (const TradeTaxUtils::TaxingUnitRow& row : report.taxingUnits)
        {
            auto* item = new QTreeWidgetItem(table_);
            item->setText(0, QString::number(row.men));
            item->setText(1, (row.target.isNewUnit ? QStringLiteral("NEW ") : QString{}) +
                             QString::number(row.target.unitNumber));
            item->setText(2, QString::fromStdWString(row.unitName));
            item->setText(3, QString::number(row.factionNumber));
            item->setText(4, QString::fromStdWString(row.factionName));
            item->setTextAlignment(0, Qt::AlignRight | Qt::AlignVCenter);
            item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
            item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);
        }
        resizeColumns();
    }

    void clear(const std::wstring& message)
    {
        summary_->setPlainText(QString::fromStdWString(message));
        table_->clear();
        resizeColumns();
    }

    int preferredWidth() const
    {
        return table_->header()->length() + 2 * table_->frameWidth() +
               table_->verticalScrollBar()->sizeHint().width();
    }

    void setSummaryHeight(int height)
    {
        summary_->setFixedHeight(height);
    }

    void setRowActivatedCallback(std::function<void(std::size_t)> callback)
    {
        rowActivated_ = std::move(callback);
    }

private:
    void resizeColumns()
    {
        for (int column = 0; column < table_->columnCount(); ++column)
        {
            table_->resizeColumnToContents(column);
        }
    }

    QPlainTextEdit* summary_ { nullptr };
    QTreeWidget* table_ { nullptr };
    std::function<void(std::size_t)> rowActivated_;
};
