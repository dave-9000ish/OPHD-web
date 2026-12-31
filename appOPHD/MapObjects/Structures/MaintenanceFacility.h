#pragma once

#include "../Structure.h"

#include <vector>


struct StorableResources;

using StructureList = std::vector<Structure*>;


class MaintenanceFacility : public Structure
{
public:
	MaintenanceFacility(Tile& tile);

	void resources(const StorableResources& resources);
	void maintenanceCostReduction(float reduction) { mMaintenanceCostReduction = reduction; }
	bool suppliesAvailable() const;
	int supplies() const { return mMaterialsLevel; }
	void supplies(int amount);

	int maintenancePersonnel() const;
	void addPersonnel();
	void removePersonnel();
	int personnel() const;
	void personnel(int assigned);
	bool personnelAvailable() const;

	void addPriorityStructure(Structure* structure);
	void removePriorityStructure(Structure* structure);
	bool hasPriorityStructures() const;
	const StructureList& priorityStructures() const { return mPriorityList; }

	void repairStructures(const StructureList& structures);

protected:
	bool canMakeRepairs() const;

	void repairStructure(Structure* structure);

	void think() override;

private:
	const StorableResources& resources();

	int mMaterialsLevel;
	int mMaintenancePersonnel;
	int mAssignedPersonnel;

	StructureList mPriorityList;

	const StorableResources* mResources;
	float mMaintenanceCostReduction{0.0f};
};
