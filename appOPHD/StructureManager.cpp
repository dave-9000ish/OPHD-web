#include "StructureManager.h"

#include "GraphWalker.h"
#include "IOHelper.h"
#include "StructureCatalog.h"
#include "Map/Tile.h"
#include "MapObjects/Structure.h"
#include "MapObjects/StructureState.h"
#include "MapObjects/Structures/CommandCenter.h"
#include "MapObjects/Structures/FoodProduction.h"
#include "MapObjects/Structures/MaintenanceFacility.h"
#include "MapObjects/Structures/MineFacility.h"
#include "MapObjects/Structures/OreRefining.h"
#include "MapObjects/Structures/ResearchFacility.h"
#include "MapObjects/Structures/Residence.h"
#include "MapObjects/Structures/Warehouse.h"

#include "States/MapViewStateHelper.h"

#include <libOPHD/EnumDisabledReason.h>
#include <libOPHD/EnumStructureID.h>
#include <libOPHD/MapObjects/StructureType.h>
#include <libOPHD/Population/PopulationPool.h>

#include <NAS2D/ParserHelper.h>
#include <NAS2D/Xml/XmlElement.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>


namespace
{
	PopulationRequirements fillPopulationRequirements(PopulationPool& populationPool, const PopulationRequirements& required)
	{
		return {
			std::min(required.workers, populationPool.availableWorkers()),
			std::min(required.scientists, populationPool.availableScientists())
		};
	}


	StorableResources computeRefinedResources(const StructureList& structures)
	{
		StorableResources resources;
		for (const auto* structure : structures)
		{
			if (structure->isOreStore())
			{
				resources += structure->storage();
			}
		}
		return resources;
	}


	NAS2D::Xml::XmlElement* serializeStructure(const Structure& structure)
	{
		const auto& position = structure.xyz();
		NAS2D::Dictionary dictionary{{
			{"x", position.xy.x},
			{"y", position.xy.y},
			{"depth", position.z},
		}};
		dictionary += structure.getDataDict();

		auto* structureElement = dictionaryToAttributes("structure", dictionary);

		const auto& production = structure.production();
		if (!production.isEmpty())
		{
			structureElement->linkEndChild(writeResources(production, "production"));
		}

		const auto& stored = structure.storage();
		if (!stored.isEmpty())
		{
			structureElement->linkEndChild(writeResources(stored, "storage"));
		}

		if (structure.isWarehouse())
		{
			structureElement->linkEndChild(NAS2D::dictionaryToAttributes(
				"warehouse_products",
				dynamic_cast<const Warehouse&>(structure).products().serialize()
			));
		}

		if (structure.isFoodStore())
		{
			structureElement->linkEndChild(
				NAS2D::dictionaryToAttributes(
					"food",
					NAS2D::Dictionary{{{"level", dynamic_cast<const FoodProduction&>(structure).foodLevel()}}}
				)
			);
		}

		if (const auto* residence = dynamic_cast<const Residence*>(&structure))
		{
			structureElement->linkEndChild(
				NAS2D::dictionaryToAttributes(
					"waste",
					NAS2D::Dictionary{{
						{"accumulated", residence->wasteAccumulated()},
						{"overflow", residence->wasteOverflow()},
					}}
				)
			);
		}

		if (structure.isMineFacility())
		{
			const auto& facility = dynamic_cast<const MineFacility&>(structure);

			structureElement->linkEndChild(
				NAS2D::dictionaryToAttributes(
					"trucks",
					NAS2D::Dictionary{{{"assigned", facility.assignedTrucks()}}}
				)
			);
			structureElement->linkEndChild(
				NAS2D::dictionaryToAttributes(
					"extension",
					NAS2D::Dictionary{{{"turns_remaining", facility.digTimeRemaining()}}}
				)
			);
		}

		if (structure.isMaintenance())
		{
			const auto& maintenance = dynamic_cast<const MaintenanceFacility&>(structure);
			structureElement->attribute("maintenance_supplies", maintenance.supplies());
			structureElement->linkEndChild(
				NAS2D::dictionaryToAttributes(
					"personnel",
					NAS2D::Dictionary{{{"assigned", maintenance.personnel()}}}
				)
			);
			for (const auto* target : maintenance.priorityStructures())
			{
				const auto& location = target->xyz();
				structureElement->linkEndChild(NAS2D::dictionaryToAttributes(
					"repair_priority",
					NAS2D::Dictionary{{{"x", location.xy.x}, {"y", location.xy.y}, {"depth", location.z}}}
				));
			}
		}

		return structureElement;
	}
}


StructureManager::StructureManager()
{
}


Structure& StructureManager::create(StructureID structureId, Tile& tile)
{
	auto& structure = *StructureCatalog::create(structureId, tile);
	addStructure(structure, tile);
	return structure;
}


void StructureManager::addStructure(Structure& structure, Tile& tile)
{
	if (tile.hasMapObject())
	{
		tile.removeMapObject();
	}

	mDeployedStructures.push_back(&structure);
	tile.mapObject(&structure);
}


void StructureManager::removeStructure(Structure& structure)
{
	const auto tileTableIt = std::find(mDeployedStructures.begin(), mDeployedStructures.end(), &structure);
	if (tileTableIt == mDeployedStructures.end())
	{
		throw std::runtime_error("StructureManager::removeStructure(): Attempting to remove a Structure that is not managed by the StructureManager.");
	}

	structure.tile().removeMapObject();
	mDeployedStructures.erase(tileTableIt);
	for (auto* deployed : mDeployedStructures)
	{
		if (auto* maint = dynamic_cast<MaintenanceFacility*>(deployed))
		{
			maint->removePriorityStructure(&structure);
		}
	}
	delete &structure;
}


void StructureManager::removeAllStructures()
{
	for (const auto* structure : mDeployedStructures)
	{
		structure->tile().removeMapObject();
		delete structure;
	}

	mDeployedStructures.clear();
	mTotalEnergyOutput = 0;
	mTotalEnergyUsed = 0;
	mSpaceProgram = {};
	mResearchEffects = {};
}


StructureList StructureManager::structureList(StructureClass structureClass) const
{
	StructureList structuresOut;

	for (auto* structure : mDeployedStructures)
	{
		if (structure->structureClass() == structureClass)
		{
			structuresOut.push_back(structure);
		}
	}

	return structuresOut;
}


StructureList StructureManager::structureList(StructureID structureId) const
{
	StructureList structuresOut;

	for (auto* structure : mDeployedStructures)
	{
		if (structure->structureId() == structureId)
		{
			structuresOut.push_back(structure);
		}
	}

	return structuresOut;
}


const StructureList& StructureManager::allStructures() const
{
	return mDeployedStructures;
}


StructureList StructureManager::agingStructures() const
{
	StructureList agingStructures{};

	for (auto* structure : mDeployedStructures)
	{
		if (structure->ages() && (structure->age() >= structure->maxAge() - 10))
		{
			agingStructures.push_back(structure);
		}
	}

	return agingStructures;
}


StructureList StructureManager::newlyBuiltStructures() const
{
	StructureList newlyBuiltStructures{};

	for (auto* structure : mDeployedStructures)
	{
		if (structure->ages() && structure->isNew())
		{
			newlyBuiltStructures.push_back(structure);
		}
	}

	return newlyBuiltStructures;
}


StructureList StructureManager::structuresWithCrime() const
{
	StructureList structuresWithCrime{};

	for (auto* structure : mDeployedStructures)
	{
		if (structure->hasCrime() && !structure->underConstruction())
		{
			structuresWithCrime.push_back(structure);
		}
	}

	return structuresWithCrime;
}


StructureList StructureManager::commandCenters() const
{
	StructureList structures;
	for (auto* structure : mDeployedStructures)
	{
		if (structure->isCommand())
		{
			structures.push_back(structure);
		}
	}
	return structures;
}


StructureList StructureManager::activeCommandCenters() const
{
	StructureList structures;
	for (auto* structure : mDeployedStructures)
	{
		if (structure->isCommand() && structure->operational())
		{
			structures.push_back(structure);
		}
	}
	return structures;
}


StructureList StructureManager::activePoliceStations() const
{
	StructureList structures;
	for (auto* structure : mDeployedStructures)
	{
		if (structure->isPolice() && structure->operational())
		{
			structures.push_back(structure);
		}
	}
	return structures;
}


bool StructureManager::hasCommandCenter() const
{
	for (auto* structure : mDeployedStructures)
	{
		if (structure->isCommand())
		{
			return true;
		}
	}
	return false;
}


CommandCenter& StructureManager::firstCc() const
{
	for (auto* structure : mDeployedStructures)
	{
		auto* commandCenter = dynamic_cast<CommandCenter*>(structure);
		if (commandCenter)
		{
			return *commandCenter;
		}
	}
	throw std::runtime_error("firstCc() called with no active CommandCenter");
}


std::vector<MapCoordinate> StructureManager::operationalCommandCenterPositions() const
{
	std::vector<MapCoordinate> positions;
	for (const auto* commandCenter : activeCommandCenters())
	{
		positions.push_back(commandCenter->xyz());
	}
	return positions;
}


bool StructureManager::isInCcRange(NAS2D::Point<int> position) const
{
	for (const auto* commandCenter : commandCenters())
	{
		const auto location = commandCenter->xyz().xy;
		if (isPointInRange(position, location, commandCenter->commRange()))
		{
			return true;
		}
	}
	return false;
}


int StructureManager::effectiveCommRange(const Structure& structure) const
{
	const auto baseRange = structure.commRange();
	if (baseRange > 0 && structure.structureId() == StructureID::CommTower && structure.operational())
	{
		return baseRange + mResearchEffects.commRangeBonus;
	}
	return baseRange;
}


int StructureManager::effectiveEnergyProduced(const Structure& structure) const
{
	const auto baseEnergy = structure.energyProduced();
	if (baseEnergy > 0 && structure.structureId() == StructureID::SolarPanel1 && mResearchEffects.solarOutputBonus > 0.0f)
	{
		return baseEnergy + static_cast<int>(std::lround(static_cast<float>(baseEnergy) * mResearchEffects.solarOutputBonus));
	}
	return baseEnergy;
}


bool StructureManager::isInCommRange(NAS2D::Point<int> position) const
{
	if (mSpaceProgram.hasGlobalComms())
	{
		return true;
	}

	for (const auto* structure : mDeployedStructures)
	{
		const auto commRange = effectiveCommRange(*structure);
		if (commRange > 0 && isPointInRange(position, structure->xyz().xy, commRange))
		{
			return true;
		}
	}

	return false;
}


void StructureManager::updateConnectedness(TileMap& tileMap)
{
	disconnectAll();
	walkGraph(operationalCommandCenterPositions(), tileMap);
}


std::vector<Tile*> StructureManager::getConnectednessOverlay() const
{
	std::vector<Tile*> result;
	result.reserve(mDeployedStructures.size());
	for (const auto* structure : mDeployedStructures)
	{
		if (structure->connected())
		{
			result.push_back(&structure->tile());
		}
	}
	return result;
}


void StructureManager::disconnectAll()
{
	for (auto* structure : mDeployedStructures)
	{
		structure->connected(false);
	}
}


int StructureManager::count() const
{
	return static_cast<int>(mDeployedStructures.size());
}


int StructureManager::operationalCount(StructureClass structureClass) const
{
	int count = 0;
	for (const auto* structure : mDeployedStructures)
	{
		if ((structure->structureClass() == structureClass) && structure->operational())
		{
			++count;
		}
	}
	return count;
}


int StructureManager::operationalCount(StructureID structureId) const
{
	int count = 0;
	for (const auto* structure : mDeployedStructures)
	{
		if ((structure->structureId() == structureId) && structure->operational())
		{
			++count;
		}
	}
	return count;
}


int StructureManager::disabledCount() const
{
	int count = 0;
	for (const auto* structure : mDeployedStructures)
	{
		if (structure->state() == StructureState::Disabled)
		{
			++count;
		}
	}
	return count;
}


int StructureManager::destroyedCount() const
{
	int count = 0;
	for (const auto* structure : mDeployedStructures)
	{
		if (structure->state() == StructureState::Destroyed)
		{
			++count;
		}
	}
	return count;
}


bool StructureManager::CHAPAvailable() const
{
	for (const auto* structure : mDeployedStructures)
	{
		if (structure->isChap() && structure->operational()) { return true; }
	}
	return false;
}


int StructureManager::totalChapCapacity() const
{
	return operationalCount(StructureID::Chap) * ChapColonistCapacity;
}


void StructureManager::updateEnergy()
{
	updateEnergyProduction();
	updateEnergyConsumed();
}


void StructureManager::updateEnergyProduction()
{
	mTotalEnergyOutput = 0;

	for (auto* structure : mDeployedStructures)
	{
		mTotalEnergyOutput += effectiveEnergyProduced(*structure);
	}

	mTotalEnergyOutput += mSpaceProgram.orbitalEnergyBonus(operationalCount(StructureID::SolarPlant));
}


void StructureManager::updateEnergyConsumed()
{
	mTotalEnergyUsed = 0;

	for (const auto* structure : mDeployedStructures)
	{
		if (structure->operational())
		{
			mTotalEnergyUsed += structure->energyRequirement();
		}
	}
}


int StructureManager::totalRefinedOreStorageCapacity() const
{
	int storageCapacity = 0;

	for (const auto* structure : mDeployedStructures)
	{
		if (structure->isOperable())
		{
			storageCapacity += structure->refinedOreStorageCapacity();
		}
	}

	return storageCapacity;
}


int StructureManager::totalFoodStorageCapacity() const
{
	int storageCapacity = 0;

	for (const auto* structure : mDeployedStructures)
	{
		if (structure->isOperable())
		{
			storageCapacity += structure->foodStorageCapacity();
		}
	}

	return storageCapacity;
}


int StructureManager::totalResidentialCapacity() const
{
	int residentialCapacity = 0;

	for (const auto* structure : mDeployedStructures)
	{
		if (structure->operational()) { residentialCapacity += structure->residentialCapacity(); }
	}

	return residentialCapacity;
}


int StructureManager::totalBioWasteStorageCapacity() const
{
	int bioWasteStorageCapacity = 0;

	for (const auto* structure : mDeployedStructures)
	{
		if (structure->operational()) { bioWasteStorageCapacity += structure->bioWasteStorageCapacity(); }
	}

	return bioWasteStorageCapacity;
}


int StructureManager::totalBioWasteProcessingCapacity() const
{
	int bioWasteProcessingCapacity = 0;

	for (const auto* structure : mDeployedStructures)
	{
		if (structure->operational()) { bioWasteProcessingCapacity += structure->bioWasteProcessingCapacity(); }
	}

	return bioWasteProcessingCapacity;
}


int StructureManager::totalRobotCommandCapacity() const
{
	int totalRobotCommandCapacity = 0;

	for (const auto* structure : mDeployedStructures)
	{
		if (structure->operational())
		{
			totalRobotCommandCapacity += structure->type().robotCommandCapacity;
			if (structure->structureId() == StructureID::RobotCommand)
			{
				totalRobotCommandCapacity += mResearchEffects.robotCommandBonusPerCenter;
			}
		}
	}

	return totalRobotCommandCapacity;
}


void StructureManager::assignColonistsToResidences(PopulationPool& population)
{
	int populationCount = population.size();
	for (auto* structure : mDeployedStructures)
	{
		Residence* residence = dynamic_cast<Residence*>(structure);
		if (residence && residence->operational())
		{
			residence->assignColonists(populationCount);
			populationCount -= residence->assignedColonists();
		}
	}
}


void StructureManager::assignScientistsToResearchFacilities(PopulationPool& population)
{
	int availableScientists = population.availableScientists();
	for (auto* laboratory : mDeployedStructures)
	{
		auto* lab = dynamic_cast<ResearchFacility*>(laboratory);
		if (lab)
		{
			lab->assignScientists(0);
			if (lab->operational())
			{
				lab->assignScientists(availableScientists);
				availableScientists -= lab->assignedScientists();
				population.usePopulation({0, lab->assignedScientists()});
			}
		}
	}
}


void StructureManager::update(StorableResources& resources, PopulationPool& population)
{
	updateStructures(resources, population, mDeployedStructures);

	assignColonistsToResidences(population);

	/**
	 * Scientists are assigned to labs after other facilities like medical, university, etc
	 * as those are much higher priority than labs. If the player wants to free up scientists,
	 * they can either manually set a structure to idle or bulldoze it.
	 */
	assignScientistsToResearchFacilities(population);
}


NAS2D::Xml::XmlElement* StructureManager::serialize() const
{
	auto* structures = new NAS2D::Xml::XmlElement("structures");

	for (const auto* structure : mDeployedStructures)
	{
		structures->linkEndChild(serializeStructure(*structure));
	}

	return structures;
}


void StructureManager::updateStructures(StorableResources& resources, PopulationPool& population, StructureList& structures)
{
	mTotalEnergyOutput = mSpaceProgram.orbitalEnergyBonus(0);
	mTotalEnergyUsed = 0;

	std::ranges::stable_sort(
		mDeployedStructures,
		std::ranges::greater(),
		[](const Structure* structure)
		{
			const int tier = structure->energyProducedMax() > 0 ? 3
				: (structure->isSmelter() ? 2
				: (structure->highPriority() ? 1 : 0));
			return std::pair<int, int>{tier, structure->type().priority};
		}
	);

	const auto structuresSnapshot = structures;
	for (auto* structure : structuresSnapshot)
	{
		updateStructure(resources, population, *structure);
	}
}


void StructureManager::updateStructure(StorableResources& resources, PopulationPool& population, Structure& structure)
{
	structure.processTurn(mResearchEffects.structureDecayReduction, mResearchEffects.breakdownReduction);

	// State Check
	// ASSUMPTION:	Construction sites are considered self sufficient until they are
	//				completed and connected to the rest of the colony.
	if (structure.underConstruction() || structure.destroyed())
	{
		return;
	}

	if (structure.disabled() && structure.disabledReason() == DisabledReason::StructuralIntegrity)
	{
		return;
	}

	// Connection Check
	if (!structure.connected() && !structure.selfSustained())
	{
		structure.disable(DisabledReason::Disconnected);
		return;
	}

	// CHAP Check
	if (structure.requiresCHAP() && !CHAPAvailable())
	{
		structure.disable(DisabledReason::Chap);
		return;
	}

	// Population Check
	const auto& populationRequired = structure.populationRequirements();
	auto& populationAvailable = structure.populationAvailable();

	populationAvailable = fillPopulationRequirements(population, populationRequired);

	if ((populationAvailable.workers < populationRequired.workers) ||
		(populationAvailable.scientists < populationRequired.scientists))
	{
		structure.disable(DisabledReason::Population);
		return;
	}

	if (structure.energyRequirement() > totalEnergyAvailable())
	{
		structure.disable(DisabledReason::Energy);
		return;
	}

	// Check that enough resources are available for input.
	if (!structure.isIdle() && !(resources >= structure.resourcesIn()))
	{
		structure.disable(DisabledReason::RefinedResources);
		return;
	}

	structure.enable();

	if (structure.operational())
	{
		population.usePopulation(populationRequired);

		auto consumed = structure.resourcesIn();
		if (!consumed.isEmpty())
		{
			removeRefinedResources(consumed);
			resources = computeRefinedResources(mDeployedStructures);
		}

		if (auto* oreRefining = dynamic_cast<OreRefining*>(&structure))
		{
			oreRefining->outputBonus(mResearchEffects.totalSmelterBonus());
		}
		if (auto* maintenance = dynamic_cast<MaintenanceFacility*>(&structure))
		{
			maintenance->maintenanceCostReduction(mResearchEffects.maintenanceCostReduction);
		}

		mTotalEnergyOutput += effectiveEnergyProduced(structure);
		if (structure.structureId() == StructureID::SolarPlant && mSpaceProgram.solarPowerSats > 0)
		{
			mTotalEnergyOutput += std::min(mSpaceProgram.solarPowerSats, 4) * 500;
		}
		mTotalEnergyUsed += structure.energyRequirement();

		structure.think();
		resources = computeRefinedResources(mDeployedStructures);
	}
}
