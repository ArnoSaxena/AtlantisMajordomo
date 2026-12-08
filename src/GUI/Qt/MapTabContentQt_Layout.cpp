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
 * File: MapTabContentQt_Layout.cpp
 *
 * Step 7.2 — constructor and QSplitter wiring.
 */

// 304c89c8-6d3c-4586-b0c4-fad2e67b2f65

#include "GUI/Qt/MapTabContentQt.hpp"
#include "GUI/Qt/MapCanvasWidget.hpp"
#include "GUI/Common/MapLayoutPolicy.hpp"

#include <QApplication>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QPainter>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSplitter>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTableWidget>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <QStringList>

#include <functional>
#include <utility>

namespace
{
template<std::size_t N>
class MapSidebarSplitter final : public QSplitter
{
public:
    explicit MapSidebarSplitter(QWidget* parent) : QSplitter(Qt::Vertical, parent)
    {
        setHandleWidth(8);
        setChildrenCollapsible(false);
        connect(this, &QSplitter::splitterMoved, this, [this](int position, int index) {
            Q_ASSERT(index > 0 && index < static_cast<int>(N));
            const std::size_t boundary = static_cast<std::size_t>(index - 1);
            int previousPosition = contentsRect().top();
            for (int section = 0; section < index; ++section)
            {
                previousPosition += heights_[static_cast<std::size_t>(section)];
                if (section > 0)
                    previousPosition += handleWidth();
            }
            const auto pair = MapLayoutPolicy::resizeSectionPair(
                heights_[boundary], heights_[boundary + 1],
                minimumHeights_[boundary], minimumHeights_[boundary + 1], position - previousPosition);
            preferredHeights_ = heights_;
            preferredHeights_[boundary] = pair[0];
            preferredHeights_[boundary + 1] = pair[1];
            hasCustomHeights_ = true;
            updateSectionHeights();
        });
    }

    void configure(const std::array<int, N>& minimumHeights,
                   std::function<std::array<int, N>(int)> defaultHeights)
    {
        Q_ASSERT(count() == static_cast<int>(N));
        minimumHeights_ = minimumHeights;
        defaultHeights_ = std::move(defaultHeights);
        for (int index = 0; index < count(); ++index)
        {
            widget(index)->setMinimumHeight(0);
            widget(index)->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        }
        updateSectionHeights();
    }

    void updateSectionHeights()
    {
        const int available = (std::max)(0, contentsRect().height() - static_cast<int>(N - 1) * handleWidth());
        heights_ = MapLayoutPolicy::fitSectionHeights(
            available, hasCustomHeights_ ? preferredHeights_ : defaultHeights_(contentsRect().height()), minimumHeights_);
        QList<int> requestedSizes;
        for (const int height : heights_)
            requestedSizes.append(height);
        const QSignalBlocker blocker(this);
        setSizes(requestedSizes);
        const QList<int> actualSizes = sizes();
        for (std::size_t index = 0; index < N; ++index)
            heights_[index] = actualSizes.at(static_cast<int>(index));
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QSplitter::resizeEvent(event);
        if (defaultHeights_)
            updateSectionHeights();
    }

    void showEvent(QShowEvent* event) override
    {
        QSplitter::showEvent(event);
        if (defaultHeights_)
            updateSectionHeights();
    }

private:
    std::array<int, N> heights_ {};
    std::array<int, N> minimumHeights_ {};
    std::array<int, N> preferredHeights_ {};
    std::function<std::array<int, N>(int)> defaultHeights_;
    bool hasCustomHeights_ { false };
};

class GuardHighlightDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter,
               const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        QStyleOptionViewItem guardOption(option);
        initStyleOption(&guardOption, index);
        if (guardOption.backgroundBrush.color() == QColor(144, 238, 144))
        {
            guardOption.palette.setBrush(QPalette::Highlight, guardOption.backgroundBrush);
            guardOption.palette.setColor(QPalette::HighlightedText, guardOption.palette.color(QPalette::Text));
        }
        QStyledItemDelegate::paint(painter, guardOption, index);
    }
};

class NegativeSilverDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter,
               const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        const QString text = index.data(Qt::DisplayRole).toString();
        const int bracketStart = text.lastIndexOf(" (");
        if (bracketStart == -1 || bracketStart + 2 >= text.size() || text[bracketStart + 2] != QLatin1Char('-'))
        {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }

        QStyleOptionViewItem backgroundOption(option);
        initStyleOption(&backgroundOption, index);
        backgroundOption.text.clear();
        QStyle* style = backgroundOption.widget ? backgroundOption.widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &backgroundOption, painter, backgroundOption.widget);

        const QRect textRect = style->subElementRect(
            QStyle::SE_ItemViewItemText, &backgroundOption, backgroundOption.widget);
        const QString currentSilverText = text.left(bracketStart + 1);
        const QString afterCommandsText = text.mid(bracketStart + 1);
        const QPalette::ColorRole textRole =
            (backgroundOption.state & QStyle::State_Selected) ? QPalette::HighlightedText : QPalette::Text;

        painter->save();
        painter->setPen(backgroundOption.palette.color(textRole));
        painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, currentSilverText);

        QRect afterCommandsRect = textRect;
        afterCommandsRect.setLeft(textRect.left() + painter->fontMetrics().horizontalAdvance(currentSilverText));
        painter->setPen(QColor(200, 0, 0));
        painter->drawText(afterCommandsRect, Qt::AlignLeft | Qt::AlignVCenter, afterCommandsText);
        painter->restore();
    }
};
} // namespace

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

MapTabContentQt::MapTabContentQt(AppData&   appData,
                                  AppConfig& appConfig,
                                  QWidget*   parent)
    : QWidget(parent)
    , appData_  (&appData)
    , appConfig_(&appConfig)
{
    // -----------------------------------------------------------------------
    // Top-level layout
    // -----------------------------------------------------------------------
    auto* topLayout = new QVBoxLayout(this);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(0);

    // -----------------------------------------------------------------------
    // Outer horizontal splitter: left (details + map + units) | right (unit panel)
    // -----------------------------------------------------------------------
    mainSplitter_ = new QSplitter(Qt::Horizontal, this);
    mainSplitter_->setHandleWidth(8);
    mainSplitter_->setChildrenCollapsible(false);
    topLayout->addWidget(mainSplitter_);

    // -----------------------------------------------------------------------
    // Left container
    // -----------------------------------------------------------------------
    auto* leftContainer = new QWidget(mainSplitter_);
    leftContainer->setMinimumWidth(280);
    mainSplitter_->addWidget(leftContainer);

    auto* leftLayout = new QVBoxLayout(leftContainer);
    leftLayout->setContentsMargins(4, 4, 4, 4);
    leftLayout->setSpacing(4);

    auto* topBottomSplitter = new QSplitter(Qt::Vertical, leftContainer);
    topBottomSplitter->setChildrenCollapsible(false);
    topBottomSplitter->setHandleWidth(8);
    leftLayout->addWidget(topBottomSplitter);

    // Inner horizontal splitter: region-details column | map canvas
    detailsMapSplitter_ = new QSplitter(Qt::Horizontal, topBottomSplitter);
    detailsMapSplitter_->setMinimumHeight(160);
    detailsMapSplitter_->setChildrenCollapsible(false);
    detailsMapSplitter_->setHandleWidth(8);
    topBottomSplitter->addWidget(detailsMapSplitter_);

    auto* unitsPanel = new QWidget(topBottomSplitter);
    unitsPanel->setMinimumHeight(140);
    auto* unitsPanelLayout = new QVBoxLayout(unitsPanel);
    unitsPanelLayout->setContentsMargins(0, 0, 0, 0);
    unitsPanelLayout->setSpacing(8);
    topBottomSplitter->addWidget(unitsPanel);

    // -----------------------------------------------------------------------
    // Details pane (left half of inner splitter)
    // Region date, hover label, read-only region text, resource / sale / wanted lists.
    // Content is populated by MapTabContentQt_RegionDetails.cpp (step 7.6).
    // -----------------------------------------------------------------------
    auto* detailsPane = new MapSidebarSplitter<4>(detailsMapSplitter_);
    detailsPane->setMinimumWidth(180);
    detailsMapSplitter_->addWidget(detailsPane);

    auto* regionSummary = new QWidget(detailsPane);
    auto* regionSummaryLayout = new QVBoxLayout(regionSummary);
    regionSummaryLayout->setContentsMargins(0, 0, 0, 0);
    regionSummaryLayout->setSpacing(2);
    detailsPane->addWidget(regionSummary);

    regionDateLabel_   = new QLabel("\u2014", regionSummary);       // em-dash placeholder
    hoverRegionLabel_  = new QLabel("Hover: -", regionSummary);
    hoverRegionLabel_->setWordWrap(true);
    hoverRegionLabel_->setMinimumWidth(0);

    regionDetailsView_ = new QPlainTextEdit(regionSummary);
    regionDetailsView_->setReadOnly(true);
    regionDetailsView_->setMinimumHeight(0);
    regionDetailsView_->setPlaceholderText("No region selected");

    // Resources tree: Item | Amount | After Cmd
    auto* resourcesSection = new QWidget(detailsPane);
    auto* resourcesLayout = new QVBoxLayout(resourcesSection);
    resourcesLayout->setContentsMargins(0, 0, 0, 0);
    resourcesLayout->setSpacing(2);
    regionResourcesLabel_ = new QLabel("Resources", resourcesSection);
    regionResourcesList_ = new QTreeWidget(resourcesSection);
    regionResourcesList_->setMinimumHeight(0);
    resourcesLayout->addWidget(regionResourcesLabel_);
    resourcesLayout->addWidget(regionResourcesList_, 1);
    detailsPane->addWidget(resourcesSection);
    regionResourcesList_->setColumnCount(3);
    regionResourcesList_->setHeaderLabels({"Item", "Amount", "After Cmd"});
    regionResourcesList_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    regionResourcesList_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    regionResourcesList_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    regionResourcesList_->setRootIsDecorated(false);
    regionResourcesList_->setSelectionMode(QAbstractItemView::NoSelection);

    // For Sale tree: Token | Amount | Price | After Cmd
    auto* forSaleSection = new QWidget(detailsPane);
    auto* forSaleLayout = new QVBoxLayout(forSaleSection);
    forSaleLayout->setContentsMargins(0, 0, 0, 0);
    forSaleLayout->setSpacing(2);
    regionForSaleLabel_ = new QLabel("For Sale", forSaleSection);
    regionForSaleList_ = new QTreeWidget(forSaleSection);
    regionForSaleList_->setMinimumHeight(0);
    forSaleLayout->addWidget(regionForSaleLabel_);
    forSaleLayout->addWidget(regionForSaleList_, 1);
    detailsPane->addWidget(forSaleSection);
    regionForSaleList_->setColumnCount(4);
    regionForSaleList_->setHeaderLabels({"Token", "Amount", "Price", "After Cmd"});
    regionForSaleList_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    regionForSaleList_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    regionForSaleList_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    regionForSaleList_->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    regionForSaleList_->setRootIsDecorated(false);
    regionForSaleList_->setSelectionMode(QAbstractItemView::NoSelection);

    // Wanted tree: Token | Amount | Price | After Cmd
    auto* wantedSection = new QWidget(detailsPane);
    auto* wantedLayout = new QVBoxLayout(wantedSection);
    wantedLayout->setContentsMargins(0, 0, 0, 0);
    wantedLayout->setSpacing(2);
    regionWantedLabel_ = new QLabel("Wanted", wantedSection);
    regionWantedList_ = new QTreeWidget(wantedSection);
    regionWantedList_->setMinimumHeight(0);
    wantedLayout->addWidget(regionWantedLabel_);
    wantedLayout->addWidget(regionWantedList_, 1);
    detailsPane->addWidget(wantedSection);
    regionWantedList_->setColumnCount(4);
    regionWantedList_->setHeaderLabels({"Token", "Amount", "Price", "After Cmd"});
    regionWantedList_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    regionWantedList_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    regionWantedList_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    regionWantedList_->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    regionWantedList_->setRootIsDecorated(false);
    regionWantedList_->setSelectionMode(QAbstractItemView::NoSelection);

    regionSummaryLayout->addWidget(regionDateLabel_);
    regionSummaryLayout->addWidget(hoverRegionLabel_);
    regionSummaryLayout->addWidget(regionDetailsView_, 1);

    const int lineHeight = (std::max)(20, fontMetrics().lineSpacing());
    const int labelHeight = (std::max)(16, fontMetrics().height());
    const MapLayoutPolicy::SidebarMetrics sidebarMetrics {
        labelHeight, lineHeight, 8, 60, 100, 3 * lineHeight + 4, 3 * lineHeight + 8
    };
    detailsPane->configure(
        MapLayoutPolicy::regionSidebarSizing(0, sidebarMetrics).minimumHeights,
        [sidebarMetrics](int height) {
            return MapLayoutPolicy::regionSidebarSizing(height, sidebarMetrics).preferredHeights;
        });

    // -----------------------------------------------------------------------
    // Map canvas (right half of inner splitter)
    // Step 7.9.1 introduces the MapCanvasWidget skeleton.
    // -----------------------------------------------------------------------
    mapCanvas_ = new MapCanvasWidget(*appData_, *appConfig_, detailsMapSplitter_);
    mapCanvas_->setMinimumWidth(220);
    mapCanvas_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    detailsMapSplitter_->addWidget(mapCanvas_);

    detailsMapSplitter_->setSizes({144, 856});
    detailsMapSplitter_->setStretchFactor(0, 144);
    detailsMapSplitter_->setStretchFactor(1, 856);

    // -----------------------------------------------------------------------
    // Button row: check / warning navigation / unit search
    // (below the map, above the units list)
    // -----------------------------------------------------------------------
    auto* buttonRowWidget = new QWidget(unitsPanel);
    buttonRowWidget->setFixedHeight(30);
    unitsPanelLayout->addWidget(buttonRowWidget);

    auto* buttonRowLayout = new QHBoxLayout(buttonRowWidget);
    buttonRowLayout->setContentsMargins(0, 0, 0, 0);
    buttonRowLayout->setSpacing(4);

    checkOrdersButton_  = new QPushButton("Check Orders",  buttonRowWidget);
    prevWarningButton_  = new QPushButton("Last",           buttonRowWidget);
    clearWarningButton_ = new QPushButton("Clear",          buttonRowWidget);
    nextWarningButton_  = new QPushButton("Next",           buttonRowWidget);
    warningsCountLabel_ = new QLabel("Warnings: 0",         buttonRowWidget);
    unitSearchEdit_     = new QLineEdit(buttonRowWidget);
    unitSearchEdit_->setPlaceholderText("Unit id\u2026");
    unitSearchEdit_->setFixedWidth(90);
    unitSearchButton_ = new QPushButton("Search", buttonRowWidget);

    buttonRowLayout->addWidget(checkOrdersButton_);
    buttonRowLayout->addWidget(warningsCountLabel_);
    buttonRowLayout->addWidget(prevWarningButton_);
    buttonRowLayout->addWidget(clearWarningButton_);
    buttonRowLayout->addWidget(nextWarningButton_);
    buttonRowLayout->addStretch();
    buttonRowLayout->addWidget(unitSearchEdit_);
    buttonRowLayout->addWidget(unitSearchButton_);

    // -----------------------------------------------------------------------
    // Units list (QTableWidget — filled by MapTabContentQt_UnitDetails.cpp, step 7.3)
    // Columns mirror the Win32 LVS_REPORT: #, Name, Faction, Faction Name,
    // Structure, Men, Silver, Flags, Skills, Month Order, !, B, D.
    // -----------------------------------------------------------------------
    unitsList_ = new QTableWidget(0, 13, unitsPanel);
    unitsList_->setSelectionBehavior(QAbstractItemView::SelectRows);
    unitsList_->setSelectionMode(QAbstractItemView::SingleSelection);
    unitsList_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    unitsList_->setAlternatingRowColors(true);
    unitsList_->verticalHeader()->setVisible(false);
    unitsList_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    unitsListBaseHeaderLabels_ = QStringList({
        "#", "Name", "Faction", "Faction Name",
        "Structure", "Men", "Silver", "Flags", "Skills", "Month Order", "!", "B", "D"
    });
    unitsList_->setHorizontalHeaderLabels(unitsListBaseHeaderLabels_);
    unitsList_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    unitsList_->horizontalHeader()->setSortIndicatorShown(true);
    unitsList_->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder);
    unitsList_->setItemDelegateForColumn(0, new GuardHighlightDelegate(unitsList_));
    unitsList_->setItemDelegateForColumn(1, new GuardHighlightDelegate(unitsList_));
    unitsList_->setItemDelegateForColumn(6, new NegativeSilverDelegate(unitsList_));
    unitsList_->setColumnWidth(0, 50);
    unitsList_->setColumnWidth(1, 180);
    unitsList_->setColumnWidth(2, 50);
    unitsList_->setColumnWidth(3, 120);
    unitsList_->setColumnWidth(4, 150);
    unitsList_->setColumnWidth(5, 60);
    unitsList_->setColumnWidth(6, 70);
    unitsList_->setColumnWidth(7, 200);
    unitsList_->setColumnWidth(8, 200);
    unitsList_->setColumnWidth(9, 180);
    unitsList_->setColumnWidth(10, 28);
    unitsList_->setColumnWidth(11, 28);
    unitsList_->setColumnWidth(12, 28);
    unitsList_->setMinimumHeight(80);
    unitsPanelLayout->addWidget(unitsList_, 1);
    topBottomSplitter->setSizes({750, 250});
    topBottomSplitter->setStretchFactor(0, 3);
    topBottomSplitter->setStretchFactor(1, 1);

    // -----------------------------------------------------------------------
    // Match the Windows sidebar: title, flags, warnings, items, weight, capacities, skills, tabs.
    // -----------------------------------------------------------------------
    auto* rightPanel = new MapSidebarSplitter<8>(mainSplitter_);
    rightPanel->setMinimumWidth(250);
    mainSplitter_->addWidget(rightPanel);

    selectedUnitLabel_    = new QLabel(rightPanel);
    selectedUnitLabel_->setWordWrap(true);
    selectedUnitLabel_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    rightPanel->addWidget(selectedUnitLabel_);
    unitCoordinatesLabel_ = new QLabel(this);
    unitCoordinatesLabel_->hide();
    unitFlagsLabel_       = new QLabel(rightPanel);
    unitFlagsLabel_->setWordWrap(true);
    unitFlagsLabel_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    rightPanel->addWidget(unitFlagsLabel_);
    unitWarningLabel_     = new QLabel(rightPanel);
    unitWarningLabel_->setWordWrap(true);
    unitWarningLabel_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    rightPanel->addWidget(unitWarningLabel_);
    unitWeightLabel_      = new QLabel(rightPanel);
    unitWeightLabel_->setWordWrap(true);
    unitWeightLabel_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    rightPanel->addWidget(unitWeightLabel_);

    auto* capacitiesSection = new QWidget(rightPanel);
    auto* capacitiesLayout = new QVBoxLayout(capacitiesSection);
    capacitiesLayout->setContentsMargins(0, 0, 0, 0);
    capacitiesLayout->setSpacing(2);
    unitCapacitiesLabel_  = new QLabel(capacitiesSection);
    unitCapacitiesLabel_->setWordWrap(true);
    unitCapacitiesLabel_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    unitShipCapacityLabel_ = new QLabel(capacitiesSection);
    unitShipCapacityLabel_->setWordWrap(true);
    unitShipCapacityLabel_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    unitShipCapacityLabel_->hide();
    capacitiesLayout->addWidget(unitCapacitiesLabel_);
    capacitiesLayout->addWidget(unitShipCapacityLabel_);
    capacitiesLayout->addStretch();
    rightPanel->addWidget(capacitiesSection);

    auto* itemsSection = new QWidget(rightPanel);
    auto* itemsLayout = new QVBoxLayout(itemsSection);
    itemsLayout->setContentsMargins(0, 0, 0, 0);
    itemsLayout->setSpacing(2);
    auto* itemsHeaderLabel = new QLabel("Unit Items", itemsSection);
    itemsLayout->addWidget(itemsHeaderLabel);

    unitItemsList_ = new QTableWidget(0, 5, itemsSection);
    unitItemsList_->setSelectionBehavior(QAbstractItemView::SelectRows);
    unitItemsList_->setSelectionMode(QAbstractItemView::SingleSelection);
    unitItemsList_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    unitItemsList_->verticalHeader()->setVisible(false);
    unitItemsList_->setHorizontalHeaderLabels({"Token", "Name", "Amount", "after give", "after com."});
    unitItemsList_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    unitItemsList_->setColumnWidth(0, 70);
    unitItemsList_->setColumnWidth(1, 100);
    unitItemsList_->setColumnWidth(2, 60);
    unitItemsList_->setColumnWidth(3, 70);
    unitItemsList_->setColumnWidth(4, 70);
    unitItemsList_->setMinimumHeight(0);
    itemsLayout->addWidget(unitItemsList_, 1);
    rightPanel->insertWidget(3, itemsSection);

    // Skills list — mirrors Win32 unitSkillsList_
    auto* skillsSection = new QWidget(rightPanel);
    auto* skillsLayout = new QVBoxLayout(skillsSection);
    skillsLayout->setContentsMargins(0, 0, 0, 0);
    skillsLayout->setSpacing(2);
    auto* skillsHeaderLabel = new QLabel("Unit Skills", skillsSection);
    skillsLayout->addWidget(skillsHeaderLabel);

    unitSkillsList_ = new QListWidget(skillsSection);
    unitSkillsList_->setMinimumHeight(0);
    skillsLayout->addWidget(unitSkillsList_, 1);
    rightPanel->addWidget(skillsSection);

    // --- Lower part: Orders / Events / Errors / Warnings tabs ---
    // Tabs: Orders | Events | Errors | Warnings
    // Data population is implemented in steps 7.3 and 7.4.
    unitDetailsTabs_ = new QTabWidget(rightPanel);
    rightPanel->addWidget(unitDetailsTabs_);

    // Orders tab — mirrors Win32 ordersEditor_ + saveOrdersButton_
    {
        auto* ordersPage   = new QWidget(unitDetailsTabs_);
        auto* ordersLayout = new QVBoxLayout(ordersPage);
        ordersLayout->setContentsMargins(0, 0, 0, 0);
        ordersLayout->setSpacing(4);

        ordersEditor_ = new QPlainTextEdit(ordersPage);
        ordersEditor_->setEnabled(false);
        ordersLayout->addWidget(ordersEditor_, 1);

        saveOrdersButton_ = new QPushButton("Save Orders", ordersPage);
        saveOrdersButton_->setEnabled(false);
        ordersLayout->addWidget(saveOrdersButton_);

        unitDetailsTabs_->addTab(ordersPage, "Orders");  // index 0
    }

    // Events tab — mirrors Win32 unitEventsList_
    unitEventsList_ = new QListWidget(unitDetailsTabs_);
    unitDetailsTabs_->addTab(unitEventsList_, "Events");  // index 1

    // Errors tab — mirrors Win32 unitErrorsList_
    unitErrorsList_ = new QListWidget(unitDetailsTabs_);
    unitDetailsTabs_->addTab(unitErrorsList_, "Errors");  // index 2

    // Warnings tab — mirrors Win32 unitWarningsList_
    unitWarningsList_ = new QListWidget(unitDetailsTabs_);
    unitDetailsTabs_->addTab(unitWarningsList_, "Warnings");  // index 3

    unitDetailsTabs_->setCurrentIndex(0); // start on Orders tab

    rightPanel->configure(
        MapLayoutPolicy::unitSidebarSizing(0, 0, sidebarMetrics).minimumHeights,
        [this, sidebarMetrics](int height) {
            return MapLayoutPolicy::unitSidebarSizing(height, detailsMapSplitter_->height(), sidebarMetrics).preferredHeights;
        });
    connect(topBottomSplitter, &QSplitter::splitterMoved, rightPanel,
            [rightPanel](int, int) { rightPanel->updateSectionHeights(); });

        connect(unitsList_, &QTableWidget::itemSelectionChanged,
            this, &MapTabContentQt::onUnitsSelectionChanged);
        unitsList_->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(unitsList_, &QTableWidget::customContextMenuRequested,
            this, &MapTabContentQt::onUnitsListContextMenuRequested);
        connect(unitsList_->horizontalHeader(), &QHeaderView::sectionDoubleClicked,
            this, &MapTabContentQt::onUnitsHeaderSectionDoubleClicked);
        connect(unitDetailsTabs_, &QTabWidget::currentChanged,
            this, &MapTabContentQt::onUnitDetailsTabChanged);
        connect(saveOrdersButton_, &QPushButton::clicked,
            this, &MapTabContentQt::onSaveOrdersClicked);
        connect(checkOrdersButton_, &QPushButton::clicked,
            this, &MapTabContentQt::onCheckOrdersClicked);
        connect(prevWarningButton_, &QPushButton::clicked,
            this, &MapTabContentQt::onPrevWarningClicked);
        connect(nextWarningButton_, &QPushButton::clicked,
            this, &MapTabContentQt::onNextWarningClicked);
        connect(clearWarningButton_, &QPushButton::clicked,
            this, &MapTabContentQt::onClearWarningClicked);
        connect(unitSearchButton_, &QPushButton::clicked,
            this, &MapTabContentQt::onSearchUnitClicked);
        connect(unitSearchEdit_, &QLineEdit::returnPressed,
            this, &MapTabContentQt::onSearchUnitClicked);

        ordersEditor_->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(ordersEditor_, &QPlainTextEdit::customContextMenuRequested,
            this, &MapTabContentQt::onOrdersEditorContextMenuRequested);

        connect(qApp, &QApplication::focusChanged,
            this,
            [this](QWidget* oldWidget, QWidget* nowWidget)
            {
                if (oldWidget == ordersEditor_ && nowWidget != ordersEditor_)
                {
                    saveOrdersToSelectedUnit();
                }
            });

        unitSkillsList_->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(unitSkillsList_, &QListWidget::customContextMenuRequested,
            this, &MapTabContentQt::onUnitSkillsContextMenuRequested);

        unitWarningsList_->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(unitWarningsList_, &QListWidget::customContextMenuRequested,
            this, &MapTabContentQt::onUnitWarningsContextMenuRequested);

        regionResourcesList_->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(regionResourcesList_, &QTreeWidget::customContextMenuRequested,
            this, &MapTabContentQt::onRegionResourcesContextMenuRequested);

        regionForSaleList_->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(regionForSaleList_, &QTreeWidget::customContextMenuRequested,
            this, &MapTabContentQt::onRegionForSaleContextMenuRequested);

        regionWantedList_->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(regionWantedList_, &QTreeWidget::customContextMenuRequested,
            this, &MapTabContentQt::onRegionWantedContextMenuRequested);

            connect(mapCanvas_, &MapCanvasWidget::mapRegionLeftClicked,
                this, &MapTabContentQt::onMapRegionLeftClicked);
            connect(mapCanvas_, &MapCanvasWidget::mapRegionDoubleClicked,
                this, &MapTabContentQt::onMapRegionDoubleClicked);
            connect(mapCanvas_, &MapCanvasWidget::mapRegionRightClicked,
                this, &MapTabContentQt::onMapRegionRightClicked);
            connect(mapCanvas_, &MapCanvasWidget::mapNoRegionClicked,
                this, &MapTabContentQt::onMapNoRegionClicked);
            connect(mapCanvas_, &MapCanvasWidget::zSelectionRequested,
                this, &MapTabContentQt::onZSelectionRequested);
            connect(mapCanvas_, &MapCanvasWidget::hoverTextChanged,
                this,
                [this](const QString& hoverText)
                {
                    if (hoverRegionLabel_)
                    {
                        hoverRegionLabel_->setText(hoverText);
                    }
                });

    // -----------------------------------------------------------------------
    // Outer splitter initial sizes: left 75 % | right 25 %
    // -----------------------------------------------------------------------
    mainSplitter_->setSizes({750, 250});
    mainSplitter_->setStretchFactor(0, 3);
    mainSplitter_->setStretchFactor(1, 1);
}

