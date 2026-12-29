#pragma once

#include "ResearchTracker.h"
#include "Technology.h"
#include "TechnologyCatalog.h"

#include <string>
#include <vector>


struct StorableResources;


struct ResearchEffects
{
	// Upstream Technology::Modifier aggregates
	float maintenanceCostReduction{0.0f};
	float recyclingBonus{0.0f};
	float structureDecayReduction{0.0f};
	float structureCostReduction{0.0f};
	float breakdownReduction{0.0f};
	float populationMoraleBonus{0.0f};
	float populationFertilityBonus{0.0f};
	float populationMortalityReduction{0.0f};
	float agricultureBonus{0.0f};
	float educationBonus{0.0f};
	float smelterEfficiencyBonus{0.0f};

	// Colony-wide upgrades mapped from tech0-1.xml unlock keys and tech IDs
	int commRangeBonus{0};
	int robotCommandBonusPerCenter{0};
	float solarOutputBonus{0.0f};
	float smelterOutputBonus{0.0f};
	float researchSpeedBonus{0.0f};
	float factorySpeedBonus{0.0f};
	int robotLifespanBonus{0};
	bool explorerBotUnlocked{false};
	bool enrichedDiet{false};
	bool recyclingReclamationUnlocked{false};
	bool deepCoreMiningUnlocked{false};
	bool orbitalClimateUnlocked{false};
	bool ecoSeedingUnlocked{false};

	StorableResources applyStructureCost(const StorableResources& baseCost) const;
	StorableResources applyRecyclingBonus(const StorableResources& baseRecycle, const StorableResources& maxCost) const;
	int moraleBonusPoints() const;
	float totalSmelterBonus() const;

	std::vector<std::string> activeBonusSummaries() const;
	static std::string describeTechnologyEffects(const Technology& technology);
};


ResearchEffects computeResearchEffects(const std::vector<Technology>& completedTechnologies);

inline ResearchEffects computeResearchEffects(const TechnologyCatalog& catalog, const ResearchTracker& tracker)
{
	std::vector<Technology> completed;
	completed.reserve(tracker.completedResearch().size());
	for (const auto techId : tracker.completedResearch())
	{
		completed.push_back(catalog.technologyFromId(techId));
	}

	return computeResearchEffects(completed);
}
