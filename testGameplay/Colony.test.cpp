#include "tools/headless_driver/HeadlessRuntime.h"

#include "appOPHD/Map/OreHaulRoutes.h"
#include "appOPHD/Map/Tile.h"
#include "appOPHD/Map/TileMap.h"
#include "appOPHD/MapObjects/Structures/CommandCenter.h"
#include "appOPHD/MapObjects/Structures/Factory.h"
#include "appOPHD/MapObjects/Structures/MineFacility.h"
#include "appOPHD/MapObjects/Structures/MaintenanceFacility.h"
#include "appOPHD/MapObjects/Structures/Road.h"
#include "appOPHD/States/GameState.h"
#include "appOPHD/StructureManager.h"

#include <libOPHD/DirectionOffset.h>
#include <libOPHD/EnumDifficulty.h>
#include <libOPHD/EnumDisabledReason.h>
#include <libOPHD/RandomNumberGenerator.h>
#include <libOPHD/MapObjects/OreDeposit.h>

#include <NAS2D/Resource/AnimationSet.h>
#include <NAS2D/Resource/AnimationFrame.h>

#include <gtest/gtest.h>

#include <array>
#include <stdexcept>
#include <string>
#include <utility>


namespace
{
	PlanetAttributes mars()
	{
		randomNumber.seed(1);
		return parsePlanetAttributes("planets/PlanetAttributes.xml").at(1);
	}


	class Colony : public testing::Test
	{
	protected:
		static void SetUpTestSuite() { initializeHeadlessRuntime(); }

		GameState game{mars(), Difficulty::Medium};
		MapViewState& map = game.mMapViewState;
		StructureManager& buildings = game.structureManager();

		void SetUp() override
		{
			// Initialize the simulation without the game music playlist.
			game.reportsState().initialize();
			map.initialize();
			game.initializeMapViewState();
			add(StructureID::CommandCenter, 40, 40);
			add(StructureID::Tube, 41, 40);
			add(StructureID::SeedPower, 41, 41);
			map.nextTurn();
		}

		Structure& add(StructureID id, int x, int y, int depth = 0)
		{
			auto& tile = map.mTileMap->getTile({{x, y}, depth});
			if (tile.hasMapObject()) { throw std::logic_error("Occupied fixture tile"); }
			tile.excavate();
			tile.bulldoze();
			auto& structure = buildings.create(id, tile);
			structure.age(structure.turnsToBuild() + 1);
			structure.onConstructionComplete();
			map.updateLocalConnections(tile.xyz());
			return structure;
		}

		void stock(int metals, int minerals)
		{
			buildings.firstCc().storage() = {metals, minerals, 0, 0};
			map.updatePlayerResources();
		}

		MaintenanceFacility& addMaintenance()
		{
			auto& facility = dynamic_cast<MaintenanceFacility&>(add(StructureID::MaintenanceFacility, 42, 40));
			facility.resources(map.mResourcesCount);
			return facility;
		}
	};


	TEST_F(Colony, UpkeepStopsWhenIdleAndResumesAfterShortage)
	{
		auto& facility = addMaintenance();
		stock(0, 1);
		facility.forceIdle(true);
		map.nextTurn();
		EXPECT_TRUE(facility.isIdle());
		EXPECT_EQ(map.mResourcesCount.resources[1], 1);
		EXPECT_EQ(buildings.totalEnergyUsed(), 0);
		EXPECT_TRUE(map.mResourceBreakdownPanel.mOperationalUpkeep.isEmpty());

		facility.forceIdle(false);
		map.nextTurn();
		EXPECT_TRUE(facility.operational());
		EXPECT_EQ(buildings.totalEnergyUsed(), 4);
		EXPECT_TRUE(map.mResourcesCount.isEmpty());
		map.nextTurn();
		EXPECT_EQ(facility.disabledReason(), DisabledReason::RefinedResources);
		EXPECT_EQ(buildings.totalEnergyUsed(), 0);

		stock(0, 1);
		map.nextTurn();
		EXPECT_TRUE(facility.operational());
		EXPECT_TRUE(map.mResourcesCount.isEmpty());
	}


	TEST_F(Colony, PowerLossAndRestorationAcrossSave)
	{
		auto& facility = addMaintenance();
		stock(0, 3);
		auto* generator = buildings.structureList(StructureID::SeedPower).at(0);
		generator->forceIdle(true);
		map.nextTurn();
		EXPECT_EQ(facility.disabledReason(), DisabledReason::Energy);
		EXPECT_EQ(map.mResourcesCount.resources[1], 3);
		generator->forceIdle(false);
		map.nextTurn();
		EXPECT_TRUE(facility.operational());
		ASSERT_EQ(buildings.totalEnergyAvailable(), 46);

		SavedGameFile save;
		map.save(save);
		map.nextTurn();
		const auto remaining = map.mResourcesCount;
		map.load(save);
		EXPECT_EQ(buildings.totalEnergyAvailable(), 46);
		EXPECT_EQ(map.mResourcesCount.resources[1], 2);
		EXPECT_EQ(map.mResourceBreakdownPanel.mOperationalUpkeep.resources[1], 1);
		map.nextTurn();
		EXPECT_EQ(map.mResourcesCount.resources, remaining.resources);
	}


	TEST_F(Colony, LifeSupportNeedsWorkersAndMetalsToKeepHousingOnline)
	{
		auto& chap = add(StructureID::Chap, 42, 40);
		auto& home = add(StructureID::Residence, 41, 39);
		stock(1, 0);
		map.nextTurn();
		EXPECT_EQ(chap.disabledReason(), DisabledReason::Population);
		EXPECT_EQ(home.disabledReason(), DisabledReason::Chap);
		EXPECT_EQ(map.mResourcesCount.resources[0], 1);
		map.mPopulationModel.addPopulation({.worker = 4});
		buildings.firstCc().foodLevel(20);
		map.nextTurn();
		EXPECT_TRUE(chap.operational());
		EXPECT_TRUE(home.operational());
		EXPECT_EQ(buildings.totalResidentialCapacity(), 25);
		map.nextTurn();
		EXPECT_EQ(chap.disabledReason(), DisabledReason::RefinedResources);
		EXPECT_EQ(home.disabledReason(), DisabledReason::Chap);
		EXPECT_EQ(buildings.totalResidentialCapacity(), 0);
	}


	TEST_F(Colony, UndergroundNetworkRequiresMatchingShafts)
	{
		add(StructureID::AirShaft, 42, 40);
		auto& shaft = add(StructureID::AirShaft, 42, 40, 1);
		auto& lab = add(StructureID::Laboratory, 43, 40, 1);
		stock(0, 3);
		map.nextTurn();
		EXPECT_TRUE(lab.operational());
		map.removeStructure(shaft.tile());
		auto& tube = add(StructureID::Tube, 42, 40, 1);
		map.nextTurn();
		EXPECT_EQ(lab.disabledReason(), DisabledReason::Disconnected);
		EXPECT_EQ(map.mResourcesCount.resources[1], 2);
		map.removeStructure(tube.tile());
		add(StructureID::AirShaft, 42, 40, 1);
		map.nextTurn();
		EXPECT_TRUE(lab.operational());
		EXPECT_EQ(map.mResourcesCount.resources[1], 1);
	}


	TEST_F(Colony, DiagonalReactsImmediatelyToBranchPlacementAndRemoval)
	{
		for (std::size_t i = 0; i < DirectionClockwise4.size(); ++i)
		{
			SCOPED_TRACE(i);
			const auto a = DirectionClockwise4[i];
			const auto b = DirectionClockwise4[(i + 1) % 4];
			const NAS2D::Point center{50 + static_cast<int>(i) * 6, 50};
			const auto place = [&](auto offset) -> Road& {
				const auto point = center + offset;
				return dynamic_cast<Road&>(add(StructureID::Road, point.x, point.y));
			};
			place(a);
			auto& bend = place(DirectionCenter);
			place(b);
			EXPECT_FALSE(bend.connectsDiagonally(a, b));
			place(b - a);
			EXPECT_TRUE(bend.connectsDiagonally(a, b));
			auto& branch = place(b * 2);
			EXPECT_FALSE(bend.connectsDiagonally(a, b));
			map.removeStructure(branch.tile());
			EXPECT_TRUE(bend.connectsDiagonally(b, a));
		}
	}


	TEST_F(Colony, MedicineLoopKeepsItsRecipeDuringShortageAndReload)
	{
		auto& factory = dynamic_cast<Factory&>(add(StructureID::UndergroundFactory, 42, 42, 1));
		factory.resourcePool(&map.mResourcesCount);
		factory.productType(ProductType::PRODUCT_MEDICINE);
		stock(0, 2);
		factory.updateProduction();
		EXPECT_TRUE(factory.isIdle());
		EXPECT_EQ(buildings.firstCc().storage().resources[1], 2);

		SavedGameFile save;
		map.save(save);
		map.load(save);
		auto& restored = *buildings.getStructures<Factory>().at(0);
		buildings.firstCc().storage() = {0, 2, 0, 1};
		map.updatePlayerResources();
		restored.enable();
		restored.updateProduction();
		EXPECT_TRUE(restored.isContinuousProduction());
		EXPECT_EQ(restored.productWaiting(), ProductType::PRODUCT_MEDICINE);
		EXPECT_TRUE(buildings.firstCc().storage().isEmpty());
	}


	TEST_F(Colony, HaulCapacityTracksTrucksAndRoadWear)
	{
		const auto point = map.mTileMap->oreDeposits().at(0)->location();
		const int dx = point.x < map.mTileMap->size().x / 2 ? 1 : -1;
		auto& mine = dynamic_cast<MineFacility&>(add(StructureID::MineFacility, point.x, point.y));
		auto& road = add(StructureID::Road, point.x + dx, point.y);
		add(StructureID::SeedSmelter, point.x + dx * 2, point.y);
		auto& routes = *map.mOreHaulRoutes;
		mine.assignedTrucks(1);
		routes.updateRoutes();
		ASSERT_TRUE(routes.hasRoute(mine));
		EXPECT_EQ(routes.getRouteCost(mine), 6);
		EXPECT_EQ(routes.getOreHaulCapacity(mine), 23);
		mine.assignedTrucks(2);
		EXPECT_EQ(routes.getOreHaulCapacity(mine), 47);
		road.integrity(70);
		routes.updateRoutes();
		EXPECT_EQ(routes.getRouteCost(mine), 7);
		EXPECT_EQ(routes.getOreHaulCapacity(mine), 46);
	}


	TEST_F(Colony, PriorityDeterminesWhoPaysTheLastMineral)
	{
		auto& ordinary = add(StructureID::Laboratory, 42, 40);
		auto& priority = add(StructureID::Laboratory, 41, 39);
		priority.highPriority(true);
		stock(0, 1);
		map.nextTurn();
		EXPECT_TRUE(priority.operational());
		EXPECT_EQ(ordinary.disabledReason(), DisabledReason::RefinedResources);
		EXPECT_TRUE(map.mResourcesCount.isEmpty());
		EXPECT_EQ(map.mResourceBreakdownPanel.mOperationalUpkeep.resources[1], 1);
	}


	TEST_F(Colony, RoadsAndTubesSelectTheCorrectJunctionAfterEachEdit)
	{
		const std::array<std::string, 16> expected = {
			"intersection", "left", "right", "bend-ne", "left", "left", "bend-es", "tee-nes",
			"right", "bend-wn", "right", "tee-wne", "bend-sw", "tee-swn", "tee-esw", "intersection",
		};
		for (auto [type, depth] : {std::pair{StructureID::Road, 0}, std::pair{StructureID::Tube, 0}, std::pair{StructureID::Tube, 1}})
		{
			const int x = type == StructureID::Road ? 50 : 60;
			auto& center = add(type, x, 50, depth);
			const auto& sprite = center.mSprite;
			for (std::size_t mask = 0; mask < expected.size(); ++mask)
			{
				SCOPED_TRACE(mask);
				for (std::size_t i = 0; i < DirectionClockwise4.size(); ++i)
				{
					const auto offset = DirectionClockwise4[i];
					auto& tile = map.mTileMap->getTile(center.xyz().translate(offset));
					const bool connected = (mask & (1u << i)) != 0;
					if (connected && !tile.hasStructure()) { add(type, x + offset.x, 50 + offset.y, depth); }
					if (!connected && tile.hasStructure()) { map.removeStructure(tile); }
				}
				EXPECT_EQ(&sprite.mAnimatedImage.frame(), &sprite.animationSet().frames(expected[mask]).frame(0));
			}
		}
	}


	TEST_F(Colony, ConstructionCompletesOnlyOnceAndDestructionIsPermanent)
	{
		auto& tile = map.mTileMap->getTile({{43, 40}, 0});
		tile.bulldoze();
		stock(5, 5);
		map.placeStructure(tile, StructureID::Road);
		ASSERT_TRUE(tile.hasStructure());
		auto& road = *tile.structure();
		EXPECT_TRUE(map.mResourcesCount.isEmpty());
		map.nextTurn();
		EXPECT_TRUE(road.underConstruction());
		map.nextTurn();
		EXPECT_TRUE(road.operational());
		EXPECT_TRUE(road.isNew());
		ASSERT_GT(road.maxAge(), 0);
		road.age(road.maxAge() - 1);
		map.nextTurn();
		EXPECT_TRUE(road.destroyed());
		EXPECT_FALSE(road.repairable());
		map.nextTurn();
		EXPECT_TRUE(road.destroyed());
	}


	TEST_F(Colony, MaintenanceChargesOnlyForCompleteRefills)
	{
		auto& facility = addMaintenance();
		stock(1, 3);
		map.nextTurn();
		EXPECT_EQ(facility.supplies(), 1);
		EXPECT_EQ(map.mResourcesCount.resources[0], 0);
		EXPECT_EQ(map.mResourcesCount.resources[1], 1);
		EXPECT_EQ(map.mResourceBreakdownPanel.mOperationalUpkeep.resources[1], 1);
	}


	TEST_F(Colony, MaintenanceKeepsSurplusMetalWhenMineralsRunOut)
	{
		auto& facility = addMaintenance();
		stock(2, 2);
		map.nextTurn();
		EXPECT_EQ(facility.supplies(), 1);
		EXPECT_EQ(map.mResourcesCount.resources[0], 1);
		EXPECT_EQ(map.mResourcesCount.resources[1], 0);
	}


	TEST_F(Colony, MaintenanceVisitsBothDamagedRoads)
	{
		auto& facility = addMaintenance();
		facility.personnel(2);
		auto& first = add(StructureID::Road, 44, 40);
		auto& second = add(StructureID::Road, 45, 40);
		first.integrity(65);
		second.integrity(70);
		stock(2, 3);
		map.nextTurn();
		EXPECT_EQ(first.integrity(), 100);
		EXPECT_EQ(second.integrity(), 100);
		EXPECT_EQ(facility.supplies(), 0);
		EXPECT_FALSE(first.isNew());
		EXPECT_FALSE(second.isNew());
	}


	TEST_F(Colony, MaintenanceFinishesQueuedRepairBeforeNewDamage)
	{
		auto& facility = addMaintenance();
		auto& queued = add(StructureID::Road, 44, 40);
		auto& other = add(StructureID::Road, 45, 40);
		queued.integrity(25);
		stock(2, 4);
		map.nextTurn();
		ASSERT_EQ(queued.integrity(), 50);
		other.integrity(40);
		map.nextTurn();
		EXPECT_EQ(queued.integrity(), 100);
		EXPECT_EQ(other.integrity(), 39);
		EXPECT_FALSE(facility.hasPriorityStructures());
	}


	TEST_F(Colony, ReloadPreservesRepairSuppliesAndPriority)
	{
		auto& facility = addMaintenance();
		auto& road = add(StructureID::Road, 44, 40);
		road.integrity(25);
		stock(2, 4);
		map.nextTurn();
		ASSERT_EQ(road.integrity(), 50);
		ASSERT_TRUE(facility.hasPriorityStructures());
		ASSERT_EQ(facility.supplies(), 1);

		SavedGameFile save;
		map.save(save);
		map.load(save);
		auto& restored = *buildings.getStructures<MaintenanceFacility>().at(0);
		EXPECT_EQ(restored.supplies(), 1);
		EXPECT_TRUE(restored.hasPriorityStructures());
		map.nextTurn();
		EXPECT_EQ(buildings.structureList(StructureID::Road).at(0)->integrity(), 100);
	}


	TEST_F(Colony, ReloadKeepsRepairOrderAcrossDepthsUntilBulldozed)
	{
		auto& facility = addMaintenance();
		facility.personnel(2);
		add(StructureID::AirShaft, 43, 40);
		add(StructureID::AirShaft, 43, 40, 1);
		auto& road = add(StructureID::Road, 44, 40);
		auto& lab = add(StructureID::Laboratory, 44, 40, 1);
		road.integrity(25);
		lab.integrity(15);
		stock(2, 6);
		map.nextTurn();
		ASSERT_EQ(facility.priorityStructures().size(), 2u);

		SavedGameFile save;
		map.save(save);
		map.load(save);
		const auto& queue = buildings.getStructures<MaintenanceFacility>().at(0)->priorityStructures();
		auto* restoredLab = buildings.structureList(StructureID::Laboratory).at(0);
		auto* restoredRoad = buildings.structureList(StructureID::Road).at(0);
		ASSERT_EQ(queue.size(), 2u);
		EXPECT_EQ(queue.front(), restoredLab);
		EXPECT_EQ(queue.back(), restoredRoad);
		map.removeStructure(restoredLab->tile());
		ASSERT_EQ(queue.size(), 1u);
		EXPECT_EQ(queue.front(), restoredRoad);
	}
}
