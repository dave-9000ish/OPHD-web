#pragma once

#include "Wrapper.h"
#include "CrimeRateUpdate.h"
#include "CrimeExecution.h"
#include "StructureTracker.h"

#include "../RobotPool.h"

#include "../UI/NotificationArea.h"
#include "../UI/NotificationWindow.h"
#include "../UI/DiggerDirection.h"
#include "../UI/FactoryProduction.h"
#include "../UI/GameOverDialog.h"
#include "../UI/GameOptionsDialog.h"
#include "../UI/HelpDialog.h"
#include "../UI/ObjectivesDialog.h"
#include "../UI/VictoryDialog.h"
#include "../UI/IconGrid.h"
#include "../UI/MajorEventAnnouncement.h"
#include "../UI/MapObjectPicker.h"
#include "../UI/MineOperationsWindow.h"
#include "../UI/PopulationPanel.h"
#include "../UI/ResourceBreakdownPanel.h"
#include "../UI/RobotInspector.h"
#include "../UI/StructureInspector.h"
#include "../UI/TileInspector.h"
#include "../UI/TutorialHighlight.h"
#include "../UI/WarehouseInspector.h"
#include "../UI/ResourceInfoBar.h"
#include "../UI/RobotDeploymentSummary.h"
#include "../UI/CheatMenu.h"

#include <libOPHD/ColonyEvents.h>
#include <libOPHD/PlanetAttributes.h>
#include <libOPHD/RebelColony.h>
#include <libOPHD/SpaceProgram.h>
#include <libOPHD/StorableResources.h>
#include <libOPHD/Terraforming.h>

#include <libOPHD/Map/MapCoordinate.h>

#include <libOPHD/Population/PopulationPool.h>
#include <libOPHD/Population/PopulationModel.h>
#include <libOPHD/ColonyHistory.h>
#include <libOPHD/Population/Morale.h>

#include <libOPHD/Technology/ResearchEffects.h>
#include <libOPHD/Technology/ResearchTracker.h>

#include <NAS2D/EnumMouseButton.h>
#include <libOPHD/Technology/TechnologyCatalog.h>

#include <libControls/WindowStack.h>
#include <libControls/ToolTip.h>

#include <NAS2D/Signal/Delegate.h>
#include <NAS2D/Math/Rectangle.h>
#include <NAS2D/Renderer/Fade.h>
#include <NAS2D/Timer.h>

#include <string>
#include <memory>
#include <vector>


namespace NAS2D
{
	namespace Xml
	{
		class XmlElement;
	}

	template <typename BaseType> struct Point;
}

enum class Difficulty;
enum class Direction;
enum class StructureID;
enum class RobotTypeIndex;

class Structure;
class StructureManager;
class Tile;
class TileMap;
class OreHaulRoutes;
class MapView;
class LandingSurvey;
class DetailMap;
class MiniMap;
class NavControl;
class ReportsState;
class GameState;
class FileIo;
class ColonyShip;
class SavedGameFile;


enum class GameMode { Standard, Tutorial };


class MapViewState : public Wrapper
{
public:
	using EventDelegate = NAS2D::Delegate<void()>;

public:
	MapViewState(GameState& gameState, SavedGameFile& saveGameFile, EventDelegate quitHandler);
	MapViewState(GameState& gameState, const PlanetAttributes& planetAttributes, Difficulty selectedDifficulty, GameMode mode, EventDelegate quitHandler);
	~MapViewState() override;

	void mapChangedHandler(EventDelegate newMapChangedHandler) { mMapChangedHandler = newMapChangedHandler; }

	void focusOnStructure(const Structure* s);
	void focusOnCommandCenter();

	Difficulty difficulty() const { return mDifficulty; }
	void difficulty(Difficulty difficulty);

	bool hasGameEnded();
	bool canAdvanceTurn() const;
	bool hasModalOverlayOpen() const { return modalUiElementDisplayed(); }
	void openHelpDialog() { onOpenHelpDialog(); }
	const int& turnCountRef() const { return mTurnCount; }
	void advanceTurnFromReports();

	void initialize() override;
	State* update() override;

	void save(SavedGameFile&);
	void onGameSaved();

private:
	void onDeactivate() override;
	void onActivate() override;

	// EVENT HANDLERS
	void onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier mod, bool repeat);
	bool pointInBreakdownPanel(NAS2D::Point<int> position) const;
	void onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position);
	void onMouseUp(NAS2D::MouseButton button, NAS2D::Point<int> position);
	void onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> relative);
	void onMouseWheel(NAS2D::Vector<int> scrollAmount);
	void onMouseDoubleClick(NAS2D::MouseButton button, NAS2D::Point<int> position);
	void onWindowResized(NAS2D::Vector<int> newSize);

	void onInspect(const MapCoordinate& tilePosition, bool inspectModifier);
	void onInspectStructure(Structure& structure, bool inspectModifier);
	void onInspectRobot(Robot& robot);
	void onInspectTile(Tile& tile);

	void onClickMap();

	void startLandingSurvey();
	void showSuggestedSite(std::size_t index);
	void drawLandingSurvey(NAS2D::Renderer& renderer) const;
	bool onLandingClick(NAS2D::Point<int> position);

	void centerTutorial();
	void refreshTutorial();
	void updateTutorialTarget();
	void drawTutorial(NAS2D::Renderer& renderer);
	bool onTutorialClick(NAS2D::Point<int> position);
	bool tutorialAllowsPlacement(const Tile& tile) const;
	bool tutorialComplete() const;
	void endTutorial();

	void onSystemMenu();

	// ROBOT EVENT HANDLERS
	void onDozerTaskComplete(Robot& robot);
	void onDiggerTaskComplete(Robot& robot);
	void onMinerTaskComplete(Robot& robot);

	void onRobotSelfDestruct(const Robot& robot);
	void onRobotBreakDown(const Robot& robot);
	void onRobotTaskComplete(const Robot& robot);
	void onRobotTaskCancel(const Robot& robot);

	// DRAWING FUNCTIONS
	void drawUI();
	void drawSystemButton() const;
	void drawZoomControl(NAS2D::Renderer& renderer) const;
	void drawPlacementBanner(NAS2D::Renderer& renderer) const;

	// INSERT OBJECT HANDLING
	void onDeployCargoLander();
	void onDeployColonistLander();
	void onDeploySeedLander(NAS2D::Point<int> point);
	bool insertSeedLander(NAS2D::Point<int> point);

	void updateAllTubeConnectorDir();
	void updateSurroundingTubeConnectorDir(const MapCoordinate& updatedLocation);
	void removeStructure(Tile& tile);
	void insertTube(Tile& tile);
	void placeTubes(Tile& tile);
	void placeStructure(Tile& tile, StructureID structureID);
	void placeRobot(Tile& tile, RobotTypeIndex robotTypeIndex);

	void placeRobodozer(Tile&);
	void placeRobodigger(Tile&);
	void placeRobominer(Tile&);

	Robot& addRobot(RobotTypeIndex robotTypeIndex);

	// MISCELLANEOUS UTILITY FUNCTIONS
	void updateFood();
	void transferFoodToCommandCenter();

	void updateRouteOverlay();
	void updateCommRangeOverlay();
	void showCommRangeOverlay();
	void updatePoliceOverlay();
	void updateConnectedness();
	void changeViewDepth(int);
	void moveView(MapOffset offset);
	void onChangeDepth(int oldDepth, int newDepth);

	void pullRobotFromFactory(ProductType pt, Factory& factory);
	void pullRobotsFromWarehouses();
	void onFactoryProductionComplete(Factory& factory);
	void onCheatCodeEntry(CheatMenu::CheatCode cheatCode);

	void onMineFacilityExtend(MineFacility* mf);

	void onCrimeEvent(std::string title, std::string text, const Structure& structure);

	void updatePlayerResources();
	void updateResearchProgress();
	void notifyResearchCompleted(const Technology& technology);
	void notifyResearchLabsIdle();
	void updateResearch();
	void updateColonyEvents();
	void unlockStructure(const Technology& technology, const std::string& structureName);

	// TURN LOGIC
	void checkColonyShip();
	void onColonyShipCrash(const ColonyShipLanders&);
	void checkWarehouseCapacity();
	void checkSurvivalWarnings();
	void recordColonySnapshot();
	void configureDetailMap();
	void onAmbientEffectsChanged(bool enabled);
	void autoSave();
	void quickSave();
	void quickLoad();
	void cycleAttentionStructure();
	void nextTurn();
	void updatePopulation();
	void updateCommercial();
	void updateMaintenance();
	void updateMorale();
	void notifyBirthsAndDeaths();
	void updateResidentialCapacity();
	void updateBiowasteRecycling();
	void updateResources();
	void updateRoads();
	void updateRobots();

	void transportResourcesToStorage();

	void checkAgingStructures();
	void checkNewlyBuiltStructures();
	void triggerMassDriverLaunchAnimation();

	// SAVE GAME MANAGEMENT FUNCTIONS
	void readRobots(NAS2D::Xml::XmlElement* element);
	void readStructures(NAS2D::Xml::XmlElement* element);
	void readTurns(NAS2D::Xml::XmlElement* element);
	void readPopulation(NAS2D::Xml::XmlElement* element);
	void readMoraleChanges(NAS2D::Xml::XmlElement*);

	void load(SavedGameFile&);
	NAS2D::Xml::XmlElement* serializeProperties();

	void hideUi();
	void unhideUi();
	void initUi();
	void resetUi();

	bool modalUiElementDisplayed() const;
	void updateModalActionButtons();

	void setupUiPositions(NAS2D::Vector<int> size);

	void populateRobotMenu();
	void populateStructureMenu();

	void updateStructuresAvailability();

	// UI EVENT HANDLERS
	void onTurns();
	void setOverlay(std::vector<Tile*>& tileList, Tile::Overlay overlay);
	void clearOverlays();
	void clearOverlay(std::vector<Tile*>& tileList);
	void updateOverlays();
	void changePoliceOverlayDepth(int oldDepth, int newDepth);
	void onToggleHeightmap();
	void onToggleConnectedness();
	void onToggleCommRangeOverlay();
	void onToggleRouteOverlay();
	void onTogglePoliceOverlay();
	void onToggleIntegrityOverlay();
	void onToggleAnimations();
	void onToggleClassicTerrain();

	void onNotificationClicked(const NotificationArea::Notification&);
	void onShowResearchReport();

	void onOpenSaveGameDialog();
	void onOpenLoadGameDialog();
	void onOpenHelpDialog();
	void onToggleObjectivesDialog();
	void updateObjectivesSnapshot();
	void onOpenStructureReport(Structure& structure);
	void hideInspectors();
	bool hasActiveOverlayWindow() const;
	void onReturnToGame();
	void onGameOver();
	void onVictoryContinue();
	void onLaunchSatellite(SatelliteType type);
	void onLaunchOrbitalColonyPayload();
	void onLaunchOrbitalMirror();
	void onLaunchCometRedirect();
	void onRebelAction(int actionId);
	void syncPlanetaryVisuals();
	void updateTerraforming();
	void updateRebelColony();

	void onMapObjectSelectionChanged();
	bool isDragBuildMode() const;
	void rebuildDragPreview();
	void executeDragBuild();
	void clearBuildDrag();
	void onDiggerSelectionDialog(Direction direction, Tile& tile);

	void onTakeMeThere(const MapCoordinate& position);

private:
	GameState& mGameState;
	Difficulty mDifficulty;
	std::unique_ptr<TileMap> mTileMap;
	StructureManager& mStructureManager;
	CrimeRateUpdate mCrimeRateUpdate;
	CrimeExecution mCrimeExecution;

	ColonyShip& mColonyShip;
	StructureTracker mStructureTracker;

	ResearchTracker mResearchTracker;
	ResearchEffects mResearchEffects{};
	ColonyEvents mColonyEvents{};
	SpaceProgram mSpaceProgram{};
	Terraforming mTerraforming{};
	RebelColony mRebelColony{};
	TechnologyCatalog mTechnologyReader;
	bool mResearchLabsIdleNotified = false;

	PlanetAttributes mPlanetAttributes;

	int mFood{0};

	// MISCELLANEOUS
	int mTurnCount = 0;

	int mTurnNumberOfLanding; /**< First turn that human colonists landed. */

	Morale mMorale;

	int mResidentialCapacity = 0;

	// POOLS
	StorableResources mResourcesCount;
	RobotPool mRobotPool; /**< Robots that are currently available for use. */
	PopulationPool mPopulationPool;

	std::vector<Robot*>& mDeployedRobots;
	PopulationModel mPopulationModel;

	// ROUTING
	std::unique_ptr<OreHaulRoutes> mOreHaulRoutes;

	std::unique_ptr<LandingSurvey> mLandingSurvey;

	bool mTutorialActive = false;
	bool mConfirmEndTutorial = false;
	TutorialHighlight mTutorialControl;
	TutorialHighlight mTutorialCounter;
	NAS2D::Rectangle<int> mTutorialPanel{};
	NAS2D::Rectangle<int> mTutorialAction{};
	NAS2D::Rectangle<int> mTutorialExit{};

	bool mLoadingExisting = false;
	SavedGameFile* mExistingToLoad = nullptr;
	bool mModalActionButtonsDisabled{false};
	bool mTurnsButtonEnabledBeforeModal{false};
	bool mModalWasVisible{false};
	bool mMetalSupplyWarningShown{false};
	bool mSeedSmelterAgingWarningShown{false};
	bool mMetalDecliningWarningShown{false};
	bool mPendingMassDriverFire{false};
	NAS2D::Timer mMassDriverFireTimer;
	bool mPendingVictoryDialog{false};
	NAS2D::Timer mVictoryDialogTimer;
	std::string mPendingVictorySummary;
	int mCrimeRisingAlertCooldown{0};
	int mFoodDrainAlertCooldown{0};
	int mPowerMarginAlertCooldown{0};
	int mAgingWaveAlertCooldown{0};
	int mRareReserveAlertCooldown{0};
	int mChapAlertCooldown{0};
	int mChapIntegrityAlertCooldown{0};
	bool mChapOverloadedLastTurn{false};
	bool mMineTruckHintShown{false};
	ColonyHistory mColonyHistory;
	std::size_t mAttentionCycleIndex{0};

	ReportsState& mReportsState;
	std::unique_ptr<MapView> mMapView;

	const NAS2D::Image mUiIcons{"ui/icons.png"}; /**< User interface icons. */
	const NAS2D::Image mBackground{"sys/bg1.png"}; /**< Background image drawn behind the tile map. */

	MapObjectPicker mMapObjectPicker;
	IconGrid& mStructures;
	IconGrid& mRobots;
	IconGrid& mConnections;

	// USER INTERFACE
	Button mBtnTurns;
	Button mBtnToggleHeightmap;
	Button mBtnToggleRouteOverlay;
	Button mBtnToggleConnectedness;
	Button mBtnToggleCommRangeOverlay;
	Button mBtnTogglePoliceOverlay;
	Button mBtnToggleIntegrityOverlay;
	Button mBtnToggleAnimations;
	Button mBtnToggleClassicTerrain;

	// Bare Control's use for ToolTips
	Control mTooltipSystemButton;
	Control mTooltipCurrentTurns;
	mutable Control mTooltipColonyShipOrbit;
	mutable NAS2D::Rectangle<int> mHudReportsRect{};
	mutable NAS2D::Rectangle<int> mHudCommandCenterRect{};
	mutable NAS2D::Rectangle<int> mHudGoalsRect{};
	mutable NAS2D::Rectangle<int> mHudResearchRect{};
	mutable NAS2D::Rectangle<int> mHudZoomOutRect{};
	mutable NAS2D::Rectangle<int> mHudZoomResetRect{};
	mutable NAS2D::Rectangle<int> mHudZoomInRect{};

	bool mMapDragActive = false;
	bool mMapDragMoved = false;
	NAS2D::MouseButton mMapDragButton = NAS2D::MouseButton::Left;
	NAS2D::Point<int> mMapDragStart{};
	NAS2D::Point<float> mMapDragAnchor{};

	bool mBuildDragActive = false;
	bool mBuildDragAxisLocked = false;
	bool mBuildDragHorizontalFirst = true;
	MapCoordinate mBuildDragStartTile{{-1, -1}, 0};
	std::vector<MapCoordinate> mBuildDragTiles{};

	ToolTip mToolTip;

	CheatMenu mCheatMenu;
	DiggerDirection mDiggerDirection;
	FactoryProduction mFactoryProduction;
	FileIo& mFileIoDialog;
	GameOverDialog mGameOverDialog;
	GameOptionsDialog mGameOptionsDialog;
	HelpDialog mHelpDialog;
	ObjectivesDialog mObjectivesDialog;
	VictoryDialog mVictoryDialog;
	MajorEventAnnouncement mAnnouncement;
	MineOperationsWindow mMineOperationsWindow;
	NotificationArea mNotificationArea;
	NotificationWindow mNotificationWindow;
	PopulationPanel mPopulationPanel;
	ResourceBreakdownPanel mResourceBreakdownPanel;
	RobotInspector mRobotInspector;
	StructureInspector mStructureInspector;
	TileInspector mTileInspector;
	WarehouseInspector mWarehouseInspector;

	WindowStack mWindowStack;

	NAS2D::Rectangle<int> mBottomUiRect;

	// SIGNALS
	EventDelegate mQuitHandler;
	EventDelegate mMapChangedHandler;

	std::vector<Tile*> mTruckRouteOverlay;
	std::vector<Tile*> mConnectednessOverlay;
	std::vector<Tile*> mCommandRangeOverlay;
	std::vector<Tile*> mCommRangeOverlay;
	std::vector<std::vector<Tile*>> mPoliceOverlays;

	ResourceInfoBar mResourceInfoBar;
	RobotDeploymentSummary mRobotDeploymentSummary;
	std::unique_ptr<MiniMap> mMiniMap;
	std::unique_ptr<DetailMap> mDetailMap;
	std::unique_ptr<NavControl> mNavControl;

	NAS2D::Fade mFade;
	bool mMedicineSupplied{false};
};
