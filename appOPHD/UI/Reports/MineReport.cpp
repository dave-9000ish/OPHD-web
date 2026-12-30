#include "MineReport.h"

#include "ReportTheme.h"
#include "../TextRender.h"
#include "../ProgressBar.h"

#include "../../Constants/Strings.h"
#include "../../Constants/UiConstants.h"

#include "../../CacheImage.h"
#include "../../CacheFont.h"
#include "../../Resources.h"
#include "../../StructureManager.h"
#include "../../TruckAvailability.h"

#include "../../Map/OreHaulRoutes.h"
#include "../../Map/Route.h"
#include "../../Map/Tile.h"
#include "../../MapObjects/Structures/MineFacility.h"

#include <libOPHD/MapObjects/OreDeposit.h>

#include <NAS2D/StringFrom.h>
#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Resource/Image.h>

#include <array>
#include <cfloat>
#include <map>
#include <algorithm>


namespace
{
	std::string getStructureDescription(const Structure& structure)
	{
		const auto& surfaceLocation = structure.xyz().xy;
		return structure.name() + " at " + NAS2D::stringFrom(surfaceLocation);
	}
}


MineReport::MineReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler) :
	mStructureManager{structureManager},
	mTakeMeThereHandler{takeMeThereHandler},
	font{Control::getDefaultFont()},
	fontBold{Control::getDefaultFontBold()},
	fontMedium{getFontMedium()},
	fontMediumBold{getFontMediumBold()},
	fontBigBold{getFontHugeBold()},
	mineFacilityImage{getImage("ui/interface/mine.png")},
	uiIcons{getImage("ui/icons.png")},
	btnShowAll{"All", {this, &MineReport::onShowAll}},
	btnShowActive{"Active", {this, &MineReport::onShowActive}},
	btnShowIdle{"Idle", {this, &MineReport::onShowIdle}},
	btnShowExhausted{"Exhausted", {this, &MineReport::onShowExhausted}},
	btnShowDisabled{"Disabled", {this, &MineReport::onShowDisabled}},
	btnIdle{constants::Idle, {this, &MineReport::onIdle}},
	btnDigNewLevel{"Dig New Level", {this, &MineReport::onDigNewLevel}},
	btnTakeMeThere{constants::TakeMeThere, {this, &MineReport::onTakeMeThere}},
	btnAddTruck{constants::AddTruck, {this, &MineReport::onAddTruck}},
	btnRemoveTruck{constants::RemoveTruck, {this, &MineReport::onRemoveTruck}},
	lstMineFacilities{{this, &MineReport::onMineFacilitySelectionChange}},
	mSelectedFacility{nullptr},
	mAvailableTrucks{0}
{
	auto buttonOffset = NAS2D::Vector{10, 10};
	const auto buttonSize = NAS2D::Vector{94, 26};
	const auto buttons = std::array{&btnShowAll, &btnShowActive, &btnShowIdle, &btnShowExhausted, &btnShowDisabled};
	for (auto button : buttons)
	{
		button->size(buttonSize);
		button->type(Button::Type::Toggle);
		add(*button, buttonOffset);
		buttonOffset.x += button->size().x + constants::MarginTight;
	}

	btnShowAll.toggle(true);

	add(lstMineFacilities, {10, 10 + buttonOffset.y + buttonSize.y});

	// DETAIL PANE
	btnIdle.type(Button::Type::Toggle);
	btnIdle.size({140, 26});
	btnDigNewLevel.size({140, 26});
	btnTakeMeThere.size({140, 26});
	btnAddTruck.size({140, 26});
	btnRemoveTruck.size({140, 26});

	add(btnIdle, {0, 58});
	add(btnDigNewLevel, {0, 90});
	add(btnTakeMeThere, {0, 122});
	add(btnAddTruck, {0, 154});
	add(btnRemoveTruck, {0, 186});

	fillLists();
}


bool MineReport::canView(const Structure& structure)
{
	return dynamic_cast<const MineFacility*>(&structure) || structure.isSmelter();
}


void MineReport::selectStructure(Structure& structure)
{
	lstMineFacilities.setSelected(&structure);
}


void MineReport::clearSelected()
{
	lstMineFacilities.clearSelected();
	mSelectedFacility = nullptr;
}


void MineReport::fillLists()
{
	lstMineFacilities.clear();
	for (auto* mineFacility : mStructureManager.getStructures<MineFacility>())
	{
		lstMineFacilities.addItem(mineFacility);
		lstMineFacilities.last()->text = getStructureDescription(*mineFacility);
	}

	lstMineFacilities.setSelected(mSelectedFacility);
	mAvailableTrucks = getTruckAvailability();
}


void MineReport::refresh()
{
	onShowAll();
}


void MineReport::injectOreHaulRoutes(const OreHaulRoutes& oreHaulRoutes)
{
	mOreHaulRoutes = &oreHaulRoutes;
}


void MineReport::onResize()
{
	Control::onResize();

	const auto origin = area().startPoint();
	const auto centerX = area().center().x;
	const int leftWidth = centerX - origin.x - 24;

	int buttonX = origin.x + 16;
	for (auto button : {&btnShowAll, &btnShowActive, &btnShowIdle, &btnShowExhausted, &btnShowDisabled})
	{
		button->position({buttonX, origin.y + 14});
		buttonX += button->size().x + constants::MarginTight;
	}

	lstMineFacilities.position({origin.x + 16, origin.y + 148});
	lstMineFacilities.size({leftWidth, area().endPoint().y - (origin.y + 148) - 16});

	const auto buttonPositionX = area().endPoint().x - 172;
	btnIdle.position({buttonPositionX, origin.y + 58});
	btnDigNewLevel.position({buttonPositionX, origin.y + 90});
	btnTakeMeThere.position({buttonPositionX, origin.y + 122});
	btnAddTruck.position({buttonPositionX, origin.y + 154});
	btnRemoveTruck.position({buttonPositionX, origin.y + 186});
}


void MineReport::onVisibilityChange(bool visible)
{
	Report::onVisibilityChange(visible);

	onManagementButtonsVisibilityChange();
}


void MineReport::onManagementButtonsVisibilityChange()
{
	bool isVisible = visible() && mSelectedFacility;

	btnIdle.visible(isVisible);
	btnDigNewLevel.visible(isVisible);
	btnTakeMeThere.visible(isVisible);

	bool isTruckButtonVisible = isVisible &&
		!(mSelectedFacility->destroyed() || mSelectedFacility->underConstruction());

	btnAddTruck.visible(isTruckButtonVisible);
	btnRemoveTruck.visible(isTruckButtonVisible);
}


void MineReport::onFilterButtonClicked()
{
	btnShowAll.toggle(false);
	btnShowActive.toggle(false);
	btnShowIdle.toggle(false);
	btnShowExhausted.toggle(false);
	btnShowDisabled.toggle(false);
}


void MineReport::onShowAll()
{
	onFilterButtonClicked();
	btnShowAll.toggle(true);

	fillLists();
}


void MineReport::onShowActive()
{
	onFilterButtonClicked();
	btnShowActive.toggle(true);

	lstMineFacilities.clear();
	for (auto* mineFacility : mStructureManager.getStructures<MineFacility>())
	{
		if (mineFacility->operational() && !mineFacility->isIdle())
		{
			lstMineFacilities.addItem(mineFacility);
			lstMineFacilities.last()->text = getStructureDescription(*mineFacility);
		}
	}
	if (!lstMineFacilities.isEmpty()) { lstMineFacilities.selectedIndex(0); }
	mSelectedFacility = dynamic_cast<MineFacility*>(lstMineFacilities.selectedStructure());
	onManagementButtonsVisibilityChange();
}


void MineReport::onShowIdle()
{
	onFilterButtonClicked();
	btnShowIdle.toggle(true);

	lstMineFacilities.clear();
	for (auto* mineFacility : mStructureManager.getStructures<MineFacility>())
	{
		if (mineFacility->isIdle())
		{
			lstMineFacilities.addItem(mineFacility);
			lstMineFacilities.last()->text = getStructureDescription(*mineFacility);
		}
	}
	if (!lstMineFacilities.isEmpty()) { lstMineFacilities.selectedIndex(0); }
	mSelectedFacility = dynamic_cast<MineFacility*>(lstMineFacilities.selectedStructure());
	onManagementButtonsVisibilityChange();
}


void MineReport::onShowExhausted()
{
	onFilterButtonClicked();
	btnShowExhausted.toggle(true);

	lstMineFacilities.clear();
	for (auto* mineFacility : mStructureManager.getStructures<MineFacility>())
	{
		if (mineFacility->phase() == MineFacility::MinePhase::Exhausted)
		{
			lstMineFacilities.addItem(mineFacility);
			lstMineFacilities.last()->text = getStructureDescription(*mineFacility);
		}
	}
	if (!lstMineFacilities.isEmpty()) { lstMineFacilities.selectedIndex(0); }
	mSelectedFacility = dynamic_cast<MineFacility*>(lstMineFacilities.selectedStructure());
	onManagementButtonsVisibilityChange();
}


void MineReport::onShowDisabled()
{
	onFilterButtonClicked();
	btnShowDisabled.toggle(true);

	lstMineFacilities.clear();
	for (auto* mineFacility : mStructureManager.getStructures<MineFacility>())
	{
		if (mineFacility->disabled() || mineFacility->destroyed())
		{
			lstMineFacilities.addItem(mineFacility);
			lstMineFacilities.last()->text = getStructureDescription(*mineFacility);
		}
	}
	if (!lstMineFacilities.isEmpty()) { lstMineFacilities.selectedIndex(0); }
	mSelectedFacility = dynamic_cast<MineFacility*>(lstMineFacilities.selectedStructure());
	onManagementButtonsVisibilityChange();
}


void MineReport::onMineFacilitySelectionChange()
{
	mSelectedFacility = dynamic_cast<MineFacility*>(lstMineFacilities.selectedStructure());

	onManagementButtonsVisibilityChange();

	if (!mSelectedFacility) { return; }

	const auto& mineFacility = *mSelectedFacility;
	btnIdle.toggle(mineFacility.isIdle());
	btnIdle.enabled(mineFacility.isOperable());

	btnDigNewLevel.toggle(mineFacility.extending());
	btnDigNewLevel.text(mineFacility.nextExtendIsDeepCore() ? "Drill Deep Core" : "Dig New Level");
	btnDigNewLevel.enabled(mineFacility.canExtend() && (mineFacility.isOperable()));
}


void MineReport::onIdle()
{
	mSelectedFacility->forceIdle(btnIdle.isPressed());
}


void MineReport::onDigNewLevel()
{
	auto& mineFacility = *mSelectedFacility;
	mineFacility.extend();

	btnDigNewLevel.toggle(mineFacility.extending());
	btnDigNewLevel.enabled(mineFacility.canExtend());
}


void MineReport::onTakeMeThere()
{
	if (mSelectedFacility)
	{
		if (mTakeMeThereHandler) { mTakeMeThereHandler(mSelectedFacility); }
	}
}


void MineReport::onAddTruck()
{
	if (!mSelectedFacility) { return; }

	auto& mineFacility = *mSelectedFacility;

	if (mineFacility.assignedTrucks() == mineFacility.maxTruckCount()) { return; }

	if (pullTruckFromInventory())
	{
		mineFacility.addTruck();
		mAvailableTrucks = getTruckAvailability();
	}
}


void MineReport::onRemoveTruck()
{
	if (!mSelectedFacility) { return; }

	auto& mineFacility = *mSelectedFacility;

	if (mineFacility.assignedTrucks() == 1) { return; }

	if (pushTruckIntoInventory())
	{
		mineFacility.removeTruck();
		mAvailableTrucks = getTruckAvailability();
	}
}


int MineReport::drawMineFacilityPane(NAS2D::Renderer& renderer, const NAS2D::Point<int>& origin) const
{
	const int cardW = area().endPoint().x - origin.x - 16;
	const auto& mineFacility = *mSelectedFacility;
	const auto stateColor = mineFacility.disabled() || mineFacility.destroyed()
		? reportTheme::StatusDanger
		: mineFacility.isIdle()
			? reportTheme::StatusWarn
			: reportTheme::StatusGood;

	const int textLeft = origin.x + 16;
	const int textRight = btnAddTruck.position().x - 16;
	const int imageColumn = mineFacilityImage.size().x + 18;
	const int minTextWidth = fontBold.width("Total Haul Capacity") + 16 + font.width("0000");
	const bool showImage = textRight - textLeft >= imageColumn + minTextWidth;
	const int columnX = textLeft + (showImage ? imageColumn : 0);
	const int labelWidth = textRight - columnX;

	const int titleSpacing = fontMediumBold.height() + constants::MarginTight;
	const auto valueSpacing = NAS2D::Vector{0, std::max(font.height(), fontBold.height()) + constants::MarginTight};
	const auto statusOrigin = NAS2D::Point{columnX, origin.y + 56};
	const auto statusPosition = statusOrigin + NAS2D::Vector{0, titleSpacing};
	const auto trucksOrigin = statusPosition + NAS2D::Vector{0, titleSpacing + constants::Margin};
	const auto truckValueOrigin = trucksOrigin + NAS2D::Vector{0, titleSpacing};
	const auto routeOrigin = truckValueOrigin + valueSpacing * 2 + NAS2D::Vector{0, constants::Margin};
	const auto routeValueOrigin = routeOrigin + NAS2D::Vector{0, titleSpacing};
	const int bottom = routeValueOrigin.y + valueSpacing.y * 3 + 12;

	reportTheme::drawCard(renderer, {origin, {cardW, bottom - origin.y}}, stateColor);
	renderer.drawText(fontBigBold, getStructureDescription(mineFacility), NAS2D::Point{textLeft, origin.y + 10}, reportTheme::TextPrimary);
	if (showImage)
	{
		renderer.drawImage(mineFacilityImage, NAS2D::Point{textLeft, statusOrigin.y + 2});
	}

	renderer.drawText(fontMediumBold, "Status", statusOrigin, reportTheme::AccentCyan);
	const std::string statusText = mineFacility.isDeepCore() && !mineFacility.isIdle() && !mineFacility.extending()
		? "Deep Core Active"
		: mineFacility.extending() && mineFacility.nextExtendIsDeepCore()
			? "Drilling Deep Core"
			: mineFacility.stateDescription();
	renderer.drawText(fontMediumBold, statusText, statusPosition, stateColor);

	if (mineFacility.destroyed() || mineFacility.underConstruction())
	{
		return bottom;
	}

	renderer.drawText(fontMediumBold, "Trucks", trucksOrigin, reportTheme::AccentCyan);
	drawLabelAndValueRightJustify(
		truckValueOrigin,
		labelWidth,
		"Assigned to Facility",
		std::to_string(mineFacility.assignedTrucks()),
		reportTheme::TextPrimary
	);
	drawLabelAndValueRightJustify(
		truckValueOrigin + valueSpacing,
		labelWidth,
		"Available in Storage",
		std::to_string(mAvailableTrucks),
		reportTheme::TextSecondary
	);

	if (mineFacility.isOperable())
	{
		renderer.drawText(fontMediumBold, "Haul Route", routeOrigin, reportTheme::AccentCyan);
		drawHaulRoute(routeValueOrigin, labelWidth, valueSpacing);
	}
	return bottom;
}


void MineReport::drawHaulRoute(const NAS2D::Point<int>& routeValueOrigin, int labelWidth, NAS2D::Vector<int> valueSpacing) const
{
	const bool routeAvailable = mOreHaulRoutes->hasRoute(*mSelectedFacility);
	const bool smelterFull = !routeAvailable && mOreHaulRoutes->blockedBySmelterCapacity(*mSelectedFacility);
	drawLabelAndValueRightJustify(
		routeValueOrigin,
		labelWidth,
		"Available",
		routeAvailable ? "Yes" : (smelterFull ? "Smelter Full" : "No"),
		routeAvailable ? reportTheme::StatusGood : (smelterFull ? NAS2D::Color{242, 188, 78} : reportTheme::StatusDanger)
	);

	if (!routeAvailable)
	{
		return;
	}

	const auto routeCost = mOreHaulRoutes->getRouteCost(*mSelectedFacility);
	drawLabelAndValueRightJustify(
		routeValueOrigin + valueSpacing,
		labelWidth,
		"Cost",
		std::to_string(routeCost),
		reportTheme::TextSecondary
	);

	const auto oreHaulCapacity = mOreHaulRoutes->getOreHaulCapacity(*mSelectedFacility);
	drawLabelAndValueRightJustify(
		routeValueOrigin + valueSpacing * 2,
		labelWidth,
		"Total Haul Capacity",
		std::to_string(oreHaulCapacity * 4),
		reportTheme::TextPrimary
	);
}


void MineReport::drawOreProductionPane(NAS2D::Renderer& renderer, const NAS2D::Point<int>& origin) const
{
	const int cardW = area().endPoint().x - origin.x - 16;
	const int cardH = std::max(240, area().endPoint().y - origin.y - 16);
	reportTheme::drawCard(renderer, {{origin.x, origin.y}, {cardW, cardH}}, reportTheme::AccentCyan);

	const int innerX = origin.x + 16;
	const int panelWidth = cardW - 32;
	renderer.drawText(fontMediumBold, "Ore Vein Reserves", NAS2D::Point<int>{innerX, origin.y + 14}, reportTheme::TextPrimary);
	drawLabelRightJustify(NAS2D::Point<int>{innerX, origin.y + 14}, panelWidth, fontMediumBold, "Haul Capacity", reportTheme::AccentCyan);
	const auto lineY = origin.y + 18 + fontMediumBold.height();
	renderer.drawLine(NAS2D::Point<int>{innerX, lineY}, NAS2D::Point<int>{innerX + panelWidth, lineY}, reportTheme::DividerColor, 1);

	const auto& oreDeposit = mSelectedFacility->oreDeposit();
	const auto oreAvailable = oreDeposit.availableResources();
	const auto oreTotalYield = oreDeposit.totalYield();

	const auto oreHaulCapacity = mOreHaulRoutes->getOreHaulCapacity(*mSelectedFacility);

	int rowY = lineY + 14;
	const int barH = std::max(24, fontBold.height() + constants::MarginTight * 2);
	const auto progressBarSize = NAS2D::Vector<int>{panelWidth, barH};
	for (size_t i = 0; i < 4; ++i)
	{
		const NAS2D::Point<int> resourcePosition{innerX, rowY};
		renderer.drawSubImage(uiIcons, resourcePosition, ResourceImageRectsOre[i]);
		const auto resourceNameOffset = NAS2D::Vector{ResourceImageRectsOre[i].size.x + constants::MarginTight + 2, 0};
		renderer.drawText(fontBold, ResourceNamesOre[i], resourcePosition + resourceNameOffset, reportTheme::TextPrimary);
		drawLabelRightJustify(resourcePosition, panelWidth, font, std::to_string(oreHaulCapacity), reportTheme::TextSecondary);

		const auto resourceNameHeight = std::max(ResourceImageRectsOre[i].size.y, fontBold.height());
		const NAS2D::Point<int> progressBarPosition{innerX, rowY + resourceNameHeight + constants::MarginTight + 2};
		const NAS2D::Rectangle<int> progressBarArea{progressBarPosition, progressBarSize};
		const bool showInfinite = mSelectedFacility->isDeepCore() && (oreAvailable.resources[i] == 0);
		drawProgressBar(
			showInfinite ? oreTotalYield.resources[i] : oreAvailable.resources[i],
			oreTotalYield.resources[i],
			progressBarArea
		);

		const std::string str = showInfinite
			? std::string{"INF (Deep Core)"}
			: (std::to_string(oreAvailable.resources[i]) + " of " + std::to_string(oreTotalYield.resources[i]) + " Remaining");
		const auto strOffset = (progressBarSize - fontBold.size(str)) / 2;
		renderer.drawText(fontBold, str, progressBarPosition + strOffset, showInfinite ? NAS2D::Color{64, 204, 236} : reportTheme::TextPrimary);

		rowY += resourceNameHeight + barH + 22;
	}
}


void MineReport::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);
	ControlContainer::update();

	if (lstMineFacilities.isEmpty())
	{
		const auto origin = area().startPoint();
		renderer.drawText(
			fontMedium,
			"No matching mine facilities.",
			NAS2D::Point<int>{origin.x + 28, origin.y + 162},
			reportTheme::TextMuted
		);
	}
}


void MineReport::draw(NAS2D::Renderer& renderer) const
{
	const auto origin = area().startPoint();
	const int centerX = area().center().x;
	const int leftWidth = centerX - origin.x - 24;

	// Left-column Mining Overview KPI Card
	const auto mines = mStructureManager.getStructures<MineFacility>();
	int activeCount = 0;
	int idleCount = 0;
	for (const auto* m : mines)
	{
		if (m->operational() && !m->isIdle()) { ++activeCount; }
		else if (m->isIdle()) { ++idleCount; }
	}
	const NAS2D::Rectangle<int> kpiCard{{origin.x + 16, origin.y + 52}, {leftWidth, 84}};
	reportTheme::drawCard(renderer, kpiCard, reportTheme::StatusWarn);
	const int tileW = (leftWidth - 40) / 3;
	reportTheme::drawKpiTile(renderer, {{kpiCard.position.x + 12, kpiCard.position.y + 14}, {tileW, 56}}, font, fontMediumBold, "TOTAL MINES", std::to_string(mines.size()), reportTheme::TextPrimary);
	reportTheme::drawKpiTile(renderer, {{kpiCard.position.x + 20 + tileW, kpiCard.position.y + 14}, {tileW, 56}}, font, fontMediumBold, "ACTIVE / IDLE", std::to_string(activeCount) + " / " + std::to_string(idleCount), reportTheme::StatusGood);
	reportTheme::drawKpiTile(renderer, {{kpiCard.position.x + 28 + tileW * 2, kpiCard.position.y + 14}, {tileW, 56}}, font, fontMediumBold, "AVAIL. TRUCKS", std::to_string(mAvailableTrucks), reportTheme::AccentCyan);

	renderer.drawLine(
		NAS2D::Point<int>{centerX, origin.y + 12},
		NAS2D::Point<int>{centerX, area().endPoint().y - 12},
		reportTheme::DividerColor
	);

	if (mSelectedFacility)
	{
		const int facilityBottom = drawMineFacilityPane(renderer, NAS2D::Point<int>{centerX + 16, origin.y + 14});
		drawOreProductionPane(renderer, NAS2D::Point<int>{centerX + 16, facilityBottom + 14});
	}
	else
	{
		const int rightX = centerX + 16;
		const int rightW = area().endPoint().x - rightX - 16;
		reportTheme::drawEmptyStateCard(
			renderer,
			{{rightX, origin.y + 14}, {rightW, area().size.y - 30}},
			fontBigBold,
			fontMedium,
			mines.empty() ? "No Mine Facilities" : "No Matching Mines",
			{
				mines.empty()
					? "Deploy a RoboMiner onto a surface ore deposit inside Comm Range."
					: "Try switching filter tabs on the left to view other mines.",
				"- Trucks automatically haul ore from each Mine to the nearest Smelter.",
				"- Keep an unobstructed surface path around your Smelter and Mine.",
				"- Toggle the Truck Route overlay on the map to verify active haul paths.",
			},
			reportTheme::StatusWarn
		);
	}
}
