// ==================================================================================
// = This file implements the functions that handle processing a turn.
// ==================================================================================

#include "MapViewState.h"
#include "../UI/DetailMap.h"
#include "MapViewStateHelper.h"
#include "ColonyShip.h"


#include "../Map/OreHaulRoutes.h"
#include "../Map/Route.h"
#include "../Map/RouteFinder.h"
#include "../Map/TileMap.h"

#include "../MapObjects/RobotTypeIndex.h"
#include "../MapObjects/StructureState.h"
#include "../MapObjects/Structures/CommandCenter.h"
#include "../MapObjects/Structures/Factory.h"
#include "../MapObjects/Structures/MineFacility.h"
#include "../MapObjects/Structures/MaintenanceFacility.h"
#include "../MapObjects/Structures/Recycling.h"
#include "../MapObjects/Structures/ResearchFacility.h"
#include "../MapObjects/Structures/Residence.h"
#include "../MapObjects/Structures/Road.h"
#include "../MapObjects/Structures/Warehouse.h"

#include "../CacheImage.h"
#include "../CacheSound.h"
#include "../WebSync.h"
#include "../MoraleString.h"
#include "../SavedGameFile.h"
#include "../StructureCatalog.h"
#include "../StructureManager.h"
#include "../Constants/Strings.h"

#include <libOPHD/DirectionOffset.h>
#include <libOPHD/EnumDifficulty.h>
#include <libOPHD/EnumMoraleIndex.h>
#include <libOPHD/EnumIdleReason.h>
#include <libOPHD/StorableResources.h>
#include <libOPHD/MapObjects/StructureType.h>
#include <libOPHD/Population/MoraleChangeEntry.h>

#include <NAS2D/Configuration.h>
#include <NAS2D/Filesystem.h>
#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Xml/XmlMemoryBuffer.h>

#include <vector>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <iostream>


namespace
{
	const std::map<std::string, StructureID> SurfaceStructureIdFromString =
	{
		{"HotLaboratory", StructureID::HotLaboratory},
		{"Recycling", StructureID::Recycling},
		{"FusionReactor", StructureID::FusionReactor},
		{"SolarPlant", StructureID::SolarPlant},
		{"MassDriver", StructureID::MassDriver},
		{"AtmosphereProcessor", StructureID::AtmosphereProcessor}
	};

	const std::map<std::string, StructureID> UndergroundStructureIdFromString =
	{
		{"MedicalCenter", StructureID::MedicalCenter},
		{"RecreationCenter", StructureID::RecreationCenter},
		{"Nursery", StructureID::Nursery},
		{"University", StructureID::University},
		{"Commercial", StructureID::Commercial}
	};

	// Length of "honeymoon period" of no crime/morale updates after landing, in turns
	const std::map<Difficulty, int> GracePeriod
	{
		{Difficulty::Beginner, 30},
		{Difficulty::Easy, 25},
		{Difficulty::Medium, 20},
		{Difficulty::Hard, 15}
	};

	// Morale loss multiplier on colonist death due to colony ship de-orbit
	const std::map<Difficulty, int> ColonyShipDeorbitMoraleLossMultiplier
	{
		{Difficulty::Beginner, 1},
		{Difficulty::Easy, 3},
		{Difficulty::Medium, 6},
		{Difficulty::Hard, 10}
	};


	constexpr inline int ColonistsPerLander = 50;
	constexpr inline int CargoMoraleLossPerLander = 25;

	std::vector<std::string> LoggedUnknownUnlocks;


	void logUnknownStructureUnlock(const Technology& technology, const std::string& value)
	{
		const auto found = std::ranges::find(LoggedUnknownUnlocks, value);
		if (found == LoggedUnknownUnlocks.end())
		{
			std::cout << "Research topic '" << technology.name << "' id [" << technology.id << "] unlocks unknown structure '" << value << "'" << std::endl;
			LoggedUnknownUnlocks.push_back(value);
		}
	}


	int consumeFood(FoodProduction& producer, int amountToConsume)
	{
		const auto foodLevel = producer.foodLevel();
		const auto toTransfer = std::min(foodLevel, amountToConsume);

		producer.foodLevel(foodLevel - toTransfer);
		return toTransfer;
	}


	void consumeFood(const std::vector<FoodProduction*>& foodProducers, int amountToConsume)
	{
		for (auto* foodProducer : foodProducers)
		{
			if (amountToConsume <= 0) { break; }
			amountToConsume -= consumeFood(*foodProducer, amountToConsume);
		}
	}


	int pullProductFromWarehouses(const StructureManager& structureManager, ProductType productType, int amount)
	{
		if (amount <= 0) { return 0; }
		int pulled = 0;
		for (auto* warehouse : structureManager.getStructures<Warehouse>())
		{
			if (!warehouse->operational()) { continue; }
			pulled += warehouse->products().pull(productType, amount - pulled);
			if (pulled >= amount) { break; }
		}
		return pulled;
	}


	int researchPointsProduced(const std::vector<ResearchFacility*>& researchFacilities, LabType labType)
	{
		int points = 0;
		for (const auto* researchFacility : researchFacilities)
		{
			points += (labType == LabType::Hot) ? researchFacility->hotResearchProduced() : researchFacility->regularResearchProduced();
		}
		return points;
	}
}


void MapViewState::updatePopulation()
{
	mMedicineSupplied = mPopulationModel.getPopulations().size() > 0 &&
		pullProductFromWarehouses(mStructureManager, ProductType::PRODUCT_MEDICINE, 1) > 0;

	int amountToConsume = mPopulationModel.update({
			mMorale.currentMorale(),
			mFood,
			mStructureManager.operationalCount(StructureClass::Residence),
			mStructureManager.operationalCount(StructureClass::University),
			mStructureManager.operationalCount(StructureClass::Nursery),
			mStructureManager.operationalCount(StructureClass::MedicalCenter),
			mResearchEffects.populationFertilityBonus + mColonyEvents.totalFertilityModifier(),
			mResearchEffects.populationMortalityReduction + (mMedicineSupplied ? 0.20f : 0.0f),
			mPopulationPool.availableWorkers(),
			mResearchEffects.enrichedDiet
		});

	consumeFood(mStructureManager.getStructures<FoodProduction>(), amountToConsume);
	mFood = std::max(0, mFood - amountToConsume);
}


void MapViewState::updateCommercial()
{
	const auto& commercial = mStructureManager.structureList(StructureClass::Commercial);

	// No need to do anything if there are no commercial structures.
	if (commercial.empty()) { return; }

	int luxuryRemaining = mStructureManager.operationalCount(StructureClass::Commercial);
	const int commercialCount = luxuryRemaining;

	static constexpr std::array LuxuryProducts{
		ProductType::PRODUCT_CLOTHING,
		ProductType::PRODUCT_TOYS,
		ProductType::PRODUCT_ELECTRONICS,
		ProductType::PRODUCT_SPORTING_GOODS,
	};

	int distinctTypes = 0;
	bool toysSupplied = false;
	bool sportingSupplied = false;

	// Pass 1: pull one of each available luxury type to maximize variety morale.
	for (const auto product : LuxuryProducts)
	{
		if (luxuryRemaining <= 0) { break; }
		if (pullProductFromWarehouses(mStructureManager, product, 1) > 0)
		{
			++distinctTypes;
			if (product == ProductType::PRODUCT_TOYS) { toysSupplied = true; }
			if (product == ProductType::PRODUCT_SPORTING_GOODS) { sportingSupplied = true; }
			--luxuryRemaining;
		}
	}

	// Pass 2: satisfy any remaining commercial demand from any stocked luxury type.
	for (const auto product : LuxuryProducts)
	{
		if (luxuryRemaining <= 0) { break; }
		const int pulled = pullProductFromWarehouses(mStructureManager, product, luxuryRemaining);
		if (pulled > 0)
		{
			if (product == ProductType::PRODUCT_TOYS && !toysSupplied) { toysSupplied = true; ++distinctTypes; }
			if (product == ProductType::PRODUCT_SPORTING_GOODS && !sportingSupplied) { sportingSupplied = true; ++distinctTypes; }
			luxuryRemaining -= pulled;
		}
	}

	auto commercialReverseIterator = commercial.rbegin();
	for (std::size_t i = 0; i < static_cast<std::size_t>(luxuryRemaining) && commercialReverseIterator != commercial.rend(); ++i, ++commercialReverseIterator)
	{
		if ((*commercialReverseIterator)->operational())
		{
			(*commercialReverseIterator)->idle(IdleReason::InsufficientLuxuryProduct);
		}
	}

	mMorale.journalMoraleChange({"Commercial - Luxury", commercialCount - luxuryRemaining});
	if (distinctTypes >= 2)
	{
		mMorale.journalMoraleChange({"Luxury Variety", distinctTypes - 1});
	}
	if (toysSupplied && (mPopulationModel.getPopulations().child > 0 || mStructureManager.operationalCount(StructureClass::Nursery) > 0))
	{
		mMorale.journalMoraleChange({"Family Welfare - Toys", 1});
	}
	if (sportingSupplied && mStructureManager.operationalCount(StructureClass::RecreationCenter) > 0)
	{
		mMorale.journalMoraleChange({"Recreation - Sporting Goods", 1});
	}
}


void MapViewState::updateMorale()
{
	// POSITIVE MORALE EFFECTS
	// =========================================
	const int birthCount = mPopulationModel.birthCount();
	const int parkCount = mStructureManager.operationalCount(StructureClass::Park);
	const int recreationCount = mStructureManager.operationalCount(StructureClass::RecreationCenter);
	const int foodProducingStructures = mStructureManager.operationalCount(StructureClass::FoodProduction);
	const int commercialCount = mStructureManager.operationalCount(StructureClass::Commercial);

	// NEGATIVE MORALE EFFECTS
	// =========================================
	const int deathCount = mPopulationModel.deathCount();
	const int structuresDisabled = mStructureManager.disabledCount();
	const int structuresDestroyed = mStructureManager.destroyedCount();
	const int foodProductionHit = foodProducingStructures > 0 ? 0 : 5;
	const int popSize = mPopulationModel.getPopulations().size();

	const auto& residences = mStructureManager.getStructures<Residence>();
	int bioWasteAccumulation = 0;
	for (const auto* residence : residences)
	{
		if (residence->wasteOverflow() > 0) { ++bioWasteAccumulation; }
	}

	const int expectedParks = popSize / 85;
	const int expectedRec = popSize / 125;
	const int expectedComm = popSize / 140;

	// positive
	mMorale.journalMoraleChange({moraleString(MoraleIndexs::Births), birthCount});
	mMorale.journalMoraleChange({moraleString(MoraleIndexs::Parks), std::min(parkCount, 4)});
	mMorale.journalMoraleChange({moraleString(MoraleIndexs::Recreation), std::min(recreationCount, 4)});
	mMorale.journalMoraleChange({moraleString(MoraleIndexs::Commercial), std::min(commercialCount, 4)});

	// negative
	mMorale.journalMoraleChange({moraleString(MoraleIndexs::Deaths), -deathCount});
	if (popSize > 0)
	{
		if (mResidentialCapacity == 0 || popSize > mResidentialCapacity)
		{
			mMorale.journalMoraleChange({moraleString(MoraleIndexs::ResidentialOverflow), -6});
		}
		else
		{
			const int occupancyPct = (popSize * 100) / mResidentialCapacity;
			if (occupancyPct >= 90)
			{
				mMorale.journalMoraleChange({"Crowded Housing", -3});
			}
			else if (occupancyPct >= 80)
			{
				mMorale.journalMoraleChange({"Crowded Housing", -1});
			}
			else if (occupancyPct < 50 && mResidentialCapacity >= 25)
			{
				mMorale.journalMoraleChange({"Spacious Housing", 1});
			}
		}
	}
	mMorale.journalMoraleChange({moraleString(MoraleIndexs::BiowasteOverflow), -std::min(bioWasteAccumulation * 2, 6)});
	mMorale.journalMoraleChange({moraleString(MoraleIndexs::StructuresDisabled), -std::min(structuresDisabled, 8)});
	mMorale.journalMoraleChange({moraleString(MoraleIndexs::StructuresDestroyed), -std::min(structuresDestroyed, 8)});
	mMorale.journalMoraleChange({"Food Production Issues", -foodProductionHit});

	const int parkDeficit = std::max(0, expectedParks - parkCount);
	const int recDeficit = std::max(0, expectedRec - recreationCount);
	const int commDeficit = std::max(0, expectedComm - commercialCount);
	const int amenityDeficit = parkDeficit + recDeficit + commDeficit;
	if (amenityDeficit > 0)
	{
		std::string missing;
		auto appendMissing = [&missing](const char* label) {
			if (!missing.empty()) { missing += '/'; }
			missing += label;
		};
		if (parkDeficit > 0) { appendMissing("Park"); }
		if (recDeficit > 0) { appendMissing("Rec"); }
		if (commDeficit > 0) { appendMissing("Comm"); }
		mMorale.journalMoraleChange({"Civic Amenities Shortage (" + missing + ")", -std::min(amenityDeficit * 2, 10)});
	}

	const int chapCap = static_cast<int>(std::lround(static_cast<float>(mStructureManager.totalChapCapacity()) * mTerraforming.chapCapacityMultiplier()));
	if (!mTerraforming.isShirtSleeveWorld() && popSize > chapCap && chapCap > 0)
	{
		const int over = popSize - chapCap;
		const int chapHit = std::clamp(6 + over / 15, 6, 22);
		mMorale.journalMoraleChange({"Air Rationing (CHAP Overload)", -chapHit});
		if (mChapAlertCooldown == 0)
		{
			mNotificationArea.push({
				"CHAP Overloaded - Air Rationing",
				"Population (" + std::to_string(popSize) + ") exceeds CHAP life-support capacity (" + std::to_string(chapCap) + "). Build another CHAP Facility to end air rationing.",
				{{-1, -1}, 0},
				NotificationArea::NotificationType::Warning
			});
			mChapAlertCooldown = 10;
		}
		mChapOverloadedLastTurn = true;
	}
	else if (mChapOverloadedLastTurn && chapCap > 0 && popSize <= chapCap)
	{
		mChapOverloadedLastTurn = false;
		mColonyEvents.addModifier({"CHAP Recovery Trauma", -6, 0.0f, 12});
	}
	else if (chapCap == 0)
	{
		mChapOverloadedLastTurn = false;
	}


	for (const auto& moraleChangeEntry : mCrimeRateUpdate.moraleChanges())
	{
		mMorale.journalMoraleChange(moraleChangeEntry);
	}

	mPopulationPanel.crimeRate(mCrimeRateUpdate.meanCrimeRate());

	for (const auto& moraleChangeEntry : mCrimeExecution.moraleChanges())
	{
		mMorale.journalMoraleChange(moraleChangeEntry);
	}

	if (mResearchEffects.moraleBonusPoints() > 0)
	{
		mMorale.journalMoraleChange({"Research and Welfare", mResearchEffects.moraleBonusPoints()});
	}

	if (mSpaceProgram.surveyMoraleBonus() > 0)
	{
		mMorale.journalMoraleChange({"Orbital Survey Satellites", mSpaceProgram.surveyMoraleBonus()});
	}

	if (mTerraforming.moraleBonus() > 0)
	{
		mMorale.journalMoraleChange({"Planetary Terraforming", mTerraforming.moraleBonus()});
	}

	// Planet Hostility environmental drag (Outpost 1994 style constant baseline pressure)
	int hostilityDrag = 1;
	if (mPlanetAttributes.hostility == PlanetHostility::High) { hostilityDrag = 4; }
	else if (mPlanetAttributes.hostility == PlanetHostility::Medium) { hostilityDrag = 2; }
	if (mDifficulty == Difficulty::Beginner) { hostilityDrag -= 1; }
	else if (mDifficulty == Difficulty::Easy) { hostilityDrag -= 1; }
	else if (mDifficulty == Difficulty::Hard) { hostilityDrag += 1; }
	if (mTerraforming.isShirtSleeveWorld())
	{
		hostilityDrag = 0;
	}
	else if (mTerraforming.stage() >= 3)
	{
		hostilityDrag -= 2;
	}
	else if (mTerraforming.stage() >= 2)
	{
		hostilityDrag -= 1;
	}
	hostilityDrag = std::max(0, hostilityDrag);
	if (hostilityDrag > 0)
	{
		mMorale.journalMoraleChange({"Planetary Environment", -hostilityDrag});
	}

	for (const auto& modifier : mColonyEvents.modifiers())
	{
		if (modifier.moraleDelta != 0)
		{
			mMorale.journalMoraleChange({modifier.label + " (" + std::to_string(modifier.turnsRemaining) + "t)", modifier.moraleDelta});
		}
	}

	if (mMorale.currentMorale() >= 950)
	{
		mMorale.journalMoraleChange({"High Colony Expectations", -3});
	}
	else if (mMorale.currentMorale() >= 850)
	{
		mMorale.journalMoraleChange({"High Colony Expectations", -2});
	}
}


void MapViewState::notifyBirthsAndDeaths()
{
	const int birthCount = mPopulationModel.birthCount();
	const int deathCount = mPopulationModel.deathCount();

	// Push notifications
	if (birthCount)
	{
		mNotificationArea.push({
			"Baby Born",
			std::to_string(birthCount) + (birthCount > 1 ? " babies were born." : " baby was born."),
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Information});
	}

	if (deathCount)
	{
		mNotificationArea.push({
			"Colonist Died",
			std::to_string(deathCount) + (deathCount > 1 ? " colonists met their demise." : " colonist met their demise."),
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning});
	}
}


void MapViewState::transportResourcesToStorage()
{
	const auto structureIsSmelter = [](const Structure& structure) { return structure.isSmelter(); };
	const auto& smelters = mStructureManager.getStructures(structureIsSmelter);
	for (auto* smelter : smelters)
	{
		if (!smelter->isOperable()) { continue; }

		auto& stored = smelter->storage();
		const auto toMove = stored.cap(25);

		const auto unmoved = addRefinedResources(toMove);
		stored -= (toMove - unmoved);
	}
}


void MapViewState::updateResources()
{
	mOreHaulRoutes->updateRoutes();
	for (const auto* mine : mStructureManager.getStructures<MineFacility>())
	{
		if (mine->isOperable() && !mine->forceIdle() && !mine->extending() && !mOreHaulRoutes->hasRoute(*mine))
		{
			if (mOreHaulRoutes->blockedBySmelterCapacity(*mine))
			{
				mNotificationArea.push({
					"Smelter Capacity Full",
					"All operational Smelters are at their mine intake limit (2 for SEED Smelter, 3 for Smelter). Build another Smelter to haul from this mine.",
					mine->xyz(),
					NotificationArea::NotificationType::Warning
				});
			}
			else
			{
				mNotificationArea.push({
					"Mine Route Blocked",
					"A Mine Facility has no unblocked surface route to a Smelter. Keep tiles around Smelters clear of tubes/buildings and check the Truck Route overlay.",
					mine->xyz(),
					NotificationArea::NotificationType::Warning
				});
			}
		}
	}
	mOreHaulRoutes->transportOreFromMines();
	transportResourcesToStorage();
	updatePlayerResources();
}


void MapViewState::checkColonyShip()
{
	if (mColonyShip.crashed())
	{
		playSoundEffect(SoundEffect::AlertCritical);
		const auto& crashedLanders = mColonyShip.crashedLanders();
		onColonyShipCrash(crashedLanders);
		mAnnouncement.onColonyShipCrash(mWindowStack, crashedLanders);
	}
}


void MapViewState::onColonyShipCrash(const ColonyShipLanders& colonyShipLanders)
{
	if(colonyShipLanders.colonist > 0)
	{
		int moraleChange = -1 * colonyShipLanders.colonist * ColonyShipDeorbitMoraleLossMultiplier.at(mDifficulty) * ColonistsPerLander;
		mMorale.journalMoraleChange({moraleString(MoraleIndexs::ColonistLanderLost), moraleChange});
	}

	if (colonyShipLanders.cargo > 0)
	{
		int moraleChange = -1 * colonyShipLanders.cargo * ColonyShipDeorbitMoraleLossMultiplier.at(mDifficulty) * CargoMoraleLossPerLander;
		mMorale.journalMoraleChange({moraleString(MoraleIndexs::CargoLanderLost), moraleChange});
	}
}


void MapViewState::checkWarehouseCapacity()
{
	const auto& warehouses = mStructureManager.getStructures<Warehouse>();

	if (warehouses.size() == 0) { return; } // no divisions by zero, pl0x

	int availableStorageTotal = 0;
	int operationalWarehouseCount = 0;
	for (const auto warehouse : warehouses)
	{
		if (!warehouse->operational()) { continue; }
		availableStorageTotal += warehouse->products().availableStoragePercent();
		++operationalWarehouseCount;
	}

	if (operationalWarehouseCount == 0) { return; }

	const int availableStorage = availableStorageTotal / operationalWarehouseCount;

	if (availableStorage == 0) // FIXME -- Magic Number
	{
		mNotificationArea.push({
			"No Warehouse Space",
			"You are out of storage space at your warehouses! Your Factories will go idle until you build more Warehouses or reduce inventory.",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Critical
		});
	}
	else if (availableStorage < 5) // FIXME -- Ditto
	{
		mNotificationArea.push({
			"Warehouse Space Critically Low",
			"Warehouse space is critically low! You only have " + std::to_string(availableStorage) + "% storage capacity remaining!",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Critical
		});
	}
	else if (availableStorage < 15) // FIXME -- Ditto
	{
		mNotificationArea.push({
			"Warehouse Space Low",
			"Warehouse space is running low. Current available storage capacity is at " + std::to_string(availableStorage) + "%.",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
	}
}


void MapViewState::updateResidentialCapacity()
{
	mResidentialCapacity = mStructureManager.totalResidentialCapacity();
	mPopulationPanel.residentialCapacity(mResidentialCapacity);
	const int effectiveChapCap = static_cast<int>(std::lround(static_cast<float>(mStructureManager.totalChapCapacity()) * mTerraforming.chapCapacityMultiplier()));
	mPopulationPanel.chapCapacity(effectiveChapCap);
	mPopulationPanel.openAirWorld(mTerraforming.isShirtSleeveWorld());
}


void MapViewState::updateBiowasteRecycling()
{
	int bioWasteProcessingCapacity = mStructureManager.totalBioWasteProcessingCapacity();
	if (bioWasteProcessingCapacity <= 0) { return; }

	int totalWasteProcessed = 0;

	// Process overflow first, prioritizing structures with minimal overflow
	auto residences = mStructureManager.getStructures<Residence>();
	std::ranges::stable_sort(residences, std::ranges::less{}, [](const Residence* residence) { return residence->wasteOverflow(); });
	for (auto* residence : residences)
	{
		if (bioWasteProcessingCapacity <= 0) { break; }
		const auto amountToProcess = std::min(bioWasteProcessingCapacity, residence->wasteOverflow());
		const auto processedWaste = residence->removeWaste(amountToProcess);
		bioWasteProcessingCapacity -= processedWaste;
		totalWasteProcessed += processedWaste;
	}

	// Process base amounts
	if (bioWasteProcessingCapacity > 0)
	{
		for (auto* residence : mStructureManager.getStructures<Residence>())
		{
			if (bioWasteProcessingCapacity <= 0) { break; }
			const auto processedWaste = residence->removeWaste(bioWasteProcessingCapacity);
			bioWasteProcessingCapacity -= processedWaste;
			totalWasteProcessed += processedWaste;
		}
	}

	if (mResearchEffects.recyclingReclamationUnlocked && totalWasteProcessed > 0)
	{
		const int operationalRecyclers = mStructureManager.operationalCount(StructureID::Recycling);
		const int activeFacilities = std::min(operationalRecyclers, std::max(1, (totalWasteProcessed + 4) / 5));
		if (activeFacilities > 0)
		{
			addRefinedResources({activeFacilities, activeFacilities, 0, 0});
			updatePlayerResources();
		}
	}
}


void MapViewState::updateFood()
{
	mFood = 0;

	for (const auto* producer : mStructureManager.getStructures<FoodProduction>())
	{
		if (!producer->destroyed() && !producer->underConstruction())
		{
			mFood += producer->foodLevel();
		}
	}
}


void MapViewState::transferFoodToCommandCenter()
{
	auto foodProducers = mStructureManager.getStructures<FoodProduction>();
	std::erase_if(foodProducers, [](const auto* producer) { return producer->isCommand(); });
	const auto& commandCenters = mStructureManager.getStructures<CommandCenter>();

	auto foodProducerIterator = foodProducers.begin();
	for (auto* commandCenter : commandCenters)
	{
		if (!commandCenter->operational()) { continue; }

		int foodToMove = commandCenter->foodStorageCapacity() - commandCenter->foodLevel();

		while (foodProducerIterator != foodProducers.end())
		{
			auto* foodProducer = *foodProducerIterator;
			const int foodMoved = std::clamp(foodToMove, 0, foodProducer->foodLevel());
			foodProducer->foodLevel(foodProducer->foodLevel() - foodMoved);
			commandCenter->foodLevel(commandCenter->foodLevel() + foodMoved);

			foodToMove -= foodMoved;

			if (foodToMove == 0) { break; }

			++foodProducerIterator;
		}
	}
}


/**
 * Update road intersection patterns
 */
void MapViewState::updateRoads()
{
	const auto& roads = mStructureManager.getStructures<Road>();

	for (auto* road : roads)
	{
		road->updateConnections(*mTileMap);
	}
}


void MapViewState::checkAgingStructures()
{
	const auto& structures = mStructureManager.agingStructures();

	for (const auto* structure : structures)
	{
		if (structure->age() == structure->maxAge() - 10)
		{
			mNotificationArea.push({
				"Aging Structure",
				structure->name() + " is getting old. You should replace it soon.",
				structure->xyz(),
				NotificationArea::NotificationType::Warning});
		}
		else if (structure->age() == structure->maxAge() - 5)
		{
			mNotificationArea.push({
				"Aging Structure",
				structure->name() + " is about to collapse. You should replace it right away or consider demolishing it.",
				structure->xyz(),
				NotificationArea::NotificationType::Critical});
		}
	}
}


void MapViewState::checkNewlyBuiltStructures()
{
	const auto& structures = mStructureManager.newlyBuiltStructures();

	for (const auto* structure : structures)
	{
		mNotificationArea.push({
			"Construction Finished",
			structure->name() + " completed construction.",
			structure->xyz(),
			NotificationArea::NotificationType::Success});
	}
}


void MapViewState::updateMaintenance()
{
	auto sortLambda = [](const Structure* lhs, const Structure* rhs) -> bool
	{
		return lhs->integrity() < rhs->integrity();
	};

	auto structures = mStructureManager.allStructures();
	std::sort(structures.begin(), structures.end(), sortLambda);

	const auto& maintenanceFacilities = mStructureManager.getStructures<MaintenanceFacility>();
	for (auto* maintenanceFacility : maintenanceFacilities)
	{
		maintenanceFacility->repairStructures(structures);
	}
}


void MapViewState::updateOverlays()
{
	updateRouteOverlay();
	updateCommRangeOverlay();
	updatePoliceOverlay();

	if (mBtnToggleRouteOverlay.isPressed()) { onToggleRouteOverlay(); }
	if (mBtnToggleConnectedness.isPressed()) { onToggleConnectedness(); }
	if (mBtnToggleCommRangeOverlay.isPressed()) { onToggleCommRangeOverlay(); }
	if (mBtnTogglePoliceOverlay.isPressed()) { onTogglePoliceOverlay(); }
}


void MapViewState::updateResearchProgress()
{
	const auto hasRemainingTechs = [&](LabType labType) -> bool
	{
		for (const auto& category : mTechnologyReader.categories())
		{
			for (const auto& tech : category.technologies)
			{
				if (tech.labType == labType && !mResearchTracker.isCompleted(tech.id))
				{
					return true;
				}
			}
		}
		return false;
	};

	const auto& researchFacilities = mStructureManager.getStructures<ResearchFacility>();
	bool labsIdle = false;
	for (const auto labType : {LabType::Standard, LabType::Hot})
	{
		auto points = researchPointsProduced(researchFacilities, labType);
		if (points <= 0)
		{
			continue;
		}
		if (mResearchEffects.researchSpeedBonus > 0.0f)
		{
			points = std::max(points + 1, static_cast<int>(std::lround(static_cast<float>(points) * (1.0f + mResearchEffects.researchSpeedBonus))));
		}

		const auto activeTechId = mResearchTracker.activeResearch(labType);
		if (!activeTechId)
		{
			if (hasRemainingTechs(labType))
			{
				labsIdle = true;
				continue;
			}

			// All techs for this lab type are complete: run repeatable Basic Science
			if (mResearchTracker.addBasicScienceProgress(labType, points))
			{
				const int cycle = mResearchTracker.basicScienceCycles(labType);
				const std::string labLabel = (labType == LabType::Standard) ? "Standard Labs" : "Hot Labs";
				playSoundEffect(SoundEffect::ResearchComplete);
				if (cycle % 3 == 1)
				{
					addRefinedResources({15, 8, 0, 0});
					mNotificationArea.push({
						"Basic Science Breakthrough",
						labLabel + " (Cycle #" + std::to_string(cycle) + "): Materials synthesis yielded +15 Common Metals and +8 Common Minerals.",
						{{-1, -1}, 0},
						NotificationArea::NotificationType::Information
					});
				}
				else if (cycle % 3 == 2)
				{
					mColonyEvents.addModifier({"Basic Science Breakthrough", 2, 0.0f, 5});
					if (mStructureManager.hasCommandCenter())
					{
						auto& cc = mStructureManager.firstCc();
						cc.foodLevel(std::min(cc.foodStorageCapacity(), cc.foodLevel() + 25));
					}
					mNotificationArea.push({
						"Basic Science Breakthrough",
						labLabel + " (Cycle #" + std::to_string(cycle) + "): Civic discovery boosted morale (+2 for 5t) and +25 Food.",
						{{-1, -1}, 0},
						NotificationArea::NotificationType::Information
					});
				}
				else
				{
					addRefinedResources({12, 0, 6, 0});
					auto structures = mStructureManager.allStructures();
					std::vector<Structure*> damaged;
					for (auto* s : structures)
					{
						if (s && !s->destroyed() && !s->underConstruction() && s->integrity() < 100)
						{
							damaged.push_back(s);
						}
					}
					std::sort(damaged.begin(), damaged.end(), [](const Structure* a, const Structure* b) {
						return a->integrity() < b->integrity();
					});
					const std::size_t repairCount = std::min<std::size_t>(5, damaged.size());
					for (std::size_t i = 0; i < repairCount; ++i)
					{
						damaged[i]->integrity(std::min(100, damaged[i]->integrity() + 15));
					}
					mNotificationArea.push({
						"Basic Science Breakthrough",
						labLabel + " (Cycle #" + std::to_string(cycle) + "): Precision fabrication yielded +12 Common Metals, +6 Rare Metals" +
							(repairCount > 0 ? ", and repaired " + std::to_string(repairCount) + " structure(s)." : "."),
						{{-1, -1}, 0},
						NotificationArea::NotificationType::Information
					});
				}
			}
			continue;
		}

		const auto& technology = mTechnologyReader.technologyFromId(*activeTechId);
		if (mResearchTracker.addProgress(technology, points))
		{
			notifyResearchCompleted(technology);

			while (!mResearchTracker.activeResearch(labType))
			{
				const auto nextQueuedId = mResearchTracker.popNextQueuedResearch(labType);
				if (!nextQueuedId) { break; }
				const auto& nextTech = mTechnologyReader.technologyFromId(*nextQueuedId);
				if (!mResearchTracker.isCompleted(nextTech.id) && mResearchTracker.prerequisitesMet(nextTech))
				{
					mResearchTracker.setActiveResearch(nextTech);
					mNotificationArea.push({
						"Queued Research Started",
						"Now researching " + nextTech.name + ".",
						{{-1, -1}, 0},
						NotificationArea::NotificationType::Information
					});
					break;
				}
			}
		}
	}

	if (labsIdle && !mResearchLabsIdleNotified)
	{
		notifyResearchLabsIdle();
	}
	mResearchLabsIdleNotified = labsIdle;
}


void MapViewState::notifyResearchCompleted(const Technology& technology)
{
	static constexpr std::array MajorCapstoneTechIds{
		1100, // Hot Laboratory
		5001, // University
		5005, // Commercial / Administration Facility
		3230, // Smelter Mark II
		3300, // Photovoltaic Cells (Solar Mk II)
		7020, // Nano-Immunology
		1030, // Commsat
		6120, // Orbital Mechanics / Solar PowerSat
		5084, // SurveySat
		1130, // Fusion Reactor
		6130, // Electromagnetic Mass Driver
		6140, // Orbital Colony Architecture
		4030, // Atmospheric Engineering
		4040, // Orbital Climate Control
		4050, // Planetary Eco-Seeding
		5069, // Artificial General Intelligence
		5070, // Humanoid Workers
	};
	if (std::ranges::find(MajorCapstoneTechIds, technology.id) != MajorCapstoneTechIds.end())
	{
		mColonyEvents.addModifier({"Major Breakthrough", 1, 0.0f, 3});
	}
	playSoundEffect(SoundEffect::ResearchComplete);
	const std::string displayName = (technology.name == "Oribtal Mechanics") ? "Orbital Mechanics" : technology.name;
	mNotificationArea.push({
		"Research Completed",
		"Research on " + displayName + " has been completed.",
		{{-1, -1}, 0},
		NotificationArea::NotificationType::Information});
}


void MapViewState::notifyResearchLabsIdle()
{
	mNotificationArea.push({
		"Research Labs Idle",
		"One or more labs are idle. Select a research topic to put them to work.",
		{{-1, -1}, 0},
		NotificationArea::NotificationType::Warning,
		"Go to Research Panel",
		{this, &MapViewState::onShowResearchReport}});
}


void MapViewState::updateResearch()
{
	const int previousCommRangeBonus = mResearchEffects.commRangeBonus;
	mResearchEffects = computeResearchEffects(mTechnologyReader, mResearchTracker);
	mStructureManager.researchEffects(mResearchEffects);

	for (const auto techId : mResearchTracker.completedResearch())
	{
		const auto& technology = mTechnologyReader.technologyFromId(techId);
		for (const auto& unlock : technology.unlocks)
		{
			if (unlock.unlocks == Technology::Unlock::Unlocks::Structure)
			{
				unlockStructure(technology, unlock.value);
			}
		}
	}

	if (mResearchEffects.commRangeBonus != previousCommRangeBonus)
	{
		updateCommRangeOverlay();
	}

	if (mDetailMap)
	{
		mDetailMap->leggedRobots(mResearchTracker.isCompleted(5060));
	}

	for (auto* mine : mStructureManager.getStructures<MineFacility>())
	{
		if (mine)
		{
			mine->deepCoreUnlocked(mResearchEffects.deepCoreMiningUnlocked);
		}
	}

	// remove obsolete structures from available structure list
}


void MapViewState::updateColonyEvents()
{
	std::vector<int> completedIds;
	completedIds.reserve(mResearchTracker.completedResearch().size());
	for (const auto id : mResearchTracker.completedResearch())
	{
		completedIds.push_back(id);
	}
	auto countermeasures = ColonyEvents::countermeasuresFromTechIds(completedIds);
	if (mMedicineSupplied)
	{
		countermeasures.plaguePrediction = true;
	}
	else
	{
		for (const auto* warehouse : mStructureManager.getStructures<Warehouse>())
		{
			if (warehouse->operational() && warehouse->products().count(ProductType::PRODUCT_MEDICINE) > 0)
			{
				countermeasures.plaguePrediction = true;
				break;
			}
		}
	}
	const uint32_t roll = static_cast<uint32_t>(mTurnCount) * 2654435761u + static_cast<uint32_t>(mPopulationModel.getPopulations().size()) * 97u + static_cast<uint32_t>(mStructureManager.count()) * 31u;
	const auto outcome = mColonyEvents.evaluateTurn(mTurnCount, roll, countermeasures);

	if (outcome.triggered == ColonyEventType::None)
	{
		return;
	}

	if (outcome.isWarning)
	{
		playSoundEffect(SoundEffect::ColonyEvent);
		mNotificationArea.push({
			outcome.title,
			outcome.message,
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
		return;
	}

	const auto applyDamage = [&](bool surfaceOnly, int damage)
	{
		if (damage <= 0) { return; }
		std::vector<Structure*> candidates;
		for (auto* s : mStructureManager.allStructures())
		{
			if (!s || s->destroyed() || s->isCommand() || s->isLander()) { continue; }
			const bool isSurface = (s->xyz().z == 0);
			if (surfaceOnly == isSurface)
			{
				candidates.push_back(s);
			}
		}
		if (candidates.empty()) { return; }
		const std::size_t scaledHits = std::clamp<std::size_t>(2 + candidates.size() / 25, 2, 6);
		const std::size_t hits = std::min(scaledHits, candidates.size());
		const int extraDamage = (candidates.size() >= 100) ? 10 : ((candidates.size() >= 60) ? 5 : 0);
		std::size_t idx = static_cast<std::size_t>(roll) % candidates.size();
		const std::size_t step = (candidates.size() > 7 && (candidates.size() % 7 != 0)) ? 7u : 1u;
		for (std::size_t i = 0; i < hits; ++i)
		{
			auto* target = candidates[idx];
			const int floorIntegrity = outcome.mitigated ? 15 : 5;
			target->integrity(std::max(floorIntegrity, target->integrity() - (damage + extraDamage)));
			idx = (idx + step) % candidates.size();
		}
	};

	if (outcome.surfaceDamage > 0)
	{
		const int scaledDamage = std::max(1, static_cast<int>(std::lround(static_cast<float>(outcome.surfaceDamage) * mTerraforming.stormDamageMultiplier())));
		applyDamage(true, scaledDamage);
	}
	if (outcome.undergroundDamage > 0)
	{
		applyDamage(false, outcome.undergroundDamage);
	}

	const int popSize = mPopulationModel.getPopulations().size();
	if (!outcome.mitigated && outcome.moraleDelta < 0 && popSize >= 150)
	{
		const int disruption = (popSize >= 250) ? -4 : -2;
		mColonyEvents.addModifier({"Large-Colony Disruption", disruption, 0.0f, 4});
	}

	if (outcome.bonusResources > 0)
	{
		addRefinedResources({outcome.bonusResources, outcome.bonusResources, outcome.bonusResources / 2, outcome.bonusResources / 2});
		updatePlayerResources();
	}

	if (outcome.bonusResearch > 0)
	{
		for (const auto labType : {LabType::Standard, LabType::Hot})
		{
			if (const auto activeId = mResearchTracker.activeResearch(labType))
			{
				const auto& technology = mTechnologyReader.technologyFromId(*activeId);
				if (mResearchTracker.addProgress(technology, outcome.bonusResearch))
				{
					notifyResearchCompleted(technology);
				}
				break;
			}
		}
	}

	const bool positive = (outcome.bonusResearch > 0 || outcome.bonusResources > 0 || outcome.prevented);
	const auto notifType = positive
		? NotificationArea::NotificationType::Success
		: outcome.mitigated
			? NotificationArea::NotificationType::Warning
			: NotificationArea::NotificationType::Critical;

	playSoundEffect(positive ? SoundEffect::Discovery : (outcome.mitigated ? SoundEffect::ColonyEvent : SoundEffect::AlertCritical));
	mNotificationArea.push({
		outcome.title,
		outcome.message,
		{{-1, -1}, 0},
		notifType
	});
}


void MapViewState::unlockStructure(const Technology& technology, const std::string& structureName)
{
	if (structureName == "CommTower2" ||
		structureName == "CommTower3" ||
		structureName == "OrbitalCommsLink" ||
		structureName == "Smelter2" ||
		structureName == "SolarPanel2" ||
		structureName == "SolarPhysicsBoost" ||
		structureName == "RobotCommand1Boost" ||
		structureName == "RobotCommand2" ||
		structureName == "RobotCommand" ||
		structureName == "AstrophysicsResearch" ||
		structureName == "ExpertSystemsResearch" ||
		structureName == "HumanoidAutomation" ||
		structureName == "AgiColonyOptimization" ||
		structureName == "placeholder_factory_production_upgrade" ||
		structureName == "placeholder_research_speed_upgrade")
	{
		return;
	}

	if (const auto it = SurfaceStructureIdFromString.find(structureName); it != SurfaceStructureIdFromString.end())
	{
		mStructureTracker.addUnlockedSurfaceStructure(it->second);
		return;
	}

	if (const auto it = UndergroundStructureIdFromString.find(structureName); it != UndergroundStructureIdFromString.end())
	{
		mStructureTracker.addUnlockedUndergroundStructure(it->second);
		return;
	}

	logUnknownStructureUnlock(technology, structureName);
}


void MapViewState::pullRobotsFromWarehouses()
{
	if (!mRobotPool.commandCapacityAvailable()) { return; }

	constexpr std::array robotProducts{
		std::pair{ProductType::PRODUCT_DOZER, RobotTypeIndex::Dozer},
		std::pair{ProductType::PRODUCT_DIGGER, RobotTypeIndex::Digger},
		std::pair{ProductType::PRODUCT_MINER, RobotTypeIndex::Miner},
	};

	const auto& warehouses = mStructureManager.getStructures<Warehouse>();
	bool pulledAny = true;
	while (pulledAny && mRobotPool.commandCapacityAvailable())
	{
		pulledAny = false;
		for (const auto& [productType, robotTypeIndex] : robotProducts)
		{
			if (!mRobotPool.commandCapacityAvailable()) { break; }
			for (auto* warehouse : warehouses)
			{
				if (!warehouse->operational()) { continue; }
				if (warehouse->products().pull(productType, 1) > 0)
				{
					addRobot(robotTypeIndex);
					pulledAny = true;
					break;
				}
			}
		}
	}
}


void MapViewState::checkSurvivalWarnings()
{
	// 1. Food runway warning
	const int pop = mPopulationModel.getPopulations().size();
	if (pop > 0)
	{
		const int perFood = PopulationModel::colonistsPerFood(pop, mResearchEffects.enrichedDiet);
		const int foodPerTurn = (pop + perFood - 1) / perFood;
		int foodProduced = 0;
		for (const auto* farm : mStructureManager.getStructures<FoodProduction>())
		{
			if (farm->operational())
			{
				foodProduced += farm->foodProduced();
			}
		}

		if (foodPerTurn > foodProduced)
		{
			const int deficit = foodPerTurn - foodProduced;
			const int runway = mFood / deficit;
			if (runway <= 5)
			{
				mNotificationArea.push({
					"Food Runway Low",
					"Estimated ~" + std::to_string(runway) + (runway == 1 ? " turn" : " turns") + " of food remaining. Build Agricultural Domes.",
					{{-1, -1}, 0},
					runway <= 2 ? NotificationArea::NotificationType::Critical : NotificationArea::NotificationType::Warning
				});
			}
		}
	}

	// 2. Power grid overload warning
	if (mStructureManager.totalEnergyAvailable() < 0)
	{
		mNotificationArea.push({
			"Power Grid Overload",
			"Colony energy demand exceeds supply. Build Solar Arrays or a Fusion Reactor.",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
	}

	// 3. Colony ship final de-orbit alert
	if (!mColonyShip.crashed() &&
		(mColonyShip.colonistLanders() > 0 || mColonyShip.cargoLanders() > 0) &&
		mColonyShip.turnsOfManeuveringFuel() == 3)
	{
		mNotificationArea.push({
			"Colony Ship De-Orbit Imminent",
			"Only 3 turns left before the colony ship de-orbits with remaining landers!",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Critical
		});
	}

	// 4. Smelter & Common Metals economy status (resource panel footer + subtle edge-triggered notices)
	int operationalSmelters = 0;
	for (const auto* smelter : mStructureManager.getStructures([](const Structure& s) { return s.isSmelter(); }))
	{
		if (smelter->operational())
		{
			++operationalSmelters;
		}
	}

	int activeMineRoutes = 0;
	for (const auto* mine : mStructureManager.getStructures<MineFacility>())
	{
		if (mine->operational() && mOreHaulRoutes->hasRoute(*mine))
		{
			++activeMineRoutes;
		}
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

	const int smelterCmCost = StructureCatalog::costToBuild(StructureID::Smelter).resources[0];
	const int currentCm = mResourcesCount.resources[0];
	const int previousCm = mResourceBreakdownPanel.previousResources().resources[0];

	if (mRareReserveAlertCooldown > 0) { --mRareReserveAlertCooldown; }
	if (mChapIntegrityAlertCooldown > 0) { --mChapIntegrityAlertCooldown; }
	if (mStructureManager.operationalCount(StructureID::Chap) == 1 && mChapIntegrityAlertCooldown == 0)
	{
		for (const auto* chap : mStructureManager.structureList(StructureID::Chap))
		{
			if (chap && chap->operational() && chap->integrity() <= 45)
			{
				mNotificationArea.push({
					"Sole CHAP Integrity Low",
					"Your only operational CHAP Facility is at " + std::to_string(chap->integrity()) + "% integrity. Build a Maintenance Facility or a backup CHAP before life support fails.",
					chap->xyz(),
					NotificationArea::NotificationType::Warning
				});
				mChapIntegrityAlertCooldown = 10;
				break;
			}
		}
	}
	const int currentRm = mResourcesCount.resources[2];
	const int previousRm = mResourceBreakdownPanel.previousResources().resources[2];
	const int currentRn = mResourcesCount.resources[3];
	const int previousRn = mResourceBreakdownPanel.previousResources().resources[3];
	const bool rmDraining = (currentRm < 120) && (currentRm < previousRm);
	const bool rnDraining = (currentRn < 120) && (currentRn < previousRn);
	if (mTurnCount >= 25 && (rmDraining || rnDraining) && mRareReserveAlertCooldown == 0)
	{
		std::string which;
		if (rmDraining && rnDraining) { which = "Rare Metals (" + std::to_string(currentRm) + ") & Rare Minerals (" + std::to_string(currentRn) + ")"; }
		else if (rmDraining) { which = "Rare Metals (" + std::to_string(currentRm) + ")"; }
		else { which = "Rare Minerals (" + std::to_string(currentRn) + ")"; }

		mNotificationArea.push({
			"Rare Reserves Draining",
			which + " are running low under active upkeep. Build another Smelter or idle excess Hot Labs/facilities.",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
		mRareReserveAlertCooldown = 12;
	}

	const bool metalSupplyAtRisk = (mTurnCount >= 5) && (currentCm < smelterCmCost) && (operationalSmelters == 0 || activeMineRoutes == 0);
	if (metalSupplyAtRisk && !mMetalSupplyWarningShown)
	{
		mMetalSupplyWarningShown = true;
		mNotificationArea.push({
			"Metal Supply At Risk",
			"Common Metals are below Smelter cost with no active Mine -> Smelter income. Deploy a RoboMiner on ore and keep Smelter tiles clear, or salvage spent landers.",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
	}
	else if (!metalSupplyAtRisk)
	{
		mMetalSupplyWarningShown = false;
	}

	const bool hasPermanentSmelter = !mStructureManager.structureList(StructureID::Smelter).empty();
	const Structure* agingSeedSmelter = nullptr;
	int seedTurnsLeft = 0;
	if (!hasPermanentSmelter)
	{
		for (const auto* s : mStructureManager.structureList(StructureID::SeedSmelter))
		{
			if (s && s->operational() && s->ages())
			{
				const int remaining = s->maxAge() - s->age();
				if (remaining <= 35)
				{
					agingSeedSmelter = s;
					seedTurnsLeft = remaining;
					break;
				}
			}
		}
	}

	if (agingSeedSmelter && !mSeedSmelterAgingWarningShown)
	{
		mSeedSmelterAgingWarningShown = true;
		mNotificationArea.push({
			"SEED Smelter Aging Out",
			"Your SEED Smelter has ~" + std::to_string(std::max(0, seedTurnsLeft)) + " turns left and no permanent Smelter is built yet. Reserve CM:" + std::to_string(smelterCmCost) + " to build a permanent Smelter before it fails.",
			agingSeedSmelter->xyz(),
			NotificationArea::NotificationType::Warning
		});
	}
	else if (!agingSeedSmelter)
	{
		mSeedSmelterAgingWarningShown = false;
	}

	const bool metalDeclining = (mTurnCount >= 10) && (currentCm > 0) && (currentCm <= 30) && (currentCm < previousCm);
	if (metalDeclining && !mMetalDecliningWarningShown)
	{
		mMetalDecliningWarningShown = true;
		mNotificationArea.push({
			"Common Metals Declining",
			"Common Metals are running low and draining faster than smelting output. Check Mine haul routes or pause non-essential structures.",
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Warning
		});
	}
	else if (currentCm > 35)
	{
		mMetalDecliningWarningShown = false;
	}
}


void MapViewState::autoSave()
{
	const auto& configuration = NAS2D::Utility<NAS2D::Configuration>::get();
	if (!configuration["options"].get<bool>("autosave", true))
	{
		return;
	}

	try
	{
		const auto saveGamePath = constants::SaveGamePath + "autosave.xml";
		SavedGameFile savedGameFile;
		save(savedGameFile);

		NAS2D::Xml::XmlMemoryBuffer buff;
		savedGameFile.savedGameDocument().accept(&buff);

		NAS2D::Utility<NAS2D::Filesystem>::get().writeFile(NAS2D::VirtualPath{saveGamePath}, buff.buffer());
		syncWebPersistence();
	}
	catch (const std::exception& e)
	{
		std::cerr << "Warning: auto-save failed: " << e.what() << std::endl;
	}
}


void MapViewState::nextTurn()
{
	playSoundEffect(SoundEffect::TurnAdvance);
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	const auto imageProcessingTurn = &getImage("sys/processing_turn.png");
	renderer.drawImage(*imageProcessingTurn, renderer.center() - imageProcessingTurn->size() / 2);
	renderer.update();

	mNotificationWindow.hide();
	mDiggerDirection.hide();
	mNotificationArea.clear();

	mMorale.closeJournal();

	mMapObjectPicker.clearBuildMode();
	mMapObjectPicker.clearSelections();

	mPopulationPool.clear();

	mResourceBreakdownPanel.previousResources(mResourcesCount);

	updateConnectedness();

	mStructureManager.update(mResourcesCount, mPopulationPool);

	checkAgingStructures();
	checkNewlyBuiltStructures();

	transferFoodToCommandCenter();

	updateResidentialCapacity();

	// Colony will not have morale or crime effects until at least n turns from landing, depending on difficulty
	bool isMoraleEnabled = mTurnCount > mTurnNumberOfLanding + GracePeriod.at(mDifficulty);

	if (isMoraleEnabled)
	{
		mCrimeRateUpdate.update(mMorale.currentMorale());
		auto structuresCommittingCrimes = mCrimeRateUpdate.structuresCommittingCrimes();
		mCrimeExecution.executeCrimes(structuresCommittingCrimes);
	}

	updateFood();
	updatePopulation();

	updateMaintenance();
	updateCommercial();
	updateBiowasteRecycling();

	if (isMoraleEnabled)
	{
		updateMorale();
	}

	notifyBirthsAndDeaths();

	updateRobots();
	pullRobotsFromWarehouses();
	updateResources();
	updateStructuresAvailability();
	updateRoads();

	updateOverlays();

	const auto& factories = mStructureManager.getStructures<Factory>();
	int factoriesShortOfResources = 0;
	MapCoordinate firstShortagePosition{{-1, -1}, 0};
	const bool applyFactorySpeedBonus = (mResearchEffects.factorySpeedBonus > 0.0f) && (mTurnCount > 0) && (mTurnCount % 4 == 0);
	for (auto* factory : factories)
	{
		factory->updateProduction();
		updatePlayerResources();
		if (applyFactorySpeedBonus && factory->operational() && factory->productType() != ProductType::PRODUCT_NONE)
		{
			factory->updateProduction(true);
			updatePlayerResources();
		}
		if (factory->isIdle() && factory->idleReason() == IdleReason::FactoryInsufficientResources)
		{
			if (factoriesShortOfResources == 0)
			{
				firstShortagePosition = factory->xyz();
			}
			++factoriesShortOfResources;
		}
	}

	if (factoriesShortOfResources > 0)
	{
		mNotificationArea.push({
			"Factory Supply Shortage",
			std::to_string(factoriesShortOfResources) + (factoriesShortOfResources == 1 ? " factory paused due to insufficient refined resources." : " factories paused due to insufficient refined resources."),
			firstShortagePosition,
			NotificationArea::NotificationType::Warning
		});
	}

	updateResearchProgress();
	updateResearch();
	updateTerraforming();
	updateRebelColony();
	updateColonyEvents();
	syncPlanetaryVisuals();

	if (!mColonyShip.crashed())
	{
		mColonyShip.onTurn();
		checkColonyShip();
	}

	// Proactive trend alerts (cooldown-gated so notifications stay calm)
	if (mCrimeRisingAlertCooldown > 0) { --mCrimeRisingAlertCooldown; }
	if (mFoodDrainAlertCooldown > 0) { --mFoodDrainAlertCooldown; }
	if (mPowerMarginAlertCooldown > 0) { --mPowerMarginAlertCooldown; }
	if (mAgingWaveAlertCooldown > 0) { --mAgingWaveAlertCooldown; }
	if (mChapAlertCooldown > 0) { --mChapAlertCooldown; }

	const auto& snaps = mColonyHistory.snapshots();
	if (!snaps.empty())
	{
		const auto& latest = snaps.back();
		const int risingStreak = mColonyHistory.crimeRisingStreak(20);
		const bool peakSpike = (latest.maxCrime >= 35 && snaps.size() >= 2 && latest.maxCrime > snaps[snaps.size() - 2].maxCrime);
		if (mCrimeRisingAlertCooldown == 0 && (risingStreak >= 4 || peakSpike))
		{
			MapCoordinate worstPos{{-1, -1}, 0};
			int worstCrime = -1;
			for (const auto* s : mStructureManager.allStructures())
			{
				if (s->crimeRate() > worstCrime)
				{
					worstCrime = s->crimeRate();
					worstPos = s->xyz();
				}
			}
			mNotificationArea.push({
				"Crime Rising",
				"Mean crime is " + std::to_string(latest.meanCrime) + "% (peak " + std::to_string(latest.maxCrime) + "%). Add Police coverage or raise Police priority.",
				worstPos,
				NotificationArea::NotificationType::Warning
			});
			mCrimeRisingAlertCooldown = 10;
		}

		const int foodTurnsLeft = mColonyHistory.estimatedFoodTurnsLeft();
		if (mFoodDrainAlertCooldown == 0 && mColonyHistory.foodDeficitStreak() >= 3 && foodTurnsLeft > 0 && foodTurnsLeft <= 20)
		{
			mNotificationArea.push({
				"Food Reserves Draining",
				"Net food has dropped for 3+ turns (~" + std::to_string(foodTurnsLeft) + " turns left). Check Telemetry [F1].",
				{{-1, -1}, 0},
				NotificationArea::NotificationType::Warning
			});
			mFoodDrainAlertCooldown = 10;
		}

		if (mPowerMarginAlertCooldown == 0 && latest.powerProduction > 0 && latest.powerAvailable > 0 && (latest.powerAvailable * 100 / latest.powerProduction) < 10)
		{
			mNotificationArea.push({
				"Power Margin Tight",
				"Only " + std::to_string(latest.powerAvailable) + " / " + std::to_string(latest.powerProduction) + " spare energy remaining.",
				{{-1, -1}, 0},
				NotificationArea::NotificationType::Warning
			});
			mPowerMarginAlertCooldown = 10;
		}
	}

	if (mAgingWaveAlertCooldown == 0)
	{
		int agingSoonCount = 0;
		int oldestRemaining = 9999;
		MapCoordinate oldestPos{{-1, -1}, 0};
		for (const auto* s : mStructureManager.allStructures())
		{
			if (s->operational() && s->ages())
			{
				const int remaining = s->maxAge() - s->age();
				if (remaining > 10 && remaining <= 25)
				{
					++agingSoonCount;
					if (remaining < oldestRemaining)
					{
						oldestRemaining = remaining;
						oldestPos = s->xyz();
					}
				}
			}
		}
		if (agingSoonCount >= 3)
		{
			mNotificationArea.push({
				"Aging Wave Ahead",
				std::to_string(agingSoonCount) + " structures are within 25 turns of end-of-life (earliest: " + std::to_string(oldestRemaining) + "t).",
				oldestPos,
				NotificationArea::NotificationType::Information
			});
			mAgingWaveAlertCooldown = 12;
		}
	}

	if (!mMineTruckHintShown)
	{
		MineFacility* backedUpMine = nullptr;
		for (auto* mine : mStructureManager.getStructures<MineFacility>())
		{
			if (!mine->operational()) { continue; }
			if (mine->assignedTrucks() > 1)
			{
				mMineTruckHintShown = true;
				backedUpMine = nullptr;
				break;
			}
			const int cap = mine->maxCapacity().total();
			if (!backedUpMine && mine->assignedTrucks() <= 1 && cap > 0 && mine->storage().total() >= (cap * 3) / 4)
			{
				backedUpMine = mine;
			}
		}
		if (backedUpMine)
		{
			mNotificationArea.push({
				"Mine Ore Buffer Backing Up",
				"A mine with 1 truck is filling faster than ore is hauled. To scale mining: build a Warehouse, produce Trucks at a Surface Factory, then open Mine Operations [F1] and click (+) to assign extra trucks.",
				backedUpMine->xyz(),
				NotificationArea::NotificationType::Information
			});
			mMineTruckHintShown = true;
		}
	}

	checkWarehouseCapacity();
	checkSurvivalWarnings();

	mMineOperationsWindow.updateTruckAvailability();

	// Check for Game Over conditions
	if (mPopulationModel.getPopulations().size() <= 0 && mColonyShip.colonistLanders() == 0)
	{
		hideUi();
		mGameOverDialog.show();
	}

	populateRobotMenu();
	populateStructureMenu();

	mMorale.commitMoraleChanges();

	mTurnCount++;
	refreshTutorial();
	recordColonySnapshot();

	mResourceInfoBar.ignoreGlow(false);

	if (!mGameOverDialog.visible())
	{
		autoSave();
	}
}


void MapViewState::recordColonySnapshot()
{
	int maxCrime = 0;
	for (const auto* s : mStructureManager.allStructures())
	{
		if (s->crimeRate() > maxCrime)
		{
			maxCrime = s->crimeRate();
		}
	}

	mColonyHistory.record(ColonySnapshot{
		.turn = mTurnCount,
		.population = mPopulationModel.getPopulations().size(),
		.births = mPopulationModel.birthCount(),
		.deaths = mPopulationModel.deathCount(),
		.morale = mMorale.currentMorale(),
		.meanCrime = mCrimeRateUpdate.meanCrimeRate(),
		.maxCrime = maxCrime,
		.food = mFood,
		.foodCapacity = mStructureManager.totalFoodStorageCapacity(),
		.powerAvailable = mStructureManager.totalEnergyAvailable(),
		.powerProduction = mStructureManager.totalEnergyProduction(),
		.commonMetals = mResourcesCount.resources[0],
		.commonMinerals = mResourcesCount.resources[1],
		.rareMetals = mResourcesCount.resources[2],
		.rareMinerals = mResourcesCount.resources[3],
	});
}


void MapViewState::updateTerraforming()
{
	const int procCount = mStructureManager.operationalCount(StructureID::AtmosphereProcessor);
	const int domeCount = mStructureManager.operationalCount(StructureID::Agridome);
	const bool hasAgi = mResearchTracker.isCompleted(5069);
	const uint32_t roll = static_cast<uint32_t>(mTurnCount) * 2654435761u +
		static_cast<uint32_t>(mTerraforming.mirrorAttempts * 97 + mTerraforming.cometAttempts * 31) +
		static_cast<uint32_t>(mPopulationModel.getPopulations().size()) * 13u + 7u;
	const auto outcome = mTerraforming.evaluateTurn({
		mTurnCount,
		procCount,
		domeCount,
		mResearchEffects.ecoSeedingUnlocked,
		mSpaceProgram.commSats,
		mSpaceProgram.surveySats,
		hasAgi,
		roll,
	});

	if (outcome.missionResolved)
	{
		playSoundEffect(outcome.missionSuccess ? SoundEffect::Discovery : SoundEffect::ColonyEvent);
		mNotificationArea.push({
			outcome.missionTitle,
			outcome.missionMessage,
			{{-1, -1}, 0},
			outcome.missionSuccess ? NotificationArea::NotificationType::Success : NotificationArea::NotificationType::Warning,
		});
	}

	if (const float foodMult = mTerraforming.agridomeFoodMultiplier(); foodMult > 1.0f && domeCount > 0)
	{
		const int bonusFood = static_cast<int>(std::lround(static_cast<float>(domeCount) * 8.0f * (foodMult - 1.0f)));
		if (bonusFood > 0 && mStructureManager.hasCommandCenter())
		{
			auto& cc = mStructureManager.firstCc();
			cc.foodLevel(std::min(cc.foodStorageCapacity(), cc.foodLevel() + bonusFood));
		}
	}

	if (outcome.crossedMilestone > 0)
	{
		mRebelColony.addTerraformingAweBonus(outcome.crossedMilestone);
		playSoundEffect(outcome.justAchievedVictory ? SoundEffect::VictoryFanfare : SoundEffect::Discovery);
		mNotificationArea.push({
			outcome.title,
			outcome.message,
			{{-1, -1}, 0},
			NotificationArea::NotificationType::Success,
		});
	}

	if (outcome.justAchievedVictory)
	{
		const std::string summary =
			"Your colony has transformed the planetary environment into a breathable, "
			"living world on Turn " + std::to_string(mTurnCount) + "!\n\n"
			"Terraforming: 100%   |   Stage: " + std::string{mTerraforming.stageName()} + "\n"
			"Population: " + std::to_string(mPopulationModel.getPopulations().size()) +
			"   |   Morale: " + std::to_string(mMorale.currentMorale()) + "\n"
			"Orbital Mirrors/Sunshades: " + std::to_string(mTerraforming.orbitalMirrors) +
			"   |   Cometary Redirects: " + std::to_string(mTerraforming.cometRedirects);

		mVictoryDialog.setSummary(summary);
		mVictoryDialog.show();
		updateModalActionButtons();
	}
}


void MapViewState::updateRebelColony()
{
	int ccX = 150;
	int ccY = 75;
	if (mStructureManager.hasCommandCenter())
	{
		const auto ccPos = mStructureManager.firstCc().xyz().xy;
		ccX = ccPos.x;
		ccY = ccPos.y;
	}

	const uint32_t roll = static_cast<uint32_t>(mTurnCount) * 2246822519u +
		static_cast<uint32_t>(mPopulationModel.getPopulations().size()) * 3266489917u +
		static_cast<uint32_t>(mMorale.currentMorale()) * 668265263u + 17u;

	const int policeCount = mStructureManager.operationalCount(StructureClass::SurfacePolice) +
		mStructureManager.operationalCount(StructureClass::UndergroundPolice);
	const bool hasStrongPolice = policeCount >= 2 &&
		mCrimeRateUpdate.meanCrimeRate() < 15;

	const auto outcome = mRebelColony.evaluateTurn({
		mTurnCount,
		mDifficulty,
		mPopulationModel.getPopulations().size(),
		mMorale.currentMorale(),
		mCrimeRateUpdate.meanCrimeRate(),
		mTerraforming.stage(),
		ccX,
		ccY,
		hasStrongPolice,
		roll,
	});

	if (outcome.populationToPlayer > 0)
	{
		mPopulationModel.addPopulation({0, 0, outcome.populationToPlayer, 0, 0});
	}
	else if (outcome.populationToPlayer < 0)
	{
		mPopulationModel.removePopulation({0, 0, -outcome.populationToPlayer, 0, 0});
	}

	if (outcome.justReunified)
	{
		if (outcome.reunifiedPopulation > 0)
		{
			mPopulationModel.addPopulation({0, 0, outcome.reunifiedPopulation, 0, 0});
		}
		addRefinedResources(outcome.reunifiedResources);
		updatePlayerResources();
		mColonyEvents.addModifier({"Colony Reunification", 6, 0.0f, 30});
		playSoundEffect(SoundEffect::VictoryFanfare);
		mNotificationArea.push({
			outcome.title,
			outcome.message,
			{{mRebelColony.sectorX, mRebelColony.sectorY}, 0},
			NotificationArea::NotificationType::Success,
		});
		return;
	}

	if (outcome.hostileRaid)
	{
		if (!outcome.raidedResources.isEmpty())
		{
			auto raided = outcome.raidedResources;
			removeRefinedResources(raided);
			updatePlayerResources();
		}
		if (outcome.raidTargetProcessor)
		{
			for (auto* s : mStructureManager.structureList(StructureID::AtmosphereProcessor))
			{
				if (s && s->operational())
				{
					s->integrity(std::max(15, s->integrity() - 25));
					break;
				}
			}
		}
		playSoundEffect(SoundEffect::AlertCritical);
		mNotificationArea.push({
			outcome.title,
			outcome.message,
			{{mRebelColony.sectorX, mRebelColony.sectorY}, 0},
			NotificationArea::NotificationType::Critical,
		});
		return;
	}

	if (!outcome.title.empty())
	{
		playSoundEffect(outcome.justEmerged ? SoundEffect::ColonyEvent : SoundEffect::Discovery);
		mNotificationArea.push({
			outcome.title,
			outcome.message,
			{{mRebelColony.sectorX, mRebelColony.sectorY}, 0},
			outcome.justEmerged ? NotificationArea::NotificationType::Warning : NotificationArea::NotificationType::Information,
		});
	}
}
