#include "MapViewState.h"

#include "../CacheFont.h"
#include "../Map/MapView.h"
#include "../Map/TileMap.h"
#include "../MapObjects/Robot.h"
#include "../MapObjects/RobotType.h"
#include "../MapObjects/Structure.h"
#include "../StructureCatalog.h"
#include "../UI/DetailMap.h"
#include "../UI/MessageBox.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/MapObjects/StructureType.h>

#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>


extern NAS2D::Point<int> MOUSE_COORDS;


namespace
{
	// The first deposit on this map is one tile east of the SEED Smelter.
	constexpr MapCoordinate Landing{{77, 92}, 0};
	constexpr MapCoordinate Command{{78, 91}, 0};
	constexpr MapCoordinate Ore{{79, 93}, 0};
	constexpr MapCoordinate Cargo{{80, 91}, 0};
	constexpr MapCoordinate Supplies{{80, 90}, 0};
	constexpr MapCoordinate Shaft{{77, 94}, 0};
	constexpr MapCoordinate Air{{77, 90}, 0};
	constexpr MapCoordinate Food{{75, 92}, 0};
	constexpr MapCoordinate Housing{{77, 95}, 1};
	constexpr MapCoordinate MoreHousing{{78, 94}, 1};
	constexpr MapCoordinate Crew{{75, 94}, 0};
	constexpr auto Gold = TutorialHighlight::Gold;

	enum class Counter { None, Materials, FoodAndPower, Population, Orbit };

	struct Lesson
	{
		int chapter;
		MapCoordinate target;
		const char* title;
		const char* explanation;
		const char* tip;
		StructureID structure = StructureID::None;
		RobotTypeIndex robot = RobotTypeIndex::None;
		Counter counter = Counter::None;

		bool complete() const { return chapter == 6; }
		bool advance() const { return !complete() && structure == StructureID::None && robot == RobotTypeIndex::None; }

		bool selected(const MapObjectPicker& picker) const
		{
			return (picker.isInsertingStructure() && picker.selectedStructureId() == structure) ||
				(picker.isInsertingRobot() && picker.selectedRobotIndex() == robot);
		}
	};


	Lesson prepareSite(const Tile& site, int chapter, const char* title, const char* purpose, const char* tip, StructureID building)
	{
		if (site.hasRobot())
		{
			return {chapter, site.xyz(), "Wait for the Robodozer",
				"You can build here once the Robodozer clears the ground.",
				"Then you can select it again in Robots."};
		}
		if (!site.isBulldozed())
		{
			return {chapter, site.xyz(), title, purpose,
				"Clear the ground with the Robodozer before you build.", StructureID::None, RobotTypeIndex::Dozer};
		}
		return {chapter, site.xyz(), title, purpose, tip, building};
	}


	Lesson landingLesson(const TileMap& map)
	{
		const auto* command = map.getTile(Command).structure();
		if (!command)
		{
			if (!map.getTile(Landing).hasStructure())
			{
				return {1, Landing, "Start your base on Mars",
					"The SEED Lander builds your base while your crew waits in orbit.",
					"This flat spot is close to ore, so trucks have a short trip.", StructureID::SeedLander};
			}
			return {1, Landing, "End your first turn",
				"Time passes only when you end a turn.",
				"On this turn, the lander connects your new buildings with tubes."};
		}
		if (command->underConstruction())
		{
			return {1, Command, "Finish the Command Center",
				"The Command Center controls your robots and stores supplies.",
				"Once construction ends, you can put your robots to work."};
		}
		if (!map.getTile(Cargo).hasStructure())
		{
			return {2, Cargo, "Land your supplies",
				"Each Cargo Lander carries food and building materials.",
				"Leave space beside the tubes so you can add buildings later.", StructureID::CargoLander};
		}
		if (!map.getTile(Supplies).hasStructure())
		{
			return {2, Supplies, "Deliver the second shipment",
				"You can give several orders in one turn.",
				"Send the second Cargo Lander now, before you end this turn.", StructureID::CargoLander};
		}
		return {2, Ore, "Open a mine",
			"Send the Robominer to the ore marker. It can build only one mine.",
			"Keep the path to the smelter clear so trucks can deliver ore.", StructureID::None, RobotTypeIndex::Miner};
	}


	Lesson surfaceLesson(const TileMap& map)
	{
		const auto& shaft = map.getTile(Shaft);
		if (!shaft.hasMapObject())
		{
			return {3, Shaft, "Dig an air shaft",
				"Your colonists will live underground. The shaft carries air to them.",
				"Dig beside a tube to connect the shaft to your base.", StructureID::None, RobotTypeIndex::Digger};
		}
		if (!map.getTile(Air).hasStructure())
		{
			return prepareSite(map.getTile(Air), 3, "Supply air to the colony",
				"The CHAP Facility supplies breathable air to your colony.",
				"Build it next to a tube so air can reach the rest of the base.", StructureID::Chap);
		}
		if (!map.getTile(Food).hasStructure())
		{
			return prepareSite(map.getTile(Food), 3, "Grow food",
				"The Agricultural Dome grows food for your colonists.",
				"It needs air from the CHAP Facility and one worker.", StructureID::Agridome);
		}
		return {3, Shaft, "Finish the air shaft",
			"The Robodigger is clearing space for homes one level underground.",
			"Leave the red buildings in place. They need workers."};
	}


	Lesson housingLesson(const TileMap& map)
	{
		if (!map.getTile(Housing).hasStructure())
		{
			return prepareSite(map.getTile(Housing), 4, "Build your first home",
				"Each Residential Facility houses 25 people underground.",
				"Build beside the shaft so the home gets air and power.", StructureID::Residence);
		}
		if (!map.getTile(MoreHousing).hasStructure())
		{
			return prepareSite(map.getTile(MoreHousing), 4, "Build a second home",
				"The first 50 colonists need two homes.",
				"You can connect both homes to the same shaft.", StructureID::Residence);
		}
		return {4, MoreHousing, "Finish both homes",
			"Wait until both homes are ready before you land the first crew.",
			"Check Orbit at the top right for the time left to land both crews.",
			StructureID::None, RobotTypeIndex::None, Counter::Orbit};
	}


	// Derive progress from the saved colony, including unfinished robot orders.
	Lesson currentLesson(const TileMap& map)
	{
		if (!map.getTile(Ore).hasMapObject()) { return landingLesson(map); }
		if (!map.getTile(Shaft).hasStructure() || !map.getTile(Food).hasStructure()) { return surfaceLesson(map); }
		const auto* home = map.getTile(MoreHousing).structure();
		if (!home || home->underConstruction()) { return housingLesson(map); }

		const auto* crew = map.getTile(Crew).structure();
		if (!crew)
		{
			return {5, Crew, "Land the first 50 colonists",
				"You have room for one crew. Leave the other crew in orbit for now.",
				"When Orbit reaches zero, anyone still on the ship dies.", StructureID::ColonistLander};
		}
		if (crew->underConstruction())
		{
			return {5, Crew, "Move the crew into their homes",
				"Your colonists move in when you end this turn.",
				"The number beside the face at the top shows your population.",
				StructureID::None, RobotTypeIndex::None, Counter::Population};
		}
		if (crew->isNew())
		{
			return {5, Crew, "Watch the crew start work",
				"Workers start running the dome and CHAP Facility on their own.",
				"Check the food and power totals at the top of the screen.",
				StructureID::None, RobotTypeIndex::None, Counter::FoodAndPower};
		}
		if (crew->age() == 2)
		{
			return {5, Ore, "Check your building materials",
				"The smelter turns ore into metals and minerals for construction.",
				"Watch the numbers at the top left when you end this turn.",
				StructureID::None, RobotTypeIndex::None, Counter::Materials};
		}
		return {6, Crew, "Save your colony",
			"Click Save game or press F2. Name your colony and click Save.",
			"To resume, choose Continue, select your colony and click Load.",
			StructureID::None, RobotTypeIndex::None, Counter::Orbit};
	}


	bool useShaft(const Lesson& lesson, const TileMap& map, int depth)
	{
		return lesson.target.z != depth && depth <= 1 && map.getTile(Shaft).hasStructure();
	}


	void drawButton(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& area, const std::string& label)
	{
		const auto& font = getFontBold();
		const bool hover = area.contains(MOUSE_COORDS);
		renderer.drawBoxFilled(area, hover ? NAS2D::Color{41, 68, 88} : NAS2D::Color{26, 39, 55});
		renderer.drawBox(area, hover ? Gold : NAS2D::Color{86, 118, 144});
		renderer.drawText(font, label, area.position + (area.size - font.size(label)) / 2, NAS2D::Color::White);
	}
}


void MapViewState::centerTutorial()
{
	mMapView->centerOn(Landing.xy);
	const auto target = currentLesson(*mTileMap).target;
	if (!mMapView->viewTileRect().contains(target.xy)) { mMapView->centerOn(target.xy); }
}


void MapViewState::refreshTutorial()
{
	if (!mTutorialActive) { return; }

	const auto lesson = currentLesson(*mTileMap);
	mConfirmEndTutorial = false;
	mBtnTurns.enabled(lesson.advance());
	mMapObjectPicker.clearSelections();
	mMapObjectPicker.clearBuildMode();
	if (!mMapView->viewTileRect().contains(lesson.target.xy)) { centerTutorial(); }
}


void MapViewState::updateTutorialTarget()
{
	if (modalUiElementDisplayed() || mConfirmEndTutorial)
	{
		mTutorialControl.clear();
		mTutorialCounter.clear();
		mDetailMap->tutorialTarget(std::nullopt);
		return;
	}

	const auto lesson = currentLesson(*mTileMap);
	const auto depth = mMapView->currentDepth();
	std::optional<MapCoordinate> target;
	if (!lesson.complete() && useShaft(lesson, *mTileMap, depth) && !mMapObjectPicker.isInserting())
	{
		target = MapCoordinate{Shaft.xy, depth};
	}
	else if (depth == lesson.target.z && !lesson.advance() && !lesson.complete() && lesson.selected(mMapObjectPicker))
	{
		target = lesson.target;
	}
	mDetailMap->tutorialTarget(target);
}


bool MapViewState::tutorialAllowsPlacement(const Tile& tile) const
{
	if (!mMapObjectPicker.isInserting()) { return true; }
	const auto lesson = currentLesson(*mTileMap);
	if (lesson.selected(mMapObjectPicker))
	{
		if (tile.xy() == lesson.target.xy && tile.depth() == lesson.target.z) { return true; }
		doAlertMessage("Tutorial", "Click the tile outlined in gold. Use Show tile to find it.");
		return false;
	}

	doAlertMessage("Tutorial", "Click the button or icon outlined in gold first.");
	return false;
}


bool MapViewState::tutorialComplete() const
{
	return mTutorialActive && currentLesson(*mTileMap).complete();
}


void MapViewState::endTutorial()
{
	updateModalActionButtons();
	mTutorialActive = false;
	mDetailMap->tutorialTarget(std::nullopt);
	const bool landed = mTurnCount > 0 || mTileMap->getTile(Landing).hasStructure();
	mBtnTurns.enabled(landed);
	if (!landed) { startLandingSurvey(); }
	resetUi();
}


void MapViewState::onGameSaved()
{
	if (!mTutorialActive) { return; }
	if (tutorialComplete())
	{
		endTutorial();
		doAlertMessage("Colony saved", "Build two more homes beside the shaft. Land the second crew before Orbit reaches zero. Press H for the guide.");
	}
	else
	{
		doAlertMessage("Tutorial saved", "Choose Continue on the main menu to resume this lesson.");
	}
}


bool MapViewState::onTutorialClick(NAS2D::Point<int> position)
{
	if (mConfirmEndTutorial)
	{
		mConfirmEndTutorial = false;
		if (mTutorialAction.contains(position)) { endTutorial(); }
		return mTutorialPanel.contains(position);
	}
	if (!mTutorialPanel.contains(position)) { return false; }

	const auto lesson = currentLesson(*mTileMap);
	if (mTutorialAction.contains(position))
	{
		if (lesson.complete())
		{
			onOpenSaveGameDialog();
		}
		else
		{
			changeViewDepth(lesson.target.z);
			mMapView->centerOn(lesson.target.xy);
		}
	}
	else if (mTutorialExit.contains(position))
	{
		if (lesson.complete()) { endTutorial(); }
		else { mConfirmEndTutorial = true; }
	}
	return true;
}


void MapViewState::drawTutorial(NAS2D::Renderer& renderer)
{
	const auto lesson = currentLesson(*mTileMap);
	const auto& font = getFont();
	const auto& bold = getFontBold();
	const auto& title = getFontMediumBold();
	const auto origin = NAS2D::Point{(renderer.size().x - 540) / 2, 34};
	mTutorialPanel = {origin, {540, 142}};
	mTutorialAction = {origin + NAS2D::Vector{413, 101}, {113, 29}};
	mTutorialExit = {origin + NAS2D::Vector{413, 10}, {113, 26}};

	renderer.drawBoxFilled(mTutorialPanel, NAS2D::Color{14, 21, 32, 248});
	renderer.drawBox(mTutorialPanel, NAS2D::Color{70, 94, 118});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{origin, {90 * lesson.chapter, 3}}, Gold);
	if (mConfirmEndTutorial)
	{
		renderer.drawText(title, "End tutorial?", origin + NAS2D::Vector{14, 10}, NAS2D::Color::White);
		renderer.drawText(font, "You can keep playing this colony without the lessons.", origin + NAS2D::Vector{14, 48}, NAS2D::Color::White);
		renderer.drawText(font, "If you choose Tutorial again, you'll start a new colony.", origin + NAS2D::Vector{14, 70}, NAS2D::Color::White);
		drawButton(renderer, mTutorialExit, "Go back");
		drawButton(renderer, mTutorialAction, "Play freely");
		return;
	}
	renderer.drawText(title, lesson.title, origin + NAS2D::Vector{14, 10}, NAS2D::Color::White);
	renderer.drawText(font, lesson.explanation, origin + NAS2D::Vector{14, 44}, NAS2D::Color{215, 228, 242});
	renderer.drawText(font, lesson.tip, origin + NAS2D::Vector{14, 66}, NAS2D::Color{215, 228, 242});

	NAS2D::Rectangle<int> highlight{};
	std::string instruction;
	if (lesson.complete())
	{
		instruction = "Land the second crew before Orbit reaches zero.";
		highlight = mTutorialAction;
	}
	else if (useShaft(lesson, *mTileMap, mMapView->currentDepth()) && !mMapObjectPicker.isInserting())
	{
		instruction = lesson.target.z ? "Click the shaft or press 1 to go underground." : "Click the shaft or press 0 to return to the surface.";
	}
	else if (mMapView->currentDepth() != lesson.target.z)
	{
		highlight = mTutorialAction;
		instruction = lesson.target.z ? "Click Show tile or press 1 to go underground." : "Click Show tile or press 0 to return to the surface.";
	}
	else if (lesson.advance())
	{
		instruction = "Click Next turn or press Enter.";
		highlight = mBtnTurns.area();
		const auto& tile = mTileMap->getTile(lesson.target);
		const auto* building = tile.structure();
		const int remaining = building ? building->turnsToBuild() - building->age() : tile.robot()->turnsToCompleteTask();
		if (remaining > 1) { instruction += "   " + std::to_string(remaining) + " turns of work left"; }
	}
	else if (lesson.selected(mMapObjectPicker))
	{
		instruction = "Click the map tile outlined in gold.";
	}
	else if (lesson.structure != StructureID::None)
	{
		instruction = "Select " + StructureCatalog::getType(lesson.structure).name + " in Structures.";
		highlight = mStructures.itemArea(static_cast<int>(lesson.structure));
	}
	else
	{
		instruction = "Select " + Robot::robotType(lesson.robot).name + " in Robots.";
		highlight = mRobots.itemArea(static_cast<int>(lesson.robot));
	}

	renderer.drawText(bold, instruction, origin + NAS2D::Vector{14, 105}, Gold);
	drawButton(renderer, mTutorialAction, lesson.complete() ? "Save game" : "Show tile");
	drawButton(renderer, mTutorialExit, lesson.complete() ? "Play on" : "End tutorial");

	NAS2D::Rectangle<int> counter{};
	switch (lesson.counter)
	{
		case Counter::None: break;
		case Counter::Materials: counter = mResourceInfoBar.materialsArea(); break;
		case Counter::FoodAndPower: counter = mResourceInfoBar.foodAndPowerArea(); break;
		case Counter::Population: counter = mResourceInfoBar.populationArea(); break;
		case Counter::Orbit:
			counter = mTooltipColonyShipOrbit.area();
			if (!counter.empty()) { counter = counter.inset({-5, 0}); }
			break;
	}

	mTutorialControl.drawBox(renderer, highlight);
	mTutorialCounter.drawBox(renderer, counter);
}
