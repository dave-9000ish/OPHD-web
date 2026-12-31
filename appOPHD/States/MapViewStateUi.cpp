// ==================================================================================
// = This file implements the UI and UI Event Handlers used by MapViewState. I separated
// = it into its own file because the MapViewState.cpp file was starting to get a little
// = out of control.
// ==================================================================================

#include "MapViewState.h"
#include "ColonyShip.h"
#include "GameState.h"
#include "MapViewStateHelper.h"
#include "../SavedGameFile.h"
#include "../Map/OreHaulRoutes.h"
#include "../MapObjects/Structures/MineFacility.h"
#include <NAS2D/Filesystem.h>
#include <NAS2D/Xml/XmlMemoryBuffer.h>

#include "MainMenuState.h"
#include "ReportsState.h"

#include "../CacheSound.h"
#include "../WebSync.h"
#include "../Constants/Strings.h"
#include "../Constants/UiConstants.h"

#include "../StructureCatalog.h"
#include "../StructureManager.h"
#include "../Map/TileMap.h"
#include "../Map/MapView.h"
#include "../MapObjects/Robots.h"
#include "../MapObjects/Structures/CommandCenter.h"
#include "../MapObjects/Structures/FoodProduction.h"

#include "../UI/MessageBox.h"
#include "../UI/NavControl.h"
#include "../UI/DetailMap.h"
#include "../UI/MiniMap.h"
#include "../UI/CheatMenu.h"

#include <libOPHD/DirectionOffset.h>
#include <libOPHD/EnumDirection.h>
#include <libOPHD/EnumStructureID.h>

#include <libOPHD/Map/MapCoordinate.h>
#include <libOPHD/MapObjects/StructureType.h>

#include <NAS2D/Utility.h>
#include <NAS2D/Configuration.h>
#include <NAS2D/Renderer/Renderer.h>


namespace
{
	constexpr int MainButtonSize{30};
	constexpr int BottomUiHeight{162};
}


/**
 * Sets up the user interface elements
 */
void MapViewState::initUi()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();

	mCheatMenu.hide();
	mDiggerDirection.hide();

	mTileInspector.position(renderer.center() - NAS2D::Vector{mTileInspector.size().x / 2.0f, 175.0f});
	mTileInspector.hide();

	mStructureInspector.position(renderer.center() - NAS2D::Vector{mStructureInspector.size().x / 2.0f, 175.0f});
	mStructureInspector.hide();

	mRobotInspector.position(renderer.center() - NAS2D::Vector{mRobotInspector.size().x / 2.0f, 175.0f});
	mRobotInspector.hide();

	mFactoryProduction.position(NAS2D::Point{renderer.center().x - mFactoryProduction.size().x / 2.0f, 175.0f});
	mFactoryProduction.hide();

	mFileIoDialog.anchored(true);
	mFileIoDialog.hide();

	mResourceBreakdownPanel.position({0, 22});
	mResourceBreakdownPanel.playerResources(&mResourcesCount);

	mGameOverDialog.hide();

	mGameOptionsDialog.hide();
	mHelpDialog.hide();
	mObjectivesDialog.hide();
	mVictoryDialog.hide();

	mAnnouncement.hide();
	mMineOperationsWindow.hide();
	mWarehouseInspector.hide();

	mWindowStack.addWindow(mTileInspector);
	mWindowStack.addWindow(mStructureInspector);
	mWindowStack.addWindow(mFactoryProduction);
	mWindowStack.addWindow(mDiggerDirection);
	mWindowStack.addWindow(mAnnouncement);
	mWindowStack.addWindow(mWarehouseInspector);
	mWindowStack.addWindow(mMineOperationsWindow);
	mWindowStack.addWindow(mRobotInspector);
	mWindowStack.addWindow(mNotificationWindow);
	mWindowStack.addWindow(mCheatMenu);

	mNotificationWindow.hide();

	// BUTTONS

	mBtnTurns.size(MainButtonSize);
	mBtnTurns.enabled(false);

	mBtnToggleHeightmap.size(MainButtonSize);
	mBtnToggleHeightmap.type(Button::Type::Toggle);

	mBtnToggleRouteOverlay.size(MainButtonSize);
	mBtnToggleRouteOverlay.type(Button::Type::Toggle);

	mBtnToggleConnectedness.size(MainButtonSize);
	mBtnToggleConnectedness.type(Button::Type::Toggle);

	mBtnToggleCommRangeOverlay.size(MainButtonSize);
	mBtnToggleCommRangeOverlay.type(Button::Type::Toggle);

	mBtnTogglePoliceOverlay.size(MainButtonSize);
	mBtnTogglePoliceOverlay.type(Button::Type::Toggle);

	mBtnToggleIntegrityOverlay.size(MainButtonSize);
	mBtnToggleIntegrityOverlay.type(Button::Type::Toggle);

	mBtnToggleAnimations.size(MainButtonSize);
	mBtnToggleAnimations.type(Button::Type::Toggle);
	mBtnToggleAnimations.toggle(!NAS2D::Utility<NAS2D::Configuration>::get()["options"].get<bool>("ambient-effects", true));

	mBtnToggleClassicTerrain.size(MainButtonSize);
	mBtnToggleClassicTerrain.type(Button::Type::Toggle);
	mBtnToggleClassicTerrain.toggle(NAS2D::Utility<NAS2D::Configuration>::get()["options"].get<bool>("classic-terrain", false));

	// Initial Structures
	mMapObjectPicker.addStructure(StructureID::SeedLander);

	// tooltip control sizes
	constexpr auto hudHeight = constants::ResourceIconSize + constants::MarginTight * 2;

	mTooltipCurrentTurns.size({45, hudHeight});
	mTooltipSystemButton.size({hudHeight, hudHeight});

	// Tool Tips
	mToolTip.add(mBtnTurns, constants::ToolTipBtnTurns);
	mToolTip.add(mBtnToggleHeightmap, constants::ToolTipBtnHeightmap);
	mToolTip.add(mBtnToggleRouteOverlay, constants::ToolTipBtnRoutes);
	mToolTip.add(mBtnToggleConnectedness, constants::ToolTipBtnConnectedness);
	mToolTip.add(mBtnToggleCommRangeOverlay, constants::ToolTipBtnCommRange);
	mToolTip.add(mBtnTogglePoliceOverlay, constants::ToolTipBtnPolice);
	mToolTip.add(mBtnToggleIntegrityOverlay, "Toggle Structure Integrity Bars [I]");
	mToolTip.add(mBtnToggleAnimations, "Pause Map Animations & Ambient Effects");
	mToolTip.add(mBtnToggleClassicTerrain, "Switch Between Seamless & Classic Terrain");
	mToolTip.add(mTooltipCurrentTurns, constants::ToolTipCurrentTurns);
	mToolTip.add(mTooltipColonyShipOrbit, "Turns remaining before the colony ship de-orbits with any remaining landers.");
	mToolTip.add(mTooltipSystemButton, constants::ToolTipSystemMenu);
}


void MapViewState::setupUiPositions(NAS2D::Vector<int> size)
{
	mResourceInfoBar.width(size.x);

	const auto populationPanelX = std::min(675, size.x - mPopulationPanel.size().x);
	mPopulationPanel.position({populationPanelX, constants::ResourceIconSize + 4 + constants::MarginTight});

	// Bottom UI Area
	mBottomUiRect = {{0, size.y - BottomUiHeight}, {size.x, BottomUiHeight}};

	// Menu / System Icon
	mTooltipSystemButton.position({size.x - (constants::ResourceIconSize + constants::MarginTight * 2), 0});
	mTooltipCurrentTurns.position({size.x - 80 , 0});

	mRobotDeploymentSummary.area({{8, 30}, {96, 112}});

	// Mini Map
	mMiniMap->area({{size.x - 300 - constants::Margin, mBottomUiRect.position.y + constants::Margin}, {300, 150}});

	const auto navControlEndPoint = NAS2D::Point{size.x, mBottomUiRect.position.y};
	mNavControl->position(navControlEndPoint - mNavControl->size());

	// Notification Area
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	mNotificationArea.height(mNavControl->position().y - 22 - constants::Margin - 30);
	mNotificationArea.position({renderer.size().x - mNotificationArea.size().x, 22});

	// Position UI Buttons
	const auto buttonColumnOrigin = mMiniMap->position() + NAS2D::Vector{-MainButtonSize - constants::MarginTight, 0};
	mBtnTurns.position(NAS2D::Point{buttonColumnOrigin.x - MainButtonSize, buttonColumnOrigin.y});
	mBtnToggleIntegrityOverlay.position({buttonColumnOrigin.x - MainButtonSize, buttonColumnOrigin.y + MainButtonSize});
	mBtnToggleAnimations.position({buttonColumnOrigin.x - MainButtonSize, buttonColumnOrigin.y + MainButtonSize * 2});
	mBtnToggleClassicTerrain.position({buttonColumnOrigin.x - MainButtonSize, buttonColumnOrigin.y + MainButtonSize * 3});
	mBtnToggleHeightmap.position({buttonColumnOrigin.x, buttonColumnOrigin.y});
	mBtnToggleRouteOverlay.position({buttonColumnOrigin.x, buttonColumnOrigin.y + MainButtonSize});
	mBtnToggleConnectedness.position({buttonColumnOrigin.x, buttonColumnOrigin.y + MainButtonSize * 2});
	mBtnToggleCommRangeOverlay.position({buttonColumnOrigin.x, buttonColumnOrigin.y + MainButtonSize * 3});
	mBtnTogglePoliceOverlay.position({buttonColumnOrigin.x, buttonColumnOrigin.y + MainButtonSize * 4});

	// UI Panels
	mMapObjectPicker.area({
		{constants::Margin, mBottomUiRect.position.y + constants::Margin},
		{mBtnTurns.position().x - constants::Margin - constants::MarginTight, mBottomUiRect.size.y - constants::Margin * 2}
	});

	mDetailMap->area({
		mResourceInfoBar.area().crossYPoint(),
		{size.x, size.y - mResourceInfoBar.size().y - mBottomUiRect.size.y}
	});

	// Allow for centering with rounding to integer values
	const auto rendererCenter = NAS2D::Utility<NAS2D::Renderer>::get().center().to<int>();
	const auto centerPosition = [&rendererCenter](const Control& control) { return (rendererCenter - control.size() / 2); };

	// Anchored window positions
	mFileIoDialog.position(NAS2D::Point{centerPosition(mFileIoDialog).x, 50});
	mCheatMenu.position(NAS2D::Point{centerPosition(mCheatMenu).x, centerPosition(mCheatMenu).y});
	mGameOverDialog.position(centerPosition(mGameOverDialog) - NAS2D::Vector{0, 100});
	mAnnouncement.position(centerPosition(mAnnouncement) - NAS2D::Vector{0, 100});
	mGameOptionsDialog.position(centerPosition(mGameOptionsDialog) - NAS2D::Vector{0, 100});
	mHelpDialog.position(centerPosition(mHelpDialog));
	mObjectivesDialog.position(centerPosition(mObjectivesDialog));
	mVictoryDialog.position(centerPosition(mVictoryDialog) - NAS2D::Vector{0, 40});

	mDiggerDirection.position(NAS2D::Point{centerPosition(mDiggerDirection).x, size.y / 2 - 125});

	mWarehouseInspector.position(centerPosition(mWarehouseInspector) - NAS2D::Vector{0, 100});
	mMineOperationsWindow.position(centerPosition(mMineOperationsWindow) - NAS2D::Vector{0, 100});

	mNotificationWindow.position(centerPosition(mNotificationWindow));

	/**
	 * \note	We are not setting the tile inspector window's position here because it's something that can be
	 *			moved around by the user. Re-centering it here could annoy the user.
	 */
}


/**
 * Hides ALL UI elements.
 */
void MapViewState::hideUi()
{
	mBtnTurns.hide();

	mBtnToggleHeightmap.hide();
	mBtnToggleRouteOverlay.hide();
	mBtnToggleConnectedness.hide();
	mBtnToggleCommRangeOverlay.hide();
	mBtnTogglePoliceOverlay.hide();
	mBtnToggleIntegrityOverlay.hide();
	mBtnToggleAnimations.hide();
	mBtnToggleClassicTerrain.hide();

	mMapObjectPicker.hide();

	mWindowStack.hide();
}


/**
 * Unhides the UI.
 */
void MapViewState::unhideUi()
{
	mBtnTurns.show();

	mBtnToggleHeightmap.show();
	mBtnToggleRouteOverlay.show();
	mBtnToggleConnectedness.show();
	mBtnToggleCommRangeOverlay.show();
	mBtnTogglePoliceOverlay.visible(true);
	mBtnToggleIntegrityOverlay.visible(true);
	mBtnToggleAnimations.visible(true);
	mBtnToggleClassicTerrain.visible(true);

	mMapObjectPicker.visible(!mLandingSurvey);

	mGameOverDialog.enabled(true);
	mGameOptionsDialog.enabled(true);
	mVictoryDialog.enabled(true);
}


/**
 * Hides all non-essential UI elements.
 */
void MapViewState::resetUi()
{
	clearBuildDrag();
	mMapObjectPicker.clearBuildMode();
	mMapObjectPicker.clearSelections();

	mWindowStack.hide();
}


/**
 * Adds selection options to the Structure Menu
 */
void MapViewState::populateStructureMenu()
{
	mStructures.clear();
	mConnections.clear();

	// Above Ground structures only
	if (mStructureManager.count() == 0)
	{
		if (mMapView->isSurface())
		{
			mMapObjectPicker.setStructureIds({StructureID::SeedLander});
		}
	}
	else if (!mStructureManager.hasCommandCenter())
	{
		// Wait for the placed SEED Lander to deploy before unlocking other structures/landers.
	}
	else if (mMapView->isSurface())
	{
		mMapObjectPicker.setStructureIds(mStructureTracker.availableSurfaceStructures());
		mMapObjectPicker.setTubesAboveGround();

		// Special case code, not thrilled with this
		if (mColonyShip.colonistLanders() > 0) { mMapObjectPicker.addStructure(StructureID::ColonistLander); }
		if (mColonyShip.cargoLanders() > 0) { mMapObjectPicker.addStructure(StructureID::CargoLander); }
	}
	else
	{
		mMapObjectPicker.setStructureIds(mStructureTracker.availableUndergroundStructures());
		mMapObjectPicker.setTubesUnderGround();
	}

	updateStructuresAvailability();

	mStructures.sort();
}


/**
 * Update IconGridItems availability
 */
void MapViewState::updateStructuresAvailability()
{
	for (std::size_t id = 1; id < StructureCatalog::count(); ++id)
	{
		const auto& structureType = StructureCatalog::getType(id);
		const auto adjustedCost = mResearchEffects.applyStructureCost(structureType.buildCost);
		const auto hasSufficientResources = adjustedCost <= mResourcesCount;
		mStructures.itemAvailable(structureType.name, hasSufficientResources);
	}
}


/**
 * Some UI elements should be treated as 'modal' and block input when they're
 * visible. This is a central way to check for a modal UI element without
 * having to check for multiple elements in a variety of places in the code.
 */
bool MapViewState::modalUiElementDisplayed() const
{
	return mGameOptionsDialog.visible() ||
		mFileIoDialog.visible() ||
		mGameOverDialog.visible() ||
		mHelpDialog.visible() ||
		mObjectivesDialog.visible() ||
		mVictoryDialog.visible();
}


void MapViewState::updateModalActionButtons()
{
	const bool modalDisplayed = modalUiElementDisplayed();
	if (modalDisplayed == mModalActionButtonsDisabled)
	{
		return;
	}

	mModalActionButtonsDisabled = modalDisplayed;
	if (modalDisplayed)
	{
		mTurnsButtonEnabledBeforeModal = mBtnTurns.enabled();
		mBtnTurns.enabled(false);
		mBtnToggleHeightmap.enabled(false);
		mBtnToggleRouteOverlay.enabled(false);
		mBtnToggleConnectedness.enabled(false);
		mBtnToggleCommRangeOverlay.enabled(false);
		mBtnTogglePoliceOverlay.enabled(false);
		mBtnToggleIntegrityOverlay.enabled(false);
		mBtnToggleAnimations.enabled(false);
		mBtnToggleClassicTerrain.enabled(false);
		mStructures.enabled(false);
		mRobots.enabled(false);
		mConnections.enabled(false);
	}
	else
	{
		mBtnTurns.enabled(mTurnsButtonEnabledBeforeModal);
		mBtnToggleHeightmap.enabled(true);
		mBtnToggleRouteOverlay.enabled(true);
		mBtnToggleConnectedness.enabled(true);
		mBtnToggleCommRangeOverlay.enabled(true);
		mBtnTogglePoliceOverlay.enabled(true);
		mBtnToggleIntegrityOverlay.enabled(true);
		mBtnToggleAnimations.enabled(true);
		mBtnToggleClassicTerrain.enabled(true);
		mStructures.enabled(true);
		mRobots.enabled(true);
		mConnections.enabled(true);
	}
}


/**
* Updates and draws the UI.
*/
void MapViewState::drawUI()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();

	// Bottom UI
	renderer.drawBoxFilled(mBottomUiRect.inset(1), NAS2D::Color{18, 22, 30});
	renderer.drawBox(mBottomUiRect, NAS2D::Color{42, 54, 72});
	renderer.drawLine(NAS2D::Point{mBottomUiRect.position.x + 1, mBottomUiRect.position.y}, NAS2D::Point{mBottomUiRect.position.x + mBottomUiRect.size.x - 1, mBottomUiRect.position.y}, NAS2D::Color{54, 68, 88});

	mMiniMap->draw(renderer);
	mNavControl->draw(renderer);
	drawZoomControl(renderer);
	if (!mResourceInfoBar.isResourcePanelVisible()) { mRobotDeploymentSummary.draw(renderer); }

	if (mResourceInfoBar.isPopulationPanelVisible()) { mPopulationPanel.update(); }
	if (mResourceInfoBar.isResourcePanelVisible()) { mResourceBreakdownPanel.update(); }

	mResourceInfoBar.update();
	drawSystemButton();
	if (!mTutorialActive && !mLandingSurvey) { drawPlacementBanner(renderer); }

	mNotificationArea.update();

	// Buttons
	mBtnTurns.update();
	mBtnToggleHeightmap.update();
	mBtnToggleRouteOverlay.update();
	mBtnToggleConnectedness.update();
	mBtnToggleCommRangeOverlay.update();
	mBtnTogglePoliceOverlay.update();
	mBtnToggleIntegrityOverlay.update();
	mBtnToggleAnimations.update();
	mBtnToggleClassicTerrain.update();

	// Menus
	mMapObjectPicker.update();
	if (mLandingSurvey) { drawLandingSurvey(renderer); }
	if (mTutorialActive && !modalUiElementDisplayed()) { drawTutorial(renderer); }

	// Windows
	mFileIoDialog.update();
	mGameOptionsDialog.update();
	mHelpDialog.update();
	mObjectivesDialog.update();
	mVictoryDialog.update();
	mWindowStack.update();

	if (!modalUiElementDisplayed()) { mToolTip.update(); }
}


void MapViewState::setOverlay(std::vector<Tile*>& tileList, Tile::Overlay overlay)
{
	for (auto tile : tileList)
	{
		tile->overlay(overlay);
	}
}


void MapViewState::clearOverlays()
{
	clearOverlay(mTruckRouteOverlay);
	clearOverlay(mConnectednessOverlay);
	clearOverlay(mCommandRangeOverlay);
	clearOverlay(mCommRangeOverlay);
	clearOverlay(mPoliceOverlays[static_cast<std::size_t>(mMapView->currentDepth())]);
}


void MapViewState::clearOverlay(std::vector<Tile*>& tileList)
{
	setOverlay(tileList, Tile::Overlay::None);
}


void MapViewState::changePoliceOverlayDepth(int oldDepth, int newDepth)
{
	clearOverlay(mPoliceOverlays[static_cast<std::size_t>(oldDepth)]);
	setOverlay(mPoliceOverlays[static_cast<std::size_t>(newDepth)], Tile::Overlay::Police);
}


void MapViewState::onToggleHeightmap()
{
	mMiniMap->heightMapVisible(mBtnToggleHeightmap.isPressed());
}


/**
 * Handles clicks of the Connectedness Overlay button.
 */
void MapViewState::onToggleConnectedness()
{
	clearOverlays();

	if (mBtnToggleConnectedness.isPressed())
	{
		mBtnToggleRouteOverlay.toggle(false);
		mBtnToggleCommRangeOverlay.toggle(false);
		mBtnTogglePoliceOverlay.toggle(false);

		setOverlay(mConnectednessOverlay, Tile::Overlay::Connectedness);
	}
}


void MapViewState::onToggleCommRangeOverlay()
{
	clearOverlays();

	if (mBtnToggleCommRangeOverlay.isPressed())
	{
		mBtnToggleRouteOverlay.toggle(false);
		mBtnToggleConnectedness.toggle(false);
		mBtnTogglePoliceOverlay.toggle(false);

		showCommRangeOverlay();
	}
}


void MapViewState::showCommRangeOverlay()
{
	setOverlay(mCommRangeOverlay, Tile::Overlay::Communications);
	setOverlay(mCommandRangeOverlay, Tile::Overlay::Command);
}


void MapViewState::onTogglePoliceOverlay()
{
	clearOverlays();

	if (mBtnTogglePoliceOverlay.isPressed())
	{
		mBtnToggleRouteOverlay.toggle(false);
		mBtnToggleConnectedness.toggle(false);
		mBtnToggleCommRangeOverlay.toggle(false);

		setOverlay(mPoliceOverlays[static_cast<std::size_t>(mMapView->currentDepth())], Tile::Overlay::Police);
	}
}


void MapViewState::onToggleIntegrityOverlay()
{
	if (mDetailMap)
	{
		mDetailMap->showIntegrityBars(mBtnToggleIntegrityOverlay.isPressed());
	}
}


void MapViewState::onToggleAnimations()
{
	const bool enabled = !mBtnToggleAnimations.isPressed();
	auto& config = NAS2D::Utility<NAS2D::Configuration>::get();
	config["options"].set("ambient-effects", enabled);
	mGameOptionsDialog.syncAmbientEffectsLabel();
	if (mDetailMap)
	{
		mDetailMap->ambientEffects(enabled);
	}
}


void MapViewState::onToggleClassicTerrain()
{
	const bool classic = mBtnToggleClassicTerrain.isPressed();
	auto& config = NAS2D::Utility<NAS2D::Configuration>::get();
	config["options"].set("classic-terrain", classic);
	if (mDetailMap)
	{
		mDetailMap->classicTerrain(classic);
	}
}

void MapViewState::onToggleRouteOverlay()
{
	clearOverlays();

	if (mBtnToggleRouteOverlay.isPressed())
	{
		mBtnToggleConnectedness.toggle(false);
		mBtnToggleCommRangeOverlay.toggle(false);
		mBtnTogglePoliceOverlay.toggle(false);

		setOverlay(mTruckRouteOverlay, Tile::Overlay::TruckingRoutes);
	}
}


void MapViewState::onNotificationClicked(const NotificationArea::Notification& notification)
{
	mNotificationWindow.notification(notification);
	mNotificationWindow.show();
	mWindowStack.bringToFront(mNotificationWindow);
}


void MapViewState::onShowResearchReport()
{
	mReportsState.showResearchReport();
}


void MapViewState::onDiggerSelectionDialog(Direction direction, Tile& tile)
{
	mDiggerDirection.visible(false);

	if (!mRobotPool.robotAvailable(RobotTypeIndex::Digger) || !mRobotPool.isControlCapacityAvailable())
	{
		return;
	}

	if (tile.hasRobot())
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, "Another robot is already operating on this tile.");
		return;
	}

	if (direction == Direction::Down)
	{
		if (tile.depth() > 0)
		{
			if (!tile.hasStructure() || !tile.structure()->isAirShaft())
			{
				doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertStructureInWay);
				return;
			}
			if (tile.depth() >= mTileMap->maxDepth())
			{
				doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertMaxDigDepth);
				return;
			}
			mStructureManager.removeStructure(*tile.structure());
			updateConnectedness();
		}
		else if (tile.hasMapObject())
		{
			doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertStructureInWay);
			return;
		}
	}
	else if (tile.hasMapObject())
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, constants::AlertStructureInWay);
		return;
	}

	if (direction != Direction::Down && !mTileMap->isValidPosition(tile.xyz().translate(direction)))
	{
		doAlertMessage(constants::AlertInvalidRobotPlacement, "Cannot dig beyond the map boundary.");
		return;
	}

	mRobotPool.deployDigger(tile, direction);
	playSoundEffect(SoundEffect::DeployRobot);

	if (direction != Direction::Down)
	{
		mTileMap->getTile(tile.xyz().translate(direction)).excavate();
	}

	populateRobotMenu();
	if (!mRobotPool.robotAvailable(RobotTypeIndex::Digger))
	{
		mMapObjectPicker.clearBuildMode();
	}
	else
	{
		mRobots.setSelectionByMeta(static_cast<int>(RobotTypeIndex::Digger));
	}
}


/**
 * Click handler for the main menu Save Game button.
 */
void MapViewState::onOpenSaveGameDialog()
{
	mGameOptionsDialog.hide();
	mFileIoDialog.showSave(constants::SaveGamePath, mTutorialActive);
	updateModalActionButtons();
}


/**
 * Click handler for the main menu Load Game button.
 */
void MapViewState::onOpenLoadGameDialog()
{
	mGameOptionsDialog.hide();
	mFileIoDialog.showOpen(constants::SaveGamePath);
	updateModalActionButtons();
}


void MapViewState::onOpenHelpDialog()
{
	mGameOptionsDialog.hide();
	mObjectivesDialog.hide();
	mHelpDialog.show();
	updateModalActionButtons();
}


void MapViewState::updateObjectivesSnapshot()
{
	ObjectiveSnapshot snap{};
	snap.hasCommandCenter = mStructureManager.hasCommandCenter();

	for (auto* mine : mStructureManager.getStructures<MineFacility>())
	{
		if (mine->operational() && mOreHaulRoutes->hasRoute(*mine))
		{
			snap.hasActiveMineRoute = true;
			break;
		}
	}

	snap.hasLifeSupportAndFood =
		mStructureManager.CHAPAvailable() &&
		mStructureManager.operationalCount(StructureID::Agridome) > 0;
	snap.hasColonistsAndHousing =
		mPopulationModel.getPopulations().size() > 0 &&
		mStructureManager.operationalCount(StructureID::Residence) > 0;
	snap.hasStorageAndWarehouse =
		mStructureManager.operationalCount(StructureID::StorageTanks) > 0 &&
		mStructureManager.operationalCount(StructureID::Warehouse) > 0;

	snap.hasOrbitalMechanics = mResearchTracker.isCompleted(SpaceProgram::TechIdMassDriver);
	snap.hasOperationalMassDriver = mStructureManager.operationalCount(StructureID::MassDriver) > 0;
	snap.hasOperationalFusionReactor = mStructureManager.operationalCount(StructureID::FusionReactor) > 0;
	snap.hasSatelliteInOrbit = mSpaceProgram.hasFullSatelliteNetwork();
	snap.hasOrbitalArchitecture = mResearchTracker.isCompleted(SpaceProgram::TechIdOrbitalArchitecture);
	snap.hasVictoryPopulation = static_cast<int>(mPopulationModel.getPopulations().size()) >= SpaceProgram::MinVictoryPopulation;
	snap.hasVictory = mSpaceProgram.victoryAchieved;
	snap.hasTerraformingTech = mResearchTracker.isCompleted(Terraforming::TechIdAtmosphericEngineering);
	snap.terraformingPercent = mTerraforming.overallPercent();
	snap.hasTerraformingVictory = mTerraforming.victoryAchieved;
	snap.rebelStatus = static_cast<int>(mRebelColony.status);
	snap.rebelAttitude = mRebelColony.attitude;
	mObjectivesDialog.updateSnapshot(snap);
}


void MapViewState::onToggleObjectivesDialog()
{
	if (mObjectivesDialog.visible())
	{
		mObjectivesDialog.hide();
	}
	else
	{
		mGameOptionsDialog.hide();
		mHelpDialog.hide();
		updateObjectivesSnapshot();
		mObjectivesDialog.show();
	}
	updateModalActionButtons();
}


void MapViewState::quickSave()
{
	try
	{
		const auto saveGamePath = constants::SaveGamePath + "quicksave.xml";
		SavedGameFile savedGameFile;
		save(savedGameFile);

		NAS2D::Xml::XmlMemoryBuffer buff;
		savedGameFile.savedGameDocument().accept(&buff);
		NAS2D::Utility<NAS2D::Filesystem>::get().writeFile(NAS2D::VirtualPath{saveGamePath}, buff.buffer());
		syncWebPersistence();

		playSoundEffect(SoundEffect::Click);
		mNotificationArea.push({
			"Quick-Saved",
			"Colony state saved to quicksave.xml (press F9 to quick-load).",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Success
		});
	}
	catch (const std::exception& e)
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({
			"Quick-Save Failed",
			e.what(),
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
	}
}


void MapViewState::quickLoad()
{
	if (!mGameState.quickLoad())
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({
			"No Quick-Save Found",
			"Press F5 first to create a quick-save before using F9.",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
	}
}


void MapViewState::cycleAttentionStructure()
{
	std::vector<const Structure*> targets;
	for (const auto* s : mStructureManager.allStructures())
	{
		if (!s || s->destroyed()) { continue; }
		if (s->disabled() || ((s->isFactory() || s->isMineFacility()) && s->isIdle()))
		{
			targets.push_back(s);
		}
	}

	if (targets.empty())
	{
		return;
	}

	mAttentionCycleIndex %= targets.size();
	focusOnStructure(targets[mAttentionCycleIndex]);
	mAttentionCycleIndex = (mAttentionCycleIndex + 1) % targets.size();
	playSoundEffect(SoundEffect::Click);
}


void MapViewState::onOpenStructureReport(Structure& structure)
{
	mReportsState.showReport(structure);
}


/**
 * Click handler for the main menu Return to Game button.
 */
void MapViewState::onReturnToGame()
{
	mGameOptionsDialog.hide();
	updateModalActionButtons();
}


/**
 * Click handler for the main menu Return to Main Menu Screen button.
 */
void MapViewState::onGameOver()
{
	mFade.fadeOut(constants::FadeSpeed);
	if (mQuitHandler) { mQuitHandler(); }
}


void MapViewState::onVictoryContinue()
{
	mVictoryDialog.hide();
	updateModalActionButtons();
}


void MapViewState::onLaunchSatellite(SatelliteType type)
{
	if (mStructureManager.operationalCount(StructureID::MassDriver) <= 0)
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({
			"Launch Failed",
			"An operational Mass Driver is required to launch satellites.",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
		return;
	}

	const int reqTechId = SpaceProgram::requiredTechForSatellite(type);
	if (!mResearchTracker.isCompleted(reqTechId))
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({
			"Technology Required",
			"Research " + std::string{SpaceProgram::requiredTechNameForSatellite(type)} + " before launching " + std::string{SpaceProgram::satelliteName(type)} + ".",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
		return;
	}

	auto cost = SpaceProgram::satelliteCost(type);
	if (!(cost <= mResourcesCount))
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({
			"Insufficient Resources",
			"Not enough refined resources to launch " + std::string{SpaceProgram::satelliteName(type)} + ".",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
		return;
	}

	removeRefinedResources(cost);
	mSpaceProgram.recordSatelliteLaunch(type);
	mColonyEvents.addModifier({"Orbital Milestone", 5, 0.0f, 10});
	mStructureManager.spaceProgram(mSpaceProgram);
	mStructureManager.updateEnergy();
	updatePlayerResources();
	updateStructuresAvailability();
	updateCommRangeOverlay();

	triggerMassDriverLaunchAnimation();
	mNotificationArea.push({
		"Satellite Launched",
		std::string{SpaceProgram::satelliteName(type)} + " successfully inserted into orbit! (" + std::to_string(mSpaceProgram.totalSatellites()) + " total in orbit)",
		{{-1, -1}, 0},
		NotificationArea::NotificationType::Success
	});
}


void MapViewState::onLaunchOrbitalColonyPayload()
{
	const OrbitalPayloadRequirements requirements{
		mStructureManager.operationalCount(StructureID::MassDriver) > 0,
		mStructureManager.operationalCount(StructureID::FusionReactor) > 0,
		mResearchTracker.isCompleted(SpaceProgram::TechIdOrbitalArchitecture),
		static_cast<int>(mPopulationModel.getPopulations().size())
	};
	if (!mSpaceProgram.canLaunchOrbitalPayload(requirements))
	{
		std::string reason;
		if (!requirements.hasOperationalMassDriver) { reason = "An operational Mass Driver is required."; }
		else if (!requirements.hasOperationalFusionReactor) { reason = "An operational Fusion Reactor is required to power the payload launch."; }
		else if (!mSpaceProgram.hasFullSatelliteNetwork()) { reason = "Launch all 3 satellite types (Commsat, Solar PowerSat, Survey Sat) first."; }
		else if (!requirements.hasOrbitalArchitectureTech) { reason = "Research Orbital Colony Architecture first."; }
		else if (requirements.colonyPopulation < SpaceProgram::MinVictoryPopulation) { reason = "Grow colony population to at least " + std::to_string(SpaceProgram::MinVictoryPopulation) + " colonists."; }
		else { reason = "Orbital Colony Payload has already been launched."; }

		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({
			"Launch Blocked",
			reason,
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
		return;
	}

	auto cost = SpaceProgram::orbitalColonyPayloadCost();
	if (!(cost <= mResourcesCount))
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({
			"Insufficient Resources",
			"Not enough refined resources to launch the Orbital Colony Payload.",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
		return;
	}

	removeRefinedResources(cost);
	mSpaceProgram.recordOrbitalPayloadLaunch(mTurnCount);
	mStructureManager.spaceProgram(mSpaceProgram);
	updatePlayerResources();
	updateStructuresAvailability();

	triggerMassDriverLaunchAnimation();
	mNotificationArea.push({
		"Orbital Colony Victory!",
		"The Mass Driver fired the Orbital Colony Payload on Turn " + std::to_string(mTurnCount) + "!",
		{{-1, -1}, 0},
		NotificationArea::NotificationType::Success
	});

	const std::string summary =
		"Your colony has fired the electromagnetic Mass Driver and delivered "
		"the Orbital Colony Payload into orbit on Turn " + std::to_string(mTurnCount) + "!\n\n"
		"Population: " + std::to_string(mPopulationModel.getPopulations().size()) +
		"   |   Morale: " + std::to_string(mMorale.currentMorale()) +
		"   |   Total Launches: " + std::to_string(mSpaceProgram.totalLaunches) + "\n"
		"Satellites in Orbit: " + std::to_string(mSpaceProgram.totalSatellites()) +
		"  (Comm: " + std::to_string(mSpaceProgram.commSats) +
		", Solar: " + std::to_string(mSpaceProgram.solarPowerSats) +
		", Survey: " + std::to_string(mSpaceProgram.surveySats) + ")";

	mPendingVictorySummary = summary;
	mPendingVictoryDialog = true;
	mVictoryDialogTimer.reset();
}


void MapViewState::onLaunchOrbitalMirror()
{
	if (!mResearchTracker.isCompleted(Terraforming::TechIdOrbitalClimateControl))
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({"Technology Required", "Research Orbital Climate Control first.", {{-1, -1}, 0}, NotificationArea::NotificationType::Warning});
		return;
	}
	if (mStructureManager.operationalCount(StructureID::MassDriver) <= 0)
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({"Launch Failed", "An operational Mass Driver is required to deploy orbital climate platforms.", {{-1, -1}, 0}, NotificationArea::NotificationType::Warning});
		return;
	}
	if (!mTerraforming.canLaunchOrbitalMirror())
	{
		playSoundEffect(SoundEffect::InvalidAction);
		if (mTerraforming.pendingMirrorTurns > 0)
		{
			mNotificationArea.push({"Mission In Transit", "A climate platform is already en route (" + std::to_string(mTerraforming.pendingMirrorTurns) + "t remaining).", {{-1, -1}, 0}, NotificationArea::NotificationType::Information});
		}
		else
		{
			mNotificationArea.push({"Network Complete", "Maximum orbital mirror/sunshade array already deployed.", {{-1, -1}, 0}, NotificationArea::NotificationType::Information});
		}
		return;
	}
	auto cost = Terraforming::orbitalMirrorCost();
	if (!(cost <= mResourcesCount))
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({"Insufficient Resources", "Not enough refined resources to launch this climate platform.", {{-1, -1}, 0}, NotificationArea::NotificationType::Warning});
		return;
	}

	removeRefinedResources(cost);
	mTerraforming.startOrbitalMirrorMission();
	updatePlayerResources();
	updateStructuresAvailability();
	syncPlanetaryVisuals();
	triggerMassDriverLaunchAnimation();
	const int chance = Terraforming::mirrorSuccessChancePct(mSpaceProgram.commSats, mSpaceProgram.surveySats, mResearchTracker.isCompleted(5069));
	mNotificationArea.push({
		std::string{Terraforming::mirrorLabel(mTerraforming.planet)} + " Launched",
		"In transit - arrives in " + std::to_string(Terraforming::MirrorTransitTurns) + " turns (est. " + std::to_string(chance) + "% success).",
		{{-1, -1}, 0},
		NotificationArea::NotificationType::Information,
	});
}


void MapViewState::onLaunchCometRedirect()
{
	if (!mResearchTracker.isCompleted(Terraforming::TechIdOrbitalClimateControl))
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({"Technology Required", "Research Orbital Climate Control first.", {{-1, -1}, 0}, NotificationArea::NotificationType::Warning});
		return;
	}
	if (mStructureManager.operationalCount(StructureID::MassDriver) <= 0)
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({"Launch Failed", "An operational Mass Driver is required to redirect cometary ice.", {{-1, -1}, 0}, NotificationArea::NotificationType::Warning});
		return;
	}
	if (!mTerraforming.canLaunchCometRedirect())
	{
		playSoundEffect(SoundEffect::InvalidAction);
		if (mTerraforming.pendingCometTurns > 0)
		{
			mNotificationArea.push({"Mission In Transit", "An ice comet redirect is already en route (" + std::to_string(mTerraforming.pendingCometTurns) + "t remaining).", {{-1, -1}, 0}, NotificationArea::NotificationType::Information});
		}
		else
		{
			mNotificationArea.push({"Redirect Cap Reached", "Maximum cometary ice redirects already completed.", {{-1, -1}, 0}, NotificationArea::NotificationType::Information});
		}
		return;
	}
	auto cost = Terraforming::cometRedirectCost();
	if (!(cost <= mResourcesCount))
	{
		playSoundEffect(SoundEffect::InvalidAction);
		mNotificationArea.push({"Insufficient Resources", "Not enough refined resources for a Cometary Ice Redirect.", {{-1, -1}, 0}, NotificationArea::NotificationType::Warning});
		return;
	}

	removeRefinedResources(cost);
	mTerraforming.startCometRedirectMission();
	updatePlayerResources();
	updateStructuresAvailability();
	syncPlanetaryVisuals();
	triggerMassDriverLaunchAnimation();
	const int chance = Terraforming::cometSuccessChancePct(mSpaceProgram.commSats, mSpaceProgram.surveySats, mResearchTracker.isCompleted(5069));
	mNotificationArea.push({
		"Ice Comet Redirect Launched",
		"In transit - impact window in " + std::to_string(Terraforming::CometTransitTurns) + " turns (est. " + std::to_string(chance) + "% success).",
		{{-1, -1}, 0},
		NotificationArea::NotificationType::Information,
	});
}


void MapViewState::onRebelAction(int actionId)
{
	if (mRebelColony.status != RebelStatus::Active) { return; }

	const auto resourcesBefore = mResourcesCount;
	int foodBefore = mFood;
	std::string msg;
	bool ok = false;
	if (actionId == 0)
	{
		ok = mRebelColony.acceptStandingOffer(mResourcesCount, mFood, mTurnCount, msg);
	}
	else if (actionId == 1)
	{
		mRebelColony.declineStandingOffer(mTurnCount);
		ok = true;
		msg = "Trade offer declined.";
	}
	else if (actionId == 2)
	{
		ok = mRebelColony.sendAidOrProposeTrade(4, 150, 0, 0, mResourcesCount, mFood, mTurnCount, msg);
	}
	else if (actionId == 3)
	{
		ok = mRebelColony.sendAidOrProposeTrade(0, 60, 2, 25, mResourcesCount, mFood, mTurnCount, msg);
	}
	else if (actionId == 4)
	{
		ok = mRebelColony.sendAidOrProposeTrade(1, 60, 3, 25, mResourcesCount, mFood, mTurnCount, msg);
	}

	// Propagate resource deltas back into Command Center / StorageTanks
	StorableResources toRemove;
	StorableResources toAdd;
	for (std::size_t i = 0; i < mResourcesCount.resources.size(); ++i)
	{
		const int delta = mResourcesCount.resources[i] - resourcesBefore.resources[i];
		if (delta < 0)
		{
			toRemove.resources[i] = -delta;
		}
		else if (delta > 0)
		{
			toAdd.resources[i] = delta;
		}
	}
	mResourcesCount = resourcesBefore;
	if (!toRemove.isEmpty())
	{
		removeRefinedResources(toRemove);
	}
	if (!toAdd.isEmpty())
	{
		addRefinedResources(toAdd);
	}

	// Propagate any food delta back into Command Center / FoodProduction storage
	const int foodDelta = mFood - foodBefore;
	if (foodDelta > 0 && mStructureManager.hasCommandCenter())
	{
		auto& cc = mStructureManager.firstCc();
		cc.foodLevel(std::min(cc.foodStorageCapacity(), cc.foodLevel() + foodDelta));
	}
	else if (foodDelta < 0)
	{
		int foodToRemove = -foodDelta;
		for (auto* fp : mStructureManager.getStructures<FoodProduction>())
		{
			if (foodToRemove <= 0) { break; }
			const int take = std::min(fp->foodLevel(), foodToRemove);
			fp->foodLevel(fp->foodLevel() - take);
			foodToRemove -= take;
		}
		if (foodToRemove > 0 && mStructureManager.hasCommandCenter())
		{
			auto& cc = mStructureManager.firstCc();
			cc.foodLevel(std::max(0, cc.foodLevel() - foodToRemove));
		}
	}

	updateFood();
	updatePlayerResources();
	updateStructuresAvailability();
	syncPlanetaryVisuals();
	playSoundEffect(ok ? SoundEffect::Click : SoundEffect::InvalidAction);
	if (!msg.empty())
	{
		mNotificationArea.push({
			ok ? "Diplomatic Action" : "Action Unavailable",
			msg,
			{{mRebelColony.sectorX, mRebelColony.sectorY}, 0},
			ok ? NotificationArea::NotificationType::Information : NotificationArea::NotificationType::Warning,
		});
	}
}


void MapViewState::onTakeMeThere(const MapCoordinate& position)
{
	mMapView->centerOn(position);
	if (mDetailMap)
	{
		mDetailMap->highlightTile(position);
	}
	populateStructureMenu();
}


bool MapViewState::canAdvanceTurn() const
{
	return mBtnTurns.enabled() && !mModalActionButtonsDisabled && !mGameOverDialog.visible() && !mVictoryDialog.visible();
}


void MapViewState::advanceTurnFromReports()
{
	if (canAdvanceTurn())
	{
		nextTurn();
	}
}


/**
 * Turns button clicked.
 */
void MapViewState::onTurns()
{
	nextTurn();
}

void MapViewState::onCheatCodeEntry(CheatMenu::CheatCode cheatCode)
{
	switch(cheatCode)
	{
		case CheatMenu::CheatCode::Invalid:
			return;
		case CheatMenu::CheatCode::AddResources:
			addRefinedResources({1000, 1000, 1000, 1000});
		break;
		case CheatMenu::CheatCode::AddFood:
		{
			auto foodProducers = mStructureManager.getStructures<FoodProduction>();
			const auto& command = mStructureManager.getStructures<CommandCenter>();
			foodProducers.insert(foodProducers.begin(), command.begin(), command.end());

			for (auto* foodProducer : foodProducers)
			{
				foodProducer->foodLevel(foodProducer->foodStorageCapacity());
			}
		}
		break;
		case CheatMenu::CheatCode::AddChildren:
			mPopulationModel.addPopulation({10, 0, 0, 0, 0});
		break;
		case CheatMenu::CheatCode::AddStudents:
			mPopulationModel.addPopulation({0, 10, 0, 0, 0});
		break;
		case CheatMenu::CheatCode::AddWorkers:
			mPopulationModel.addPopulation({0, 0, 10, 0, 0});
		break;
		case CheatMenu::CheatCode::AddScientists:
			mPopulationModel.addPopulation({0, 0, 0, 10, 0});
		break;
		case CheatMenu::CheatCode::AddRetired:
			mPopulationModel.addPopulation({0, 0, 0, 0, 10});
		break;
		case CheatMenu::CheatCode::RemoveChildren:
			mPopulationModel.removePopulation({10, 0, 0, 0, 0});
		break;
		case CheatMenu::CheatCode::RemoveStudents:
			mPopulationModel.removePopulation({0, 10, 0, 0, 0});
		break;
		case CheatMenu::CheatCode::RemoveWorkers:
			mPopulationModel.removePopulation({0, 0, 10, 0, 0});
		break;
		case CheatMenu::CheatCode::RemoveScientists:
			mPopulationModel.removePopulation({0, 0, 0, 10, 0});
		break;
		case CheatMenu::CheatCode::RemoveRetired:
			mPopulationModel.removePopulation({0, 0, 0, 0, 10});
		break;
		case CheatMenu::CheatCode::AddRobots:
			mRobotPool.addRobot(RobotTypeIndex::Digger);
			mRobotPool.addRobot(RobotTypeIndex::Dozer);
			mRobotPool.addRobot(RobotTypeIndex::Miner);
		break;

	}
	updatePlayerResources();
	updateStructuresAvailability();
	updateFood();
}
