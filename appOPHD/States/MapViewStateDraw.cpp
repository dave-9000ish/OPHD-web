// ==================================================================================
// = This file implements the functions that handle drawing HUD overlays.
// ==================================================================================

#include "MapViewState.h"
#include "ColonyShip.h"

#include "../CacheFont.h"
#include "../CacheImage.h"
#include "../Map/MapView.h"
#include "../StructureCatalog.h"
#include "../StructureManager.h"
#include "../UI/DetailMap.h"
#include "../UI/NavControl.h"
#include "../Constants/UiConstants.h"
#include "../MapObjects/Structures/SeedLander.h"
#include "../MapObjects/Structures/ResearchFacility.h"
#include "../MapObjects/RobotTypeIndex.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/MapObjects/StructureType.h>

#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Resource/Sprite.h>

#include <algorithm>
#include <cmath>
#include <string>


extern NAS2D::Point<int> MOUSE_COORDS;


namespace
{
	std::string structurePreviewSummary(StructureID id, const std::string& fallback)
	{
		switch (id)
		{
		case StructureID::Agridome: return "Produces food (+10/t, cap 1000)";
		case StructureID::Chap: return "Life support & air for connected grid";
		case StructureID::CommTower: return "Extends robot remote comm range";
		case StructureID::Smelter: return "Refines raw ore from Mine haul trucks";
		case StructureID::SolarPanel1: return "Clean baseline surface power";
		case StructureID::StorageTanks: return "Stores refined metals & minerals";
		case StructureID::Warehouse: return "Stores goods & overflow robots";
		case StructureID::SurfaceFactory: return "Builds field Robots & Haul Trucks";
		case StructureID::RobotCommand: return "+10 Robot Command slots (base: 3)";
		case StructureID::MaintenanceFacility: return "Repairs structures (crew 1-10)";
		case StructureID::SurfacePolice:
		case StructureID::UndergroundPolice: return "Reduces nearby crime & morale hit";
		case StructureID::Road: return "Speeds up Mine-to-Smelter trucks";
		case StructureID::HotLaboratory: return "Hot research (+3 pts/t; stacks)";
		case StructureID::Laboratory: return "Standard research (+3 pts/t; stacks)";
		case StructureID::Recycling: return "Processes residential biowaste";
		case StructureID::FusionReactor: return "High-output endgame power plant";
		case StructureID::SolarPlant: return "Receiver for orbital Solar PowerSats";
		case StructureID::MassDriver: return "Launches satellites & colony payload";
		case StructureID::AtmosphereProcessor: return "Thickens atmosphere & terraforms world";
		case StructureID::Residence: return "Underground housing for 50 colonists";
		case StructureID::UndergroundFactory: return "Makes Clothing, Medicine & Parts";
		case StructureID::Park: return "Steady passive morale boost";
		case StructureID::RedLightDistrict: return "Morale boost (raises local crime)";
		case StructureID::RecreationCenter: return "Strong clean morale boost";
		case StructureID::Nursery: return "Boosts colony birth rate";
		case StructureID::MedicalCenter: return "Lowers mortality & crisis losses";
		case StructureID::University: return "Trains Workers & Scientists";
		case StructureID::Commercial: return "Consumes Clothing for morale";
		default: return fallback;
		}
	}
}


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
		auto orbitText = "Orbit: " + std::to_string(turnsLeft);
		if (rightEdgeX - font.width(orbitText + " turns") >= 830)
		{
			orbitText += turnsLeft == 1 ? " turn" : " turns";
		}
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
		if (pillX < 824)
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
		const auto hasRemainingForLab = [&](LabType labType) -> bool
		{
			for (const auto& category : mTechnologyReader.categories())
			{
				for (const auto& tech : category.technologies)
				{
					if (tech.labType == labType && !mResearchTracker.isCompleted(tech.id))
					{
						return true;
					}
				}
			}
			return false;
		};

		const auto cleanTechName = [](const std::string& name) -> std::string
		{
			return (name == "Oribtal Mechanics") ? "Orbital Mechanics" : name;
		};

		int stdPts = 0;
		int hotPts = 0;
		for (const auto* lab : mStructureManager.getStructures<ResearchFacility>())
		{
			stdPts += lab->regularResearchProduced();
			hotPts += lab->hotResearchProduced();
		}
		if (mResearchEffects.researchSpeedBonus > 0.0f)
		{
			if (stdPts > 0) { stdPts = std::max(stdPts + 1, static_cast<int>(std::lround(static_cast<float>(stdPts) * (1.0f + mResearchEffects.researchSpeedBonus)))); }
			if (hotPts > 0) { hotPts = std::max(hotPts + 1, static_cast<int>(std::lround(static_cast<float>(hotPts) * (1.0f + mResearchEffects.researchSpeedBonus)))); }
		}

		struct LabSummary
		{
			std::string shortText;
			std::string detailLine;
			bool isIdle{false};
			bool isBasicScience{false};
		};

		const auto describeLab = [&](LabType labType, const std::string& tag, const std::string& fullLabel, int count, int pts) -> LabSummary
		{
			LabSummary info{};
			const auto activeId = mResearchTracker.activeResearch(labType);
			if (activeId)
			{
				const auto& tech = mTechnologyReader.technologyFromId(*activeId);
				const int progress = mResearchTracker.isInProgress(tech.id) ? mResearchTracker.researchProgress(tech.id).progress : 0;
				const int rem = std::max(0, tech.cost - progress);
				const int eta = (pts > 0) ? ((rem + pts - 1) / pts) : 0;
				info.shortText = tag + " " + std::to_string(progress) + "/" + std::to_string(tech.cost);
				info.detailLine = fullLabel + " (" + std::to_string(count) + ", +" + std::to_string(pts) + "/t): " +
					cleanTechName(tech.name) + " (" + std::to_string(progress) + "/" + std::to_string(tech.cost) +
					(eta > 0 ? ", ~" + std::to_string(eta) + "t)" : ")");
			}
			else if (!hasRemainingForLab(labType))
			{
				const int prog = mResearchTracker.basicScienceProgress(labType);
				const int cycle = mResearchTracker.basicScienceCycles(labType) + 1;
				const int cycleCost = mResearchTracker.basicScienceCycleCost(labType);
				info.isBasicScience = true;
				info.shortText = tag + " Sci " + std::to_string(prog) + "/" + std::to_string(cycleCost);
				info.detailLine = fullLabel + " (" + std::to_string(count) + ", +" + std::to_string(pts) + "/t): Basic Science (Cycle #" +
					std::to_string(cycle) + ", " + std::to_string(prog) + "/" + std::to_string(cycleCost) + ")";
			}
			else
			{
				info.isIdle = true;
				info.shortText = tag + " Idle";
				info.detailLine = fullLabel + " (" + std::to_string(count) + ", +" + std::to_string(pts) + "/t): Idle (click to select)";
			}
			return info;
		};

		const bool hasStd = stdLabs > 0;
		const bool hasHot = hotLabs > 0;
		const LabSummary stdInfo = hasStd ? describeLab(LabType::Standard, "Std", "Standard Labs", stdLabs, stdPts) : LabSummary{};
		const LabSummary hotInfo = hasHot ? describeLab(LabType::Hot, "Hot", "Hot Labs", hotLabs, hotPts) : LabSummary{};

		std::string pillText;
		if (hasStd && hasHot)
		{
			pillText = stdInfo.shortText + " | " + hotInfo.shortText;
		}
		else if (hasStd)
		{
			pillText = stdInfo.shortText;
		}
		else
		{
			pillText = hotInfo.shortText;
		}

		const bool anyIdle = (hasStd && stdInfo.isIdle) || (hasHot && hotInfo.isIdle);
		const bool anyActiveTech = (hasStd && !stdInfo.isIdle && !stdInfo.isBasicScience) || (hasHot && !hotInfo.isIdle && !hotInfo.isBasicScience);
		const NAS2D::Color pillColor = anyIdle
			? NAS2D::Color{242, 188, 78}
			: (anyActiveTech ? NAS2D::Color{64, 204, 236} : NAS2D::Color{82, 224, 146});

		drawPill(pillText, pillColor, pillColor, mHudResearchRect);

		if (mHudResearchRect.size.x > 0 && mHudResearchRect.contains(MOUSE_COORDS) && !modalUiElementDisplayed())
		{
			const auto& boldFont = getFontBold();
			std::vector<std::pair<std::string, NAS2D::Color>> lines;
			if (hasStd)
			{
				const auto col = stdInfo.isIdle ? NAS2D::Color{242, 188, 78} : (stdInfo.isBasicScience ? NAS2D::Color{82, 224, 146} : NAS2D::Color{225, 236, 248});
				lines.emplace_back(stdInfo.detailLine, col);
			}
			if (hasHot)
			{
				const auto col = hotInfo.isIdle ? NAS2D::Color{242, 188, 78} : (hotInfo.isBasicScience ? NAS2D::Color{82, 224, 146} : NAS2D::Color{225, 236, 248});
				lines.emplace_back(hotInfo.detailLine, col);
			}
			const std::string footer = "Click to open Research Tree [F1]";
			int maxW = std::max(boldFont.width("Active Research"), font.width(footer));
			for (const auto& [txt, _] : lines)
			{
				maxW = std::max(maxW, font.width(txt));
			}
			const int pad = 10;
			const int boxW = maxW + pad * 2;
			const int lineH = font.height() + 4;
			const int boxH = pad * 2 + boldFont.height() + 4 + static_cast<int>(lines.size()) * lineH + 4 + font.height();
			const int boxX = std::clamp(mHudResearchRect.position.x, 8, std::max(8, renderer.size().x - boxW - 8));
			const int boxY = mResourceInfoBar.size().y + 4;
			const NAS2D::Rectangle<int> tipRect{{boxX, boxY}, {boxW, boxH}};

			renderer.drawBoxFilled(tipRect, NAS2D::Color{14, 20, 30, 245});
			renderer.drawBox(tipRect, NAS2D::Color{56, 74, 96});
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{tipRect.position, {tipRect.size.x, 2}}, pillColor);

			int ty = boxY + pad;
			renderer.drawText(boldFont, "Active Research", NAS2D::Point<int>{boxX + pad, ty}, pillColor);
			ty += boldFont.height() + 4;
			for (const auto& [txt, col] : lines)
			{
				renderer.drawText(font, txt, NAS2D::Point<int>{boxX + pad, ty}, col);
				ty += lineH;
			}
			ty += 4;
			renderer.drawText(font, footer, NAS2D::Point<int>{boxX + pad, ty}, NAS2D::Color{136, 156, 180});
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
	if (modalUiElementDisplayed())
	{
		return;
	}

	enum class PreviewKind { None, Structure, Tube, Robot };
	PreviewKind kind = PreviewKind::None;
	bool isSelected = false;
	StructureID structureId = StructureID::None;
	RobotTypeIndex robotType = RobotTypeIndex::None;

	if (const auto* hovered = mMapObjectPicker.structures().highlightedItem())
	{
		structureId = static_cast<StructureID>(hovered->meta);
		if (structureId != StructureID::None)
		{
			kind = PreviewKind::Structure;
			isSelected = mMapObjectPicker.isInsertingStructure() && mMapObjectPicker.selectedStructureId() == structureId;
		}
	}
	else if (mMapObjectPicker.tubes().highlightedItem() != nullptr)
	{
		kind = PreviewKind::Tube;
		isSelected = mMapObjectPicker.isInsertingTube();
	}
	else if (const auto* hoveredRobot = mMapObjectPicker.robots().highlightedItem())
	{
		robotType = static_cast<RobotTypeIndex>(hoveredRobot->meta);
		if (robotType != RobotTypeIndex::None)
		{
			kind = PreviewKind::Robot;
			isSelected = mMapObjectPicker.isInsertingRobot() && mMapObjectPicker.selectedRobotIndex() == robotType;
		}
	}
	else if (mMapObjectPicker.isInsertingTube())
	{
		kind = PreviewKind::Tube;
		isSelected = true;
	}
	else if (mMapObjectPicker.isInsertingRobot())
	{
		kind = PreviewKind::Robot;
		robotType = mMapObjectPicker.selectedRobotIndex();
		isSelected = true;
	}
	else if (mMapObjectPicker.isInsertingStructure())
	{
		const auto id = mMapObjectPicker.selectedStructureId();
		if (id == StructureID::Tube)
		{
			kind = PreviewKind::Tube;
			isSelected = true;
		}
		else if (id != StructureID::None)
		{
			kind = PreviewKind::Structure;
			structureId = id;
			isSelected = true;
		}
	}

	if (kind == PreviewKind::None)
	{
		return;
	}

	std::string name;
	std::string descLine;
	std::string costLine;
	std::string statsLine;
	std::string upkeepLine;
	std::string hintLine = isSelected
		? "Click tile to place  |  RMB / Esc: Cancel"
		: "Click to select";
	std::string spritePath;
	std::string spriteAction = "operational";
	NAS2D::Color accent{64, 204, 236};
	bool affordable = true;

	if (kind == PreviewKind::Tube)
	{
		name = "Tube";
		descLine = "Connects structures to Command Center";
		statsLine = "Required for power, air & resource flow";
		if (isSelected)
		{
			hintLine = "Click or Drag to place  |  RMB / Esc: Cancel";
		}
		spritePath = (mMapView->currentDepth() > 0) ? "structures/tubes_ug.sprite" : "structures/tubes.sprite";
		spriteAction = "operational";
	}
	else if (kind == PreviewKind::Robot)
	{
		accent = NAS2D::Color{82, 224, 146};
		spriteAction = "running";
		switch (robotType)
		{
		case RobotTypeIndex::Miner:
			name = "RoboMiner";
			descLine = "Establishes Mine Facility on surface ore";
			statsLine = "Requires surface deposit in Comm Range";
			spritePath = "robots/robominer.sprite";
			break;
		case RobotTypeIndex::Digger:
			name = "RoboDigger";
			descLine = "Excavates caverns & digs Air Shafts";
			statsLine = "Unlocks underground building levels";
			spritePath = "robots/robodigger.sprite";
			break;
		case RobotTypeIndex::Dozer:
			name = "RoboDozer";
			descLine = "Clears rough terrain & salvages ruins";
			statsLine = "Prepares tiles for construction";
			spritePath = "robots/robodozer.sprite";
			break;
		default:
			return;
		}
		if (isSelected)
		{
			hintLine = (robotType == RobotTypeIndex::Dozer)
				? "Click or Drag to clear tiles  |  RMB / Esc: Cancel"
				: "Click tile to deploy  |  RMB / Esc: Cancel";
		}
	}
	else if (kind == PreviewKind::Structure)
	{
		const auto& type = StructureCatalog::getType(structureId);
		const auto adjustedCost = mResearchEffects.applyStructureCost(type.buildCost);
		affordable = adjustedCost <= mResourcesCount;
		accent = affordable ? NAS2D::Color{64, 204, 236} : NAS2D::Color{238, 92, 92};
		name = type.name;
		descLine = structurePreviewSummary(structureId, type.description);
		costLine = "Cost  CM:" + std::to_string(adjustedCost.resources[0]) +
			"  CN:" + std::to_string(adjustedCost.resources[1]) +
			"  RM:" + std::to_string(adjustedCost.resources[2]) +
			"  RN:" + std::to_string(adjustedCost.resources[3]);

		if (type.energyProduced > 0)
		{
			statsLine = "Power: +" + std::to_string(type.energyProduced);
		}
		else if (type.energyRequired > 0)
		{
			statsLine = "Power: -" + std::to_string(type.energyRequired);
		}
		if (type.populationRequirements.workers > 0 || type.populationRequirements.scientists > 0)
		{
			if (!statsLine.empty()) { statsLine += "   "; }
			statsLine += "Staff:";
			if (type.populationRequirements.workers > 0) { statsLine += " " + std::to_string(type.populationRequirements.workers) + "W"; }
			if (type.populationRequirements.scientists > 0) { statsLine += " " + std::to_string(type.populationRequirements.scientists) + "S"; }
		}
		if (type.turnsToBuild > 0)
		{
			if (!statsLine.empty()) { statsLine += "   "; }
			statsLine += "Build: " + std::to_string(type.turnsToBuild) + "t";
		}
		if (!type.operationalCost.isEmpty())
		{
			std::string upkeep;
			const char* tags[4] = {"CM", "CN", "RM", "RN"};
			for (std::size_t i = 0; i < 4; ++i)
			{
				if (type.operationalCost.resources[i] > 0)
				{
					if (!upkeep.empty()) { upkeep += " "; }
					upkeep += std::to_string(type.operationalCost.resources[i]) + tags[i];
				}
			}
			upkeepLine = "Upkeep: " + upkeep + "/t";
		}
		if (!affordable)
		{
			hintLine = "Not enough resources";
		}
		else if (isSelected && structureId == StructureID::Road)
		{
			hintLine = "Click or Drag to place  |  RMB / Esc: Cancel";
		}
		spritePath = (mMapView->currentDepth() > 0 && !type.spritePathUnderground.empty())
			? type.spritePathUnderground
			: type.spritePath;
		spriteAction = "operational";
	}

	const auto& bodyFont = Control::getDefaultFont();
	const auto& boldFont = getFontBold();
	const auto& titleFont = getFontMediumBold();

	int maxLineW = titleFont.width(name);
	if (!descLine.empty()) { maxLineW = std::max(maxLineW, bodyFont.width(descLine)); }
	if (!costLine.empty()) { maxLineW = std::max(maxLineW, boldFont.width(costLine)); }
	if (!statsLine.empty()) { maxLineW = std::max(maxLineW, bodyFont.width(statsLine)); }
	if (!upkeepLine.empty()) { maxLineW = std::max(maxLineW, bodyFont.width(upkeepLine)); }
	maxLineW = std::max(maxLineW, bodyFont.width(hintLine));

	constexpr int minCardW = 456;
	const int maxCardW = std::max(minCardW, renderer.size().x - 20);
	const int cardW = std::clamp(std::max(minCardW, 152 + maxLineW + 16), minCardW, maxCardW);
	constexpr int cardH = 164;
	const int x = 10;
	const int y = mBottomUiRect.position.y - cardH - 8;
	const NAS2D::Rectangle<int> card{{x, y}, {cardW, cardH}};

	renderer.drawBoxFilled(card, NAS2D::Color{16, 22, 32, 240});
	renderer.drawBox(card, NAS2D::Color{50, 66, 88});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{card.position, {card.size.x, 3}}, accent);

	// Left isometric sprite pedestal
	const NAS2D::Rectangle<int> pedestal{{card.position.x + 8, card.position.y + 10}, {132, cardH - 20}};
	renderer.drawBoxFilled(pedestal, NAS2D::Color{11, 16, 24});
	renderer.drawBox(pedestal, NAS2D::Color{40, 54, 74});
	renderer.drawLine(
		NAS2D::Point<int>{pedestal.position.x + 10, pedestal.position.y + pedestal.size.y - 26},
		NAS2D::Point<int>{pedestal.endPoint().x - 10, pedestal.position.y + pedestal.size.y - 26},
		NAS2D::Color{28, 40, 56}
	);

	if (!spritePath.empty())
	{
		try
		{
			NAS2D::Sprite sprite{getAnimationSet(spritePath), spriteAction};
			const int spriteScale = (sprite.size().x >= 256) ? 2 : 1;
			const auto logicalSize = sprite.size() / spriteScale;
			const bool isFullTallSprite = (spritePath.find("mass_driver") != std::string::npos);
			const bool isFlatSprite = (logicalSize.y <= 64);
			float previewScale = 1.0f;
			int visualOffsetY = 0;
			if (!isFullTallSprite && !isFlatSprite)
			{
				if (kind == PreviewKind::Robot)
				{
					previewScale = 1.35f;
					visualOffsetY = -28;
				}
				else
				{
					previewScale = 1.20f;
					visualOffsetY = -22;
				}
			}

			const auto anchorOffset = (NAS2D::Point<int>{0, 0} - sprite.origin({0, 0})) / spriteScale;
			const auto topLeft = pedestal.position + (pedestal.size - logicalSize) / 2;
			renderer.clipRect(pedestal.inset(1).to<float>());
			if (previewScale > 1.01f || spriteScale > 1)
			{
				const auto screenSize = renderer.size().to<float>();
				const auto center = pedestal.center().to<float>();
				const auto orthoPos = NAS2D::Point<float>{
					center.x - center.x / previewScale,
					center.y - center.y / previewScale
				};
				const auto orthoSize = screenSize / previewScale;
				const float sf = static_cast<float>(spriteScale);
				renderer.setOrthoProjection({{orthoPos.x * sf, orthoPos.y * sf}, orthoSize * sf});
			}
			const auto drawPt = topLeft + anchorOffset + NAS2D::Vector<int>{0, visualOffsetY};
			sprite.draw({drawPt.x * spriteScale, drawPt.y * spriteScale});
			if (previewScale > 1.01f || spriteScale > 1)
			{
				renderer.setOrthoProjection({{0.0f, 0.0f}, renderer.size().to<float>()});
			}
			renderer.clipRectClear();
		}
		catch (...)
		{
			// Leave pedestal cleanly blank if a sprite asset is unavailable
		}
	}

	// Right specs column
	const int textX = card.position.x + 152;
	int textY = card.position.y + 9;

	renderer.drawText(titleFont, name, NAS2D::Point<int>{textX, textY}, NAS2D::Color{240, 246, 252});
	textY += titleFont.height() + 4;

	if (!descLine.empty())
	{
		renderer.drawText(bodyFont, descLine, NAS2D::Point<int>{textX, textY}, NAS2D::Color{170, 186, 206});
		textY += bodyFont.height() + 5;
	}

	if (!costLine.empty())
	{
		const auto costColor = affordable ? NAS2D::Color{220, 232, 244} : NAS2D::Color{244, 146, 146};
		renderer.drawText(boldFont, costLine, NAS2D::Point<int>{textX, textY}, costColor);
		textY += boldFont.height() + 4;
	}

	if (!statsLine.empty())
	{
		renderer.drawText(bodyFont, statsLine, NAS2D::Point<int>{textX, textY}, NAS2D::Color{185, 205, 224});
		textY += bodyFont.height() + 4;
	}

	if (!upkeepLine.empty())
	{
		renderer.drawText(bodyFont, upkeepLine, NAS2D::Point<int>{textX, textY}, NAS2D::Color{242, 188, 78});
		textY += bodyFont.height() + 6;
	}
	else if (!statsLine.empty())
	{
		textY += 2;
	}

	const int hintY = std::max(textY, card.endPoint().y - bodyFont.height() - 10);
	const auto hintColor = affordable ? NAS2D::Color{128, 148, 172} : NAS2D::Color{244, 146, 146};
	renderer.drawText(bodyFont, hintLine, NAS2D::Point<int>{textX, hintY}, hintColor);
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
