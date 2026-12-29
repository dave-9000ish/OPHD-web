// ==================================================================================
// = This file implements the non-UI event handlers like factory production, robot
// = task completion, etc.
// ==================================================================================
#include "MapViewState.h"

#include "MapViewStateHelper.h"

#include "../CacheSound.h"
#include "../StructureManager.h"
#include "../Map/TileMap.h"
#include "../MapObjects/Robots.h"
#include "../MapObjects/Structures/CommandCenter.h"
#include "../MapObjects/Structures/Factory.h"
#include "../MapObjects/Structures/MineFacility.h"
#include "../MapObjects/Structures/SeedFactory.h"
#include "../MapObjects/Structures/Tube.h"
#include "../MapObjects/Structures/Warehouse.h"

#include <libOPHD/DirectionOffset.h>
#include <libOPHD/EnumIdleReason.h>
#include <libOPHD/EnumStructureID.h>
#include <libOPHD/MapObjects/OreDeposit.h>
#include <libOPHD/ProductCatalog.h>

#include <stdexcept>
#include <array>


void MapViewState::pullRobotFromFactory(ProductType productType, Factory& factory)
{
	const std::map<ProductType, RobotTypeIndex> ProductTypeToRobotTypeIndex
	{
		{ProductType::PRODUCT_DIGGER, RobotTypeIndex::Digger},
		{ProductType::PRODUCT_DOZER, RobotTypeIndex::Dozer},
		{ProductType::PRODUCT_MINER, RobotTypeIndex::Miner},
	};

	if (ProductTypeToRobotTypeIndex.find(productType) == ProductTypeToRobotTypeIndex.end())
	{
		throw std::runtime_error("pullRobotFromFactory():: unsuitable ProductType: " + std::to_string(static_cast<int>(productType)));
	}

	if (mRobotPool.commandCapacityAvailable())
	{
		addRobot(ProductTypeToRobotTypeIndex.at(productType));
		factory.pullProduct();

		populateRobotMenu();
	}
	else if (Warehouse* warehouse = getAvailableWarehouse(productType, 1))
	{
		warehouse->products().store(productType, 1);
		factory.pullProduct();

		mNotificationArea.push({
			"Robot Stored in Warehouse",
			"Robot command capacity is full. Completed robot was moved to a Warehouse until command capacity becomes available.",
			factory.xyz(),
			NotificationArea::NotificationType::Information
		});
	}
	else
	{
		factory.idle(IdleReason::FactoryInsufficientRobotCommandCapacity);
		mNotificationArea.push({
			"Robot Command Capacity Full",
			"A factory has shut down because robot command capacity is full and no warehouse space is available.",
			factory.xyz(),
			NotificationArea::NotificationType::Warning
		});
	}
}


void MapViewState::onFactoryProductionComplete(Factory& factory)
{
	const auto productType = factory.productWaiting();
	switch (productType)
	{
	case ProductType::PRODUCT_DIGGER:
	case ProductType::PRODUCT_DOZER:
	case ProductType::PRODUCT_MINER:
		pullRobotFromFactory(productType, factory);
		break;

	case ProductType::PRODUCT_TRUCK:
	case ProductType::PRODUCT_MAINTENANCE_PARTS:
	case ProductType::PRODUCT_CLOTHING:
	case ProductType::PRODUCT_MEDICINE:
	case ProductType::PRODUCT_TOYS:
	case ProductType::PRODUCT_ELECTRONICS:
	case ProductType::PRODUCT_SPORTING_GOODS:
		{
			Warehouse* warehouse = getAvailableWarehouse(productType, 1);
			if (warehouse) { warehouse->products().store(productType, 1); factory.pullProduct(); }
			else
			{
				factory.idle(IdleReason::FactoryInsufficientWarehouseSpace);
				mNotificationArea.push({
					"Warehouses full",
					"A factory has shut down due to lack of available warehouse space.",
					factory.xyz(),
					NotificationArea::NotificationType::Warning
				});
			}
			break;
		}

	default:
		throw std::runtime_error("Unknown product completed");
	}

	if (factory.productType() == ProductType::PRODUCT_NONE && factory.productWaiting() == ProductType::PRODUCT_NONE)
	{
		mNotificationArea.push({
			"Factory Order Complete",
			factory.name() + " finished its queued order of " + ProductCatalog::get(productType).name + ".",
			factory.xyz(),
			NotificationArea::NotificationType::Information
		});
	}
}


void MapViewState::onDeployColonistLander()
{
	playSoundEffect(SoundEffect::LanderDeploy);
	if (mTurnNumberOfLanding > mTurnCount) {
		mTurnNumberOfLanding = mTurnCount;
		mColonyEvents.addModifier({"Survived the Voyage", 4, 0.15f, 15});
	}
	mPopulationModel.addPopulation({0, 10, 20, 20, 0});
}


void MapViewState::onDeployCargoLander()
{
	playSoundEffect(SoundEffect::LanderDeploy);
	auto& cc = mStructureManager.firstCc();
	cc.foodLevel(cc.foodLevel() + 125);
	cc.storage() += StorableResources{25, 25, 15, 15};

	updateStructuresAvailability();
}


/**
 * Sets up the initial colony deployment.
 *
 * \note	The deploy callback only gets called once so there is really no
 *			need to disconnect the callback since it will automatically be
 *			released when the seed lander is destroyed.
 */
void MapViewState::onDeploySeedLander(NAS2D::Point<int> point)
{
	playSoundEffect(SoundEffect::LanderDeploy);
	// Bulldoze lander region
	for (const auto& direction : DirectionScan3x3)
	{
		mTileMap->getTile({point + direction, 0}).bulldoze();
	}

	constexpr std::array initialStructures{
		std::tuple{DirectionNorth, StructureID::Tube},
		std::tuple{DirectionSouth, StructureID::Tube},
		std::tuple{DirectionWest, StructureID::Tube},
		std::tuple{DirectionEast, StructureID::Tube},
		std::tuple{DirectionNorthWest, StructureID::SeedPower},
		std::tuple{DirectionNorthEast, StructureID::CommandCenter},
		std::tuple{DirectionSouthWest, StructureID::SeedFactory},
		std::tuple{DirectionSouthEast, StructureID::SeedSmelter},
	};

	for (const auto& [direction, structureId] : initialStructures)
	{
		auto& tile = mTileMap->getTile({point + direction, 0});
		auto& structure = mStructureManager.create(structureId, tile);

		if (auto* seedFactory = dynamic_cast<SeedFactory*>(&structure))
		{
			seedFactory->resourcePool(&mResourcesCount);
			seedFactory->productionCompleteHandler({this, &MapViewState::onFactoryProductionComplete});
		}
	}

	mRobotPool.addRobot(RobotTypeIndex::Dozer).taskCompleteHandler({this, &MapViewState::onDozerTaskComplete});
	mRobotPool.addRobot(RobotTypeIndex::Digger).taskCompleteHandler({this, &MapViewState::onDiggerTaskComplete});
	mRobotPool.addRobot(RobotTypeIndex::Miner).taskCompleteHandler({this, &MapViewState::onMinerTaskComplete});

	populateRobotMenu();
}


void MapViewState::onDozerTaskComplete(Robot& /*robot*/)
{
	populateRobotMenu();
}


void MapViewState::onDiggerTaskComplete(Robot& robot)
{
	auto& roboDigger = dynamic_cast<Robodigger&>(robot);
	auto& tileMap = *mTileMap;
	auto& tile = roboDigger.tile();
	const auto& position = tile.xyz();
	const auto direction = roboDigger.direction();
	const auto newPosition = position.translate(direction);

	if (direction == Direction::Down)
	{
		auto& bottomTile = tileMap.getTile(newPosition);
		tile.bulldoze();
		bottomTile.bulldoze();

		mStructureManager.create(StructureID::AirShaft, tile);
		mStructureManager.create(StructureID::AirShaft, bottomTile);
	}

	for (const auto& offset : DirectionScan3x3)
	{
		const MapCoordinate checkPos{newPosition.xy + offset, newPosition.z};
		if (mTileMap->isValidPosition(checkPos))
		{
			mTileMap->getTile(checkPos).excavate();
		}
	}

	if (direction == Direction::Down)
	{
		/// \fixme Naive approach; will be slow with large colonies.
		updateConnectedness();
	}

	populateRobotMenu();
}


void MapViewState::onMinerTaskComplete(Robot& robot)
{
	auto& robotTile = robot.tile();
	auto& miner = dynamic_cast<Robominer&>(robot);

	auto& mineFacility = miner.buildMine(*mTileMap, robotTile.xyz());
	mineFacility.deepCoreUnlocked(mResearchEffects.deepCoreMiningUnlocked);
	mineFacility.extensionCompleteHandler({this, &MapViewState::onMineFacilityExtend});
}


void MapViewState::onRobotSelfDestruct(const Robot& robot)
{
	const auto& position = robot.mapCoordinate();
	mNotificationArea.push({
		"Robot Self-Destructed",
		robot.name() + " self destructed.",
		position,
		NotificationArea::NotificationType::Critical
	});
}


void MapViewState::onRobotBreakDown(const Robot& robot)
{
	const auto& position = robot.mapCoordinate();
	mNotificationArea.push({
		"Robot Broke Down",
		robot.name() + " has broken down. It will not be able to complete its task and will be removed from your inventory.",
		position,
		NotificationArea::NotificationType::Critical
	});
}


void MapViewState::onRobotTaskComplete(const Robot& robot)
{
	const auto& position = robot.mapCoordinate();
	mNotificationArea.push({
		"Robot Task Completed",
		robot.name() + " completed its task.",
		position,
		NotificationArea::NotificationType::Success
	});
}


void MapViewState::onRobotTaskCancel(const Robot& robot)
{
	const auto& position = robot.mapCoordinate();
	mNotificationArea.push({
		"Robot Task Canceled",
		robot.name() + " canceled its task.",
		position,
		NotificationArea::NotificationType::Information
	});
}




void MapViewState::onMineFacilityExtend(MineFacility* mineFacility)
{
	if (mMineOperationsWindow.mineFacility() == mineFacility) { mMineOperationsWindow.mineFacility(mineFacility); }

	const int newDepth = mineFacility->oreDeposit().digDepth();
	if (newDepth <= mTileMap->maxDepth())
	{
		auto& mineDepthTile = mTileMap->getTile({mineFacility->xyz().xy, newDepth});
		mineDepthTile.bulldoze();
		mineDepthTile.excavate();
		mStructureManager.create(StructureID::MineShaft, mineDepthTile);
	}
	else
	{
		mNotificationArea.push({
			"Deep Core Seam Tapped",
			"Mine Facility breached the planetary Deep Core and now extracts an inexhaustible ore seam.",
			mineFacility->xyz(),
			NotificationArea::NotificationType::Success
		});
	}
}


void MapViewState::onCrimeEvent(std::string title, std::string text, const Structure& structure)
{
	mNotificationArea.push({
		std::move(title),
		std::move(text),
		structure.xyz(),
		NotificationArea::NotificationType::Warning
	});
}
