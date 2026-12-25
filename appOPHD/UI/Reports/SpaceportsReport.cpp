#include "SpaceportsReport.h"

#include "../../CacheFont.h"
#include "../../Constants/UiConstants.h"
#include "../../StructureManager.h"
#include "../../MapObjects/Structure.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/Technology/ResearchTracker.h>

#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <string>


namespace
{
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
	add(lstSpaceports, {10, 62});
	add(btnTakeMeThere, {10, 420});
	add(btnLaunchCommsat, {360, 148});
	add(btnLaunchSolarSat, {360, 224});
	add(btnLaunchSurveySat, {360, 300});
	add(btnLaunchPayload, {360, 405});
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
		lstSpaceports.addItem(structure);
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
		renderer.drawText(font, "No Mass Drivers constructed yet.", NAS2D::Point<int>{origin.x + 28, origin.y + 112}, NAS2D::Color{200, 210, 220});
		renderer.drawText(
			font,
			orbitalUnlocked ? "Build one from the surface menu." : "Research Orbital Mechanics first.",
			NAS2D::Point<int>{origin.x + 28, origin.y + 134},
			NAS2D::Color{220, 190, 100}
		);
	}
}


void SpaceportsReport::onResize()
{
	const auto origin = area().startPoint();
	const int listWidth = 320;
	const int listHeight = area().size.y - 144;

	lstSpaceports.position(origin + NAS2D::Vector{16, 94});
	lstSpaceports.size({listWidth, listHeight});

	btnTakeMeThere.position(origin + NAS2D::Vector{16, 94 + listHeight + 10});

	const int rightX = origin.x + 368;
	btnLaunchCommsat.position({rightX, origin.y + 150});
	btnLaunchSolarSat.position({rightX, origin.y + 226});
	btnLaunchSurveySat.position({rightX, origin.y + 302});
	btnLaunchPayload.position({rightX, origin.y + 408});
}


void SpaceportsReport::draw(NAS2D::Renderer& renderer) const
{
	const auto origin = area().startPoint();
	const int operationalCount = mStructureManager.operationalCount(StructureID::MassDriver);

	renderer.drawText(fontBigBold, "Space Ports & Mass Driver Control", origin + NAS2D::Vector{16, 12}, constants::PrimaryTextColor);
	renderer.drawLine(origin + NAS2D::Vector{16, 54}, origin + NAS2D::Vector{area().size.x - 16, 54}, constants::PrimaryColorVariant);

	// Left column header
	renderer.drawText(fontMediumBold, "Mass Drivers", NAS2D::Point<int>{origin.x + 16, origin.y + 66}, constants::PrimaryTextColor);

	// Right column - Launch Control
	const int rightX = origin.x + 368;
	const std::string mdStatus = operationalCount > 0
		? "Mass Driver Status: OPERATIONAL (" + std::to_string(operationalCount) + " online)"
		: "Mass Driver Status: OFFLINE (requires operational Mass Driver)";
	renderer.drawText(fontMediumBold, mdStatus, NAS2D::Point<int>{rightX, origin.y + 68}, operationalCount > 0 ? NAS2D::Color{110, 235, 145} : NAS2D::Color{235, 175, 95});

	renderer.drawText(fontMediumBold, "Orbital Satellite Launches", NAS2D::Point<int>{rightX, origin.y + 102}, constants::PrimaryTextColor);

	// Satellite 1: Commsat
	renderer.drawText(fontBold, "Commsat - Cost: " + formatCost(SpaceProgram::satelliteCost(SatelliteType::Commsat)), NAS2D::Point<int>{rightX, origin.y + 128}, NAS2D::Color::White);
	renderer.drawText(font, std::string{SpaceProgram::satelliteDescription(SatelliteType::Commsat)}, NAS2D::Point<int>{rightX + 224, origin.y + 157}, NAS2D::Color{190, 205, 220});

	// Satellite 2: Solar PowerSat
	renderer.drawText(fontBold, "Solar PowerSat - Cost: " + formatCost(SpaceProgram::satelliteCost(SatelliteType::SolarPowerSat)), NAS2D::Point<int>{rightX, origin.y + 204}, NAS2D::Color::White);
	renderer.drawText(font, std::string{SpaceProgram::satelliteDescription(SatelliteType::SolarPowerSat)}, NAS2D::Point<int>{rightX + 224, origin.y + 233}, NAS2D::Color{190, 205, 220});

	// Satellite 3: Survey Satellite
	renderer.drawText(fontBold, "Survey Satellite - Cost: " + formatCost(SpaceProgram::satelliteCost(SatelliteType::SurveySat)), NAS2D::Point<int>{rightX, origin.y + 280}, NAS2D::Color::White);
	renderer.drawText(font, std::string{SpaceProgram::satelliteDescription(SatelliteType::SurveySat)}, NAS2D::Point<int>{rightX + 224, origin.y + 309}, NAS2D::Color{190, 205, 220});

	// Victory payload launch section
	renderer.drawLine(NAS2D::Point<int>{rightX, origin.y + 346}, NAS2D::Point<int>{area().endPoint().x - 20, origin.y + 346}, constants::PrimaryColorVariant);
	renderer.drawText(fontMediumBold, "Final Mission: Orbital Colony Payload", NAS2D::Point<int>{rightX, origin.y + 358}, constants::PrimaryTextColor);
	renderer.drawText(font, "Cost: " + formatCost(SpaceProgram::orbitalColonyPayloadCost()) + "   |   Requires: 1+ operational Mass Driver & 1+ satellite in orbit", NAS2D::Point<int>{rightX, origin.y + 384}, NAS2D::Color{205, 215, 225});

	if (mSpaceProgram && mSpaceProgram->victoryAchieved)
	{
		renderer.drawText(
			fontMediumBold,
			"VICTORY ACHIEVED on Turn " + std::to_string(mSpaceProgram->victoryTurn) + "! Total launches: " + std::to_string(mSpaceProgram->totalLaunches),
			NAS2D::Point<int>{rightX, origin.y + 458},
			NAS2D::Color{110, 240, 155}
		);
	}
	else if (mSpaceProgram)
	{
		renderer.drawText(
			font,
			"Total launches completed: " + std::to_string(mSpaceProgram->totalLaunches) + "  |  Satellites in orbit: " + std::to_string(mSpaceProgram->totalSatellites()),
			NAS2D::Point<int>{rightX, origin.y + 458},
			NAS2D::Color{185, 200, 215}
		);
	}
}
