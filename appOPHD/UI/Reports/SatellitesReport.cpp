#include "SatellitesReport.h"

#include "../../CacheFont.h"
#include "../../Constants/UiConstants.h"
#include "../../StructureManager.h"

#include <libOPHD/EnumStructureID.h>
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

	void drawCard(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& rect, const NAS2D::Font& titleFont, const NAS2D::Font& bodyFont, const std::string& title, const std::string& countLine, const std::string& bonusLine, const NAS2D::Color& accent)
	{
		renderer.drawBoxFilled(rect, NAS2D::Color{24, 30, 38, 235});
		renderer.drawBox(rect, accent);
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{rect.position, {rect.size.x, 4}}, accent);
		renderer.drawText(titleFont, title, rect.position + NAS2D::Vector{14, 16}, NAS2D::Color::White);
		renderer.drawText(bodyFont, countLine, rect.position + NAS2D::Vector{14, 46}, accent);
		renderer.drawText(bodyFont, bonusLine, rect.position + NAS2D::Vector{14, 72}, NAS2D::Color{200, 212, 224});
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


void SatellitesReport::injectSpaceProgram(const SpaceProgram& spaceProgram, const ResearchTracker& researchTracker)
{
	mSpaceProgram = &spaceProgram;
	mResearchTracker = &researchTracker;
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
	renderer.drawText(fontBigBold, "Orbital Satellite Network", origin + NAS2D::Vector{16, 12}, constants::PrimaryTextColor);
	renderer.drawLine(origin + NAS2D::Vector{16, 54}, origin + NAS2D::Vector{area().size.x - 16, 54}, constants::PrimaryColorVariant);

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

	drawCard(
		renderer,
		{{origin.x + 16, cardY}, {cardWidth, cardHeight}},
		fontMediumBold,
		font,
		"Commsats",
		"In Orbit: " + std::to_string(commSats),
		commSats > 0 ? "Global planetary comms: ACTIVE" : "Launch 1 for global comm range",
		commSats > 0 ? NAS2D::Color{85, 220, 255} : NAS2D::Color{110, 126, 145}
	);

	drawCard(
		renderer,
		{{origin.x + 32 + cardWidth, cardY}, {cardWidth, cardHeight}},
		fontMediumBold,
		font,
		"Solar PowerSats",
		"In Orbit: " + std::to_string(solarSats) + "  |  Receivers: " + std::to_string(receivers),
		"Orbital Energy Bonus: +" + std::to_string(energyBonus),
		solarSats > 0 ? NAS2D::Color{245, 200, 80} : NAS2D::Color{110, 126, 145}
	);

	drawCard(
		renderer,
		{{origin.x + 48 + cardWidth * 2, cardY}, {cardWidth, cardHeight}},
		fontMediumBold,
		font,
		"Survey Satellites",
		"In Orbit: " + std::to_string(surveySats),
		"Colony Morale Bonus: +" + std::to_string(moraleBonus) + " (cap +15)",
		surveySats > 0 ? NAS2D::Color{110, 235, 145} : NAS2D::Color{110, 126, 145}
	);

	// Space Program Checklist
	const int checkY = cardY + cardHeight + 36;
	renderer.drawText(fontMediumBold, "Space Program Milestones", NAS2D::Point<int>{origin.x + 16, checkY}, constants::PrimaryTextColor);
	renderer.drawText(fontBold, "Total Satellites in Orbit: " + std::to_string(totalSats) + "   |   Total Launches: " + std::to_string(totalLaunches), NAS2D::Point<int>{origin.x + 16, checkY + 26}, NAS2D::Color::White);

	const bool step1 = hasTech(mResearchTracker, 6120);
	const bool step2 = mStructureManager.operationalCount(StructureID::MassDriver) > 0;
	const bool step3 = totalSats > 0;
	const bool step4 = mSpaceProgram != nullptr && mSpaceProgram->victoryAchieved;

	const auto drawStep = [&](int row, bool done, const std::string& label) {
		const std::string prefix = done ? "[DONE]  " : "[    ]  ";
		renderer.drawText(
			fontMedium,
			prefix + label,
			NAS2D::Point<int>{origin.x + 24, checkY + 66 + row * 30},
			done ? NAS2D::Color{110, 235, 145} : NAS2D::Color{185, 195, 208}
		);
	};

	drawStep(0, step1, "1. Research Orbital Mechanics (Standard Lab) to unlock the Mass Driver & Solar Receiver Array.");
	drawStep(1, step2, "2. Build and power an operational Mass Driver on the planet surface.");
	drawStep(2, step3, "3. Launch at least one orbital satellite from the Space Ports tab.");
	drawStep(3, step4, step4 && mSpaceProgram ? "4. Fire the Orbital Colony Payload - Completed on Turn " + std::to_string(mSpaceProgram->victoryTurn) + "!" : "4. Fire the Orbital Colony Payload from the Space Ports tab to achieve Colony Victory.");
}
