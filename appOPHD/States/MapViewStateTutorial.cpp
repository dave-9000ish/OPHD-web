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
	constexpr NAS2D::Color Gold{255, 220, 92};

	struct Lesson
	{
		int chapter;
		MapCoordinate target;
		const char* title;
		const char* explanation;
		const char* tip;
		StructureID structure = StructureID::None;
		RobotTypeIndex robot = RobotTypeIndex::None;

		bool complete() const { return chapter == 6; }
		bool advance() const { return !complete() && structure == StructureID::None && robot == RobotTypeIndex::None; }

		bool selected(const MapObjectPicker& picker) const
		{
			return (picker.isInsertingStructure() && picker.selectedStructureId() == structure) ||
				(picker.isInsertingRobot() && picker.selectedRobotIndex() == robot);
		}
	};


	Lesson prepareSite(const Tile& site, int chapter, const char* title, const char* tip, StructureID building)
	{
		if (site.hasRobot())
		{
			return {chapter, site.xyz(), "Finish clearing the site",
				"The dozer returns to Robots when the ground is ready.",
				"Construction can start as soon as the dozer moves off."};
		}
		if (!site.isBulldozed())
		{
			return {chapter, site.xyz(), title,
				"Clear the ground with the Robodozer before building.",
				tip, StructureID::None, RobotTypeIndex::Dozer};
		}
		return {chapter, site.xyz(), title, tip,
			"Select the building in Structures, then place it on the cleared tile.", building};
	}


	Lesson landingLesson(const TileMap& map)
	{
		const auto* command = map.getTile(Command).structure();
		if (!command)
		{
			if (!map.getTile(Landing).hasStructure())
			{
				return {1, Landing, "Land your first colony",
					"Your crew is waiting in orbit. Send the automated SEED first.",
					"This flat site has room to unfold and an ore deposit nearby.", StructureID::SeedLander};
			}
			return {1, Landing, "Unpack the SEED",
				"Time only passes when you end a turn. Take a look around.",
				"Your first turn unfolds the lander into a base linked by tubes."};
		}
		if (command->underConstruction())
		{
			return {1, Command, "Bring the Command Center online",
				"The Command Center directs robots and stores supplies.",
				"Keep advancing turns until construction is complete."};
		}
		if (!map.getTile(Cargo).hasStructure())
		{
			return {2, Cargo, "Bring down supplies",
				"Each Cargo Lander carries food and building materials.",
				"Land clear of the tubes so there is room to expand.", StructureID::CargoLander};
		}
		if (!map.getTile(Supplies).hasStructure())
		{
			return {2, Supplies, "Land the second cargo shipment",
				"We need both shipments for life support, food and housing.",
				"You can give several orders in one turn.", StructureID::CargoLander};
		}
		return {2, Ore, "Open a mine",
			"The beacon marks ore. The Robominer becomes a mine here.",
			"Leave a clear path so trucks can haul ore to the smelter.", StructureID::None, RobotTypeIndex::Miner};
	}


	Lesson surfaceLesson(const TileMap& map)
	{
		const auto& shaft = map.getTile(Shaft);
		if (!shaft.hasMapObject())
		{
			return {3, Shaft, "Dig an air shaft",
				"Colonists live underground. A shaft beside a tube connects",
				"their homes to the base. Dig while the miner works.", StructureID::None, RobotTypeIndex::Digger};
		}
		if (!map.getTile(Air).hasStructure())
		{
			return prepareSite(map.getTile(Air), 3, "Make breathable air",
				"The CHAP Facility supplies air through connected tubes.", StructureID::Chap);
		}
		if (!map.getTile(Food).hasStructure())
		{
			return prepareSite(map.getTile(Food), 3, "Grow food",
				"The Agricultural Dome needs air and a worker to grow food.", StructureID::Agridome);
		}
		return {3, Shaft, "Finish the air shaft",
			"The digger is opening a room one level down. Red buildings",
			"above ground need workers. Leave them in place for now."};
	}


	Lesson housingLesson(const TileMap& map)
	{
		if (!map.getTile(Housing).hasStructure())
		{
			return prepareSite(map.getTile(Housing), 4, "Build underground housing",
				"Build beside the shaft to connect a home to life support.", StructureID::Residence);
		}
		if (!map.getTile(MoreHousing).hasStructure())
		{
			return prepareSite(map.getTile(MoreHousing), 4, "Make room for everyone",
				"Each Residential Facility holds 25 people. Our crew has 50.", StructureID::Residence);
		}
		return {4, MoreHousing, "Finish the new homes",
			"Both homes will draw air and power through the shaft.",
			"Advance turns until the second home is built."};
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
			return {5, Crew, "Welcome the first crew",
				"Air, food and housing are ready for workers. Land 50 people",
				"now and leave the second crew in orbit for the moment.", StructureID::ColonistLander};
		}
		if (crew->underConstruction())
		{
			return {5, Crew, "Unload the lander",
				"End the turn to bring the crew inside. The number beside",
				"the face at the top shows how many people live here."};
		}
		if (crew->isNew())
		{
			return {5, Crew, "Put the crew to work",
				"Workers take jobs automatically. Watch the power and food",
				"totals change as the dome and life support come online."};
		}
		if (crew->age() == 2)
		{
			return {5, Ore, "Turn ore into building materials",
				"The smelter now has workers and ore. Advance a turn and",
				"watch the metals and minerals rise in the top left."};
		}
		return {6, Crew, "Save your colony",
			"Choose Save game or press F2. Enter a new name and click Save.",
			"To return, choose Continue, select the colony and click Load."};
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
	const auto depth = mMapView->currentDepth();
	const auto target = useShaft(lesson, *mTileMap, depth) ? MapCoordinate{Shaft.xy, depth} : lesson.target;
	mDetailMap->tutorialTarget(lesson.complete() ? std::nullopt : std::optional{target});
}


bool MapViewState::tutorialAllowsPlacement(const Tile& tile) const
{
	if (!mMapObjectPicker.isInserting()) { return true; }
	const auto lesson = currentLesson(*mTileMap);
	if (lesson.selected(mMapObjectPicker) && tile.xy() == lesson.target.xy && tile.depth() == lesson.target.z)
	{
		return true;
	}

	doAlertMessage("Tutorial", "Follow the highlighted order, or choose End tutorial to build freely.");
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
		doAlertMessage("Colony saved", "Build two more homes beside the shaft and land the last crew before Orbit reaches zero. Press H for the guide.");
	}
	else
	{
		doAlertMessage("Tutorial saved", "Choose Continue on the main menu to pick up here.");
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
		renderer.drawText(font, "You can keep playing this colony without the instructions.", origin + NAS2D::Vector{14, 48}, NAS2D::Color::White);
		renderer.drawText(font, "To start the lessons again, choose Tutorial from the main menu.", origin + NAS2D::Vector{14, 70}, NAS2D::Color::White);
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
		instruction = "Land the last crew before Orbit reaches zero.";
	}
	else if (useShaft(lesson, *mTileMap, mMapView->currentDepth()) && !mMapObjectPicker.isInserting())
	{
		instruction = lesson.target.z ? "Click the shaft or press 1 to go underground." : "Click the shaft or press 0 to return to the surface.";
	}
	else if (mMapView->currentDepth() != lesson.target.z)
	{
		instruction = lesson.target.z ? "Go to Underground 1 with Show tile or press 1." : "Return to the surface with Show tile or press 0.";
	}
	else if (lesson.advance())
	{
		instruction = "Click Next turn or press Enter.";
		highlight = mBtnTurns.area();
		const auto& tile = mTileMap->getTile(lesson.target);
		const auto* building = tile.structure();
		const int remaining = building ? building->turnsToBuild() - building->age() : tile.robot()->turnsToCompleteTask();
		if (remaining > 1) { instruction += "   " + std::to_string(remaining) + " turns left"; }
	}
	else if (lesson.selected(mMapObjectPicker))
	{
		instruction = "Click the gold diamond on the map.";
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

	if (highlight.size.x > 0)
	{
		renderer.drawBox(highlight, Gold);
		renderer.drawBox(highlight.inset(1), Gold);
	}
	renderer.drawText(bold, instruction, origin + NAS2D::Vector{14, 105}, Gold);
	drawButton(renderer, mTutorialAction, lesson.complete() ? "Save game" : "Show tile");
	drawButton(renderer, mTutorialExit, lesson.complete() ? "Play on" : "End tutorial");
}
