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
 * File: SettingsDialogQt.cpp
 */

// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65

#include "GUI/Qt/SettingsDialogQt.hpp"
#include "AppConfig.hpp"
#include "Data/AppData.hpp"
#include "Data/Commands.hpp"
#include "Function/StringUtils.hpp"
#include "Function/OrderWarningService.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>

#include <array>

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

SettingsDialogQt::SettingsDialogQt(AppData&   appData,
                                   AppConfig& appConfig,
                                   QWidget*   parent)
    : QDialog(parent)
    , appData_  (&appData)
    , appConfig_(&appConfig)
{
    setWindowTitle("Settings");
    setMinimumSize(480, 320);
    setSizeGripEnabled(true);
    if (const QScreen* currentScreen = screen())
    {
        const QRect available = currentScreen->availableGeometry().adjusted(24, 24, -24, -24);
        resize(qMin(1000, available.width()), qMin(760, available.height()));
    }

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(12);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    auto* settingsContent = new QWidget(this);
    auto* contentLayout = new QVBoxLayout(settingsContent);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(12);
    contentLayout->setSizeConstraint(QLayout::SetMinimumSize);

    // -----------------------------------------------------------------------
    // Form section — single-value settings
    // -----------------------------------------------------------------------
    auto* formLayout = new QFormLayout();
    formLayout->setRowWrapPolicy(QFormLayout::DontWrapRows);
    formLayout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    formLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    formLayout->setSpacing(8);

    // Ship ID threshold
    shipThresholdEdit_ = new QLineEdit(this);
    shipThresholdEdit_->setFixedWidth(100);
    formLayout->addRow("Ship ID threshold:", shipThresholdEdit_);

    // Creature faction marker
    creatureFactionNumberEdit_ = new QLineEdit(this);
    creatureFactionNumberEdit_->setFixedWidth(100);
    formLayout->addRow("Creature faction:", creatureFactionNumberEdit_);

    maintenancePerManEdit_ = new QLineEdit(this);
    maintenancePerManEdit_->setFixedWidth(100);
    formLayout->addRow("Man maintenance (silver/month):", maintenancePerManEdit_);

    maintenancePerLeaderEdit_ = new QLineEdit(this);
    maintenancePerLeaderEdit_->setFixedWidth(100);
    formLayout->addRow("LEAD maintenance (silver/month):", maintenancePerLeaderEdit_);

    maxFactionTypePointsEdit_ = new QLineEdit(this);
    maxFactionTypePointsEdit_->setFixedWidth(100);
    formLayout->addRow("Max faction type points:", maxFactionTypePointsEdit_);

    // Data file path
    dataFilePathEdit_ = new QLineEdit(this);
    {
        auto* browseDataFileButton = new QPushButton("Browse...", this);
        browseDataFileButton->setFixedWidth(90);
        connect(browseDataFileButton, &QPushButton::clicked,
                this, &SettingsDialogQt::onBrowseDataFile);

        auto* dataFileRow = new QHBoxLayout();
        dataFileRow->addWidget(dataFilePathEdit_);
        dataFileRow->addWidget(browseDataFileButton);
        formLayout->addRow("Data file path:", dataFileRow);
    }

    // Report import folder
    reportFolderPathEdit_ = new QLineEdit(this);
    {
        auto* browseReportFolderButton = new QPushButton("Browse...", this);
        browseReportFolderButton->setFixedWidth(90);
        connect(browseReportFolderButton, &QPushButton::clicked,
                this, &SettingsDialogQt::onBrowseReportFolder);

        auto* reportFolderRow = new QHBoxLayout();
        reportFolderRow->addWidget(reportFolderPathEdit_);
        reportFolderRow->addWidget(browseReportFolderButton);
        formLayout->addRow("Report folder:", reportFolderRow);
    }

    // UI size mode — controls overall UI scaling: fonts, buttons, spacing, dialogs
    // Options: Auto, Compact, Standard, Large
    uiSizeModeCombo_ = new QComboBox(this);
    uiSizeModeCombo_->addItem("Auto");
    uiSizeModeCombo_->addItem("Compact");
    uiSizeModeCombo_->addItem("Standard");
    uiSizeModeCombo_->addItem("Large");
    formLayout->addRow("UI size mode:", uiSizeModeCombo_);

    // Map hex size — controls hexagon tile scaling independently from overall UI size
    // Allows combinations like "Compact UI with Large hex tiles"
    // Options: Small (0.95x), Medium (1.0x), Large (1.4x)
    mapHexSizeModeCombo_ = new QComboBox(this);
    mapHexSizeModeCombo_->addItem("Small");
    mapHexSizeModeCombo_->addItem("Medium");
    mapHexSizeModeCombo_->addItem("Large");
    formLayout->addRow("Map hex size:", mapHexSizeModeCombo_);

    mainFactionUnitColorEdit_ = new QLineEdit(this);
    mainFactionUnitColorEdit_->setPlaceholderText("0, 0, 0");
    formLayout->addRow("Main faction unit text color (R,G,B):", mainFactionUnitColorEdit_);

    otherFactionUnitColorEdit_ = new QLineEdit(this);
    otherFactionUnitColorEdit_->setPlaceholderText("128, 128, 128");
    formLayout->addRow("Other faction unit text color (R,G,B):", otherFactionUnitColorEdit_);

    alternateUnitRowBackgroundColorEdit_ = new QLineEdit(this);
    alternateUnitRowBackgroundColorEdit_->setPlaceholderText("245, 245, 245");
    formLayout->addRow("Alternate unit row background (R,G,B):", alternateUnitRowBackgroundColorEdit_);

    // Checkboxes — placed as a horizontal group in a single form row
    onlyLeaderCanTeachCheck_ = new QCheckBox("Only leader can teach", this);
    leaderMagesCheck_         = new QCheckBox("Only leader Mages",     this);
    {
        auto* checkboxRow = new QHBoxLayout();
        checkboxRow->addWidget(onlyLeaderCanTeachCheck_);
        checkboxRow->addSpacing(20);
        checkboxRow->addWidget(leaderMagesCheck_);
        checkboxRow->addStretch();
        formLayout->addRow("", checkboxRow);
    }

    contentLayout->addLayout(formLayout);

    // -----------------------------------------------------------------------
    // List sections — full-month orders and magic triggers side by side
    // -----------------------------------------------------------------------
    auto* listsRow = new QHBoxLayout();
    listsRow->setSpacing(12);

    // Helper lambda to build a list-section group box
    auto makeListGroup = [this](const QString& title,
                                const QString& description,
                                QListWidget*&  listOut,
                                QLineEdit*&    inputOut,
                                auto addSlot,
                                auto removeSlot) -> QGroupBox*
    {
        auto* groupBox = new QGroupBox(title, this);
        auto* groupLayout = new QVBoxLayout(groupBox);
        groupLayout->setSpacing(6);

        auto* descLabel = new QLabel(description, this);
        descLabel->setWordWrap(true);
        groupLayout->addWidget(descLabel);

        listOut = new QListWidget(this);
        listOut->setMinimumHeight(160);
        groupLayout->addWidget(listOut);

        inputOut = new QLineEdit(this);
        inputOut->setPlaceholderText("Enter keyword…");
        groupLayout->addWidget(inputOut);

        auto* buttonRow = new QHBoxLayout();
        auto* addButton    = new QPushButton("Add",    this);
        auto* removeButton = new QPushButton("Remove", this);
        buttonRow->addWidget(addButton);
        buttonRow->addWidget(removeButton);
        buttonRow->addStretch();
        groupLayout->addLayout(buttonRow);

        connect(addButton,    &QPushButton::clicked, this, addSlot);
        connect(removeButton, &QPushButton::clicked, this, removeSlot);

        return groupBox;
    };

    auto* fullMonthGroup = makeListGroup(
        "Full-Month Order Keywords",
        "Keywords that identify full-month orders (e.g. MOVE, WORK).",
        fullMonthOrdersList_,
        fullMonthOrdersInput_,
        &SettingsDialogQt::onAddFullMonthOrder,
        &SettingsDialogQt::onRemoveFullMonthOrder);

    auto* magicTriggersGroup = makeListGroup(
        "Magic Skill Trigger Phrases",
        "Partial skill-name phrases that flag a unit as a mage.",
        magicTriggersList_,
        magicTriggersInput_,
        &SettingsDialogQt::onAddMagicTrigger,
        &SettingsDialogQt::onRemoveMagicTrigger);

    listsRow->addWidget(fullMonthGroup);
    listsRow->addWidget(magicTriggersGroup);
    auto* movementGroup = new QGroupBox("Region movement costs", this);
    auto* movementLayout = new QVBoxLayout(movementGroup);
    auto* movementHelp = new QLabel("Cost to enter; -1 means unknown.", movementGroup);
    movementHelp->setWordWrap(true);
    movementLayout->addWidget(movementHelp);
    movementCostsTable_ = new QTableWidget(
        static_cast<int>(appConfig_->getRegionMovementCosts().size()), 2, movementGroup);
    movementCostsTable_->setHorizontalHeaderLabels({ "Region type", "Cost" });
    movementCostsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    movementCostsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    movementCostsTable_->verticalHeader()->hide();
    movementCostsTable_->setMinimumHeight(160);
    int terrainRow = 0;
    for (const auto& [terrain, cost] : appConfig_->getRegionMovementCosts())
    {
        auto* terrainItem = new QTableWidgetItem(QString::fromStdWString(terrain));
        terrainItem->setFlags(terrainItem->flags() & ~Qt::ItemIsEditable);
        movementCostsTable_->setItem(terrainRow, 0, terrainItem);
        movementCostsTable_->setItem(terrainRow, 1, new QTableWidgetItem(QString::number(cost)));
        ++terrainRow;
    }
    movementLayout->addWidget(movementCostsTable_);
    listsRow->addWidget(movementGroup);
    contentLayout->addLayout(listsRow);
    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(settingsContent);
    mainLayout->addWidget(scrollArea, 1);

    // -----------------------------------------------------------------------
    // Button box — Apply / OK / Cancel
    // -----------------------------------------------------------------------
    auto* buttonBox = new QDialogButtonBox(this);
    auto* applyButton  = buttonBox->addButton(QDialogButtonBox::Apply);
    auto* okButton     = buttonBox->addButton(QDialogButtonBox::Ok);
    auto* cancelButton = buttonBox->addButton(QDialogButtonBox::Cancel);

    connect(applyButton,  &QPushButton::clicked, this, &SettingsDialogQt::onApply);
    connect(okButton,     &QPushButton::clicked, this, &SettingsDialogQt::onAccepted);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

    mainLayout->addWidget(buttonBox);

    // -----------------------------------------------------------------------
    // Populate widgets from current AppData / AppConfig values
    // -----------------------------------------------------------------------
    shipThresholdEdit_->setText(
        QString::number(appData_->getShipStructureIdThreshold()));
    creatureFactionNumberEdit_->setText(
        QString::number(appConfig_->getCreatureFactionNumber()));
    maintenancePerManEdit_->setText(
        QString::number(appConfig_->getMaintenancePerMan()));
    maintenancePerLeaderEdit_->setText(
        QString::number(appConfig_->getMaintenancePerLeader()));
    maxFactionTypePointsEdit_->setText(
        QString::number(appConfig_->getMaxFactionTypePoints()));

    dataFilePathEdit_->setText(
        QString::fromStdWString(appConfig_->getDataFilePath()));

    reportFolderPathEdit_->setText(
        QString::fromStdWString(appConfig_->getReportImportFolder()));

    if (uiSizeModeCombo_)
    {
        const QString configuredMode = QString::fromStdWString(appConfig_->getUiSizeMode()).trimmed();
        const int modeIndex = uiSizeModeCombo_->findText(configuredMode, Qt::MatchFixedString | Qt::MatchCaseSensitive);
        uiSizeModeCombo_->setCurrentIndex(modeIndex >= 0 ? modeIndex : 0);
    }

    if (mapHexSizeModeCombo_)
    {
        const QString configuredMode = QString::fromStdWString(appConfig_->getMapHexSizeMode()).trimmed();
        const int modeIndex = mapHexSizeModeCombo_->findText(configuredMode, Qt::MatchFixedString | Qt::MatchCaseSensitive);
        mapHexSizeModeCombo_->setCurrentIndex(modeIndex >= 0 ? modeIndex : 1); // default: Medium
    }

    if (mainFactionUnitColorEdit_)
    {
        mainFactionUnitColorEdit_->setText(QString::fromStdWString(
            StringUtils::formatRgbColor(appConfig_->getMainFactionUnitTextColor())));
    }

    if (otherFactionUnitColorEdit_)
    {
        otherFactionUnitColorEdit_->setText(QString::fromStdWString(
            StringUtils::formatRgbColor(appConfig_->getOtherFactionUnitTextColor())));
    }

    if (alternateUnitRowBackgroundColorEdit_)
    {
        alternateUnitRowBackgroundColorEdit_->setText(QString::fromStdWString(
            StringUtils::formatRgbColor(appConfig_->getAlternateUnitRowBackgroundColor())));
    }

    onlyLeaderCanTeachCheck_->setChecked(appData_->getOnlyLeaderCanTeach());
    leaderMagesCheck_->setChecked(appData_->getLeaderMages());

    loadListFromCsv(fullMonthOrdersList_, Commands::getFullMonthOrderKeywordsCsv());
    loadListFromCsv(magicTriggersList_,   appData_->getMagicSkillTriggersCsv());
}

// ---------------------------------------------------------------------------
// Private — helpers
// ---------------------------------------------------------------------------

void SettingsDialogQt::loadListFromCsv(QListWidget* list, const std::wstring& csv)
{
    list->clear();
    if (csv.empty())
        return;

    // Split on comma; trim each token
    std::wstring remaining = csv;
    while (!remaining.empty())
    {
        const auto pos  = remaining.find(L',');
        std::wstring token = (pos == std::wstring::npos)
                             ? remaining
                             : remaining.substr(0, pos);

        // Trim leading/trailing whitespace
        const auto first = token.find_first_not_of(L" \t");
        const auto last  = token.find_last_not_of(L" \t");
        if (first != std::wstring::npos)
            token = token.substr(first, last - first + 1);

        if (!token.empty())
            list->addItem(QString::fromStdWString(token));

        if (pos == std::wstring::npos)
            break;
        remaining = remaining.substr(pos + 1);
    }
}

std::wstring SettingsDialogQt::buildCsvFromList(const QListWidget* list) const
{
    std::wstring csv;
    const int count = list->count();
    for (int i = 0; i < count; ++i)
    {
        if (i > 0)
            csv += L", ";
        csv += list->item(i)->text().toStdWString();
    }
    return csv;
}

bool SettingsDialogQt::addItemToList(QListWidget* list,
                                     QLineEdit*   input,
                                     const QString& listName)
{
    const QString text = input->text().trimmed();
    if (text.isEmpty())
        return false;

    // Duplicate check (case-insensitive)
    const int count = list->count();
    for (int i = 0; i < count; ++i)
    {
        if (QString::compare(list->item(i)->text(), text, Qt::CaseInsensitive) == 0)
        {
            QMessageBox::warning(this, "Duplicate Entry",
                QString("\"%1\" is already in %2.").arg(text, listName));
            return false;
        }
    }

    list->addItem(text);
    input->clear();
    return true;
}

bool SettingsDialogQt::applySettings()
{
    // Validate ship threshold
    bool ok = false;
    const int threshold = shipThresholdEdit_->text().trimmed().toInt(&ok);
    if (!ok)
    {
        QMessageBox::warning(this, "Invalid Value",
            "Ship ID threshold must be an integer.");
        shipThresholdEdit_->setFocus();
        return false;
    }

    const int creatureFactionNumber = creatureFactionNumberEdit_->text().trimmed().toInt(&ok);
    if (!ok || creatureFactionNumber <= 0)
    {
        QMessageBox::warning(this, "Invalid Value",
            "Creature faction must be a positive integer.");
        creatureFactionNumberEdit_->setFocus();
        return false;
    }

    const int maintenancePerMan = maintenancePerManEdit_->text().trimmed().toInt(&ok);
    if (!ok || maintenancePerMan <= 0)
    {
        QMessageBox::warning(this, "Invalid Value",
            "Man maintenance must be a positive integer (silver per month).");
        maintenancePerManEdit_->setFocus();
        return false;
    }

    const int maintenancePerLeader = maintenancePerLeaderEdit_->text().trimmed().toInt(&ok);
    if (!ok || maintenancePerLeader <= 0)
    {
        QMessageBox::warning(this, "Invalid Value",
            "LEAD maintenance must be a positive integer (silver per month).");
        maintenancePerLeaderEdit_->setFocus();
        return false;
    }

    const int maxFactionTypePoints = maxFactionTypePointsEdit_->text().trimmed().toInt(&ok);
    if (!ok || maxFactionTypePoints < 0)
    {
        QMessageBox::warning(this, "Invalid Value",
            "Max faction type points must be a nonnegative integer.");
        maxFactionTypePointsEdit_->setFocus();
        return false;
    }

    std::array<int, 3> mainFactionColor { 0, 0, 0 };
        if (mainFactionUnitColorEdit_ && !StringUtils::tryParseRgbColor(
            mainFactionUnitColorEdit_->text().toStdWString(), mainFactionColor))
    {
        QMessageBox::warning(this,
            "Invalid Value",
            "Main faction unit text color must be in format R, G, B with values from 0 to 255.");
        mainFactionUnitColorEdit_->setFocus();
        return false;
    }

    std::array<int, 3> otherFactionColor { 128, 128, 128 };
        if (otherFactionUnitColorEdit_ && !StringUtils::tryParseRgbColor(
            otherFactionUnitColorEdit_->text().toStdWString(), otherFactionColor))
    {
        QMessageBox::warning(this,
            "Invalid Value",
            "Other faction unit text color must be in format R, G, B with values from 0 to 255.");
        otherFactionUnitColorEdit_->setFocus();
        return false;
    }

    std::array<int, 3> alternateUnitRowBackgroundColor { 245, 245, 245 };
    if (alternateUnitRowBackgroundColorEdit_ && !StringUtils::tryParseRgbColor(
        alternateUnitRowBackgroundColorEdit_->text().toStdWString(), alternateUnitRowBackgroundColor))
    {
        QMessageBox::warning(this,
            "Invalid Value",
            "Alternate unit row background color must be in format R, G, B with values from 0 to 255.");
        alternateUnitRowBackgroundColorEdit_->setFocus();
        return false;
    }

    std::map<std::wstring, int> movementCosts;
    for (int row = 0; row < movementCostsTable_->rowCount(); ++row)
    {
        const int cost = movementCostsTable_->item(row, 1)->text().trimmed().toInt(&ok);
        if (!ok || (cost != -1 && cost <= 0))
        {
            QMessageBox::warning(this, "Invalid Value",
                "Region movement costs must be positive integers or -1 (unknown).");
            movementCostsTable_->setCurrentCell(row, 1);
            movementCostsTable_->setFocus();
            return false;
        }
        movementCosts.emplace(movementCostsTable_->item(row, 0)->text().toStdWString(), cost);
    }

    // Apply to AppData
    appData_->setShipStructureIdThreshold(threshold);
    appData_->setMagicSkillTriggersCsv(buildCsvFromList(magicTriggersList_));
    appData_->setOnlyLeaderCanTeach(onlyLeaderCanTeachCheck_->isChecked());
    appData_->setLeaderMages(leaderMagesCheck_->isChecked());
    Commands::setFullMonthOrderKeywordsCsv(buildCsvFromList(fullMonthOrdersList_));

    // Apply to AppConfig + save
    appConfig_->setOnlyLeaderCanTeach(onlyLeaderCanTeachCheck_->isChecked());
    appConfig_->setLeaderMages(leaderMagesCheck_->isChecked());
    appConfig_->setFullMonthOrdersCsv(buildCsvFromList(fullMonthOrdersList_));
    appConfig_->setMagicSkillTriggersCsv(buildCsvFromList(magicTriggersList_));
    appConfig_->setCreatureFactionNumber(creatureFactionNumber);
    appConfig_->setMaintenancePerMan(maintenancePerMan);
    appConfig_->setMaintenancePerLeader(maintenancePerLeader);
    appConfig_->setMaxFactionTypePoints(maxFactionTypePoints);
    for (const auto& [terrain, cost] : movementCosts)
    {
        appConfig_->setRegionMovementCost(terrain, cost);
    }
    appConfig_->setDataFilePath(dataFilePathEdit_->text().toStdWString());
    appConfig_->setReportImportFolder(reportFolderPathEdit_->text().toStdWString());
    if (uiSizeModeCombo_)
    {
        appConfig_->setUiSizeMode(uiSizeModeCombo_->currentText().toStdWString());
    }
    if (mapHexSizeModeCombo_)
    {
        appConfig_->setMapHexSizeMode(mapHexSizeModeCombo_->currentText().toStdWString());
    }
    appConfig_->setMainFactionUnitTextColor(mainFactionColor);
    appConfig_->setOtherFactionUnitTextColor(otherFactionColor);
    appConfig_->setAlternateUnitRowBackgroundColor(alternateUnitRowBackgroundColor);
    if (!appConfig_->save())
    {
        QMessageBox::warning(this, "Settings", "Failed to save settings.");
        return false;
    }
    OrderWarningService::runForMainFaction(*appData_);

    return true;
}

// ---------------------------------------------------------------------------
// Private slots — Apply / OK / Cancel
// ---------------------------------------------------------------------------

void SettingsDialogQt::onApply()
{
    applySettings();
}

void SettingsDialogQt::onAccepted()
{
    if (applySettings())
        accept();
}

// ---------------------------------------------------------------------------
// Private slots — Browse buttons
// ---------------------------------------------------------------------------

void SettingsDialogQt::onBrowseDataFile()
{
    const QString current = dataFilePathEdit_->text();
    const QString path = QFileDialog::getOpenFileName(
        this,
        "Select Data File",
        current,
        "Data files (*.dat *.txt);;All files (*)");

    if (!path.isEmpty())
        dataFilePathEdit_->setText(path);
}

void SettingsDialogQt::onBrowseReportFolder()
{
    const QString current = reportFolderPathEdit_->text();
    const QString path = QFileDialog::getExistingDirectory(
        this,
        "Select Report Import Folder",
        current,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (!path.isEmpty())
        reportFolderPathEdit_->setText(path);
}

// ---------------------------------------------------------------------------
// Private slots — Full-month order keywords
// ---------------------------------------------------------------------------

void SettingsDialogQt::onAddFullMonthOrder()
{
    addItemToList(fullMonthOrdersList_, fullMonthOrdersInput_,
                  "Full-Month Order Keywords");
}

void SettingsDialogQt::onRemoveFullMonthOrder()
{
    const auto selected = fullMonthOrdersList_->selectedItems();
    for (QListWidgetItem* item : selected)
        delete item;
}

// ---------------------------------------------------------------------------
// Private slots — Magic skill triggers
// ---------------------------------------------------------------------------

void SettingsDialogQt::onAddMagicTrigger()
{
    addItemToList(magicTriggersList_, magicTriggersInput_,
                  "Magic Skill Trigger Phrases");
}

void SettingsDialogQt::onRemoveMagicTrigger()
{
    const auto selected = magicTriggersList_->selectedItems();
    for (QListWidgetItem* item : selected)
        delete item;
}
