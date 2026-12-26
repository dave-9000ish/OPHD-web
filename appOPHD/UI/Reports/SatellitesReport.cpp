#include "SatellitesReport.h"

#include "ReportTheme.h"
#include "../../CacheFont.h"
#include "../../StructureManager.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/Population/PopulationModel.h>
#include <libOPHD/SpaceProgram.h>
#include <libOPHD/Technology/ResearchTracker.h>

#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <string>


namespace
{
	bool hasTech(const ResearchTracker* tracker, int techId)
	{
		if (!tracker) { return false; }
		for (const auto id : tracker->completedResearch())
		{
			if (id == techId) { return true; }
		}
		return false;
	}

	void drawSatCard(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& rect, const NAS2D::Font& titleFont, const NAS2D::Font& bodyFont, const std::string& title, const std::string& countLine, const std::string& bonusLine, const NAS2D::Color& accent)
	{
		reportTheme::drawCard(renderer, rect, accent);
		renderer.drawText(titleFont, title, NAS2D::Point<int>{rect.position.x + 14, rect.position.y + 16}, reportTheme::TextPrimary);
		renderer.drawText(bodyFont, countLine, NAS2D::Point<int>{rect.position.x + 14, rect.position.y + 46}, accent);
		renderer.drawText(bodyFont, bonusLine, NAS2D::Point<int>{rect.position.x + 14, rect.position.y + 72}, reportTheme::TextSecondary);
	}
}


SatellitesReport::SatellitesReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler) :
	mStructureManager{structureManager},
	mTakeMeThereHandler{takeMeThereHandler},
	font{getFont()},
	fontBold{getFontBold()},
	fontMedium{getFontMedium()},
	fontMediumBold{getFontMediumBold()},
	fontBigBold{getFontHugeBold()}
{
}


SatellitesReport::~SatellitesReport()
{
}


void SatellitesReport::injectSpaceProgram(const SpaceProgram& spaceProgram, const ResearchTracker& researchTracker, const PopulationModel& populationModel)
{
	mSpaceProgram = &spaceProgram;
	mResearchTracker = &researchTracker;
	mPopulationModel = &populationModel;
}


bool SatellitesReport::canView(const Structure& /*structure*/)
{
	return false;
}


void SatellitesReport::selectStructure(Structure&)
{
}


void SatellitesReport::clearSelected()
{
}


void SatellitesReport::fillLists()
{
}


void SatellitesReport::refresh()
{
}


void SatellitesReport::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);
	ControlContainer::update();
}


void SatellitesReport::onResize()
{
}


void SatellitesReport::draw(NAS2D::Renderer& renderer) const
{
	const auto origin = area().startPoint();
	renderer.drawText(fontBigBold, "Orbital Satellite Network", NAS2D::Point<int>{origin.x + 16, origin.y + 12}, reportTheme::TextPrimary);
	renderer.drawLine(NAS2D::Point<int>{origin.x + 16, origin.y + 54}, NAS2D::Point<int>{area().endPoint().x - 16, origin.y + 54}, reportTheme::DividerColor);

	const int commSats = mSpaceProgram ? mSpaceProgram->commSats : 0;
	const int solarSats = mSpaceProgram ? mSpaceProgram->solarPowerSats : 0;
	const int surveySats = mSpaceProgram ? mSpaceProgram->surveySats : 0;
	const int totalSats = mSpaceProgram ? mSpaceProgram->totalSatellites() : 0;
	const int totalLaunches = mSpaceProgram ? mSpaceProgram->totalLaunches : 0;
	const int receivers = mStructureManager.operationalCount(StructureID::SolarPlant);
	const int energyBonus = mSpaceProgram ? mSpaceProgram->orbitalEnergyBonus(receivers) : 0;
	const int moraleBonus = mSpaceProgram ? mSpaceProgram->surveyMoraleBonus() : 0;

	const int cardWidth = (area().size.x - 64) / 3;
	const int cardY = origin.y + 74;
	const int cardHeight = 112;

	drawSatCard(
		renderer,
		{{origin.x + 16, cardY}, {cardWidth, cardHeight}},
		fontMediumBold,
		font,
		"Commsats",
		"In Orbit: " + std::to_string(commSats),
		commSats > 0 ? "Global planetary comms: ACTIVE" : "Launch 1 for global comm range",
		commSats > 0 ? reportTheme::AccentCyan : reportTheme::TextMuted
	);

	drawSatCard(
		renderer,
		{{origin.x + 32 + cardWidth, cardY}, {cardWidth, cardHeight}},
		fontMediumBold,
		font,
		"Solar PowerSats",
		"In Orbit: " + std::to_string(solarSats) + "  |  Receivers: " + std::to_string(receivers),
		"Orbital Energy Bonus: +" + std::to_string(energyBonus),
		solarSats > 0 ? reportTheme::StatusWarn : reportTheme::TextMuted
	);

	drawSatCard(
		renderer,
		{{origin.x + 48 + cardWidth * 2, cardY}, {cardWidth, cardHeight}},
		fontMediumBold,
		font,
		"Survey Satellites",
		"In Orbit: " + std::to_string(surveySats),
		"Colony Morale Bonus: +" + std::to_string(moraleBonus) + " (cap +15)",
		surveySats > 0 ? reportTheme::StatusGood : reportTheme::TextMuted
	);

	// Space Program Milestones Card
	const int checkY = cardY + cardHeight + 24;
	const NAS2D::Rectangle<int> milestoneRect{{origin.x + 16, checkY}, {area().size.x - 32, 240}};
	reportTheme::drawCard(renderer, milestoneRect, reportTheme::AccentCyan);

	renderer.drawText(fontMediumBold, "Space Program Milestones", NAS2D::Point<int>{origin.x + 34, checkY + 18}, reportTheme::TextPrimary);
	renderer.drawText(
		fontBold,
		"Total Satellites in Orbit: " + std::to_string(totalSats) + "   |   Total Launches: " + std::to_string(totalLaunches),
		NAS2D::Point<int>{origin.x + 34, checkY + 46},
		reportTheme::AccentCyan
	);

	const int colonyPop = mPopulationModel ? static_cast<int>(mPopulationModel->getPopulations().size()) : 0;
	const bool step1 = hasTech(mResearchTracker, SpaceProgram::TechIdMassDriver);
	const bool step2 = mStructureManager.operationalCount(StructureID::MassDriver) > 0 &&
		mStructureManager.operationalCount(StructureID::FusionReactor) > 0;
	const bool step3 = mSpaceProgram != nullptr && mSpaceProgram->hasFullSatelliteNetwork();
	const bool step4 = hasTech(mResearchTracker, SpaceProgram::TechIdOrbitalArchitecture) &&
		colonyPop >= SpaceProgram::MinVictoryPopulation;
	const bool step5 = mSpaceProgram != nullptr && mSpaceProgram->victoryAchieved;

	const auto drawStep = [&](int row, bool done, const std::string& label) {
		const int stepY = checkY + 80 + row * 30;
		const char* badge = done ? "[DONE]" : "[    ]";
		renderer.drawText(
			fontMediumBold,
			badge,
			NAS2D::Point<int>{origin.x + 38, stepY},
			done ? reportTheme::StatusGood : reportTheme::TextMuted
		);
		renderer.drawText(
			fontMedium,
			label,
			NAS2D::Point<int>{origin.x + 114, stepY},
			done ? reportTheme::StatusGood : reportTheme::TextSecondary
		);
	};

	drawStep(0, step1, "1. Research Electromagnetic Mass Driver (Astronomy, Hot Lab).");
	drawStep(1, step2, "2. Build and power an operational Mass Driver and Fusion Reactor.");
	drawStep(2, step3, "3. Research & launch all 3 satellite types (Commsat, Solar PowerSat, Survey Sat).");
	drawStep(3, step4, "4. Research Orbital Colony Architecture & reach " + std::to_string(SpaceProgram::MinVictoryPopulation) + "+ population (" + std::to_string(colonyPop) + " now).");
	drawStep(4, step5, step5 && mSpaceProgram ? "5. Fire the Orbital Colony Payload - Completed on Turn " + std::to_string(mSpaceProgram->victoryTurn) + "!" : "5. Fire the Orbital Colony Payload from the Space Ports tab to win.");
}
