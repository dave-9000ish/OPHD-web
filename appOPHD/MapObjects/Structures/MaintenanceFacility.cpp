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


void MaintenanceFacility::repairStructures(StructureList& structures)
{
	if (!operational()) { return; }

	if (hasPriorityStructures())
	{
		repairPriorityStructures(structures);
	}

	for (auto* structure : structures)
	{
		repairStructure(structure);
		std::rotate(structures.begin(), structures.begin() + 1, structures.end());
	}
}


bool MaintenanceFacility::canMakeRepairs() const
{
	return (personnelAvailable() && suppliesAvailable());
}


void MaintenanceFacility::moveStructureToBack(StructureList& structures, Structure* structure)
{
	auto it = std::find(structures.begin(), structures.end(), structure);
	if (it != structures.end())
	{
		structures.erase(it);
		structures.push_back(structure);
	}
}


void MaintenanceFacility::repairPriorityStructures(StructureList& structures)
{
	const auto snapshot = mPriorityList;
	for (auto* structure : snapshot)
	{
		if (!canMakeRepairs()) { return; }

		repairStructure(structure);

		moveStructureToBack(structures, structure);

		if (structure->operational() || structure->destroyed())
		{
			removePriorityStructure(structure);
		}
	}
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
			structure->integrity(100);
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
		const int repairThreshold = structure->isRoad() ? 90 : 75;
		if (structure->integrity() >= repairThreshold) { return; }

		--mMaterialsLevel;
		++mAssignedPersonnel;
		structure->integrity(100);

		if (structure->isRoad())
		{
			structure->rebuild();
		}
	}
}


void MaintenanceFacility::think()
{
	mAssignedPersonnel = 0;

	if (mMaterialsLevel >= MaintenanceSuppliesCapacity) { return; }

	const int skipChance = static_cast<int>(std::lround(std::clamp(mMaintenanceCostReduction, 0.0f, 0.50f) * 100.0f));
	const int maxRefills = std::min(2, MaintenanceSuppliesCapacity - mMaterialsLevel);

	for (int i = 0; i < maxRefills; ++i)
	{
		if (mMaterialsLevel >= 5 && resources().resources[0] < 15) { break; }

		StorableResources maintenanceSuppliesCost{1, 1, 0, 0};
		if (!(resources() >= maintenanceSuppliesCost)) { break; }

		if (skipChance > 0 && randomNumber.generate(1, 100) <= skipChance)
		{
			mMaterialsLevel = std::clamp(mMaterialsLevel + 1, 0, MaintenanceSuppliesCapacity);
		}
		else
		{
			removeRefinedResources(maintenanceSuppliesCost);
			if (maintenanceSuppliesCost.isEmpty())
			{
				mMaterialsLevel = std::clamp(mMaterialsLevel + 1, 0, MaintenanceSuppliesCapacity);
			}
		}
	}
}


const StorableResources& MaintenanceFacility::resources()
{
	return *mResources;
}
