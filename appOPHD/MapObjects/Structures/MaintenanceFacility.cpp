#include "MaintenanceFacility.h"

#include "../../States/MapViewStateHelper.h"

#include <libOPHD/EnumIntegrityLevel.h>
#include <libOPHD/EnumStructureID.h>
#include <libOPHD/EnumDisabledReason.h>
#include <libOPHD/StorableResources.h>

#include <algorithm>
#include <cmath>

#include <libOPHD/RandomNumberGenerator.h>


namespace
{
	constexpr int MaintenanceSuppliesCapacity{25};
	constexpr int MaximumPersonnel{10};
	constexpr int MinimumPersonnel{1};
}


MaintenanceFacility::MaintenanceFacility(Tile& tile) :
	Structure{StructureID::MaintenanceFacility, tile},
	mMaterialsLevel{0},
	mMaintenancePersonnel{MinimumPersonnel},
	mAssignedPersonnel{0},
	mResources{nullptr}
{
}


void MaintenanceFacility::resources(const StorableResources& resources)
{
	mResources = &resources;
}


bool MaintenanceFacility::suppliesAvailable() const
{
	return mMaterialsLevel > 0;
}


void MaintenanceFacility::supplies(int amount)
{
	mMaterialsLevel = std::clamp(amount, 0, MaintenanceSuppliesCapacity);
}


int MaintenanceFacility::maintenancePersonnel() const
{
	return mMaintenancePersonnel;
}


void MaintenanceFacility::addPersonnel()
{
	mMaintenancePersonnel = std::clamp(mMaintenancePersonnel + 1, MinimumPersonnel, MaximumPersonnel);
}


void MaintenanceFacility::removePersonnel()
{
	mMaintenancePersonnel = std::clamp(mMaintenancePersonnel - 1, MinimumPersonnel, MaximumPersonnel);
}


int MaintenanceFacility::personnel() const
{
	return mMaintenancePersonnel;
}


void MaintenanceFacility::personnel(int assigned)
{
	mMaintenancePersonnel = assigned;
}


bool MaintenanceFacility::personnelAvailable() const
{
	return mAssignedPersonnel < mMaintenancePersonnel;
}


void MaintenanceFacility::addPriorityStructure(Structure* structure)
{
	if (std::find(mPriorityList.begin(), mPriorityList.end(), structure) == mPriorityList.end())
	{
		mPriorityList.push_back(structure);
	}
}


void MaintenanceFacility::removePriorityStructure(Structure* structure)
{
	auto it = std::find(mPriorityList.begin(), mPriorityList.end(), structure);
	if (it != mPriorityList.end())
	{
		mPriorityList.erase(it);
	}
}


bool MaintenanceFacility::hasPriorityStructures() const
{
	return !mPriorityList.empty();
}


void MaintenanceFacility::repairStructures(const StructureList& structures)
{
	if (!operational()) { return; }

	// Repairs can change the queue. Visit each target at most once per facility.
	const auto priorities = mPriorityList;
	for (auto* structure : priorities)
	{
		if (!canMakeRepairs()) { return; }
		repairStructure(structure);
		if (structure->isOperable() || structure->destroyed())
		{
			removePriorityStructure(structure);
		}
	}

	for (auto* structure : structures)
	{
		if (!canMakeRepairs()) { return; }
		if (std::ranges::find(priorities, structure) == priorities.end())
		{
			repairStructure(structure);
		}
	}
}


bool MaintenanceFacility::canMakeRepairs() const
{
	return (personnelAvailable() && suppliesAvailable());
}


void MaintenanceFacility::repairStructure(Structure* structure)
{
	if (structure->destroyed() || structure->underConstruction() || !structure->repairable()) { return; }

	if (!canMakeRepairs()) { return; }

	if (structure->disabled() && structure->disabledReason() == DisabledReason::StructuralIntegrity)
	{
		--mMaterialsLevel;
		++mAssignedPersonnel;
		if (structure->integrityLevel() >= IntegrityLevel::Worn)
		{
			structure->completeRepair();
			structure->enable();
		}
		else
		{
			structure->integrity(50);
			addPriorityStructure(structure);
		}
	}
	else if (structure->isOperable())
	{
		const int repairThreshold = 75;
		if (structure->integrity() >= repairThreshold) { return; }

		--mMaterialsLevel;
		++mAssignedPersonnel;
		structure->completeRepair();
	}
}


void MaintenanceFacility::think()
{
	mAssignedPersonnel = 0;

	if (mMaterialsLevel >= MaintenanceSuppliesCapacity) { return; }

	const int skipChance = static_cast<int>(std::lround(std::clamp(mMaintenanceCostReduction, 0.0f, 0.50f) * 100.0f));
	const int maxRefills = std::min(2, MaintenanceSuppliesCapacity - mMaterialsLevel);

	// The colony refreshes its totals only after this facility finishes its turn.
	auto available = resources();
	const StorableResources refillCost{1, 1, 0, 0};
	for (int i = 0; i < maxRefills; ++i)
	{
		if (mMaterialsLevel >= 5 && available.resources[0] < 15) { break; }
		if (!(available >= refillCost)) { break; }

		if (skipChance == 0 || randomNumber.generate(1, 100) > skipChance)
		{
			auto cost = refillCost;
			removeRefinedResources(cost);
			if (!cost.isEmpty()) { break; }
			available -= refillCost;
		}
		++mMaterialsLevel;
	}
}


const StorableResources& MaintenanceFacility::resources()
{
	return *mResources;
}
