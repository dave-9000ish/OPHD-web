// ==================================================================================
// = This file implements the functions that handle drawing HUD overlays.
// ==================================================================================

#include "MapViewState.h"
#include "ColonyShip.h"

#include "../StructureCatalog.h"
#include "../StructureManager.h"
#include "../UI/DetailMap.h"
#include "../UI/NavControl.h"
#include "../Constants/UiConstants.h"
#include "../MapObjects/Structures/SeedLander.h"
#include "../MapObjects/RobotTypeIndex.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/MapObjects/StructureType.h>

#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <cmath>
#include <string>


extern NAS2D::Point<int> MOUSE_COORDS;


void MapViewState::drawSystemButton() const
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();

	auto position = NAS2D::Point{renderer.size().x - 80, constants::MarginTight};
	constexpr auto textOffset = NAS2D::Vector{constants::ResourceIconSize + constants::Margin, 3 - constants::MarginTight};

	const auto drawIcon = [&renderer, &icons = mUiIcons, height = mResourceInfoBar.size().y](NAS2D::Point<int> iconPosition, NAS2D::Rectangle<int> imageRect)
	{
		const auto imageOffset = NAS2D::Vector{0, (height - imageRect.size.y - 1) / 2};
		renderer.drawSubImage(icons, iconPosition + imageOffset, imageRect);
	};

	// Turns
	const auto turnImageRect = NAS2D::Rectangle<int>{{128, 0}, {constants::ResourceIconSize, constants::ResourceIconSize}};
	drawIcon(position, turnImageRect);
	const auto& font = Control::getDefaultFont();
	renderer.drawText(font, std::to_string(mTurnCount), position + textOffset, NAS2D::Color::White);

	// Colony ship de-orbit countdown
	int rightEdgeX = position.x - constants::Margin * 2;
	if (!mColonyShip.crashed() && (mColonyShip.colonistLanders() > 0 || mColonyShip.cargoLanders() > 0))
	{
		const int turnsLeft = mColonyShip.turnsOfManeuveringFuel();
		const auto orbitText = "Orbit: " + std::to_string(turnsLeft) + (turnsLeft == 1 ? " turn" : " turns");
		const auto orbitColor = (turnsLeft <= 5) ? NAS2D::Color::Red : (turnsLeft <= 10) ? NAS2D::Color{242, 188, 78} : NAS2D::Color::White;
		const auto orbitWidth = font.width(orbitText);
		const auto orbitPosition = NAS2D::Point{rightEdgeX - orbitWidth, position.y};
		renderer.drawText(font, orbitText, orbitPosition + NAS2D::Vector{0, textOffset.y}, orbitColor);
		mTooltipColonyShipOrbit.area({orbitPosition, {orbitWidth, mResourceInfoBar.size().y}});
		rightEdgeX = orbitPosition.x - constants::Margin * 2;
	}
	else
	{
		mTooltipColonyShipOrbit.area({{0, 0}, {0, 0}});
	}

	// Quick-access HUD pills
	const int pillHeight = mResourceInfoBar.size().y - 2;
	const int pillY = 1;
	const auto drawPill = [&](const std::string& label, const NAS2D::Color& accent, const NAS2D::Color& textColor, NAS2D::Rectangle<int>& outRect)
	{
		const int pillW = font.width(label) + 10;
		const int pillX = rightEdgeX - pillW;
		if (pillX < 742)
		{
			outRect = {{0, 0}, {0, 0}};
			return;
		}
		outRect = {{pillX, pillY}, {pillW, pillHeight}};
		const bool hovered = outRect.contains(MOUSE_COORDS);
		renderer.drawBoxFilled(outRect, hovered ? NAS2D::Color{34, 48, 66} : NAS2D::Color{24, 32, 44});
		renderer.drawBox(outRect, hovered ? accent : NAS2D::Color{52, 68, 88});
		renderer.drawText(
			font,
			label,
			NAS2D::Point<int>{pillX + 5, pillY + (pillHeight - font.height()) / 2},
			hovered ? NAS2D::Color::White : textColor
		);
		rightEdgeX = pillX - 4;
	};

	drawPill("Guide [H]", NAS2D::Color{64, 204, 236}, NAS2D::Color{185, 205, 225}, mHudGuideRect);
	drawPill("Goals [O]", NAS2D::Color{82, 224, 146}, NAS2D::Color{185, 230, 200}, mHudGoalsRect);
	drawPill("Reports [F1]", NAS2D::Color{64, 204, 236}, NAS2D::Color{215, 230, 245}, mHudReportsRect);
	if (mStructureManager.hasCommandCenter())
	{
		drawPill("CC [C]", NAS2D::Color{242, 188, 78}, NAS2D::Color{245, 225, 175}, mHudCommandCenterRect);
	}
	else if (!mStructureManager.getStructures<SeedLander>().empty())
	{
		drawPill("Lander [C]", NAS2D::Color{242, 188, 78}, NAS2D::Color{245, 225, 175}, mHudCommandCenterRect);
	}
	else
	{
		mHudCommandCenterRect = {{0, 0}, {0, 0}};
	}

	const int stdLabs = mStructureManager.operationalCount(StructureID::Laboratory);
	const int hotLabs = mStructureManager.operationalCount(StructureID::HotLaboratory);
	if (stdLabs > 0 || hotLabs > 0)
	{
		const auto activeStd = mResearchTracker.activeResearch(LabType::Standard);
		const auto activeHot = mResearchTracker.activeResearch(LabType::Hot);
		const bool anyIdle = (stdLabs > 0 && !activeStd) || (hotLabs > 0 && !activeHot);
		if (anyIdle)
		{
			drawPill("Lab: Idle", NAS2D::Color{242, 188, 78}, NAS2D::Color{242, 188, 78}, mHudResearchRect);
		}
		else
		{
			const auto activeId = activeStd ? *activeStd : *activeHot;
			const auto& tech = mTechnologyReader.technologyFromId(activeId);
			const int progress = mResearchTracker.isInProgress(tech.id) ? mResearchTracker.researchProgress(tech.id).progress : 0;
			drawPill(
				"Tech: " + std::to_string(progress) + "/" + std::to_string(tech.cost),
				NAS2D::Color{64, 204, 236},
				NAS2D::Color{64, 204, 236},
				mHudResearchRect
			);
		}
	}
	else
	{
		mHudResearchRect = {{0, 0}, {0, 0}};
	}

	position = mTooltipSystemButton.area().position + NAS2D::Vector{constants::MarginTight, constants::MarginTight};
	bool isMouseInMenu = mTooltipSystemButton.area().contains(MOUSE_COORDS);
	int menuGearHighlightOffsetX = isMouseInMenu ? 144 : 128;
	const auto menuImageRect = NAS2D::Rectangle<int>{{menuGearHighlightOffsetX, 32}, {constants::ResourceIconSize, constants::ResourceIconSize}};
	drawIcon(position, menuImageRect);
}


void MapViewState::drawPlacementBanner(NAS2D::Renderer& renderer) const
{
	if (modalUiElementDisplayed() || !mMapObjectPicker.isInserting())
	{
		return;
	}

	const auto& font = Control::getDefaultFont();
	std::string text;
	NAS2D::Color accent{64, 204, 236};
	NAS2D::Color textColor{235, 242, 250};

	if (mMapObjectPicker.isInsertingTube())
	{
		text = "Placing Tube - Connects structures to Command Center   |   LMB: Place   |   RMB / Esc: Cancel";
	}
	else if (mMapObjectPicker.isInsertingRobot())
	{
		const auto robotType = mMapObjectPicker.selectedRobotIndex();
		std::string robotName = "Robot";
		std::string roleTip = "Select a valid tile to deploy";
		switch (robotType)
		{
		case RobotTypeIndex::Miner:
			robotName = "RoboMiner";
			roleTip = "Build Mine on surface ore deposit in Comm Range";
			break;
		case RobotTypeIndex::Digger:
			robotName = "RoboDigger";
			roleTip = "Excavate cavern / dig Air Shaft";
			break;
		case RobotTypeIndex::Dozer:
			robotName = "RoboDozer";
			roleTip = "Clear terrain or salvage structures";
			break;
		default:
			break;
		}
		text = "Deploy " + robotName + " - " + roleTip + "   |   LMB: Deploy   |   RMB / Esc: Cancel";
		accent = NAS2D::Color{82, 224, 146};
	}
	else if (mMapObjectPicker.isInsertingStructure())
	{
		const auto id = mMapObjectPicker.selectedStructureId();
		if (id == StructureID::None || id == StructureID::Tube)
		{
			return;
		}

		const auto& type = StructureCatalog::getType(id);
		const auto adjustedCost = mResearchEffects.applyStructureCost(type.buildCost);
		const bool canAfford = adjustedCost <= mResourcesCount;
		if (!canAfford)
		{
			accent = NAS2D::Color{238, 92, 92};
		}

		text = type.name +
			"   |   Cost CM:" + std::to_string(adjustedCost.resources[0]) +
			" CN:" + std::to_string(adjustedCost.resources[1]) +
			" RM:" + std::to_string(adjustedCost.resources[2]) +
			" RN:" + std::to_string(adjustedCost.resources[3]);

		if (type.energyProduced > 0)
		{
			text += "   |   Power: +" + std::to_string(type.energyProduced);
		}
		else if (type.energyRequired > 0)
		{
			text += "   |   Power: -" + std::to_string(type.energyRequired);
		}

		if (type.populationRequirements.workers > 0 || type.populationRequirements.scientists > 0)
		{
			text += "   |   Staff:";
			if (type.populationRequirements.workers > 0) { text += " " + std::to_string(type.populationRequirements.workers) + "W"; }
			if (type.populationRequirements.scientists > 0) { text += " " + std::to_string(type.populationRequirements.scientists) + "S"; }
		}

		if (type.turnsToBuild > 0)
		{
			text += "   |   Build: " + std::to_string(type.turnsToBuild) + (type.turnsToBuild == 1 ? " turn" : " turns");
		}

		text += "   |   LMB: Place | RMB/Esc: Cancel";
	}
	else
	{
		return;
	}

	const int bannerW = std::min(renderer.size().x - 24, font.width(text) + 28);
	const int bannerH = 34;
	const int bannerX = (renderer.size().x - bannerW) / 2;
	const int bannerY = mBottomUiRect.position.y - bannerH - 8;

	const NAS2D::Rectangle<int> rect{{bannerX, bannerY}, {bannerW, bannerH}};
	renderer.drawBoxFilled(rect, NAS2D::Color{18, 24, 34, 238});
	renderer.drawBox(rect, NAS2D::Color{48, 62, 82});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{rect.position, {rect.size.x, 2}}, accent);
	renderer.drawText(font, text, NAS2D::Point<int>{bannerX + 14, bannerY + (bannerH - font.height()) / 2 + 1}, textColor);
}


void MapViewState::drawZoomControl(NAS2D::Renderer& renderer) const
{
	const auto& font = Control::getDefaultFont();
	constexpr int totalW = 104;
	constexpr int btnW = 26;
	constexpr int height = 22;
	const int x = mNavControl->area().endPoint().x - totalW - constants::Margin;
	const int y = mNavControl->position().y - height - 4;

	mHudZoomOutRect = {{x, y}, {btnW, height}};
	mHudZoomResetRect = {{x + btnW, y}, {totalW - btnW * 2, height}};
	mHudZoomInRect = {{x + totalW - btnW, y}, {btnW, height}};

	const auto drawSegment = [&](const NAS2D::Rectangle<int>& rect, const std::string& label, const NAS2D::Color& textColor)
	{
		const bool hovered = rect.contains(MOUSE_COORDS);
		renderer.drawBoxFilled(rect, hovered ? NAS2D::Color{34, 48, 66} : NAS2D::Color{18, 24, 34, 232});
		renderer.drawBox(rect, hovered ? NAS2D::Color{64, 204, 236} : NAS2D::Color{48, 62, 82});
		const int tx = rect.position.x + (rect.size.x - font.width(label)) / 2;
		const int ty = rect.position.y + (rect.size.y - font.height()) / 2;
		renderer.drawText(font, label, NAS2D::Point<int>{tx, ty}, hovered ? NAS2D::Color::White : textColor);
	};

	const int pct = static_cast<int>(std::lround(mDetailMap->zoom() * 100.0f));
	const auto pctColor = (pct == 100) ? NAS2D::Color{215, 228, 242} : NAS2D::Color{64, 204, 236};
	drawSegment(mHudZoomOutRect, "-", NAS2D::Color{215, 228, 242});
	drawSegment(mHudZoomResetRect, std::to_string(pct) + "%", pctColor);
	drawSegment(mHudZoomInRect, "+", NAS2D::Color{215, 228, 242});
}
