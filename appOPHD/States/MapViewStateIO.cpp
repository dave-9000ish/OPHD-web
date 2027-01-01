// ==================================================================================
// = This file implements the File Input/Outpost used by MapViewState. I separated it
// = into its own file because the MapViewState.cpp file was starting to get a little
// = out of control.
// ==================================================================================

#include "MapViewState.h"
#include "ColonyShip.h"

#include "MapViewStateHelper.h"

#include "../CacheImage.h"
#include "../SavedGameFile.h"
#include "../IOHelper.h"
#include "../StructureManager.h"
#include "../Map/OreHaulRoutes.h"
#include "../Map/Route.h"
#include "../Map/RouteFinder.h"
#include "../Map/TileMap.h"
#include "../Map/MapView.h"
#include "../MapObjects/Robots.h"
#include "../MapObjects/Structures/CargoLander.h"
#include "../MapObjects/Structures/ColonistLander.h"
#include "../MapObjects/Structures/Factory.h"
#include "../MapObjects/Structures/FoodProduction.h"
#include "../MapObjects/Structures/MaintenanceFacility.h"
#include "../MapObjects/Structures/MineFacility.h"
#include "../MapObjects/Structures/Residence.h"
#include "../MapObjects/Structures/SeedLander.h"
#include "../MapObjects/Structures/Warehouse.h"

#include "../UI/DetailMap.h"
#include "../UI/NavControl.h"
#include "../UI/MiniMap.h"

#include <libOPHD/EnumDifficulty.h>
#include <libOPHD/MeanSolarDistance.h>
#include <libOPHD/XmlSerializer.h>
#include <libOPHD/Population/MoraleChangeEntry.h>
#include <libOPHD/Technology/ResearchTracker.h>
#include <libOPHD/Technology/TechnologyCatalog.h>

#include <NAS2D/Utility.h>
#include <NAS2D/Filesystem.h>
#include <NAS2D/StringUtils.h>
#include <NAS2D/Xml/XmlDocument.h>
#include <NAS2D/Xml/XmlMemoryBuffer.h>
#include <NAS2D/Xml/XmlElement.h>
#include <NAS2D/Dictionary.h>
#include <NAS2D/ParserHelper.h>
#include <NAS2D/ContainerUtils.h>

#include <string>
#include <utility>
#include <vector>
#include <stdexcept>


namespace
{
	const std::map<std::string, Difficulty> difficultyTable
	{
		{"Beginner", Difficulty::Beginner},
		{"Easy", Difficulty::Easy},
		{"Medium", Difficulty::Medium},
		{"Hard", Difficulty::Hard}
	};


	std::string difficultyEnumToString(Difficulty difficulty)
	{
		for (const auto& difficultyPair : difficultyTable)
		{
			if (difficultyPair.second == difficulty)
			{
				return difficultyPair.first;
			}
		}

		throw std::runtime_error("Provided difficulty does not exist in the difficultyMap");
	}


	Difficulty difficultyStringToEnum(const std::string& value)
	{
		return stringToEnum(difficultyTable, value);
	}


	MapCoordinate loadMapCoordinate(const NAS2D::Dictionary& dictionary)
	{
		const auto x = dictionary.get<int>("x");
		const auto y = dictionary.get<int>("y");
		const auto depth = dictionary.get<int>("depth");
		return MapCoordinate{{x, y}, depth};
	}


	NAS2D::Xml::XmlElement* writeResearch(const ResearchTracker& tracker)
	{
		auto* research = new NAS2D::Xml::XmlElement("research");

		const auto intToStr = [](const auto& x){return std::to_string(x);};
		const auto completedResearch = NAS2D::join(NAS2D::mapToVector(tracker.completedResearch(), intToStr), ",");

		research->attribute("completed_techs", completedResearch);

		if (const auto activeStandard = tracker.activeResearch(LabType::Standard))
		{
			research->attribute("active_standard", *activeStandard);
		}

		if (const auto activeHot = tracker.activeResearch(LabType::Hot))
		{
			research->attribute("active_hot", *activeHot);
		}

		if (const auto& queuedStandard = tracker.queuedResearch(LabType::Standard); !queuedStandard.empty())
		{
			research->attribute("queued_standard", NAS2D::join(NAS2D::mapToVector(queuedStandard, intToStr), ","));
		}

		if (const auto& queuedHot = tracker.queuedResearch(LabType::Hot); !queuedHot.empty())
		{
			research->attribute("queued_hot", NAS2D::join(NAS2D::mapToVector(queuedHot, intToStr), ","));
		}

		if (const int prog = tracker.basicScienceProgress(LabType::Standard); prog > 0)
		{
			research->attribute("basic_std_progress", prog);
		}
		if (const int cyc = tracker.basicScienceCycles(LabType::Standard); cyc > 0)
		{
			research->attribute("basic_std_cycles", cyc);
		}
		if (const int prog = tracker.basicScienceProgress(LabType::Hot); prog > 0)
		{
			research->attribute("basic_hot_progress", prog);
		}
		if (const int cyc = tracker.basicScienceCycles(LabType::Hot); cyc > 0)
		{
			research->attribute("basic_hot_cycles", cyc);
		}

		for (const auto& [techId, values] : tracker.currentResearch())
		{
			research->linkEndChild(NAS2D::dictionaryToAttributes(
				"current",
				NAS2D::Dictionary{{
					{"tech_id", techId},
					{"progress", values.progress},
					{"assigned", values.scientistsAssigned},
				}}
			));
		}

		return research;
	}


	void readActiveResearch(ResearchTracker& tracker, const TechnologyCatalog& catalog, const std::string& techId, LabType labType)
	{
		if (techId.empty()) { return; }

		const auto& technology = catalog.technologyFromId(std::stoi(techId));
		if (technology.labType != labType)
		{
			throw std::runtime_error("readResearch(): Active research '" + techId + "' does not match its lab type.");
		}

		tracker.setActiveResearch(technology);
	}


	ResearchTracker readResearch(NAS2D::Xml::XmlElement* element, const TechnologyCatalog& catalog)
	{
		ResearchTracker tracker;

		if (!element) { return tracker; }

		const auto researchList = NAS2D::split(element->attribute("completed_techs"));

		for (auto& item : researchList)
		{
			tracker.addCompletedResearch(std::stoi(item));
		}

		readActiveResearch(tracker, catalog, element->attribute("active_standard"), LabType::Standard);
		readActiveResearch(tracker, catalog, element->attribute("active_hot"), LabType::Hot);

		auto readQueued = [&](const std::string& attr, LabType lt)
		{
			if (attr.empty()) { return; }
			for (const auto& item : NAS2D::split(attr))
			{
				if (item.empty()) { continue; }
				const int techId = std::stoi(item);
				const auto& tech = catalog.technologyFromId(techId);
				if (tech.labType == lt && !tracker.isCompleted(tech.id) && tracker.prerequisitesMet(tech))
				{
					tracker.queueResearch(tech);
				}
			}
		};
		readQueued(element->attribute("queued_standard"), LabType::Standard);
		readQueued(element->attribute("queued_hot"), LabType::Hot);

		const auto resDict = NAS2D::attributesToDictionary(*element);
		tracker.setBasicScienceState(
			LabType::Standard,
			resDict.get<int>("basic_std_progress", 0),
			resDict.get<int>("basic_std_cycles", 0)
		);
		tracker.setBasicScienceState(
			LabType::Hot,
			resDict.get<int>("basic_hot_progress", 0),
			resDict.get<int>("basic_hot_cycles", 0)
		);

		for (auto currentResearch = element->firstChildElement();
			currentResearch != nullptr;
			currentResearch = currentResearch->nextSiblingElement())
		{
			const auto dictionary = NAS2D::attributesToDictionary(*currentResearch);

			tracker.startResearch(
				dictionary.get<int>("tech_id"),
				dictionary.get<int>("progress"),
				dictionary.get<int>("assigned")
			);
		}

		return tracker;
	}
}


void MapViewState::save(SavedGameFile& savedGameFile)
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	renderer.drawBoxFilled(NAS2D::Rectangle{{0, 0}, renderer.size()}, NAS2D::Color{0, 0, 0, 100});
	const auto imageSaving = &getImage("sys/saving.png");
	renderer.drawImage(*imageSaving, renderer.center() - imageSaving->size() / 2);
	renderer.update();

	auto* root = &savedGameFile.root();

	root->linkEndChild(serializeProperties());
	if (mTutorialActive && !tutorialComplete())
	{
		root->linkEndChild(new NAS2D::Xml::XmlElement("tutorial"));
	}
	mTileMap->serialize(root);
	mMapView->serialize(root);
	root->linkEndChild(mStructureManager.serialize());
	root->linkEndChild(mRobotPool.writeRobots());
	root->linkEndChild(writeResources(mResourceBreakdownPanel.previousResources(), "prev_resources"));
	root->linkEndChild(writeResearch(mResearchTracker));
	root->linkEndChild(NAS2D::dictionaryToAttributes(
		"space_program",
		NAS2D::Dictionary{{
			{"comm_sats", mSpaceProgram.commSats},
			{"solar_sats", mSpaceProgram.solarPowerSats},
			{"survey_sats", mSpaceProgram.surveySats},
			{"launches", mSpaceProgram.totalLaunches},
			{"victory_achieved", mSpaceProgram.victoryAchieved ? 1 : 0},
			{"victory_turn", mSpaceProgram.victoryTurn},
		}}
	));
	{
		auto* colonyEventsElement = NAS2D::dictionaryToAttributes(
			"colony_events",
			NAS2D::Dictionary{{
				{"cooldown", mColonyEvents.cooldownTurns()},
				{"last_turn", mColonyEvents.lastEventTurn()},
				{"survived", mColonyEvents.eventsSurvived()},
				{"pending_type", static_cast<int>(mColonyEvents.pendingEvent().type)},
				{"pending_turns", mColonyEvents.pendingEvent().turnsUntilImpact},
			}}
		);
		for (const auto& modifier : mColonyEvents.modifiers())
		{
			colonyEventsElement->linkEndChild(NAS2D::dictionaryToAttributes(
				"modifier",
				NAS2D::Dictionary{{
					{"label", modifier.label},
					{"morale", modifier.moraleDelta},
					{"fertility", modifier.fertilityDelta},
					{"turns", modifier.turnsRemaining},
				}}
			));
		}
		root->linkEndChild(colonyEventsElement);
	}
	root->linkEndChild(NAS2D::dictionaryToAttributes("turns", NAS2D::Dictionary{{{"count", mTurnCount}}}));

	const auto& population = mPopulationModel.getPopulations();
	root->linkEndChild(NAS2D::dictionaryToAttributes(
		"population",
		NAS2D::Dictionary{{
			{"morale", mMorale.currentMorale()},
			{"prev_morale", mMorale.previousMorale()},
			{"colonist_landers", mColonyShip.colonistLanders()},
			{"cargo_landers", mColonyShip.cargoLanders()},
			{"turn_number_of_landing", mTurnNumberOfLanding},
			{"children", population.child},
			{"students", population.student},
			{"workers", population.worker},
			{"scientists", population.scientist},
			{"retired", population.retiree},
			{"mean_crime", mPopulationPanel.crimeRate()},
		}}
	));

	auto moraleChangeReasons = new NAS2D::Xml::XmlElement("morale_change");
	auto& moraleChangeList = mMorale.moraleChangeJournal();
	for (auto& [message, value] : moraleChangeList)
	{
		moraleChangeReasons->linkEndChild(NAS2D::dictionaryToAttributes(
			"change", NAS2D::Dictionary{{{"message", message}, {"val", value}}}
		));
	}
	root->linkEndChild(moraleChangeReasons);
	root->linkEndChild(mColonyHistory.serialize());
	root->linkEndChild(mTerraforming.serialize());
	root->linkEndChild(mRebelColony.serialize());
}


NAS2D::Xml::XmlElement* MapViewState::serializeProperties()
{
	std::string hostilityStr = "Low";
	if (mPlanetAttributes.hostility == PlanetHostility::High) { hostilityStr = "High"; }
	else if (mPlanetAttributes.hostility == PlanetHostility::Medium) { hostilityStr = "Medium"; }

	return NAS2D::dictionaryToAttributes(
		"properties",
		NAS2D::Dictionary{{
			{"sitemap", mPlanetAttributes.mapImagePath},
			{"tset", mPlanetAttributes.tilesetPath},
			{"diggingdepth", mPlanetAttributes.maxDepth},
			{"meansolardistance", mPlanetAttributes.meanSolarDistance},
			{"difficulty", difficultyEnumToString(difficulty())},
			{"hostility", hostilityStr},
			{"mine_truck_hint_shown", mMineTruckHintShown ? 1 : 0},
		}}
	);
}


void MapViewState::load(SavedGameFile& savedGameFile)
{
	resetUi();

	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	renderer.drawBoxFilled(NAS2D::Rectangle{{0, 0}, renderer.size()}, NAS2D::Color{0, 0, 0, 100});
	const auto imageLoading = &getImage("sys/loading.png");
	renderer.drawImage(*imageLoading, renderer.center() - imageLoading->size() / 2);
	renderer.update();

	mBtnToggleHeightmap.toggle(false);
	mBtnToggleRouteOverlay.toggle(false);
	mBtnToggleConnectedness.toggle(false);
	mBtnToggleCommRangeOverlay.toggle(false);
	mBtnTogglePoliceOverlay.toggle(false);
	mBtnToggleIntegrityOverlay.toggle(false);
	mMorale.closeJournal();

	mRobotPool.removeDeployedRobots();
	mStructureManager.removeAllStructures();

	mStructureTracker = StructureTracker{};

	mTileMap.reset();

	auto* root = &savedGameFile.root();

	mTutorialActive = root->firstChildElement("tutorial") != nullptr;
	NAS2D::Xml::XmlElement* map = root->firstChildElement("properties");
	const auto dictionary = NAS2D::attributesToDictionary(*map);

	mPlanetAttributes = PlanetAttributes();
	mPlanetAttributes.maxDepth = dictionary.get<int>("diggingdepth");
	mPlanetAttributes.mapImagePath = dictionary.get("sitemap");
	mPlanetAttributes.tilesetPath = dictionary.get("tset");
	mPlanetAttributes.meanSolarDistance = dictionary.get<float>("meansolardistance");
	const std::string hostilityAttr = dictionary.get("hostility", std::string{});
	if (hostilityAttr == "High")
	{
		mPlanetAttributes.hostility = PlanetHostility::High;
	}
	else if (hostilityAttr == "Medium")
	{
		mPlanetAttributes.hostility = PlanetHostility::Medium;
	}
	else if (hostilityAttr == "Low")
	{
		mPlanetAttributes.hostility = PlanetHostility::Low;
	}
	else if (mPlanetAttributes.tilesetPath.find("merc") != std::string::npos)
	{
		mPlanetAttributes.hostility = PlanetHostility::High;
	}
	else if (mPlanetAttributes.tilesetPath.find("gany") != std::string::npos)
	{
		mPlanetAttributes.hostility = PlanetHostility::Medium;
	}
	else
	{
		mPlanetAttributes.hostility = PlanetHostility::Low;
	}
	mMineTruckHintShown = dictionary.get<int>("mine_truck_hint_shown", 0) != 0;

	setMeanSolarDistance(mPlanetAttributes.meanSolarDistance);

	difficulty(difficultyStringToEnum(dictionary.get("difficulty", std::string{"Medium"})));

	mTileMap = std::make_unique<TileMap>(mPlanetAttributes.mapImagePath, mPlanetAttributes.maxDepth, difficulty());
	mTileMap->deserialize(root);
	mOreHaulRoutes = std::make_unique<OreHaulRoutes>(*mTileMap, mStructureManager);
	mOreHaulRoutes->clear();
	mMapView = std::make_unique<MapView>(*mTileMap);
	mMapView->deserialize(root);
	mMiniMap = std::make_unique<MiniMap>(*mMapView, *mTileMap, mStructureManager, mDeployedRobots, *mOreHaulRoutes, mPlanetAttributes.mapImagePath);
	mDetailMap = std::make_unique<DetailMap>(*mMapView, *mTileMap, mPlanetAttributes.tilesetPath);
	mNavControl = std::make_unique<NavControl>(*mMapView);

	readRobots(root->firstChildElement("robots"));
	readStructures(root->firstChildElement("structures"));
	updateAllTubeConnectorDir();

	mResearchTracker = readResearch(root->firstChildElement("research"), mTechnologyReader);

	mSpaceProgram = SpaceProgram{};
	if (auto* spaceProgramElement = root->firstChildElement("space_program"))
	{
		const auto spDict = NAS2D::attributesToDictionary(*spaceProgramElement);
		mSpaceProgram.commSats = spDict.get<int>("comm_sats", 0);
		mSpaceProgram.solarPowerSats = spDict.get<int>("solar_sats", 0);
		mSpaceProgram.surveySats = spDict.get<int>("survey_sats", 0);
		mSpaceProgram.totalLaunches = spDict.get<int>("launches", 0);
		mSpaceProgram.victoryAchieved = spDict.get<int>("victory_achieved", 0) != 0;
		mSpaceProgram.victoryTurn = spDict.get<int>("victory_turn", 0);
	}
	mStructureManager.spaceProgram(mSpaceProgram);

	mColonyEvents = ColonyEvents{};
	if (auto* colonyEventsElement = root->firstChildElement("colony_events"))
	{
		const auto evDict = NAS2D::attributesToDictionary(*colonyEventsElement);
		PendingColonyEvent pending{};
		pending.type = static_cast<ColonyEventType>(evDict.get<int>("pending_type", 0));
		pending.turnsUntilImpact = evDict.get<int>("pending_turns", 0);
		pending.warned = (pending.type != ColonyEventType::None);

		std::vector<TransientModifier> modifiers;
		for (auto* modEl = colonyEventsElement->firstChildElement("modifier"); modEl != nullptr; modEl = modEl->nextSiblingElement("modifier"))
		{
			const auto modDict = NAS2D::attributesToDictionary(*modEl);
			modifiers.push_back(TransientModifier{
				modDict.get("label", std::string{}),
				modDict.get<int>("morale", 0),
				modDict.get<float>("fertility", 0.0f),
				modDict.get<int>("turns", 0),
			});
		}

		mColonyEvents.restoreState(
			evDict.get<int>("cooldown", 18),
			evDict.get<int>("last_turn", 0),
			evDict.get<int>("survived", 0),
			pending,
			std::move(modifiers)
		);
	}

	mColonyHistory.deserialize(root->firstChildElement("colony_history"));
	mTerraforming.resetForPlanet(Terraforming::planetFromTilesetPath(mPlanetAttributes.tilesetPath));
	mTerraforming.deserialize(root->firstChildElement("terraforming"));
	mRebelColony.reset();
	mRebelColony.deserialize(root->firstChildElement("rebels"));
	configureDetailMap();

	mResourceBreakdownPanel.previousResources() = readResources(*root, "prev_resources");
	readPopulation(root->firstChildElement("population"));
	readTurns(root->firstChildElement("turns"));

	readMoraleChanges(root->firstChildElement("morale_change"));
	mPopulationPanel.refreshMorale();

	updateConnectedness();

	updateResearch();
	mStructureManager.updateEnergy();
	mStructureManager.assignColonistsToResidences(mPopulationPool);

	mRobotPool.update();
	updateResidentialCapacity();
	updateStructuresAvailability();

	updateRoads();
	mOreHaulRoutes->updateRoutes();
	updateFood();
	updatePlayerResources();

	if (!mMineTruckHintShown)
	{
		for (const auto* mine : mStructureManager.getStructures<MineFacility>())
		{
			if (mine->assignedTrucks() > 1)
			{
				mMineTruckHintShown = true;
				break;
			}
		}
	}

	{
		int operationalSmelters = 0;
		for (const auto* smelter : mStructureManager.getStructures([](const Structure& s) { return s.isSmelter(); }))
		{
			if (smelter->operational()) { ++operationalSmelters; }
		}
		int activeMineRoutes = 0;
		for (const auto* mine : mStructureManager.getStructures<MineFacility>())
		{
			if (mine->operational() && mOreHaulRoutes->hasRoute(*mine)) { ++activeMineRoutes; }
		}
		if (operationalSmelters == 0)
		{
			mResourceBreakdownPanel.economyStatus("No operational Smelter - metal income halted", NAS2D::Color{238, 92, 92});
		}
		else if (activeMineRoutes == 0)
		{
			mResourceBreakdownPanel.economyStatus("Smelters: " + std::to_string(operationalSmelters) + " online | No active Mine haul route", NAS2D::Color{242, 188, 78});
		}
		else
		{
			mResourceBreakdownPanel.economyStatus("Smelters: " + std::to_string(operationalSmelters) + " online | Active Mines: " + std::to_string(activeMineRoutes), NAS2D::Color{155, 170, 190});
		}

		StorableResources totalUpkeep;
		for (const auto* s : mStructureManager.allStructures())
		{
			if (s->operational() && !s->isIdle())
			{
				totalUpkeep += s->resourcesIn();
			}
		}
		mResourceBreakdownPanel.operationalUpkeep(totalUpkeep);
	}

	if (mTurnCount == 0)
	{
		if (mStructureManager.count() == 0)
		{
			mBtnTurns.enabled(false);
			populateStructureMenu();
		}
		else
		{
			/**
			 * There should only ever be one structure if the turn count is 0, the
			 * SEED Lander which at this point should not have been deployed.
			 */
			const auto& list = mStructureManager.getStructures<SeedLander>();
			if (list.size() != 1) { throw std::runtime_error("MapViewState::load(): Turn counter at 0 but more than one structure in list."); }

			SeedLander* seedLander = list[0];
			if (!seedLander) { throw std::runtime_error("MapViewState::load(): Structure in list is not a SeedLander."); }

			seedLander->deployHandler({this, &MapViewState::onDeploySeedLander});

			mStructures.clear();
			mConnections.clear();
			mBtnTurns.enabled(true);
		}
	}
	else
	{
		populateStructureMenu();
	}

	updateRouteOverlay();
	updateCommRangeOverlay();
	mPoliceOverlays.resize(static_cast<std::vector<Tile*>::size_type>(mTileMap->maxDepth()+1));
	updatePoliceOverlay();

	if (mMapChangedHandler) { mMapChangedHandler(); }
}


void MapViewState::readRobots(NAS2D::Xml::XmlElement* element)
{
	mRobotPool.clear();

	for (NAS2D::Xml::XmlElement* robotElement = element->firstChildElement(); robotElement; robotElement = robotElement->nextSiblingElement())
	{
		const auto dictionary = NAS2D::attributesToDictionary(*robotElement);

		const auto type = dictionary.get<int>("type");
		const auto age = dictionary.get<int>("age");
		const auto productionTime = dictionary.get<int>("production");
		const auto x = dictionary.get<int>("x", 0);
		const auto y = dictionary.get<int>("y", 0);
		const auto depth = dictionary.get<int>("depth", 0);
		const auto direction = dictionary.get<int>("direction", 0);

		const auto robotTypeIndex = static_cast<RobotTypeIndex>(type);
		auto& robot = addRobot(robotTypeIndex);
		if (robotTypeIndex == RobotTypeIndex::Digger)
		{
			dynamic_cast<Robodigger&>(robot).direction(static_cast<Direction>(direction));
		}

		robot.fuelCellAge(age);

		if (productionTime > 0)
		{
			auto& tile = mTileMap->getTile({{x, y}, depth});
			mRobotPool.deploy(robot, tile);
			robot.startTask(tile, productionTime);
			tile.bulldoze();
			tile.excavate();
		}
	}

	populateRobotMenu();
}


void MapViewState::readStructures(NAS2D::Xml::XmlElement* element)
{
	std::vector<std::pair<MaintenanceFacility*, MapCoordinate>> repairPriorities;
	for (NAS2D::Xml::XmlElement* structureElement = element->firstChildElement(); structureElement != nullptr; structureElement = structureElement->nextSiblingElement())
	{
		const auto dictionary = NAS2D::attributesToDictionary(*structureElement);

		const auto structureId = static_cast<StructureID>(dictionary.get<int>("type"));
		const auto age = dictionary.get<int>("age");
		const auto state = static_cast<StructureState>(dictionary.get<int>("state"));
		const auto forcedIdle = dictionary.get<bool>("forced_idle");
		const auto highPriority = dictionary.get<bool>("high_priority", false);
		const auto disabledReason = static_cast<DisabledReason>(dictionary.get<int>("disabled_reason"));
		const auto idleReason = static_cast<IdleReason>(dictionary.get<int>("idle_reason"));

		const auto crimeRate = dictionary.get<int>("crime_rate", 0);
		const auto integrity = dictionary.get<int>("integrity", 100);

		const auto productionCompleted = dictionary.get<int>("production_completed", 0);
		const auto productionType = dictionary.get<int>("production_type", 0);
		const auto productWaiting = dictionary.get<int>("production_waiting", 0);
		const auto productionRemaining = dictionary.get<int>("production_remaining", 0);

		const auto pop0 = dictionary.get<int>("pop0");
		const auto pop1 = dictionary.get<int>("pop1");

		const auto mapCoordinate = loadMapCoordinate(dictionary);
		auto& tile = mTileMap->getTile(mapCoordinate);
		tile.bulldoze();
		tile.excavate();

		auto& structure = mStructureManager.create(structureId, tile);

		structure.age(age);
		structure.forcedStateChange(state, disabledReason, idleReason);
		if (forcedIdle) { structure.forceIdle(forcedIdle); }
		if (highPriority) { structure.highPriority(true); }
		structure.integrity(integrity);
		structure.production() = readResourcesOptional(*structureElement, "production");
		structure.storage() = readResourcesOptional(*structureElement, "storage");
		structure.populationAvailable() = {pop0, pop1};
		if (structure.hasCrime())
		{
			structure.crimeRate(crimeRate);
		}

		if (structureId == StructureID::ColonistLander)
		{
			dynamic_cast<ColonistLander&>(structure).deployHandler({this, &MapViewState::onDeployColonistLander});
		}

		if (structureId == StructureID::CargoLander)
		{
			dynamic_cast<CargoLander&>(structure).deployHandler({this, &MapViewState::onDeployCargoLander});
		}

		if (structure.isMineFacility())
		{
			auto& mineFacility = dynamic_cast<MineFacility&>(structure);
			mineFacility.maxDepth(mTileMap->maxDepth());
			mineFacility.extensionCompleteHandler({this, &MapViewState::onMineFacilityExtend});

			auto trucks = structureElement->firstChildElement("trucks");
			if (trucks)
			{
				mineFacility.assignedTrucks(NAS2D::attributesToDictionary(*trucks).get<int>("assigned"));
			}

			auto extension = structureElement->firstChildElement("extension");
			if (extension)
			{
				mineFacility.digTimeRemaining(NAS2D::attributesToDictionary(*extension).get<int>("turns_remaining"));
			}
		}

		if (structure.isFoodStore())
		{
			auto& foodProduction = dynamic_cast<FoodProduction&>(structure);

			auto foodStorage = structureElement->firstChildElement("food");
			if (foodStorage == nullptr)
			{
				throw std::runtime_error("MapViewState::readStructures(): FoodProduction structure saved without a food level node.");
			}

			foodProduction.foodLevel(NAS2D::attributesToDictionary(*foodStorage).get<int>("level"));
		}

		if (auto* residence = dynamic_cast<Residence*>(&structure))
		{
			if (const auto* waste = structureElement->firstChildElement("waste"))
			{
				const auto wasteDictionary = NAS2D::attributesToDictionary(*waste);
				residence->wasteAccumulated(wasteDictionary.get<int>("accumulated") + wasteDictionary.get<int>("overflow"));
			}
		}

		if (structure.isMaintenance())
		{
			auto& maintenance = dynamic_cast<MaintenanceFacility&>(structure);
			maintenance.resources(mResourcesCount);
			maintenance.supplies(dictionary.get<int>("maintenance_supplies", 0));
			if (const auto* personnel = structureElement->firstChildElement("personnel"))
			{
				maintenance.personnel(NAS2D::attributesToDictionary(*personnel).get<int>("assigned", 1));
			}
			for (const auto* target = structureElement->firstChildElement("repair_priority"); target; target = target->nextSiblingElement("repair_priority"))
			{
				repairPriorities.emplace_back(&maintenance, loadMapCoordinate(NAS2D::attributesToDictionary(*target)));
			}
		}

		if (structure.isWarehouse())
		{
			auto& warehouse = dynamic_cast<Warehouse&>(structure);
			warehouse.products().deserialize(NAS2D::attributesToDictionary(
				*structureElement->firstChildElement("warehouse_products")
			));
		}

		if (structure.isFactory())
		{
			auto& factory = dynamic_cast<Factory&>(structure);
			factory.productType(static_cast<ProductType>(productionType));
			factory.productionRemaining(productionRemaining);
			factory.productionTurnsCompleted(productionCompleted);
			factory.productWaiting(static_cast<ProductType>(productWaiting));
			factory.resourcePool(&mResourcesCount);
			factory.productionCompleteHandler({this, &MapViewState::onFactoryProductionComplete});
		}
	}

	// Repair targets may appear after their facility in the save.
	for (const auto& [facility, position] : repairPriorities)
	{
		if (!mTileMap->isValidPosition(position)) { continue; }
		if (auto* target = mTileMap->getTile(position).structure())
		{
			facility->addPriorityStructure(target);
		}
	}
}


void MapViewState::readTurns(NAS2D::Xml::XmlElement* element)
{
	if (element)
	{
		mTurnCount = NAS2D::attributesToDictionary(*element).get<int>("count");

		if (mTurnCount > 0)
		{
			mBtnTurns.enabled(true);
			populateStructureMenu();
		}
	}
}


/**
 * Reads the population tag.
 */
void MapViewState::readPopulation(NAS2D::Xml::XmlElement* element)
{
	if (element)
	{
		mPopulationModel = {};

		const auto dictionary = NAS2D::attributesToDictionary(*element);

		mMorale = Morale(dictionary.get<int>("morale"), dictionary.get<int>("prev_morale"));

		mTurnNumberOfLanding = dictionary.get<int>("turn_number_of_landing", ColonyShip::maxOrbitTime());

		const auto meanCrimeRate = dictionary.get<int>("mean_crime", 0);

		const auto children = dictionary.get<int>("children");
		const auto students = dictionary.get<int>("students");
		const auto workers = dictionary.get<int>("workers");
		const auto scientists = dictionary.get<int>("scientists");
		const auto retired = dictionary.get<int>("retired");

		mPopulationPanel.crimeRate(meanCrimeRate);

		mPopulationModel.addPopulation({children, students, workers, scientists, retired});
	}
}


void MapViewState::readMoraleChanges(NAS2D::Xml::XmlElement* moraleChangeElement)
{
	if (!moraleChangeElement) { return; }

	for (auto messageElement = moraleChangeElement->firstChildElement(); messageElement; messageElement = messageElement->nextSiblingElement())
	{
		const auto dictionary = NAS2D::attributesToDictionary(*messageElement);

		const auto message = dictionary.get("message");
		const auto val = dictionary.get<int>("val");

		mMorale.journalMoraleChange({message, val});
	}
}
