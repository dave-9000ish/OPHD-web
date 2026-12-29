#include "ObjectivesDialog.h"

#include "ProgressBar.h"
#include "../CacheFont.h"
#include "../Constants/UiConstants.h"

#include <NAS2D/EnumKeyCode.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <array>
#include <string>


namespace
{
	struct MilestoneRow
	{
		bool done;
		const char* title;
		const char* hint;
	};
}


ObjectivesDialog::ObjectivesDialog() :
	Window{"Colony Objectives & Milestones"},
	btnClose{"Close", {88, 28}, {this, &ObjectivesDialog::onClose}}
{
	size({700, 592});
	add(btnClose, {mRect.size.x - btnClose.size().x - 16, mRect.size.y - btnClose.size().y - 14});
	anchored(true);

	NAS2D::Utility<NAS2D::EventHandler>::get().keyDown().connect({this, &ObjectivesDialog::onKeyDown});
}


ObjectivesDialog::~ObjectivesDialog()
{
	NAS2D::Utility<NAS2D::EventHandler>::get().keyDown().disconnect({this, &ObjectivesDialog::onKeyDown});
}


void ObjectivesDialog::updateSnapshot(const ObjectiveSnapshot& snapshot)
{
	mSnapshot = snapshot;
}


void ObjectivesDialog::onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier /*mod*/, bool /*repeat*/)
{
	if (!visible())
	{
		return;
	}

	if (key == NAS2D::KeyCode::Escape || key == NAS2D::KeyCode::O)
	{
		onClose();
	}
}


void ObjectivesDialog::onClose()
{
	hide();
}


void ObjectivesDialog::drawClientArea(NAS2D::Renderer& renderer) const
{
	const auto& font = Control::getDefaultFont();
	const auto& fontBold = getFontMediumBold();

	const std::array milestones{
		MilestoneRow{mSnapshot.hasCommandCenter, "Deploy SEED Lander & Command Center", "Place SEED Lander on a flat surface tile and advance turn."},
		MilestoneRow{mSnapshot.hasActiveMineRoute, "Establish Mine & Smelter Haul Route", "Deploy a RoboMiner on ore in Comm Range; keep Smelter clear."},
		MilestoneRow{mSnapshot.hasLifeSupportAndFood, "Power, CHAP & Food Production", "Operate a CHAP Facility and an Agricultural Dome."},
		MilestoneRow{mSnapshot.hasColonistsAndHousing, "House Your Colonists", "Dig an Air Shaft, build underground Residence, land colonists."},
		MilestoneRow{mSnapshot.hasStorageAndWarehouse, "Expand Storage & Warehouse Logistics", "Build Storage Tanks (CC holds 62) and an operational Warehouse."},
		MilestoneRow{mSnapshot.hasOrbitalMechanics, "Unlock Hot Lab & Mass Driver Tech", "Research across branches to Electromagnetic Mass Driver (F1)."},
		MilestoneRow{mSnapshot.hasOperationalMassDriver && mSnapshot.hasOperationalFusionReactor, "Build Mass Driver & Fusion Reactor", "Operate both the Mass Driver and a Fusion Reactor on the surface."},
		MilestoneRow{mSnapshot.hasSatelliteInOrbit && mSnapshot.hasOrbitalArchitecture && mSnapshot.hasVictoryPopulation && mSnapshot.hasVictory, "Victory A: Orbital Colony Payload", "Launch all 3 sat types, reach 75+ pop, fire payload in Space Ports."},
		MilestoneRow{mSnapshot.hasTerraformingVictory, "Victory B: Planetary Terraforming (100%)", mSnapshot.hasTerraformingTech ? "Raise Atmosphere, Temp, Water & Bio to 100% (Reports -> Planetary)." : "Research Atmospheric Engineering (Hot Lab, Planetary Science)."},
	};

	int completed = 0;
	for (const auto& row : milestones)
	{
		if (row.done) { ++completed; }
	}

	const auto origin = position();
	const int total = static_cast<int>(milestones.size());
	renderer.drawText(
		fontBold,
		"Colony Progress: " + std::to_string(completed) + " / " + std::to_string(total) + " Milestones",
		NAS2D::Point<int>{origin.x + 16, origin.y + sWindowTitleBarHeight + 10},
		NAS2D::Color{235, 242, 250}
	);
	drawProgressBar(completed, total, NAS2D::Rectangle<int>{{origin.x + 16, origin.y + sWindowTitleBarHeight + 34}, {mRect.size.x - 32, 16}});

	bool markedNext = false;
	int y = origin.y + sWindowTitleBarHeight + 62;
	for (const auto& row : milestones)
	{
		const bool isNext = !row.done && !markedNext;
		if (isNext) { markedNext = true; }

		const auto badgeColor = row.done
			? NAS2D::Color{82, 224, 146}
			: isNext
				? NAS2D::Color{64, 204, 236}
				: NAS2D::Color{105, 120, 140};
		const char* badgeText = row.done ? "[DONE]" : (isNext ? "[NEXT]" : "[    ]");

		const NAS2D::Rectangle<int> rowRect{{origin.x + 16, y}, {mRect.size.x - 32, 46}};
		renderer.drawBoxFilled(rowRect, isNext ? NAS2D::Color{24, 38, 52} : NAS2D::Color{20, 26, 35});
		renderer.drawBox(rowRect, isNext ? NAS2D::Color{64, 204, 236} : NAS2D::Color{44, 56, 74});

		renderer.drawText(fontBold, badgeText, NAS2D::Point<int>{rowRect.position.x + 12, rowRect.position.y + 6}, badgeColor);
		renderer.drawText(fontBold, row.title, NAS2D::Point<int>{rowRect.position.x + 92, rowRect.position.y + 6}, row.done ? NAS2D::Color{170, 225, 190} : NAS2D::Color{235, 242, 250});
		renderer.drawText(font, row.hint, NAS2D::Point<int>{rowRect.position.x + 92, rowRect.position.y + 26}, NAS2D::Color{155, 170, 190});
		y += 50;
	}
}
