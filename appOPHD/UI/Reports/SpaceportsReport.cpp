#include "SpaceportsReport.h"

#include "ReportTheme.h"
#include "../../CacheFont.h"
#include "../../StructureManager.h"
#include "../../MapObjects/Structure.h"

#include <libOPHD/EnumStructureID.h>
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
	add(btnLaunchPayload, {RightContentX, 426});
}


SpaceportsReport::~SpaceportsReport()
{
}


void SpaceportsReport::injectSpaceProgram(
	const SpaceProgram& spaceProgram,
	const StorableResources& resources,
	const ResearchTracker& researchTracker,
	LaunchSatelliteDelegate launchSatelliteHandler,
	LaunchPayloadDelegate launchPayloadHandler,
	CloseReportsDelegate closeReportsHandler
)
{
	mSpaceProgram = &spaceProgram;
	mResources = &resources;
	mResearchTracker = &researchTracker;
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
	const auto canAfford = [this](const StorableResources& cost) {
		return mResources != nullptr && cost <= *mResources;
	};

	btnLaunchCommsat.enabled(hasOperationalMassDriver && canAfford(SpaceProgram::satelliteCost(SatelliteType::Commsat)));
	btnLaunchSolarSat.enabled(hasOperationalMassDriver && canAfford(SpaceProgram::satelliteCost(SatelliteType::SolarPowerSat)));
	btnLaunchSurveySat.enabled(hasOperationalMassDriver && canAfford(SpaceProgram::satelliteCost(SatelliteType::SurveySat)));

	const bool canLaunchPayload = hasOperationalMassDriver &&
		mSpaceProgram != nullptr &&
		mSpaceProgram->canLaunchOrbitalPayload(hasOperationalMassDriver) &&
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
		const bool orbitalUnlocked = hasTech(mResearchTracker, 6120);
		renderer.drawText(font, "No Mass Drivers constructed yet.", NAS2D::Point<int>{origin.x + LeftMargin + 12, origin.y + ListTop + 16}, reportTheme::TextSecondary);
		renderer.drawText(
			font,
			orbitalUnlocked ? "Build one from the surface menu." : "Research Orbital Mechanics first.",
			NAS2D::Point<int>{origin.x + LeftMargin + 12, origin.y + ListTop + 38},
			reportTheme::StatusWarn
		);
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
	btnLaunchPayload.position({rightX, origin.y + 426});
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

	// Satellite 1: Commsat
	renderer.drawText(fontBold, "Commsat - Cost: " + formatCost(SpaceProgram::satelliteCost(SatelliteType::Commsat)), NAS2D::Point<int>{rightX, origin.y + 140}, reportTheme::TextPrimary);
	renderer.drawText(font, std::string{SpaceProgram::satelliteDescription(SatelliteType::Commsat)}, NAS2D::Point<int>{rightX + 224, origin.y + 169}, reportTheme::TextSecondary);

	// Satellite 2: Solar PowerSat
	renderer.drawText(fontBold, "Solar PowerSat - Cost: " + formatCost(SpaceProgram::satelliteCost(SatelliteType::SolarPowerSat)), NAS2D::Point<int>{rightX, origin.y + 214}, reportTheme::TextPrimary);
	renderer.drawText(font, std::string{SpaceProgram::satelliteDescription(SatelliteType::SolarPowerSat)}, NAS2D::Point<int>{rightX + 224, origin.y + 243}, reportTheme::TextSecondary);

	// Satellite 3: Survey Satellite
	renderer.drawText(fontBold, "Survey Satellite - Cost: " + formatCost(SpaceProgram::satelliteCost(SatelliteType::SurveySat)), NAS2D::Point<int>{rightX, origin.y + 288}, reportTheme::TextPrimary);
	renderer.drawText(font, std::string{SpaceProgram::satelliteDescription(SatelliteType::SurveySat)}, NAS2D::Point<int>{rightX + 224, origin.y + 317}, reportTheme::TextSecondary);

	// Card 2: Victory payload launch section
	const NAS2D::Rectangle<int> payloadCardRect{{cardX, origin.y + 368}, {cardW, 134}};
	reportTheme::drawCard(renderer, payloadCardRect, reportTheme::AccentCyan);
	renderer.drawText(fontMediumBold, "Final Mission: Orbital Colony Payload", NAS2D::Point<int>{rightX, origin.y + 382}, reportTheme::TextPrimary);
	renderer.drawText(font, "Cost: " + formatCost(SpaceProgram::orbitalColonyPayloadCost()) + "   |   Requires: 1+ operational Mass Driver & 1+ satellite in orbit", NAS2D::Point<int>{rightX, origin.y + 404}, reportTheme::TextSecondary);

	if (mSpaceProgram && mSpaceProgram->victoryAchieved)
	{
		renderer.drawText(
			fontMediumBold,
			"VICTORY ACHIEVED on Turn " + std::to_string(mSpaceProgram->victoryTurn) + "! Total launches: " + std::to_string(mSpaceProgram->totalLaunches),
			NAS2D::Point<int>{rightX, origin.y + 474},
			reportTheme::StatusGood
		);
	}
	else if (mSpaceProgram)
	{
		renderer.drawText(
			font,
			"Total launches completed: " + std::to_string(mSpaceProgram->totalLaunches) + "  |  Satellites in orbit: " + std::to_string(mSpaceProgram->totalSatellites()),
			NAS2D::Point<int>{rightX, origin.y + 474},
			reportTheme::TextSecondary
		);
	}
}
