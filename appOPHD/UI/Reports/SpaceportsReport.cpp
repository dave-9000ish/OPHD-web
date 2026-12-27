#include "SpaceportsReport.h"

#include "ReportTheme.h"
#include "../../CacheFont.h"
#include "../../StructureManager.h"
#include "../../MapObjects/Structure.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/Population/PopulationModel.h>
#include <libOPHD/Technology/ResearchTracker.h>

#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <algorithm>
#include <string>


namespace
{
	constexpr int LeftMargin = 16;
	constexpr int ListWidth = 260;
	constexpr int ListTop = 98;
	constexpr int DividerX = 292;
	constexpr int CardX = 308;
	constexpr int RightContentX = 326;

	std::string formatCost(const StorableResources& cost)
	{
		return "CM:" + std::to_string(cost.resources[0]) +
			"  CN:" + std::to_string(cost.resources[1]) +
			"  RM:" + std::to_string(cost.resources[2]) +
			"  RN:" + std::to_string(cost.resources[3]);
	}

	bool hasTech(const ResearchTracker* tracker, int techId)
	{
		if (!tracker) { return false; }
		const auto& completed = tracker->completedResearch();
		for (const auto id : completed)
		{
			if (id == techId) { return true; }
		}
		return false;
	}
}


SpaceportsReport::SpaceportsReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler) :
	mStructureManager{structureManager},
	mTakeMeThereHandler{takeMeThereHandler},
	font{getFont()},
	fontBold{getFontBold()},
	fontMedium{getFontMedium()},
	fontMediumBold{getFontMediumBold()},
	fontBigBold{getFontHugeBold()},
	lstSpaceports{{this, &SpaceportsReport::onSelectionChange}},
	btnTakeMeThere{"Take Me There", {140, 26}, {this, &SpaceportsReport::onTakeMeThere}},
	btnLaunchCommsat{"Launch Commsat", {210, 28}, {this, &SpaceportsReport::onLaunchCommsat}},
	btnLaunchSolarSat{"Launch Solar PowerSat", {210, 28}, {this, &SpaceportsReport::onLaunchSolarPowerSat}},
	btnLaunchSurveySat{"Launch Survey Satellite", {210, 28}, {this, &SpaceportsReport::onLaunchSurveySat}},
	btnLaunchPayload{"FIRE MASS DRIVER - Launch Orbital Payload", {390, 38}, {this, &SpaceportsReport::onLaunchOrbitalPayload}}
{
	add(lstSpaceports, {LeftMargin, ListTop});
	add(btnTakeMeThere, {LeftMargin, 420});
	add(btnLaunchCommsat, {RightContentX, 162});
	add(btnLaunchSolarSat, {RightContentX, 236});
	add(btnLaunchSurveySat, {RightContentX, 310});
	add(btnLaunchPayload, {RightContentX, 504});
}


SpaceportsReport::~SpaceportsReport()
{
}


void SpaceportsReport::injectSpaceProgram(
	const SpaceProgram& spaceProgram,
	const StorableResources& resources,
	const ResearchTracker& researchTracker,
	const PopulationModel& populationModel,
	LaunchSatelliteDelegate launchSatelliteHandler,
	LaunchPayloadDelegate launchPayloadHandler,
	CloseReportsDelegate closeReportsHandler
)
{
	mSpaceProgram = &spaceProgram;
	mResources = &resources;
	mResearchTracker = &researchTracker;
	mPopulationModel = &populationModel;
	mLaunchSatelliteHandler = launchSatelliteHandler;
	mLaunchPayloadHandler = launchPayloadHandler;
	mCloseReportsHandler = closeReportsHandler;
	updateButtonStates();
}


bool SpaceportsReport::canView(const Structure& structure)
{
	return structure.structureId() == StructureID::MassDriver;
}


void SpaceportsReport::selectStructure(Structure& structure)
{
	if (!canView(structure)) { return; }
	lstSpaceports.setSelected(&structure);
	mSelectedStructure = &structure;
	updateButtonStates();
}


void SpaceportsReport::clearSelected()
{
	lstSpaceports.clearSelected();
	mSelectedStructure = nullptr;
	updateButtonStates();
}


void SpaceportsReport::fillLists()
{
	lstSpaceports.clear();
	for (auto* structure : mStructureManager.structureList(StructureID::MassDriver))
	{
		lstSpaceports.addItem(structure, structure->stateDescription());
	}
	updateButtonStates();
}


void SpaceportsReport::refresh()
{
	fillLists();
	updateButtonStates();
}


void SpaceportsReport::onVisibilityChange(bool visible)
{
	Report::onVisibilityChange(visible);
	if (visible)
	{
		refresh();
	}
}


void SpaceportsReport::onSelectionChange()
{
	mSelectedStructure = lstSpaceports.selectedStructure();
	updateButtonStates();
}


void SpaceportsReport::onTakeMeThere()
{
	if (mSelectedStructure && mTakeMeThereHandler)
	{
		mTakeMeThereHandler(mSelectedStructure);
	}
}


void SpaceportsReport::onLaunchCommsat()
{
	if (mLaunchSatelliteHandler)
	{
		mLaunchSatelliteHandler(SatelliteType::Commsat);
		updateButtonStates();
	}
}


void SpaceportsReport::onLaunchSolarPowerSat()
{
	if (mLaunchSatelliteHandler)
	{
		mLaunchSatelliteHandler(SatelliteType::SolarPowerSat);
		updateButtonStates();
	}
}


void SpaceportsReport::onLaunchSurveySat()
{
	if (mLaunchSatelliteHandler)
	{
		mLaunchSatelliteHandler(SatelliteType::SurveySat);
		updateButtonStates();
	}
}


void SpaceportsReport::onLaunchOrbitalPayload()
{
	if (mLaunchPayloadHandler)
	{
		mLaunchPayloadHandler();
		updateButtonStates();
		if (mSpaceProgram && mSpaceProgram->victoryAchieved && mCloseReportsHandler)
		{
			mCloseReportsHandler();
		}
	}
}


void SpaceportsReport::updateButtonStates()
{
	btnTakeMeThere.enabled(mSelectedStructure != nullptr);

	const bool hasOperationalMassDriver = mStructureManager.operationalCount(StructureID::MassDriver) > 0;
	const bool hasOperationalFusion = mStructureManager.operationalCount(StructureID::FusionReactor) > 0;
	const bool hasOrbitalArch = hasTech(mResearchTracker, SpaceProgram::TechIdOrbitalArchitecture);
	const int colonyPop = mPopulationModel ? static_cast<int>(mPopulationModel->getPopulations().size()) : 0;

	const auto canAfford = [this](const StorableResources& cost) {
		return mResources != nullptr && cost <= *mResources;
	};

	const auto canLaunchSat = [this, hasOperationalMassDriver, &canAfford](SatelliteType type) {
		return hasOperationalMassDriver &&
			hasTech(mResearchTracker, SpaceProgram::requiredTechForSatellite(type)) &&
			canAfford(SpaceProgram::satelliteCost(type));
	};

	btnLaunchCommsat.enabled(canLaunchSat(SatelliteType::Commsat));
	btnLaunchSolarSat.enabled(canLaunchSat(SatelliteType::SolarPowerSat));
	btnLaunchSurveySat.enabled(canLaunchSat(SatelliteType::SurveySat));

	const OrbitalPayloadRequirements requirements{
		hasOperationalMassDriver,
		hasOperationalFusion,
		hasOrbitalArch,
		colonyPop
	};
	const bool canLaunchPayload = mSpaceProgram != nullptr &&
		mSpaceProgram->canLaunchOrbitalPayload(requirements) &&
		canAfford(SpaceProgram::orbitalColonyPayloadCost());
	btnLaunchPayload.enabled(canLaunchPayload);
}


void SpaceportsReport::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);
	ControlContainer::update();

	if (mStructureManager.structureList(StructureID::MassDriver).empty())
	{
		const auto origin = area().startPoint();
		const bool massDriverUnlocked = hasTech(mResearchTracker, SpaceProgram::TechIdMassDriver);
		renderer.drawText(font, "No Mass Drivers constructed yet.", NAS2D::Point<int>{origin.x + LeftMargin + 12, origin.y + ListTop + 16}, reportTheme::TextSecondary);
		renderer.drawText(
			font,
			massDriverUnlocked ? "Build one from the surface menu." : "Research Electromagnetic Mass Driver",
			NAS2D::Point<int>{origin.x + LeftMargin + 12, origin.y + ListTop + 38},
			reportTheme::StatusWarn
		);
		if (!massDriverUnlocked)
		{
			renderer.drawText(
				font,
				"in the Astronomy tab (F1) first.",
				NAS2D::Point<int>{origin.x + LeftMargin + 12, origin.y + ListTop + 56},
				reportTheme::StatusWarn
			);
		}
	}
}


void SpaceportsReport::onResize()
{
	const auto origin = area().startPoint();
	const int listHeight = std::max(120, area().size.y - 156);

	lstSpaceports.position(origin + NAS2D::Vector{LeftMargin, ListTop});
	lstSpaceports.size({ListWidth, listHeight});

	btnTakeMeThere.position(origin + NAS2D::Vector{LeftMargin, ListTop + listHeight + 12});
	btnTakeMeThere.size({ListWidth, 28});

	const int rightX = origin.x + RightContentX;
	btnLaunchCommsat.position({rightX, origin.y + 162});
	btnLaunchSolarSat.position({rightX, origin.y + 236});
	btnLaunchSurveySat.position({rightX, origin.y + 310});
	btnLaunchPayload.position({rightX, origin.y + 504});
}


void SpaceportsReport::draw(NAS2D::Renderer& renderer) const
{
	const auto origin = area().startPoint();
	const int operationalCount = mStructureManager.operationalCount(StructureID::MassDriver);

	renderer.drawText(fontBigBold, "Space Ports & Mass Driver Control", NAS2D::Point<int>{origin.x + LeftMargin, origin.y + 12}, reportTheme::TextPrimary);
	if (mResources != nullptr)
	{
		const std::string stockpileText = "Stockpile: " + formatCost(*mResources);
		const int textX = area().endPoint().x - LeftMargin - font.width(stockpileText);
		renderer.drawText(font, stockpileText, NAS2D::Point<int>{textX, origin.y + 22}, reportTheme::AccentCyan);
	}
	renderer.drawLine(NAS2D::Point<int>{origin.x + LeftMargin, origin.y + 54}, NAS2D::Point<int>{area().endPoint().x - LeftMargin, origin.y + 54}, reportTheme::DividerColor);

	// Left column header
	renderer.drawText(fontMediumBold, "Mass Drivers", NAS2D::Point<int>{origin.x + LeftMargin, origin.y + 68}, reportTheme::TextPrimary);
	renderer.drawLine(
		NAS2D::Point<int>{origin.x + DividerX, origin.y + 66},
		NAS2D::Point<int>{origin.x + DividerX, area().endPoint().y - 16},
		reportTheme::DividerColor
	);

	// Right column cards
	const int cardX = origin.x + CardX;
	const int cardW = area().endPoint().x - cardX - LeftMargin;
	const int rightX = origin.x + RightContentX;

	// Card 1: Orbital Satellite Launches
	const NAS2D::Rectangle<int> satCardRect{{cardX, origin.y + 68}, {cardW, 286}};
	reportTheme::drawCard(renderer, satCardRect, operationalCount > 0 ? reportTheme::StatusGood : reportTheme::StatusWarn);

	const std::string mdStatus = operationalCount > 0
		? "Mass Driver Status: OPERATIONAL (" + std::to_string(operationalCount) + " online)"
		: "Mass Driver Status: OFFLINE (requires operational Mass Driver)";
	renderer.drawText(fontMediumBold, mdStatus, NAS2D::Point<int>{rightX, origin.y + 82}, operationalCount > 0 ? reportTheme::StatusGood : reportTheme::StatusWarn);
	renderer.drawText(fontMediumBold, "Orbital Satellite Launches", NAS2D::Point<int>{rightX, origin.y + 112}, reportTheme::TextPrimary);

	// Helper to render each satellite heading + lock badge
	const auto drawSatHeading = [&](SatelliteType type, const std::string& label, int y) {
		const bool unlocked = hasTech(mResearchTracker, SpaceProgram::requiredTechForSatellite(type));
		const std::string title = label + " - Cost: " + formatCost(SpaceProgram::satelliteCost(type));
		renderer.drawText(fontBold, title, NAS2D::Point<int>{rightX, origin.y + y}, reportTheme::TextPrimary);
		if (!unlocked)
		{
			const std::string lockText = "[Locked: Research " + std::string{SpaceProgram::requiredTechNameForSatellite(type)} + "]";
			renderer.drawText(font, lockText, NAS2D::Point<int>{rightX + fontBold.width(title) + 12, origin.y + y}, reportTheme::StatusWarn);
		}
	};

	// Satellite 1: Commsat
	drawSatHeading(SatelliteType::Commsat, "Commsat", 140);
	renderer.drawText(font, std::string{SpaceProgram::satelliteDescription(SatelliteType::Commsat)}, NAS2D::Point<int>{rightX + 224, origin.y + 169}, reportTheme::TextSecondary);

	// Satellite 2: Solar PowerSat
	drawSatHeading(SatelliteType::SolarPowerSat, "Solar PowerSat", 214);
	renderer.drawText(font, std::string{SpaceProgram::satelliteDescription(SatelliteType::SolarPowerSat)}, NAS2D::Point<int>{rightX + 224, origin.y + 243}, reportTheme::TextSecondary);

	// Satellite 3: Survey Satellite
	drawSatHeading(SatelliteType::SurveySat, "Survey Satellite", 288);
	renderer.drawText(font, std::string{SpaceProgram::satelliteDescription(SatelliteType::SurveySat)}, NAS2D::Point<int>{rightX + 224, origin.y + 317}, reportTheme::TextSecondary);

	// Card 2: Victory payload launch section
	const NAS2D::Rectangle<int> payloadCardRect{{cardX, origin.y + 368}, {cardW, 224}};
	reportTheme::drawCard(renderer, payloadCardRect, reportTheme::AccentCyan);
	renderer.drawText(fontMediumBold, "Final Mission: Orbital Colony Payload", NAS2D::Point<int>{rightX, origin.y + 382}, reportTheme::TextPrimary);
	renderer.drawText(font, "Cost: " + formatCost(SpaceProgram::orbitalColonyPayloadCost()), NAS2D::Point<int>{rightX, origin.y + 404}, reportTheme::AccentCyan);

	const bool hasFusion = mStructureManager.operationalCount(StructureID::FusionReactor) > 0;
	const bool hasOrbitalArch = hasTech(mResearchTracker, SpaceProgram::TechIdOrbitalArchitecture);
	const bool hasAllSats = mSpaceProgram != nullptr && mSpaceProgram->hasFullSatelliteNetwork();
	const int colonyPop = mPopulationModel ? static_cast<int>(mPopulationModel->getPopulations().size()) : 0;
	const bool hasPop = colonyPop >= SpaceProgram::MinVictoryPopulation;

	const auto drawReq = [&](int x, int y, bool ok, const std::string& label) {
		renderer.drawText(fontBold, ok ? "[OK]" : "[--]", NAS2D::Point<int>{x, y}, ok ? reportTheme::StatusGood : reportTheme::TextMuted);
		renderer.drawText(font, label, NAS2D::Point<int>{x + 36, y}, ok ? reportTheme::StatusGood : reportTheme::TextSecondary);
	};

	const int col2X = rightX + std::max(270, (cardW - 36) / 2);
	drawReq(rightX, origin.y + 430, hasOrbitalArch, "Orbital Colony Architecture tech");
	drawReq(col2X, origin.y + 430, operationalCount > 0, "Operational Mass Driver");
	drawReq(rightX, origin.y + 452, hasFusion, "Operational Fusion Reactor");
	drawReq(col2X, origin.y + 452, hasAllSats, "All 3 Satellite Types (Comm/Solar/Survey)");
	drawReq(rightX, origin.y + 474, hasPop, "Colony Population (" + std::to_string(colonyPop) + " / " + std::to_string(SpaceProgram::MinVictoryPopulation) + ")");

	const auto payloadCost = SpaceProgram::orbitalColonyPayloadCost();
	const bool hasResources = (mResources != nullptr) && (payloadCost <= *mResources);
	if (hasResources)
	{
		drawReq(col2X, origin.y + 474, true, "Refined Resources Ready");
	}
	else
	{
		std::string shortfall = "Short:";
		const char* tags[4] = {"CM", "CN", "RM", "RN"};
		for (std::size_t i = 0; i < 4; ++i)
		{
			const int have = mResources ? mResources->resources[i] : 0;
			const int diff = payloadCost.resources[i] - have;
			if (diff > 0)
			{
				shortfall += " " + std::string{tags[i]} + ":" + std::to_string(diff);
			}
		}
		renderer.drawText(fontBold, "[--]", NAS2D::Point<int>{col2X, origin.y + 474}, reportTheme::StatusWarn);
		renderer.drawText(font, shortfall, NAS2D::Point<int>{col2X + 36, origin.y + 474}, reportTheme::StatusWarn);
	}

	if (mSpaceProgram && mSpaceProgram->victoryAchieved)
	{
		renderer.drawText(
			fontMediumBold,
			"VICTORY ACHIEVED on Turn " + std::to_string(mSpaceProgram->victoryTurn) + "! Total launches: " + std::to_string(mSpaceProgram->totalLaunches),
			NAS2D::Point<int>{rightX, origin.y + 554},
			reportTheme::StatusGood
		);
	}
	else if (mSpaceProgram)
	{
		renderer.drawText(
			font,
			"Total launches completed: " + std::to_string(mSpaceProgram->totalLaunches) + "  |  Satellites in orbit: " + std::to_string(mSpaceProgram->totalSatellites()),
			NAS2D::Point<int>{rightX, origin.y + 554},
			reportTheme::TextSecondary
		);
	}
}
