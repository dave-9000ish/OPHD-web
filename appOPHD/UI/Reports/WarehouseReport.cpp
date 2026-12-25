#include "WarehouseReport.h"

#include "ReportTheme.h"
#include "../ProgressBar.h"

#include "../../CacheImage.h"
#include "../../CacheFont.h"
#include "../../StructureManager.h"
#include "../../Constants/Strings.h"
#include "../../Constants/UiConstants.h"
#include "../../MapObjects/Structures/Warehouse.h"

#include <NAS2D/Utility.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/EnumMouseButton.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <string>
#include <iterator>
#include <algorithm>


namespace
{
	constexpr auto filterButtonSectionOffset = NAS2D::Vector{10, 10};
	constexpr auto filterButtonSize = NAS2D::Vector{94, 26};
	constexpr auto infoSectionOffset = filterButtonSectionOffset + NAS2D::Vector{0, filterButtonSize.y + 10};
	constexpr auto infoSectionHeight = 66;
	constexpr auto structureListBoxOffset = infoSectionOffset + NAS2D::Vector{0, infoSectionHeight + 10};


	template <typename Predicate>
	std::vector<Warehouse*> selectWarehouses(const StructureManager& structureManager, const Predicate& predicate)
	{
		const auto& warehouses = structureManager.getStructures<Warehouse>();

		std::vector<Warehouse*> output;
		std::copy_if(warehouses.begin(), warehouses.end(), std::back_inserter(output), predicate);

		return output;
	}


	std::string structureStateDescription(const Warehouse& warehouse)
	{
		const auto& productPool = warehouse.products();

		if (!warehouse.operational()) { return warehouse.stateDescription(); }
		else if (productPool.empty()) { return constants::WarehouseEmpty; }
		else if (productPool.atCapacity()) { return constants::WarehouseFull; }
		else if (!productPool.empty() && !productPool.atCapacity()) { return constants::WarehouseVacancy; }

		return std::string{};
	}
}


WarehouseReport::WarehouseReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler) :
	mStructureManager{structureManager},
	mTakeMeThereHandler{takeMeThereHandler},
	fontMedium{getFontMedium()},
	fontMediumBold{getFontMediumBold()},
	fontBigBold{getFontHugeBold()},
	imageWarehouse{getImage("ui/interface/warehouse.png")},
	btnShowAll{"All", {this, &WarehouseReport::onShowAll}},
	btnFull{"Full", {this, &WarehouseReport::onFull}},
	btnVacancy{"Vacancy", {this, &WarehouseReport::onVacancy}},
	btnEmpty{"Empty", {this, &WarehouseReport::onEmpty}},
	btnDisabled{"Disabled", {this, &WarehouseReport::onDisabled}},
	btnTakeMeThere{constants::TakeMeThere, {this, &WarehouseReport::onTakeMeThere}},
	lstStructures{{this, &WarehouseReport::onStructureSelectionChange}}
{
	auto buttonOffset = filterButtonSectionOffset;
	for (auto button : {&btnShowAll, &btnFull, &btnVacancy, &btnEmpty, &btnDisabled})
	{
		button->size(filterButtonSize);
		button->type(Button::Type::Toggle);
		button->toggle(false);
		add(*button, buttonOffset);
		buttonOffset.x += button->size().x + constants::MarginTight;
	}

	btnShowAll.toggle(true);

	btnTakeMeThere.size({140, 30});

	NAS2D::Utility<NAS2D::EventHandler>::get().mouseDoubleClick().connect({this, &WarehouseReport::onDoubleClick});

	fillLists();

	add(btnTakeMeThere, {10, 10});
	add(lstStructures, structureListBoxOffset);
	add(lstProducts, {NAS2D::Utility<NAS2D::Renderer>::get().center().x + 10, 173});
}


WarehouseReport::~WarehouseReport()
{
	NAS2D::Utility<NAS2D::EventHandler>::get().mouseDoubleClick().disconnect({this, &WarehouseReport::onDoubleClick});
}


bool WarehouseReport::canView(const Structure& structure)
{
	return dynamic_cast<const Warehouse*>(&structure);
}


void WarehouseReport::selectStructure(Structure& structure)
{
	lstStructures.setSelected(&structure);
}


void WarehouseReport::clearSelected()
{
	lstStructures.clearSelected();
}


/**
 * Inherited interface. A better name for this function would be
 * fillListWithAll() or something to that effect.
 */
void WarehouseReport::fillLists()
{
	fillListFromStructureList(selectWarehouses(mStructureManager, [](Warehouse*) { return true; }));
}


void WarehouseReport::refresh()
{
	onShowAll();
}


const Warehouse* WarehouseReport::selectedWarehouse() const
{
	return dynamic_cast<const Warehouse*>(lstStructures.selectedStructure());
}


void WarehouseReport::computeTotalWarehouseCapacity()
{
	int capacityTotal = 0;
	int capacityAvailable = 0;

	const auto& warehouses = mStructureManager.getStructures<Warehouse>();
	for (const auto* warehouse : warehouses)
	{
		if (warehouse->operational())
		{
			const auto& warehouseProducts = warehouse->products();
			capacityAvailable += warehouseProducts.availableStorage();
			capacityTotal += warehouseProducts.capacity();
		}
	}

	warehouseCount = warehouses.size();
	warehouseCapacityTotal = capacityTotal;
	warehouseCapacityUsed = capacityTotal - capacityAvailable;
}


void WarehouseReport::fillListFromStructureList(const std::vector<Warehouse*>& warehouses)
{
	lstStructures.clear();

	for (auto* warehouse : warehouses)
	{
		lstStructures.addItem(warehouse, structureStateDescription(*warehouse));
	}

	if (!lstStructures.isEmpty()) { lstStructures.selectedIndex(0); }
	computeTotalWarehouseCapacity();
}


void WarehouseReport::fillListFull()
{
	const auto predicate = [](Warehouse* wh) {
		return wh->products().atCapacity() && wh->isOperable();
	};

	fillListFromStructureList(selectWarehouses(mStructureManager, predicate));
}


void WarehouseReport::fillListVacancy()
{
	const auto predicate = [](Warehouse* wh) {
		return !wh->products().atCapacity() && !wh->products().empty() && wh->isOperable();
	};

	fillListFromStructureList(selectWarehouses(mStructureManager, predicate));
}



void WarehouseReport::fillListEmpty()
{
	const auto predicate = [](Warehouse* wh) {
		return wh->products().empty() && wh->isOperable();
	};

	fillListFromStructureList(selectWarehouses(mStructureManager, predicate));
}


void WarehouseReport::fillListDisabled()
{
	const auto predicate = [](Warehouse* structure) {
		return structure->disabled() || structure->destroyed();
	};

	fillListFromStructureList(selectWarehouses(mStructureManager, predicate));
}


void WarehouseReport::onDoubleClick(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!visible()) { return; }
	if (button != NAS2D::MouseButton::Left) { return; }

	if (lstStructures.area().contains(position) && selectedWarehouse())
	{
		if (mTakeMeThereHandler) { mTakeMeThereHandler(selectedWarehouse()); }
	}
}


void WarehouseReport::onResize()
{
	Control::onResize();

	const auto origin = area().startPoint();
	const int centerX = area().center().x;
	const int leftWidth = centerX - origin.x - 24;

	auto buttonX = origin.x + 16;
	for (auto button : {&btnShowAll, &btnFull, &btnVacancy, &btnEmpty, &btnDisabled})
	{
		button->position({buttonX, origin.y + 14});
		buttonX += button->size().x + constants::MarginTight;
	}

	lstStructures.position({origin.x + 16, origin.y + 168});
	lstStructures.size({leftWidth, area().endPoint().y - (origin.y + 168) - 16});

	const int rightX = centerX + 16;
	const int rightW = area().endPoint().x - rightX - 16;
	btnTakeMeThere.position({area().endPoint().x - btnTakeMeThere.size().x - 32, origin.y + 32});

	const int prodCardY = origin.y + 196;
	const int prodCardH = std::max(180, area().endPoint().y - prodCardY - 16);
	lstProducts.area({
		{rightX + 16, prodCardY + 46},
		{std::max(180, rightW - 32), std::max(120, prodCardH - 62)}
	});
}


void WarehouseReport::onVisibilityChange(bool visible)
{
	Report::onVisibilityChange(visible);

	setVisibility();
}


void WarehouseReport::setVisibility()
{
	const auto isWarehouseSelected = lstStructures.isItemSelected();
	btnTakeMeThere.visible(isWarehouseSelected);
	lstProducts.visible(isWarehouseSelected);
}


void WarehouseReport::filterButtonClicked()
{
	btnShowAll.toggle(false);
	btnVacancy.toggle(false);
	btnFull.toggle(false);
	btnEmpty.toggle(false);
	btnDisabled.toggle(false);
}


void WarehouseReport::onShowAll()
{
	filterButtonClicked();
	btnShowAll.toggle(true);

	fillLists();
}


void WarehouseReport::onFull()
{
	filterButtonClicked();
	btnFull.toggle(true);

	fillListFull();
}


void WarehouseReport::onVacancy()
{
	filterButtonClicked();
	btnVacancy.toggle(true);

	fillListVacancy();
}


void WarehouseReport::onEmpty()
{
	filterButtonClicked();
	btnEmpty.toggle(true);

	fillListEmpty();
}


void WarehouseReport::onDisabled()
{
	filterButtonClicked();
	btnDisabled.toggle(true);

	fillListDisabled();
}


void WarehouseReport::onTakeMeThere()
{
	const auto* warehouse = selectedWarehouse();
	if (warehouse)
	{
		if (mTakeMeThereHandler) { mTakeMeThereHandler(warehouse); }
	}
}


void WarehouseReport::onStructureSelectionChange()
{
	const auto* warehouse = selectedWarehouse();
	if (warehouse != nullptr)
	{
		lstProducts.productPool(warehouse->products());
	}
	setVisibility();
}

void WarehouseReport::drawLeftPanel(NAS2D::Renderer& renderer) const
{
	const auto origin = area().startPoint();
	const int centerX = area().center().x;
	const int leftWidth = centerX - origin.x - 24;

	const NAS2D::Rectangle<int> summaryCard{{origin.x + 16, origin.y + 52}, {leftWidth, 104}};
	reportTheme::drawCard(renderer, summaryCard, reportTheme::StatusGood);

	const int tileW = (leftWidth - 40) / 3;
	const int freeSpace = std::max(0, warehouseCapacityTotal - warehouseCapacityUsed);
	const auto& smallFont = Control::getDefaultFont();
	reportTheme::drawKpiTile(renderer, {{summaryCard.position.x + 12, summaryCard.position.y + 10}, {tileW, 50}}, smallFont, fontMediumBold, "WAREHOUSES", std::to_string(warehouseCount), reportTheme::TextPrimary);
	reportTheme::drawKpiTile(renderer, {{summaryCard.position.x + 20 + tileW, summaryCard.position.y + 10}, {tileW, 50}}, smallFont, fontMediumBold, "TOTAL CAPACITY", std::to_string(warehouseCapacityTotal), reportTheme::AccentCyan);
	reportTheme::drawKpiTile(renderer, {{summaryCard.position.x + 28 + tileW * 2, summaryCard.position.y + 10}, {tileW, 50}}, smallFont, fontMediumBold, "FREE SPACE", std::to_string(freeSpace), freeSpace > 0 ? reportTheme::StatusGood : reportTheme::StatusWarn);

	const NAS2D::Rectangle<int> barRect{{summaryCard.position.x + 12, summaryCard.position.y + 70}, {leftWidth - 24, 22}};
	drawProgressBar(warehouseCapacityUsed, warehouseCapacityTotal, barRect);
	const std::string usageText = "Used: " + std::to_string(warehouseCapacityUsed) + " / " + std::to_string(warehouseCapacityTotal);
	const auto textX = barRect.position.x + (barRect.size.x - smallFont.width(usageText)) / 2;
	const auto textY = barRect.position.y + (barRect.size.y - smallFont.height()) / 2;
	renderer.drawText(smallFont, usageText, NAS2D::Point<int>{textX, textY}, reportTheme::TextPrimary);
}


void WarehouseReport::drawRightPanel(NAS2D::Renderer& renderer) const
{
	const auto origin = area().startPoint();
	const int rightX = area().center().x + 16;
	const int rightW = area().endPoint().x - rightX - 16;

	const auto* warehouse = selectedWarehouse();
	if (!warehouse)
	{
		reportTheme::drawEmptyStateCard(
			renderer,
			{{rightX, origin.y + 14}, {rightW, area().size.y - 30}},
			fontBigBold,
			fontMedium,
			warehouseCount == 0 ? "No Warehouses Constructed" : "No Warehouse Selected",
			{
				warehouseCount == 0
					? "Build a Warehouse on the surface to store factory output."
					: "Select a Warehouse from the list on the left to inspect its cargo.",
				"- Warehouses store Trucks, Clothing, Medicine, and Maintenance Parts.",
				"- Overflow robots are also held here when Robot Command is full.",
				"- Keep at least one operational Warehouse to avoid stalling factories.",
			},
			reportTheme::StatusGood
		);
		return;
	}

	const auto stateColor = warehouse->disabled() || warehouse->destroyed()
		? reportTheme::StatusDanger
		: warehouse->operational()
			? reportTheme::StatusGood
			: reportTheme::StatusWarn;

	const NAS2D::Rectangle<int> detailCard{{rightX, origin.y + 14}, {rightW, 166}};
	reportTheme::drawCard(renderer, detailCard, stateColor);

	renderer.drawImage(imageWarehouse, NAS2D::Point<int>{detailCard.position.x + 16, detailCard.position.y + 20});
	const int infoX = detailCard.position.x + 162;
	renderer.drawText(fontBigBold, warehouse->name(), NAS2D::Point<int>{infoX, detailCard.position.y + 16}, reportTheme::TextPrimary);
	renderer.drawText(fontMediumBold, "Status: " + warehouse->stateDescription(), NAS2D::Point<int>{infoX, detailCard.position.y + 58}, stateColor);

	const int used = warehouse->products().capacity() - warehouse->products().availableStorage();
	const int cap = warehouse->products().capacity();
	renderer.drawText(fontMedium, "Capacity: " + std::to_string(used) + " / " + std::to_string(cap), NAS2D::Point<int>{infoX, detailCard.position.y + 92}, reportTheme::TextSecondary);
	drawProgressBar(used, cap, NAS2D::Rectangle<int>{{infoX, detailCard.position.y + 118}, {std::max(140, detailCard.endPoint().x - infoX - 20), 22}});

	const int prodCardY = origin.y + 196;
	const int prodCardH = std::max(180, area().endPoint().y - prodCardY - 16);
	const NAS2D::Rectangle<int> prodCard{{rightX, prodCardY}, {rightW, prodCardH}};
	reportTheme::drawCard(renderer, prodCard, reportTheme::AccentCyan);
	renderer.drawText(fontMediumBold, "Stored Inventory", NAS2D::Point<int>{prodCard.position.x + 16, prodCard.position.y + 14}, reportTheme::TextPrimary);
}


void WarehouseReport::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);
	ControlContainer::update();

	const auto* warehouse = selectedWarehouse();
	if (warehouse && warehouse->products().empty())
	{
		renderer.drawText(
			fontMedium,
			"Warehouse is currently empty.",
			NAS2D::Point<int>{lstProducts.position().x + 14, lstProducts.position().y + 14},
			reportTheme::TextMuted
		);
	}
}


void WarehouseReport::draw(NAS2D::Renderer& renderer) const
{
	drawLeftPanel(renderer);
	const int centerX = area().center().x;
	renderer.drawLine(
		NAS2D::Point<int>{centerX, area().position.y + 12},
		NAS2D::Point<int>{centerX, area().endPoint().y - 12},
		reportTheme::DividerColor
	);
	drawRightPanel(renderer);
}
