#include "MapViewState.h"

#include "MapViewStateHelper.h"

#include "MainMenuState.h"
#include "ReportsState.h"
#include "GameState.h"
#include "ColonyShip.h"

#include "../Constants/Strings.h"
#include "../Constants/UiConstants.h"

#include "../CacheSound.h"
#include "../PointerType.h"
#include "../StructureCatalog.h"
#include "../StructureManager.h"

#include "../Map/OreHaulRoutes.h"
#include "../Map/Route.h"
#include "../Map/RouteFinder.h"
#include "../Map/Tile.h"
#include "../Map/TileMap.h"
#include "../Map/LandingSurvey.h"
#include "../Map/MapView.h"

#include "../MapObjects/Robots.h"
#include "../MapObjects/RobotTypeIndex.h"

#include "../MapObjects/Structures/CargoLander.h"
#include "../MapObjects/Structures/ColonistLander.h"
#include "../MapObjects/Structures/CommandCenter.h"
#include "../MapObjects/Structures/Factory.h"
#include "../MapObjects/Structures/MaintenanceFacility.h"
#include "../MapObjects/Structures/MineFacility.h"
#include "../MapObjects/Structures/SeedLander.h"
#include "../MapObjects/Structures/StorageTanks.h"
#include "../MapObjects/Structures/Warehouse.h"

#include "../UI/MessageBox.h"
#include "../UI/DetailMap.h"
#include "../UI/NavControl.h"
#include "../UI/MiniMap.h"

#include <libOPHD/EnumDifficulty.h>
#include <libOPHD/DirectionOffset.h>
#include <libOPHD/MeanSolarDistance.h>
#include <libOPHD/ProductCatalog.h>
#include <libOPHD/Population/MoraleChangeEntry.h>
#include <libOPHD/MapObjects/OreDeposit.h>
#include <libOPHD/MapObjects/StructureType.h>

#include <NAS2D/StringFrom.h>
#include <NAS2D/Configuration.h>
#include <NAS2D/Utility.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/EnumKeyCode.h>
#include <NAS2D/EnumMouseButton.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Math/PointInRectangleRange.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <sstream>
#include <vector>


extern NAS2D::Point<int> MOUSE_COORDS;


namespace
{
	constexpr uint32_t TutorialSeed = 2035;

	// Relative proportion of Ore Deposits with yields {low, med, high}
	const std::map<PlanetHostility, std::array<int, 3>> HostilityOreDepositYields =
	{
		{PlanetHostility::Low, {30, 50, 20}},
		{PlanetHostility::Medium, {45, 35, 20}},
		{PlanetHostility::High, {35, 20, 45}},
	};

	struct RobotMeta
	{
		std::string name;
		const int sheetIndex;
	};

	const std::map<RobotTypeIndex, RobotMeta> RobotMetaTable
	{
		{RobotTypeIndex::Digger, RobotMeta{constants::Robodigger, 1}},
		{RobotTypeIndex::Dozer, RobotMeta{constants::Robodozer, 0}},
		{RobotTypeIndex::Miner, RobotMeta{constants::Robominer, 2}}
	};


	NAS2D::Point<int> clampPointToRect(NAS2D::Point<int> point, const NAS2D::Rectangle<int>& rect)
	{
		const auto endPoint = rect.endPoint();
		return {
			std::clamp(point.x, rect.position.x, endPoint.x),
			std::clamp(point.y, rect.position.y, endPoint.y),
		};
	}


	NAS2D::Rectangle<int> buildTileRectFromCenter(const NAS2D::Rectangle<int>& mapRect, const NAS2D::Point<int>& centerPoint, int radius)
	{
		const auto offset = NAS2D::Vector{radius, radius};
		const auto areaStartPoint = clampPointToRect(centerPoint - offset, mapRect);
		const auto areaEndPoint = clampPointToRect(centerPoint + offset + NAS2D::Vector{1, 1}, mapRect);
		return NAS2D::Rectangle<int>::Create(areaStartPoint, areaEndPoint);
	}


	void fillOverlayCircle(TileMap& tileMap, std::vector<Tile*>& tileList, const Tile& centerTile, int range)
	{
		const auto center = centerTile.xy();
		const auto depth = centerTile.depth();
		auto tileRect = buildTileRectFromCenter(tileMap.area(), center, range);

		for (const auto point : NAS2D::PointInRectangleRange(tileRect))
		{
			if (isPointInRange(center, point, range))
			{
				auto& tile = tileMap.getTile({point, depth});
				if (std::find(tileList.begin(), tileList.end(), &tile) == tileList.end())
				{
					tileList.push_back(&tile);
				}
			}
		}
	}


	void pushAgingRobotMessage(const Robot* robot, const MapCoordinate& position, NotificationArea& notificationArea)
	{
		if (robot->fuelCellAge() == 190) // FIXME: magic number
		{
			notificationArea.push({
				"Aging Robot",
				"Robot '" + robot->name() + "' at location " + NAS2D::stringFrom(position.xy) + " is approaching its maximum age.",
				position,
				NotificationArea::NotificationType::Warning});
		}
		else if (robot->fuelCellAge() == 195) // FIXME: magic number
		{
			notificationArea.push({
				"Aging Robot",
				"Robot '" + robot->name() + "' at location " + NAS2D::stringFrom(position.xy) + " will fail in a few turns. Replace immediately.",
				position,
				NotificationArea::NotificationType::Critical});
		}
	}


	void updateFade(NAS2D::Renderer& renderer, NAS2D::Fade& fade)
	{
		fade.update();
		fade.draw(renderer);
	}
}


MapViewState::MapViewState(GameState& gameState, SavedGameFile& saveGameFile, EventDelegate quitHandler) :
	mGameState{gameState},
	mDifficulty{Difficulty::Medium},
	mStructureManager{gameState.structureManager()},
	mCrimeRateUpdate{mStructureManager, mDifficulty},
	mCrimeExecution{mDifficulty, {this, &MapViewState::onCrimeEvent}},
	mColonyShip{gameState.colonyShip()},
	mTechnologyReader{"tech0-1.xml"},
	mTurnNumberOfLanding{ColonyShip::maxOrbitTime()},
	mRobotPool{mStructureManager},
	mDeployedRobots{mRobotPool.deployedRobots()},
	mLoadingExisting{true},
	mExistingToLoad{&saveGameFile},
	mReportsState{gameState.reportsState()},
	mMapObjectPicker{mResourcesCount, {this, &MapViewState::onMapObjectSelectionChanged}},
	mStructures{mMapObjectPicker.structures()},
	mRobots{mMapObjectPicker.robots()},
	mConnections{mMapObjectPicker.tubes()},
	mBtnTurns{Control::getImage("ui/icons/turns.png"), {this, &MapViewState::onTurns}},
	mBtnToggleHeightmap{Control::getImage("ui/icons/height.png"), {this, &MapViewState::onToggleHeightmap}},
	mBtnToggleRouteOverlay{Control::getImage("ui/icons/route.png"), {this, &MapViewState::onToggleRouteOverlay}},
	mBtnToggleConnectedness{Control::getImage("ui/icons/connection.png"), {this, &MapViewState::onToggleConnectedness}},
	mBtnToggleCommRangeOverlay{Control::getImage("ui/icons/comm_overlay.png"), {this, &MapViewState::onToggleCommRangeOverlay}},
	mBtnTogglePoliceOverlay{Control::getImage("ui/icons/police.png"), {this, &MapViewState::onTogglePoliceOverlay}},
	mBtnToggleIntegrityOverlay{Control::getImage("ui/icons/integrity.png"), {this, &MapViewState::onToggleIntegrityOverlay}},
	mBtnToggleAnimations{Control::getImage("ui/icons/animations.png"), {this, &MapViewState::onToggleAnimations}},
	mBtnToggleClassicTerrain{Control::getImage("ui/icons/terrain_style.png"), {this, &MapViewState::onToggleClassicTerrain}},
	mCheatMenu{{this, &MapViewState::onCheatCodeEntry}},
	mDiggerDirection{{this, &MapViewState::onDiggerSelectionDialog}},
	mFileIoDialog{gameState.fileIoDialog()},
	mGameOverDialog{{this, &MapViewState::onGameOver}},
	mGameOptionsDialog{
		{this, &MapViewState::onOpenSaveGameDialog},
		{this, &MapViewState::onOpenLoadGameDialog},
		{this, &MapViewState::onOpenHelpDialog},
		{this, &MapViewState::onGameOver},
		{this, &MapViewState::onReturnToGame},
	},
	mVictoryDialog{{this, &MapViewState::onVictoryContinue}, {this, &MapViewState::onGameOver}},
	mNotificationArea{{this, &MapViewState::onNotificationClicked}},
	mNotificationWindow{{this, &MapViewState::onTakeMeThere}},
	mPopulationPanel{mPopulationModel, mPopulationPool, mMorale},
	mStructureInspector{mStructureManager, {this, &MapViewState::onOpenStructureReport}},
	mQuitHandler{quitHandler},
	mResourceInfoBar{mResourcesCount, mStructureManager, mPopulationModel, mMorale, mRobotPool, mFood},
	mRobotDeploymentSummary{mRobotPool}
{
	NAS2D::Utility<NAS2D::EventHandler>::get().windowResized().connect({this, &MapViewState::onWindowResized});
}


MapViewState::MapViewState(GameState& gameState, const PlanetAttributes& planetAttributes, Difficulty selectedDifficulty, GameMode mode, EventDelegate quitHandler) :
	mGameState{gameState},
	mDifficulty{selectedDifficulty},
	mTileMap{std::make_unique<TileMap>(planetAttributes.mapImagePath, planetAttributes.maxDepth, planetAttributes.maxOreDeposits, HostilityOreDepositYields.at(planetAttributes.hostility), selectedDifficulty,
		mode == GameMode::Tutorial ? std::optional{TutorialSeed} : std::nullopt)},
	mStructureManager{gameState.structureManager()},
	mCrimeRateUpdate{mStructureManager, mDifficulty},
	mCrimeExecution{mDifficulty, {this, &MapViewState::onCrimeEvent}},
	mColonyShip{gameState.colonyShip()},
	mTechnologyReader{"tech0-1.xml"},
	mPlanetAttributes{planetAttributes},
	mTurnNumberOfLanding{ColonyShip::maxOrbitTime()},
	mRobotPool{mStructureManager},
	mDeployedRobots{mRobotPool.deployedRobots()},
	mOreHaulRoutes{std::make_unique<OreHaulRoutes>(*mTileMap, mStructureManager)},
	mTutorialActive{mode == GameMode::Tutorial},
	mReportsState{gameState.reportsState()},
	mMapView{std::make_unique<MapView>(*mTileMap)},
	mMapObjectPicker{mResourcesCount, {this, &MapViewState::onMapObjectSelectionChanged}},
	mStructures{mMapObjectPicker.structures()},
	mRobots{mMapObjectPicker.robots()},
	mConnections{mMapObjectPicker.tubes()},
	mBtnTurns{Control::getImage("ui/icons/turns.png"), {this, &MapViewState::onTurns}},
	mBtnToggleHeightmap{Control::getImage("ui/icons/height.png"), {this, &MapViewState::onToggleHeightmap}},
	mBtnToggleRouteOverlay{Control::getImage("ui/icons/route.png"), {this, &MapViewState::onToggleRouteOverlay}},
	mBtnToggleConnectedness{Control::getImage("ui/icons/connection.png"), {this, &MapViewState::onToggleConnectedness}},
	mBtnToggleCommRangeOverlay{Control::getImage("ui/icons/comm_overlay.png"), {this, &MapViewState::onToggleCommRangeOverlay}},
	mBtnTogglePoliceOverlay{Control::getImage("ui/icons/police.png"), {this, &MapViewState::onTogglePoliceOverlay}},
	mBtnToggleIntegrityOverlay{Control::getImage("ui/icons/integrity.png"), {this, &MapViewState::onToggleIntegrityOverlay}},
	mBtnToggleAnimations{Control::getImage("ui/icons/animations.png"), {this, &MapViewState::onToggleAnimations}},
	mBtnToggleClassicTerrain{Control::getImage("ui/icons/terrain_style.png"), {this, &MapViewState::onToggleClassicTerrain}},
	mCheatMenu{{this, &MapViewState::onCheatCodeEntry}},
	mDiggerDirection{{this, &MapViewState::onDiggerSelectionDialog}},
	mFileIoDialog{gameState.fileIoDialog()},
	mGameOverDialog{{this, &MapViewState::onGameOver}},
	mGameOptionsDialog{
		{this, &MapViewState::onOpenSaveGameDialog},
		{this, &MapViewState::onOpenLoadGameDialog},
		{this, &MapViewState::onOpenHelpDialog},
		{this, &MapViewState::onGameOver},
		{this, &MapViewState::onReturnToGame},
	},
	mVictoryDialog{{this, &MapViewState::onVictoryContinue}, {this, &MapViewState::onGameOver}},
	mNotificationArea{{this, &MapViewState::onNotificationClicked}},
	mNotificationWindow{{this, &MapViewState::onTakeMeThere}},
	mPopulationPanel{mPopulationModel, mPopulationPool, mMorale},
	mStructureInspector{mStructureManager, {this, &MapViewState::onOpenStructureReport}},
	mQuitHandler{quitHandler},
	mPoliceOverlays{static_cast<std::vector<Tile*>::size_type>(mTileMap->maxDepth() + 1)},
	mResourceInfoBar{mResourcesCount, mStructureManager, mPopulationModel, mMorale, mRobotPool, mFood},
	mRobotDeploymentSummary{mRobotPool},
	mMiniMap{std::make_unique<MiniMap>(*mMapView, *mTileMap, mStructureManager, mDeployedRobots, *mOreHaulRoutes, planetAttributes.mapImagePath)},
	mDetailMap{std::make_unique<DetailMap>(*mMapView, *mTileMap, planetAttributes.tilesetPath)},
	mNavControl{std::make_unique<NavControl>(*mMapView)}
{
	mMapView->mapViewLocation({{8, 8}, 0});
	setMeanSolarDistance(mPlanetAttributes.meanSolarDistance);
	NAS2D::Utility<NAS2D::EventHandler>::get().windowResized().connect({this, &MapViewState::onWindowResized});
}


MapViewState::~MapViewState()
{
	mRobotPool.removeDeployedRobots();

	setCursor(PointerType::Normal);

	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.keyDown().disconnect({this, &MapViewState::onKeyDown});
	eventHandler.mouseButtonDown().disconnect({this, &MapViewState::onMouseDown});
	eventHandler.mouseButtonUp().disconnect({this, &MapViewState::onMouseUp});
	eventHandler.mouseMotion().disconnect({this, &MapViewState::onMouseMove});
	eventHandler.mouseWheel().disconnect({this, &MapViewState::onMouseWheel});
	eventHandler.mouseDoubleClick().disconnect({this, &MapViewState::onMouseDoubleClick});
	eventHandler.windowResized().disconnect({this, &MapViewState::onWindowResized});

	mOreHaulRoutes->clear();
}


/**
 * Initialize values, the UI and set up event handling.
 */
void MapViewState::initialize()
{
	StructureCatalog::init("StructureTypes.xml");
	ProductCatalog::init("ProductTypes.xml");

	// UI
	initUi();
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();

	setCursor(PointerType::Normal);

	mPopulationPool.population(&mPopulationModel);

	if (mLoadingExisting)
	{
		load(*mExistingToLoad);
	}
	else
	{
		mTerraforming.resetForPlanet(Terraforming::planetFromTilesetPath(mPlanetAttributes.tilesetPath));
		mRebelColony.reset();
		mStructureManager.spaceProgram(mSpaceProgram);
		mStructureManager.researchEffects(mResearchEffects);
		mStructureManager.updateEnergy();
		recordColonySnapshot();
	}

	configureDetailMap();
	mPopulationPanel.colonyHistory(&mColonyHistory);
	mResourceBreakdownPanel.colonyHistory(&mColonyHistory);
	mGameOptionsDialog.ambientEffectsChangedHandler({this, &MapViewState::onAmbientEffectsChanged});

	mResourceInfoBar.ignoreGlow(mTurnCount == 0);

	setupUiPositions(renderer.size());
	if (mTutorialActive)
	{
		centerTutorial();
		refreshTutorial();
	}
	else if (mTurnCount == 0 && mStructureManager.count() == 0)
	{
		startLandingSurvey();
	}

	mReportsState.injectOreHaulRoutes(*mOreHaulRoutes);
	mReportsState.injectColonyHistory(mColonyHistory);
	mReportsState.injectTechnology(mTechnologyReader, mResearchTracker);
	mReportsState.injectSpaceProgram(
		mSpaceProgram,
		mResourcesCount,
		mResearchTracker,
		mPopulationModel,
		{this, &MapViewState::onLaunchSatellite},
		{this, &MapViewState::onLaunchOrbitalColonyPayload}
	);
	mReportsState.injectPlanetary(
		mTerraforming,
		mRebelColony,
		mSpaceProgram,
		mResourcesCount,
		mResearchTracker,
		mPopulationModel,
		{this, &MapViewState::onLaunchOrbitalMirror},
		{this, &MapViewState::onLaunchCometRedirect},
		{this, &MapViewState::onRebelAction}
	);

	mFade.fadeIn(constants::FadeSpeed);

	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();

	eventHandler.keyDown().connect({this, &MapViewState::onKeyDown});
	eventHandler.mouseButtonDown().connect({this, &MapViewState::onMouseDown});
	eventHandler.mouseButtonUp().connect({this, &MapViewState::onMouseUp});
	eventHandler.mouseMotion().connect({this, &MapViewState::onMouseMove});
	eventHandler.mouseWheel().connect({this, &MapViewState::onMouseWheel});
	eventHandler.mouseDoubleClick().connect({this, &MapViewState::onMouseDoubleClick});
}


void MapViewState::onAmbientEffectsChanged(bool enabled)
{
	mBtnToggleAnimations.toggle(!enabled);
	if (mDetailMap)
	{
		mDetailMap->ambientEffects(enabled);
	}
}


void MapViewState::configureDetailMap()
{
	if (!mDetailMap)
	{
		return;
	}
	mDetailMap->oreHaulRoutes(mOreHaulRoutes.get());
	const auto& config = NAS2D::Utility<NAS2D::Configuration>::get();
	const bool animationsEnabled = config["options"].get<bool>("ambient-effects", true);
	mBtnToggleAnimations.toggle(!animationsEnabled);
	mDetailMap->ambientEffects(animationsEnabled);
	const bool classicTerrain = config["options"].get<bool>("classic-terrain", false);
	mBtnToggleClassicTerrain.toggle(classicTerrain);
	mDetailMap->classicTerrain(classicTerrain);
	mDetailMap->showIntegrityBars(mBtnToggleIntegrityOverlay.isPressed());
	mDetailMap->leggedRobots(mResearchTracker.isCompleted(5060));

	NAS2D::Color dustTint{215, 165, 128};
	if (mPlanetAttributes.tilesetPath.find("merc") != std::string::npos)
	{
		dustTint = NAS2D::Color{192, 190, 194};
	}
	else if (mPlanetAttributes.tilesetPath.find("gany") != std::string::npos)
	{
		dustTint = NAS2D::Color{210, 204, 196};
	}
	mDetailMap->surfaceDustTint(dustTint);
	syncPlanetaryVisuals();
}


void MapViewState::syncPlanetaryVisuals()
{
	if (mDetailMap)
	{
		mDetailMap->terraformingVisuals(mTerraforming.atmosphere, mTerraforming.water, mTerraforming.biomass);
	}
	if (mMiniMap)
	{
		mMiniMap->terraformingVisuals(mTerraforming.water, mTerraforming.biomass);
		mMiniMap->rebelBeacon(
			mRebelColony.status == RebelStatus::Active,
			{mRebelColony.sectorX, mRebelColony.sectorY},
			mRebelColony.isHostile()
		);
	}
	mPopulationPanel.openAirWorld(mTerraforming.isShirtSleeveWorld());
	const int effectiveChapCap = static_cast<int>(std::lround(static_cast<float>(mStructureManager.totalChapCapacity()) * mTerraforming.chapCapacityMultiplier()));
	mPopulationPanel.chapCapacity(effectiveChapCap);
}


void MapViewState::onActivate()
{
	unhideUi();
}


void MapViewState::triggerMassDriverLaunchAnimation()
{
	const Structure* targetDriver = nullptr;
	for (const auto* massDriver : mStructureManager.structureList(StructureID::MassDriver))
	{
		if (massDriver && massDriver->operational())
		{
			targetDriver = massDriver;
			break;
		}
	}
	if (!targetDriver) { return; }

	mGameState.showMapView();
	if (mMapView)
	{
		changeViewDepth(0);
		mMapView->centerOn(targetDriver->xyz().xy);
	}
	mPendingMassDriverFire = true;
	mMassDriverFireTimer.reset();
}


void MapViewState::onDeactivate()
{
	clearBuildDrag();
	mMapDragActive = false;
	mMapDragMoved = false;
	mGameOverDialog.enabled(false);
	mGameOptionsDialog.enabled(false);
	mVictoryDialog.enabled(false);

	hideUi();
}


void MapViewState::focusOnStructure(const Structure* structure)
{
	if (!structure) { return; }
	onTakeMeThere(structure->xyz());
}


void MapViewState::focusOnCommandCenter()
{
	if (mStructureManager.hasCommandCenter())
	{
		focusOnStructure(&mStructureManager.firstCc());
	}
	else
	{
		const auto seedLanders = mStructureManager.getStructures<SeedLander>();
		if (!seedLanders.empty())
		{
			focusOnStructure(seedLanders.front());
		}
	}
}


void MapViewState::difficulty(Difficulty difficulty)
{
	mDifficulty = difficulty;
}


/**
 * Updates the entire state of the game.
 */
NAS2D::State* MapViewState::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	const auto windowClientRect = NAS2D::Rectangle{{0, 0}, renderer.size()};

	// Game's over, don't bother drawing anything else
	if (mGameOverDialog.visible())
	{
		renderer.drawBoxFilled(windowClientRect, NAS2D::Color::Black);
		mGameOverDialog.update();

		updateFade(renderer, mFade);

		return this;
	}

	renderer.drawImageStretched(mBackground, windowClientRect);

	if (mTutorialActive) { updateTutorialTarget(); }
	if (mPendingMassDriverFire && mMassDriverFireTimer.elapsedTicks().milliseconds >= 250)
	{
		mPendingMassDriverFire = false;
		playSoundEffect(SoundEffect::MassDriverLaunch);
		for (auto* massDriver : mStructureManager.structureList(StructureID::MassDriver))
		{
			if (massDriver && massDriver->operational())
			{
				massDriver->triggerAnimation("firing");
			}
		}
	}
	if (mPendingVictoryDialog && mVictoryDialogTimer.elapsedTicks().milliseconds >= 1350)
	{
		mPendingVictoryDialog = false;
		playSoundEffect(SoundEffect::VictoryFanfare);
		mVictoryDialog.setSummary(mPendingVictorySummary);
		mVictoryDialog.show();
		updateModalActionButtons();
	}
	mDetailMap->showRange(mBtnToggleCommRangeOverlay.isPressed(), mSpaceProgram.hasGlobalComms());
	mDetailMap->update();
	mDetailMap->draw(renderer);

	// FIXME: Ugly / hacky
	if (modalUiElementDisplayed())
	{
		renderer.drawBoxFilled(windowClientRect, NAS2D::Color{0, 0, 0, 165});
	}

	updateModalActionButtons();
	mModalWasVisible = modalUiElementDisplayed();
	drawUI();

	updateFade(renderer, mFade);

	return this;
}


void MapViewState::updatePlayerResources()
{
	const auto structureIsOreStore = [](const Structure& structure) { return structure.isOreStore(); };
	const auto& storageStructures = mStructureManager.getStructures(structureIsOreStore);

	StorableResources resources;
	for (auto* structure : storageStructures)
	{
		resources += structure->storage();
	}
	mResourcesCount = resources;
}


void MapViewState::onWindowResized(NAS2D::Vector<int> newSize)
{
	clearBuildDrag();
	mMapDragActive = false;
	mMapDragMoved = false;
	setupUiPositions(newSize);
	if (mTutorialActive) { centerTutorial(); }
	if (mLandingSurvey && mLandingSurvey->pinned) { mMapView->centerOn(mLandingSurvey->site->center); }
}


/**
 * Key down event handler.
 */
void MapViewState::onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier mod, bool repeat)
{
	if (!active()) { return; }

	// FIXME: Ugly / hacky
	if (modalUiElementDisplayed())
	{
		return;
	}

	if (mCheatMenu.visible() && mCheatMenu.hasFocus())
	{
		return;
	}

	if (key == NAS2D::KeyCode::F1)
	{
		mReportsState.showReport();
		return;
	}

	const int shiftMoveScalar = NAS2D::EventHandler::shift(mod) ? 5 : 1;

	switch(key)
	{

		case NAS2D::KeyCode::W:
		case NAS2D::KeyCode::Up:
			moveView(MapOffsetNorthWest * shiftMoveScalar);
			break;

		case NAS2D::KeyCode::S:
		case NAS2D::KeyCode::Down:
			moveView(MapOffsetSouthEast * shiftMoveScalar);
			break;

		case NAS2D::KeyCode::A:
		case NAS2D::KeyCode::Left:
			moveView(MapOffsetSouthWest * shiftMoveScalar);
			break;

		case NAS2D::KeyCode::D:
		case NAS2D::KeyCode::Right:
			moveView(MapOffsetNorthEast * shiftMoveScalar);
			break;

		case NAS2D::KeyCode::Num0:
			changeViewDepth(0);
			break;

		case NAS2D::KeyCode::Num1:
			changeViewDepth(1);
			break;

		case NAS2D::KeyCode::Num2:
			changeViewDepth(2);
			break;

		case NAS2D::KeyCode::Num3:
			changeViewDepth(3);
			break;

		case NAS2D::KeyCode::Num4:
			changeViewDepth(4);
			break;

		case NAS2D::KeyCode::PageUp:
			moveView(MapOffsetUp);
			break;

		case NAS2D::KeyCode::PageDown:
			moveView(MapOffsetDown);
			break;


		case NAS2D::KeyCode::Home:
			changeViewDepth(0);
			break;

		case NAS2D::KeyCode::End:
			changeViewDepth(mTileMap->maxDepth());
			break;

		case NAS2D::KeyCode::F10:
			if (NAS2D::Utility<NAS2D::EventHandler>::get().control(mod) && NAS2D::Utility<NAS2D::EventHandler>::get().shift(mod))
			{
				mCheatMenu.show();
				mWindowStack.bringToFront(mCheatMenu);
			}
			break;

		case NAS2D::KeyCode::F2:
			onOpenSaveGameDialog();
			break;

		case NAS2D::KeyCode::F3:
			mFileIoDialog.showOpen(constants::SaveGamePath);
			updateModalActionButtons();
			break;

		case NAS2D::KeyCode::F5:
			quickSave();
			break;

		case NAS2D::KeyCode::F9:
			quickLoad();
			break;

		case NAS2D::KeyCode::C:
			focusOnCommandCenter();
			break;

		case NAS2D::KeyCode::Minus:
		case NAS2D::KeyCode::KeypadMinus:
			mDetailMap->zoomOut();
			break;

		case NAS2D::KeyCode::Equal:
		case NAS2D::KeyCode::Plus:
		case NAS2D::KeyCode::KeypadPlus:
			mDetailMap->zoomIn();
			break;

		case NAS2D::KeyCode::Backspace:
			mDetailMap->resetZoom();
			break;

		case NAS2D::KeyCode::O:
			onToggleObjectivesDialog();
			break;

		case NAS2D::KeyCode::R:
			if (!repeat && mBtnToggleCommRangeOverlay.enabled())
			{
				mBtnToggleCommRangeOverlay.toggle(!mBtnToggleCommRangeOverlay.isPressed());
				onToggleCommRangeOverlay();
			}
			break;

		case NAS2D::KeyCode::I:
			mBtnToggleIntegrityOverlay.toggle(!mBtnToggleIntegrityOverlay.isPressed());
			onToggleIntegrityOverlay();
			break;

		case NAS2D::KeyCode::Tab:
			cycleAttentionStructure();
			break;

		case NAS2D::KeyCode::H:
			if (mModalWasVisible)
			{
				break;
			}
			onOpenHelpDialog();
			break;

		case NAS2D::KeyCode::Escape:
			if (mModalWasVisible)
			{
				break;
			}
			if (mLandingSurvey && mLandingSurvey->mode == LandingSurvey::Mode::Manual && mLandingSurvey->pinned && !hasActiveOverlayWindow())
			{
				mLandingSurvey->manual();
			}
			else if (mMapObjectPicker.isInserting() || hasActiveOverlayWindow())
			{
				resetUi();
			}
			else
			{
				mGameOptionsDialog.show();
				updateModalActionButtons();
			}
			break;

		case NAS2D::KeyCode::Enter:
			if (!mModalWasVisible && mBtnTurns.enabled()) { nextTurn(); }
			break;

		default:
			break;
	}
}


bool MapViewState::pointInBreakdownPanel(NAS2D::Point<int> position) const
{
	return (mResourceInfoBar.isResourcePanelVisible() && mResourceBreakdownPanel.area().contains(position)) ||
		(mResourceInfoBar.isPopulationPanelVisible() && mPopulationPanel.area().contains(position));
}


void MapViewState::onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!active()) { return; }

	if (modalUiElementDisplayed()) { return; }

	if (mWindowStack.pointInWindow(position))
	{
		mWindowStack.updateStack(position);
		return;
	}

	mDetailMap->updateMousePosition(position);

	if (button == NAS2D::MouseButton::Left)
	{
		if (mTutorialActive && onTutorialClick(position)) { return; }
		if (mLandingSurvey && onLandingClick(position)) { return; }
		if (mResourceInfoBar.onClick(position)) { return; }
		if (mTooltipSystemButton.area().contains(position))
		{
			onSystemMenu();
			return;
		}
		if (mHudReportsRect.contains(position))
		{
			mReportsState.showReport();
			return;
		}
		if (mHudCommandCenterRect.size.x > 0 && mHudCommandCenterRect.contains(position))
		{
			focusOnCommandCenter();
			return;
		}
		if (mHudGoalsRect.contains(position))
		{
			onToggleObjectivesDialog();
			return;
		}
		if (mHudResearchRect.size.x > 0 && mHudResearchRect.contains(position))
		{
			onShowResearchReport();
			return;
		}

		if (mHudZoomOutRect.size.x > 0 && mHudZoomOutRect.contains(position))
		{
			mDetailMap->zoomOut();
			return;
		}
		if (mHudZoomResetRect.size.x > 0 && mHudZoomResetRect.contains(position))
		{
			mDetailMap->resetZoom();
			return;
		}
		if (mHudZoomInRect.size.x > 0 && mHudZoomInRect.contains(position))
		{
			mDetailMap->zoomIn();
			return;
		}

		const auto oldDepth = mMapView->currentDepth();
		mNavControl->onClick(position);
		if (oldDepth != mMapView->currentDepth())
		{
			onChangeDepth(oldDepth, mMapView->currentDepth());
		}
		if (mNavControl->area().contains(position))
		{
			return;
		}
	}

	if (pointInBreakdownPanel(position)) { return; }

	if ((button == NAS2D::MouseButton::Left) &&
		isDragBuildMode() &&
		mDetailMap->area().contains(position) &&
		!mBottomUiRect.contains(position) &&
		!mNotificationArea.area().contains(position) &&
		mDetailMap->isMouseOverTile())
	{
		const auto tilePos = mDetailMap->mouseTilePosition();
		if (mTileMap->isValidPosition(tilePos))
		{
			mBuildDragActive = true;
			mBuildDragAxisLocked = false;
			mBuildDragHorizontalFirst = true;
			mBuildDragStartTile = tilePos;
			mBuildDragTiles = {tilePos};
			rebuildDragPreview();
			return;
		}
	}

	if ((button == NAS2D::MouseButton::Left || button == NAS2D::MouseButton::Right || button == NAS2D::MouseButton::Middle) &&
		mDetailMap->area().contains(position) &&
		!mBottomUiRect.contains(position) &&
		(mLandingSurvey || !mNotificationArea.area().contains(position)))
	{
		mMapDragActive = true;
		mMapDragMoved = false;
		mMapDragButton = button;
		mMapDragStart = position;
		mMapDragAnchor = position.to<float>();
		return;
	}
}


void MapViewState::onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> /*relative*/)
{
	mResourceInfoBar.updateHover(position);
	if (!active() || modalUiElementDisplayed())
	{
		mMapDragActive = false;
		mMapDragMoved = false;
		clearBuildDrag();
		return;
	}

	if (mBuildDragActive)
	{
		mDetailMap->updateMousePosition(position);
		if (!mDetailMap->isMouseOverTile()) { return; }
		const auto curTile = mDetailMap->mouseTilePosition();
		if (!mTileMap->isValidPosition(curTile) || curTile.z != mBuildDragStartTile.z) { return; }

		if (mMapObjectPicker.isInsertingRobot() && mMapObjectPicker.selectedRobotIndex() == RobotTypeIndex::Dozer)
		{
			if (mBuildDragTiles.size() < 25 &&
				std::find_if(mBuildDragTiles.begin(), mBuildDragTiles.end(), [&](const MapCoordinate& c) {
					return c.xy == curTile.xy && c.z == curTile.z;
				}) == mBuildDragTiles.end())
			{
				mBuildDragTiles.push_back(curTile);
			}
		}
		else
		{
			const int dx = curTile.xy.x - mBuildDragStartTile.xy.x;
			const int dy = curTile.xy.y - mBuildDragStartTile.xy.y;
			if (!mBuildDragAxisLocked && (dx != 0 || dy != 0))
			{
				mBuildDragHorizontalFirst = (std::abs(dx) >= std::abs(dy));
				mBuildDragAxisLocked = true;
			}
			else if (dx == 0 && dy == 0)
			{
				mBuildDragAxisLocked = false;
			}

			mBuildDragTiles.clear();
			mBuildDragTiles.push_back(mBuildDragStartTile);
			int cx = mBuildDragStartTile.xy.x;
			int cy = mBuildDragStartTile.xy.y;
			const int stepX = (dx > 0) ? 1 : -1;
			const int stepY = (dy > 0) ? 1 : -1;
			const auto stepAxisX = [&]() {
				while (cx != curTile.xy.x && mBuildDragTiles.size() < 40)
				{
					cx += stepX;
					mBuildDragTiles.push_back({{cx, cy}, mBuildDragStartTile.z});
				}
			};
			const auto stepAxisY = [&]() {
				while (cy != curTile.xy.y && mBuildDragTiles.size() < 40)
				{
					cy += stepY;
					mBuildDragTiles.push_back({{cx, cy}, mBuildDragStartTile.z});
				}
			};
			if (mBuildDragHorizontalFirst) { stepAxisX(); stepAxisY(); }
			else { stepAxisY(); stepAxisX(); }
		}

		rebuildDragPreview();
		return;
	}

	if (!mMapDragActive)
	{
		if (mLandingSurvey && mLandingSurvey->mode == LandingSurvey::Mode::Manual && !mLandingSurvey->pinned &&
			mDetailMap->area().contains(position) && !mWindowStack.pointInWindow(position))
		{
			mDetailMap->updateMousePosition(position);
			if (mDetailMap->isMouseOverTile()) { mLandingSurvey->preview(mDetailMap->mouseTilePosition().xy, false); }
		}
		return;
	}

	if (!mMapDragMoved)
	{
		if ((position - mMapDragStart).lengthSquared() < 12 * 12) { return; }
		mMapDragMoved = true;
	}

	const auto move = mMapDragAnchor - position.to<float>();
	const float zoom = mDetailMap->zoom();
	const float tileW = 128.0f * zoom;
	const float tileH = 55.0f * zoom;
	const float exactX = (move.x * tileH + move.y * tileW) / (tileW * tileH);
	const float exactY = (move.y * tileW - move.x * tileH) / (tileW * tileH);
	const int stepX = static_cast<int>(std::trunc(exactX));
	const int stepY = static_cast<int>(std::trunc(exactY));

	if (stepX != 0 || stepY != 0)
	{
		moveView({{stepX, stepY}, 0});
		mMapDragAnchor.x -= static_cast<float>(stepX - stepY) * (tileW * 0.5f);
		mMapDragAnchor.y -= static_cast<float>(stepX + stepY) * (tileH * 0.5f);
		mDetailMap->updateMousePosition(position);
	}
}


void MapViewState::onMouseUp(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (mBuildDragActive && button == NAS2D::MouseButton::Left)
	{
		const std::size_t tileCount = mBuildDragTiles.size();
		if (tileCount <= 1)
		{
			clearBuildDrag();
			if (active() && !modalUiElementDisplayed())
			{
				mDetailMap->updateMousePosition(position);
				if (mDetailMap->isMouseOverTile())
				{
					onClickMap();
				}
			}
		}
		else
		{
			executeDragBuild();
			clearBuildDrag();
		}
		return;
	}

	if (!mMapDragActive || button != mMapDragButton) { return; }

	const bool wasDragged = mMapDragMoved;
	mMapDragActive = false;
	mMapDragMoved = false;

	if (wasDragged || !active() || modalUiElementDisplayed()) { return; }

	mDetailMap->updateMousePosition(position);

	if (button == NAS2D::MouseButton::Right || button == NAS2D::MouseButton::Middle)
	{
		if (mLandingSurvey && mLandingSurvey->mode == LandingSurvey::Mode::Manual && mLandingSurvey->pinned)
		{
			mLandingSurvey->manual();
			return;
		}
		if (mMapObjectPicker.isInserting())
		{
			resetUi();
			return;
		}

		if (!mDetailMap->isMouseOverTile()) { return; }
		const auto tilePosition = mDetailMap->mouseTilePosition();
		if (!mTileMap->isValidPosition(tilePosition)) { return; }

		const bool inspectModifier = NAS2D::Utility<NAS2D::EventHandler>::get().shift() ||
			button == NAS2D::MouseButton::Middle;

		onInspect(tilePosition, inspectModifier);
		return;
	}

	if (button == NAS2D::MouseButton::Left)
	{
		if (mDetailMap->isMouseOverTile())
		{
			onClickMap();
		}
	}
}


void MapViewState::onMouseWheel(NAS2D::Vector<int> scrollAmount)
{
	if (!active() || modalUiElementDisplayed() || mWindowStack.pointInWindow(MOUSE_COORDS)) { return; }
	if (!mDetailMap->area().contains(MOUSE_COORDS)) { return; }

	const auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	if (eventHandler.control() || eventHandler.shift())
	{
		if (scrollAmount.y > 0)
		{
			mDetailMap->zoomIn();
		}
		else if (scrollAmount.y < 0)
		{
			mDetailMap->zoomOut();
		}
		return;
	}

	if (scrollAmount.y > 0)
	{
		moveView(MapOffsetUp);
	}
	else if (scrollAmount.y < 0)
	{
		moveView(MapOffsetDown);
	}
}


void MapViewState::onMouseDoubleClick(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!active()) { return; }

	if (button == NAS2D::MouseButton::Left)
	{
		if (modalUiElementDisplayed() || (mTutorialActive && mTutorialPanel.contains(position))) { return; }
		if (mWindowStack.pointInWindow(position) || pointInBreakdownPanel(position)) { return; }
		mDetailMap->updateMousePosition(position);
		if (!mDetailMap->isMouseOverTile()) { return; }
		const auto tilePosition = mDetailMap->mouseTilePosition();
		if (!mTileMap->isValidPosition(tilePosition)) { return; }

		auto& tile = mTileMap->getTile(tilePosition);
		if (tile.hasStructure())
		{
			mReportsState.showReport(*tile.structure());
		}
	}
}


void MapViewState::onMapObjectSelectionChanged()
{
	clearBuildDrag();
	setCursor(mMapObjectPicker.isInserting() ? PointerType::PlaceTile : PointerType::Normal);
}


bool MapViewState::isDragBuildMode() const
{
	if (mTutorialActive) { return false; }
	return mMapObjectPicker.isInsertingTube() ||
		(mMapObjectPicker.isInsertingStructure() && mMapObjectPicker.selectedStructureId() == StructureID::Road) ||
		(mMapObjectPicker.isInsertingRobot() && mMapObjectPicker.selectedRobotIndex() == RobotTypeIndex::Dozer);
}


void MapViewState::clearBuildDrag()
{
	mBuildDragActive = false;
	mBuildDragAxisLocked = false;
	mBuildDragTiles.clear();
	if (mDetailMap)
	{
		mDetailMap->clearDragPreview();
	}
}


void MapViewState::rebuildDragPreview()
{
	if (!mDetailMap || mBuildDragTiles.empty())
	{
		return;
	}

	std::vector<DetailMap::DragPreviewTile> preview;
	preview.reserve(mBuildDragTiles.size());
	int validCount = 0;
	std::string badge;

	if (mMapObjectPicker.isInsertingTube())
	{
		// Evaluate connectivity starting from whichever end connects to the colony
		std::vector<MapCoordinate> ordered = mBuildDragTiles;
		bool reversed = false;
		if (ordered.size() > 1 &&
			!validTubeConnection(*mTileMap, ordered.front()) &&
			validTubeConnection(*mTileMap, ordered.back()))
		{
			std::reverse(ordered.begin(), ordered.end());
			reversed = true;
		}
		bool prevValidTube = false;
		std::vector<bool> okFlags(ordered.size(), false);
		for (std::size_t i = 0; i < ordered.size(); ++i)
		{
			auto& tile = mTileMap->getTile(ordered[i]);
			const bool clear = tile.isBulldozed() && !tile.mapObject() && !tile.oreDeposit() && tile.excavated();
			const bool connected = validTubeConnection(*mTileMap, ordered[i]) || prevValidTube;
			okFlags[i] = clear && connected;
			prevValidTube = okFlags[i];
			if (okFlags[i]) { ++validCount; }
		}
		for (std::size_t i = 0; i < ordered.size(); ++i)
		{
			const std::size_t origIdx = reversed ? (ordered.size() - 1 - i) : i;
			preview.push_back({ordered[i], okFlags[i]});
			(void)origIdx;
		}
		badge = (validCount == static_cast<int>(ordered.size()))
			? (std::to_string(validCount) + (validCount == 1 ? " Tube" : " Tubes"))
			: (std::to_string(validCount) + " / " + std::to_string(ordered.size()) + " valid Tubes");
	}
	else if (mMapObjectPicker.isInsertingStructure() && mMapObjectPicker.selectedStructureId() == StructureID::Road)
	{
		const auto roadCost = mResearchEffects.applyStructureCost(StructureCatalog::costToBuild(StructureID::Road));
		StorableResources runningCost{};
		for (const auto& coord : mBuildDragTiles)
		{
			auto& tile = mTileMap->getTile(coord);
			const bool clear = tile.excavated() && tile.isBulldozed() && !tile.mapObject() && !mTileMap->hasOreDeposit(coord) && mStructureManager.isInCcRange(coord.xy);
			const bool canAfford = (runningCost + roadCost) <= mResourcesCount;
			const bool ok = clear && canAfford;
			if (ok)
			{
				runningCost += roadCost;
				++validCount;
			}
			preview.push_back({coord, ok});
		}
		badge = std::to_string(validCount) + (validCount == 1 ? " Road" : " Roads");
		if (validCount > 0)
		{
			badge += " (CM:" + std::to_string(runningCost.resources[0]) + " CN:" + std::to_string(runningCost.resources[1]) + ")";
		}
	}
	else if (mMapObjectPicker.isInsertingRobot() && mMapObjectPicker.selectedRobotIndex() == RobotTypeIndex::Dozer)
	{
		const int availDozers = static_cast<int>(mRobotPool.getAvailableCount(RobotTypeIndex::Dozer));
		const std::size_t maxCtrl = mRobotPool.robotControlMax();
		const std::size_t curCtrl = mRobotPool.currentControlCount();
		const int freeSlots = (maxCtrl > curCtrl) ? static_cast<int>(maxCtrl - curCtrl) : 0;
		const int cap = std::min(availDozers, freeSlots);
		for (const auto& coord : mBuildDragTiles)
		{
			auto& tile = mTileMap->getTile(coord);
			// Safety guardrail: drag-dozing only clears rough terrain or destroyed ruins (never live structures)
			const bool isRuin = tile.hasStructure() && tile.structure()->destroyed();
			const bool terrainNeedsClearing = (!tile.isBulldozed() && !tile.mapObject()) || isRuin;
			const bool ok = tile.excavated() &&
				mStructureManager.isInCommRange(coord.xy) &&
				!tile.oreDeposit() &&
				terrainNeedsClearing &&
				(validCount < cap);
			if (ok) { ++validCount; }
			preview.push_back({coord, ok});
		}
		badge = std::to_string(validCount) + " / " + std::to_string(cap) + " Dozers";
	}

	mDetailMap->setDragPreview(std::move(preview), std::move(badge));
}


void MapViewState::executeDragBuild()
{
	if (!active() || modalUiElementDisplayed() || mBuildDragTiles.empty())
	{
		return;
	}

	if (mMapObjectPicker.isInsertingTube())
	{
		std::vector<MapCoordinate> ordered = mBuildDragTiles;
		if (ordered.size() > 1 &&
			!validTubeConnection(*mTileMap, ordered.front()) &&
			validTubeConnection(*mTileMap, ordered.back()))
		{
			std::reverse(ordered.begin(), ordered.end());
		}

		int placed = 0;
		for (const auto& coord : ordered)
		{
			auto& tile = mTileMap->getTile(coord);
			if (tile.isBulldozed() && !tile.mapObject() && !tile.oreDeposit() && tile.excavated() && validTubeConnection(*mTileMap, coord))
			{
				insertTube(tile);
				++placed;
			}
		}
		if (placed > 0)
		{
			playSoundEffect(SoundEffect::PlaceTube);
			updateConnectedness();
		}
		else
		{
			playSoundEffect(SoundEffect::InvalidAction);
			doAlertMessage(constants::AlertInvalidStructureAction, constants::AlertTubeInvalidLocation);
		}
	}
	else if (mMapObjectPicker.isInsertingStructure() && mMapObjectPicker.selectedStructureId() == StructureID::Road)
	{
		const auto roadCost = mResearchEffects.applyStructureCost(StructureCatalog::costToBuild(StructureID::Road));
		int placed = 0;
		for (const auto& coord : mBuildDragTiles)
		{
			auto& tile = mTileMap->getTile(coord);
			if (tile.excavated() && tile.isBulldozed() && !tile.mapObject() && !mTileMap->hasOreDeposit(coord) &&
				mStructureManager.isInCcRange(coord.xy) && roadCost <= mResourcesCount)
			{
				mStructureManager.create(StructureID::Road, tile);
				updateSurroundingTubeConnectorDir(coord);
				auto mutableCost = roadCost;
				removeRefinedResources(mutableCost);
				++placed;
			}
		}
		if (placed > 0)
		{
			playSoundEffect(SoundEffect::PlaceStructure);
			updatePlayerResources();
			updateStructuresAvailability();
			updateRoads();
		}
		else
		{
			playSoundEffect(SoundEffect::InvalidAction);
		}
	}
	else if (mMapObjectPicker.isInsertingRobot() && mMapObjectPicker.selectedRobotIndex() == RobotTypeIndex::Dozer)
	{
		int deployed = 0;
		for (const auto& coord : mBuildDragTiles)
		{
			if (!mRobotPool.robotAvailable(RobotTypeIndex::Dozer) || !mRobotPool.isControlCapacityAvailable())
			{
				break;
			}
			auto& tile = mTileMap->getTile(coord);
			const bool isRuin = tile.hasStructure() && tile.structure()->destroyed();
			const bool terrainNeedsClearing = (!tile.isBulldozed() && !tile.mapObject()) || isRuin;
			if (!tile.excavated() || !mStructureManager.isInCommRange(coord.xy) || tile.oreDeposit() || !terrainNeedsClearing)
			{
				continue;
			}
			if (isRuin)
			{
				mStructureInspector.hideStructure(*tile.structure());
				removeStructure(tile);
			}
			mRobotPool.deployDozer(tile);
			++deployed;
		}
		if (deployed > 0)
		{
			playSoundEffect(SoundEffect::DeployRobot);
			populateRobotMenu();
			if (!mRobotPool.robotAvailable(RobotTypeIndex::Dozer))
			{
				mMapObjectPicker.clearBuildMode();
			}
			else
			{
				mRobots.setSelectionByMeta(static_cast<int>(RobotTypeIndex::Dozer));
			}
		}
		else
		{
			playSoundEffect(SoundEffect::InvalidAction);
		}
	}
}


void MapViewState::hideInspectors()
{
	mTileInspector.hide();
	mRobotInspector.hide();
	mStructureInspector.hide();
	mFactoryProduction.hide();
	mWarehouseInspector.hide();
	mMineOperationsWindow.hide();
}


bool MapViewState::hasActiveOverlayWindow() const
{
	return mTileInspector.visible() ||
		mStructureInspector.visible() ||
		mFactoryProduction.visible() ||
		mDiggerDirection.visible() ||
		mAnnouncement.visible() ||
		mWarehouseInspector.visible() ||
		mMineOperationsWindow.visible() ||
		mRobotInspector.visible() ||
		mNotificationWindow.visible() ||
		mCheatMenu.visible();
}


void MapViewState::onInspect(const MapCoordinate& tilePosition, bool inspectModifier)
{
	hideInspectors();

	auto& tile = mTileMap->getTile(tilePosition);
	if (!tile.hasMapObject())
	{
		onInspectTile(tile);
	}
	else if (tile.hasRobot())
	{
		onInspectRobot(*tile.robot());
	}
	else if (tile.hasStructure())
	{
		onInspectStructure(*tile.structure(), inspectModifier);
	}
}


void MapViewState::onInspectStructure(Structure& structure, bool inspectModifier)
{
	const bool notDisabled = structure.isOperable();
	const bool preferStructureSpecificView = notDisabled && !inspectModifier;

	if (structure.isFactory() && preferStructureSpecificView)
	{
		mFactoryProduction.factory(&dynamic_cast<Factory&>(structure));
		mFactoryProduction.show();
		mWindowStack.bringToFront(mFactoryProduction);
	}
	else if (structure.isWarehouse() && preferStructureSpecificView)
	{
		mWarehouseInspector.warehouse(&dynamic_cast<Warehouse&>(structure));
		mWarehouseInspector.show();
		mWindowStack.bringToFront(mWarehouseInspector);
	}
	else if (structure.isMineFacility() && preferStructureSpecificView)
	{
		mMineOperationsWindow.mineFacility(&dynamic_cast<MineFacility&>(structure));
		mMineOperationsWindow.show();
		mWindowStack.bringToFront(mMineOperationsWindow);
	}
	else
	{
		mStructureInspector.showStructure(structure);
		mWindowStack.bringToFront(mStructureInspector);
	}
}


void MapViewState::onInspectRobot(Robot& robot)
{
	mRobotInspector.focusOnRobot(&robot, !mTutorialActive);
	mRobotInspector.show();
	mWindowStack.bringToFront(mRobotInspector);
}


void MapViewState::onInspectTile(Tile& tile)
{
	mTileInspector.tile(tile);
	mTileInspector.show();
	mWindowStack.bringToFront(mTileInspector);
}


void MapViewState::onClickMap()
{
	if (!mDetailMap->isMouseOverTile()) { return; }
	Tile& tile = mDetailMap->mouseTile();
	if (mTutorialActive && !tutorialAllowsPlacement(tile)) { return; }
	if (mLandingSurvey)
	{
		if (mLandingSurvey->mode != LandingSurvey::Mode::Manual)
		{
			for (std::size_t i = 0; i < mLandingSurvey->suggestions.size(); ++i)
			{
				if (mLandingSurvey->suggestions[i].center == tile.xy()) { showSuggestedSite(i); return; }
			}
			mLandingSurvey->manual();
		}
		mLandingSurvey->preview(tile.xy(), true);
		if (mLandingSurvey->pinned && !mMapView->viewTileRect().inset(1).contains(tile.xy()))
		{
			mMapView->centerOn(tile.xy());
		}
		return;
	}

	if (mMapObjectPicker.isInsertingStructure())
	{
		placeStructure(tile, mMapObjectPicker.selectedStructureId());
	}
	else if (mMapObjectPicker.isInsertingRobot())
	{
		placeRobot(tile, mMapObjectPicker.selectedRobotIndex());
	}
	else if (mMapObjectPicker.isInsertingTube())
	{
		placeTubes(tile);
	}
	else if (tile.hasStructure() && tile.structure()->isAirShaft())
	{
		const auto& position = tile.xyz();
		const bool hasShaftAbove = (position.z > 0) && mTileMap->getTile({position.xy, position.z - 1}).hasStructure() && mTileMap->getTile({position.xy, position.z - 1}).structure()->isAirShaft();
		const bool hasShaftBelow = (position.z < mTileMap->maxDepth()) && mTileMap->getTile({position.xy, position.z + 1}).hasStructure() && mTileMap->getTile({position.xy, position.z + 1}).structure()->isAirShaft();

		if (hasShaftBelow && !hasShaftAbove)
		{
			changeViewDepth(position.z + 1);
		}
		else if (hasShaftAbove && !hasShaftBelow)
		{
			changeViewDepth(position.z - 1);
		}
		else if (hasShaftAbove && hasShaftBelow)
		{
			const bool goUp = NAS2D::Utility<NAS2D::EventHandler>::get().shift();
			changeViewDepth(goUp ? position.z - 1 : position.z + 1);
		}
	}

	refreshTutorial();
}


void MapViewState::onSystemMenu()
{
	mGameOptionsDialog.show();
	resetUi();
	updateModalActionButtons();
}

/**
* Handle side effects of changing depth view
*/
void MapViewState::onChangeDepth(int oldDepth, int newDepth) {
	if (mLandingSurvey)
	{
		mMapView->currentDepth(0);
		return;
	}
	playSoundEffect(SoundEffect::DepthChange);

	if (mBtnTogglePoliceOverlay.isPressed())
	{
		changePoliceOverlayDepth(oldDepth, newDepth);
	}

	if (!mMapObjectPicker.isInsertingRobot()) { mMapObjectPicker.clearBuildMode(); }

	populateStructureMenu();
	refreshTutorial();
}

void MapViewState::moveView(MapOffset offset) {
	int oldZLevel = mMapView->currentDepth();
	mMapView->moveView(offset);

	int newZLevel = mMapView->currentDepth();
	if (oldZLevel != newZLevel) {
		onChangeDepth(oldZLevel, newZLevel);
	}
}

/**
 * Changes the current view depth.
 */
void MapViewState::changeViewDepth(int depth)
{
	int oldZLevel = mMapView->currentDepth();

	mMapView->currentDepth(depth);

	int newZLevel = mMapView->currentDepth();
	if (oldZLevel != newZLevel) {
		onChangeDepth(oldZLevel, newZLevel);
	}
}


void MapViewState::updateAllTubeConnectorDir()
{
	const auto& tubes = mStructureManager.structureList(StructureID::Tube);
	for (auto* tube : tubes)
	{
		tube->updateConnections(*mTileMap);
	}
}


void MapViewState::updateSurroundingTubeConnectorDir(const MapCoordinate& updatedLocation)
{
	for (const auto& offset : DirectionClockwise4)
	{
		const auto adjacentTileLocation = updatedLocation.translate(offset);
		if (!mTileMap->isValidPosition(adjacentTileLocation)) { continue; }
		const auto& adjacentTile = mTileMap->getTile(adjacentTileLocation);
		if (adjacentTile.hasStructure())
		{
			auto& structure = *adjacentTile.structure();
			if (structure.isTube())
			{
				structure.updateConnections(*mTileMap);
			}
		}
	}
}


void MapViewState::removeStructure(Tile& tile)
{
	mStructureManager.removeStructure(*tile.structure());
	updateSurroundingTubeConnectorDir(tile.xyz());
}


void MapViewState::insertTube(Tile& tile)
{
	const auto& newTubeLocation = tile.xyz();
	auto& tube = mStructureManager.create(StructureID::Tube, tile);
	tube.updateConnections(*mTileMap);

	updateSurroundingTubeConnectorDir(newTubeLocation);
}


void MapViewState::placeTubes(Tile& tile)
{
	if (!tile.isBulldozed()) {
		playSoundEffect(SoundEffect::InvalidAction);
		doAlertMessage(constants::AlertInvalidStructureAction, constants::AlertTubeTerrain);
		return;
	}

	if (tile.mapObject() || tile.oreDeposit() || !tile.excavated()) { return; }

	if (validTubeConnection(*mTileMap, tile.xyz()))
	{
		insertTube(tile);
		playSoundEffect(SoundEffect::PlaceTube);

		// FIXME: Naive approach -- will be slow with larger colonies.
		updateConnectedness();
	}
	else
	{
		playSoundEffect(SoundEffect::InvalidAction);
		doAlertMessage(constants::AlertInvalidStructureAction, constants::AlertTubeInvalidLocation);
	}
}


/**
 * Places a structure into the map.
 */
void MapViewState::placeStructure(Tile& tile, StructureID structureID)
{
	if (structureID == StructureID::None) { throw std::runtime_error("MapViewState::placeStructure() called but structureID == STRUCTURE_NONE"); }

	const auto isSelfSustained = StructureCatalog::getType(structureID).isSelfSustained;
	if (!isSelfSustained && !mStructureManager.isInCcRange(tile.xy()))
	{
		playSoundEffect(SoundEffect::InvalidAction);
		doAlertMessage(constants::AlertInvalidStructureAction, constants::AlertStructureOutOfRange);
		return;
	}

	if (mTileMap->hasOreDeposit(tile.xyz()))
	{
		playSoundEffect(SoundEffect::InvalidAction);
		doAlertMessage(constants::AlertInvalidStructureAction, constants::AlertStructureOreDepositInWay);
		return;
	}

	if (tile.mapObject())
	{
		playSoundEffect(SoundEffect::InvalidAction);
		if (tile.hasStructure())
		{
			doAlertMessage(constants::AlertInvalidStructureAction, constants::AlertStructureTileObstructed);
		}
		else
		{
			doAlertMessage(constants::AlertInvalidStructureAction, constants::AlertStructureTileMapObject);
		}
		return;
	}

	if ((!tile.isBulldozed() && !structureIsLander(structureID)))
	{
		playSoundEffect(SoundEffect::InvalidAction);
		doAlertMessage(constants::AlertInvalidStructureAction, constants::AlertStructureTerrain);
		return;
	}

	if (!tile.excavated())
	{
		playSoundEffect(SoundEffect::InvalidAction);
		doAlertMessage(constants::AlertInvalidStructureAction, constants::AlertStructureExcavated);
		return;
	}

	// The player may only place one seed lander per game.
	if (structureID == StructureID::SeedLander)
	{
		if (insertSeedLander(tile.xy()))
		{
			playSoundEffect(SoundEffect::LanderDeploy);
		}
		else
		{
			playSoundEffect(SoundEffect::InvalidAction);
		}
	}
	else if (structureID == StructureID::ColonistLander)
	{
		if (!validLanderSite(tile)) { playSoundEffect(SoundEffect::InvalidAction); return; }

		auto& s = mStructureManager.create<ColonistLander>(tile);
		updateSurroundingTubeConnectorDir(tile.xyz());
		s.deployHandler({this, &MapViewState::onDeployColonistLander});
		playSoundEffect(SoundEffect::LanderDeploy);

		mColonyShip.onDeployColonistLander();
		if (mColonyShip.colonistLanders() == 0)
		{
			resetUi();
			populateStructureMenu();
		}
	}
	else if (structureID == StructureID::CargoLander)
	{
		if (!validLanderSite(tile)) { playSoundEffect(SoundEffect::InvalidAction); return; }

		auto& cargoLander = mStructureManager.create<CargoLander>(tile);
		updateSurroundingTubeConnectorDir(tile.xyz());
		cargoLander.deployHandler({this, &MapViewState::onDeployCargoLander});
		playSoundEffect(SoundEffect::LanderDeploy);

		mColonyShip.onDeployCargoLander();
		if (mColonyShip.cargoLanders() == 0)
		{
			resetUi();
			populateStructureMenu();
		}
	}
	else
	{
		if (!validStructurePlacement(*mTileMap, tile.xyz()) && !isSelfSustained)
		{
			playSoundEffect(SoundEffect::InvalidAction);
			doAlertMessage(constants::AlertInvalidStructureAction, constants::AlertStructureNoTube);
			return;
		}

		// Check build cost (with research cost reduction applied)
		const auto cost = mResearchEffects.applyStructureCost(StructureCatalog::costToBuild(structureID));
		if (!(cost <= mResourcesCount))
		{
			playSoundEffect(SoundEffect::InvalidAction);
			resourceShortageMessage(mResourcesCount, structureID);
			return;
		}

		auto& structure = mStructureManager.create(structureID, tile);
		playSoundEffect(SoundEffect::PlaceStructure);
		updateSurroundingTubeConnectorDir(tile.xyz());

		if (structure.isFactory())
		{
			auto& factory = dynamic_cast<Factory&>(structure);
			factory.productionCompleteHandler({this, &MapViewState::onFactoryProductionComplete});
			factory.resourcePool(&mResourcesCount);
		}

		if (structure.isMaintenance())
		{
			dynamic_cast<MaintenanceFacility&>(structure).resources(mResourcesCount);
		}

		auto mutableCost = cost;
		removeRefinedResources(mutableCost);
		updatePlayerResources();
		updateStructuresAvailability();
	}
}


void MapViewState::placeRobot(Tile& tile, RobotTypeIndex robotTypeIndex)
{
	if (!tile.excavated()) { return; }
	if (!mRobotPool.isControlCapacityAvailable()) { return; }

	if (!mStructureManager.isInCommRange(tile.xy()))
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertOutOfCommRange);
		return;
	}

	switch (robotTypeIndex)
	{
	case RobotTypeIndex::Dozer:
		placeRobodozer(tile);
		break;
	case RobotTypeIndex::Digger:
		placeRobodigger(tile);
		break;
	case RobotTypeIndex::Miner:
		placeRobominer(tile);
		break;
	default:
		break;
	}
}


void MapViewState::placeRobodozer(Tile& tile)
{
	if (tile.mapObject() && !tile.hasStructure())
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, "Another robot is already operating on this tile.");
		return;
	}
	else if (tile.isBulldozed() && !tile.hasStructure())
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertTileBulldozed);
		return;
	}
	else if (tile.oreDeposit())
	{
		if (tile.oreDeposit()->digDepth() < mTileMap->maxDepth() || !tile.oreDeposit()->isExhausted())
		{
			doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertMineNotExhausted);
			return;
		}

		mMineOperationsWindow.hide();

		const auto& mineFacility = dynamic_cast<MineFacility&>(*tile.structure());
		mOreHaulRoutes->removeMine(mineFacility);

		const auto tilePosition = tile.xy();
		for (int i = 0; i <= mTileMap->maxDepth(); ++i)
		{
			auto& mineShaftTile = mTileMap->getTile({tilePosition, i});
			if (mineShaftTile.hasStructure())
			{
				removeStructure(mineShaftTile);
			}
		}
		mTileMap->removeOreDepositLocation(tilePosition);
	}
	else if (tile.hasStructure())
	{
		mStructureInspector.hideStructure(*tile.structure());

		Structure* structure = tile.structure();

		if (structure->isMineFacility()) { return; }
		if (structure->isCommand())
		{
			doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertCannotBulldozeCc);
			return;
		}

		if (structure->isLander() && structure->age() == 0)
		{
			doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertCannotBulldozeLandingSite);
			return;
		}

		if (structure->isRobotCommand())
		{
			if (mRobotPool.currentControlCount() >= mRobotPool.robotControlMax() - 10)
			{
				mNotificationArea.push({
					"Cannot bulldoze",
					"Cannot bulldoze Robot Command Center by a Robot under its command.",
					tile.xyz(),
					NotificationArea::NotificationType::Information});
				return;
			}
		}

		if (structure->isFactory() && dynamic_cast<Factory*>(structure) == mFactoryProduction.factory())
		{
			mFactoryProduction.hide();
		}

		if (structure->isWarehouse())
		{
			auto* warehouse = dynamic_cast<Warehouse*>(structure);
			if (simulateMoveProducts(warehouse)) { moveProducts(warehouse); }
			else { return; }
		}

		const bool wasComms = structure->isComms();
		const bool wasPolice = structure->isPolice();

		const auto structureName = structure->name();
		const auto structureId = structure->structureId();
		const StorableResources rescuedStorage = structure->isOreStore() ? structure->storage() : StorableResources{};

		const auto recycledResources = mResearchEffects.applyRecyclingBonus(
			StructureCatalog::recyclingValue(structureId),
			StructureCatalog::costToBuild(structureId)
		);

		removeStructure(tile);

		const auto& wastedResources = addRefinedResources(rescuedStorage + recycledResources);

		if (!wastedResources.isEmpty())
		{
			mNotificationArea.push({
				"Resources wasted",
				"Resources wasted demolishing " + structureName,
				tile.xyz(),
				NotificationArea::NotificationType::Warning});
		}

		updatePlayerResources();
		updateStructuresAvailability();
		if (wasComms) { updateCommRangeOverlay(); }
		if (wasPolice) { updatePoliceOverlay(); }
		updateConnectedness();
		playSoundEffect(SoundEffect::Bulldoze);
	}
	else
	{
		playSoundEffect(SoundEffect::DeployRobot);
	}

	mRobotPool.deployDozer(tile);
	populateRobotMenu();

	if (!mRobotPool.robotAvailable(RobotTypeIndex::Dozer))
	{
		mMapObjectPicker.clearBuildMode();
	}
	else
	{
		mRobots.setSelectionByMeta(static_cast<int>(RobotTypeIndex::Dozer));
	}
}


void MapViewState::placeRobodigger(Tile& tile)
{
	// Keep digger within a safe margin of the map boundaries.
	if (!mTileMap->area().inset(4).contains(tile.xy()))
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertDiggerEdgeBuffer);
		return;
	}

	// Reject occupied tiles before prompting to clear ore deposits.
	if (tile.hasMapObject())
	{
		if (tile.hasRobot() || !tile.hasStructure())
		{
			doAlertMessage(constants::AlertInvalidRobotPlacement, "Another robot is already operating on this tile.");
			return;
		}
		if (!tile.isSurface())
		{
			if (!tile.structure()->isAirShaft())
			{
				doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertStructureInWay);
				return;
			}
			else if (tile.depth() == mTileMap->maxDepth())
			{
				doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertMaxDigDepth);
				return;
			}
		}
		else
		{
			doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertStructureInWay);
			return;
		}
	}

	// Only check obstructions below when digging down (surface or Air Shaft).
	const bool diggingDown = tile.isSurface() || (tile.hasStructure() && tile.structure()->isAirShaft());
	if (diggingDown && tile.depth() != mTileMap->maxDepth() && mTileMap->getTile({tile.xy(), tile.depth() + 1}).hasMapObject())
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertDiggerBlockedBelow);
		return;
	}

	if (tile.hasOreDeposit())
	{
		if (!doYesNoMessage(constants::AlertDiggerMineTile, constants::AlertDiggerMine)) { return; }

		const auto position = tile.xy();
		mNotificationArea.push({
			"Mine destroyed",
			"Digger destroyed a Mine.",
			tile.xyz(),
			NotificationArea::NotificationType::Information});
		mTileMap->removeOreDepositLocation(position);
	}

	if (!tile.mapObject() && mMapView->currentDepth() > 0) { mDiggerDirection.cardinalOnlyEnabled(); }
	else { mDiggerDirection.downOnlyEnabled(); }

	mDiggerDirection.setParameters(tile);

	// If we're placing on the top level we can only ever go down.
	if (mMapView->isSurface())
	{
		mDiggerDirection.selectDown();
	}
	else
	{
		mDiggerDirection.show();
		mWindowStack.bringToFront(mDiggerDirection);

		// Popup to the right of the mouse
		auto position = MOUSE_COORDS + NAS2D::Vector{20, -32};
		// Check if popup position is off the right edge of the display area
		if (position.x + mDiggerDirection.size().x > NAS2D::Utility<NAS2D::Renderer>::get().size().x)
		{
			// Popup to the left of the mouse
			position = MOUSE_COORDS + NAS2D::Vector{-20 - mDiggerDirection.size().x, -32};
		}
		mDiggerDirection.position(position);
	}
}


void MapViewState::placeRobominer(Tile& tile)
{
	if (tile.mapObject())
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertMinerTileObstructed);
		return;
	}
	if (!mMapView->isSurface())
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertMinerSurfaceOnly);
		return;
	}
	if (!tile.oreDeposit())
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertMinerNotOnMine);
		return;
	}

	mRobotPool.deployMiner(tile);
	playSoundEffect(SoundEffect::DeployRobot);
	populateRobotMenu();

	if (!mRobotPool.robotAvailable(RobotTypeIndex::Miner))
	{
		mMapObjectPicker.clearBuildMode();
	}
	else
	{
		mRobots.setSelectionByMeta(static_cast<int>(RobotTypeIndex::Miner));
	}
}


Robot& MapViewState::addRobot(RobotTypeIndex robotTypeIndex)
{
	const std::map<RobotTypeIndex, void (MapViewState::*)(Robot&)> RobotTypeIndexToHandler
	{
		{RobotTypeIndex::Digger, &MapViewState::onDiggerTaskComplete},
		{RobotTypeIndex::Dozer, &MapViewState::onDozerTaskComplete},
		{RobotTypeIndex::Miner, &MapViewState::onMinerTaskComplete},
	};

	if (RobotTypeIndexToHandler.find(robotTypeIndex) == RobotTypeIndexToHandler.end())
	{
		throw std::runtime_error("Unknown RobotTypeIndex: " + std::to_string(static_cast<int>(robotTypeIndex)));
	}

	auto& robot = mRobotPool.addRobot(robotTypeIndex);
	robot.taskCompleteHandler({this, RobotTypeIndexToHandler.at(robotTypeIndex)});
	return robot;
}


/**
 * Checks the robot selection interface and if the robot is not available in it, adds
 * it back in.
 */
void MapViewState::populateRobotMenu()
{
	mRobots.clear();

	for (auto& [robotTypeIndex, robotMeta] : RobotMetaTable)
	{
		if (mRobotPool.robotAvailable(robotTypeIndex))
		{
			const int idleCount = static_cast<int>(mRobotPool.getAvailableCount(robotTypeIndex));
			mRobots.addItem({robotMeta.name, robotMeta.sheetIndex, static_cast<int>(robotTypeIndex), true, idleCount});
		}
	}

	mRobots.sort();
}


/**
 * Checks that the clicked tile is a suitable spot for the SEED Lander and
 * then inserts it into the TileMap.
 */
bool MapViewState::insertSeedLander(NAS2D::Point<int> point)
{
	if (const auto* reason = LandingSurvey::obstruction(*mTileMap, point))
	{
		doAlertMessage(constants::AlertLanderLocation, reason);
		return false;
	}

	auto& tile = mTileMap->getTile({point, 0});
	auto& lander = mStructureManager.create<SeedLander>(tile);
	lander.deployHandler({this, &MapViewState::onDeploySeedLander});

	mDetailMap->landingSurvey(nullptr);
	mLandingSurvey.reset();
	resetUi();
	mStructures.clear();
	mMapObjectPicker.show();
	mBtnTurns.enabled(true);
	return true;
}


void MapViewState::updateRobots()
{
	for (auto* robotPointer : mDeployedRobots)
	{
		auto& robot = *robotPointer;
		auto& tile = robot.tile();

		robot.processTurn(*mTileMap, mStructureManager);

		if (robot.isDead())
		{
			if (robot.selfDestruct())
			{
				onRobotSelfDestruct(robot);
			}
			else if (!robot.idle())
			{
				onRobotBreakDown(robot);
				robot.abortTask();
			}

			if (tile.mapObject() == &robot)
			{
				tile.removeMapObject();
			}

			if (mRobotInspector.focusedRobot() == &robot) { mRobotInspector.hide(); }
		}
		else if (robot.idle())
		{
			if (robot.taskCanceled())
			{
				if (tile.mapObject() == &robot)
				{
					tile.removeMapObject();
				}
				robot.abortTask();
				populateRobotMenu();
				robot.reset();

				onRobotTaskCancel(robot);
			}
			else if (tile.mapObject() == &robot)
			{
				tile.removeMapObject();

				onRobotTaskComplete(robot);
			}
		}
	}

	std::erase_if(mDeployedRobots, [this](Robot* robot) {
		if (!robot->isDead()) { return robot->idle(); }
		mRobotPool.erase(robot);
		return true;
	});

	for (const auto* robot : mDeployedRobots)
	{
		pushAgingRobotMessage(robot, robot->mapCoordinate(), mNotificationArea);
	}

	mRobotPool.update();
}


void MapViewState::updateRouteOverlay()
{
	const bool showRouteOverlay = mBtnToggleRouteOverlay.isPressed();
	if (showRouteOverlay) { clearOverlay(mTruckRouteOverlay); }

	mTruckRouteOverlay = mOreHaulRoutes->getRouteOverlay();

	if (showRouteOverlay) { setOverlay(mTruckRouteOverlay, Tile::Overlay::TruckingRoutes); }
}


/**
 * Checks the connectedness of all tiles surrounding
 * the Command Center.
 */
void MapViewState::updateConnectedness()
{
	const bool showConnectedness = mBtnToggleConnectedness.isPressed();
	if (showConnectedness) { clearOverlay(mConnectednessOverlay); }

	mStructureManager.updateConnectedness(*mTileMap);
	mConnectednessOverlay = mStructureManager.getConnectednessOverlay();

	if (showConnectedness) { setOverlay(mConnectednessOverlay, Tile::Overlay::Connectedness); }
}


void MapViewState::updateCommRangeOverlay()
{
	const bool showCommRange = mBtnToggleCommRangeOverlay.isPressed();
	if (showCommRange)
	{
		clearOverlay(mCommandRangeOverlay);
		clearOverlay(mCommRangeOverlay);
	}

	mCommandRangeOverlay.clear();
	mCommRangeOverlay.clear();

	for (const auto* structure : mStructureManager.allStructures())
	{
		const auto commRange = mStructureManager.effectiveCommRange(*structure);
		if (commRange > 0)
		{
			auto& tiles = structure->isCommand() ? mCommandRangeOverlay : mCommRangeOverlay;
			fillOverlayCircle(*mTileMap, tiles, structure->tile(), commRange);
		}
	}

	if (showCommRange) { showCommRangeOverlay(); }
}


void MapViewState::updatePoliceOverlay()
{
	const auto currentDepth = static_cast<std::size_t>(mMapView->currentDepth());
	const bool showPolice = mBtnTogglePoliceOverlay.isPressed() && currentDepth < mPoliceOverlays.size();
	if (showPolice) { clearOverlay(mPoliceOverlays[currentDepth]); }

	for (auto& policeOverlayLevel : mPoliceOverlays)
	{
		policeOverlayLevel.clear();
	}

	for (const auto* structure : mStructureManager.allStructures())
	{
		const auto policeRange = structure->policeRange();
		if (policeRange > 0)
		{
			const auto& centerTile = structure->tile();
			const auto depth = static_cast<std::size_t>(centerTile.depth());
			fillOverlayCircle(*mTileMap, mPoliceOverlays[depth], centerTile, policeRange);
		}
	}

	if (showPolice) { setOverlay(mPoliceOverlays[currentDepth], Tile::Overlay::Police); }
}


bool MapViewState::hasGameEnded()
{
	return mFade.isFaded();
}
