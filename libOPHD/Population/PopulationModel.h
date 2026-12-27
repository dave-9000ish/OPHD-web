#pragma once

#include "PopulationTable.h"


class PopulationModel
{
public:
	struct UpdateParameters
	{
		int morale{0};
		int food{0};
		int residences{0};
		int universities{0};
		int nurseries{0};
		int hospitals{0};
		float fertilityBonus{0.0f};
		float mortalityReduction{0.0f};
		int surplusWorkers{0};
		bool enrichedDiet{false};
	};

public:
	static int colonistsPerFood(int populationSize, bool enrichedDiet = false);

	int birthCount() const { return mBirthCount; }
	int deathCount() const { return mDeathCount; }
	int trainedScientistCount() const { return mTrainedScientistCount; }

	const PopulationTable& getPopulations() const;

	void addPopulation(const PopulationTable& population);
	void removePopulation(const PopulationTable& population);

	int update(const UpdateParameters& params);

	void starveRate(float rate) { mStarveRate = rate; }

private:
	PopulationTable spawnRoles(const PopulationTable& growth, const PopulationTable& divisor);
	void spawnPopulation(int morale, int residences, int nurseries, int universities, float fertilityBonus);

	void killRoles(const PopulationTable& divisor);
	void killPopulation(int morale, int nurseries, int hospitals, float mortalityReduction);
	void upskillWorkers(int universities, int surplusWorkers);

	int consumeFood(int food, bool enrichedDiet);


	int mBirthCount{0};
	int mDeathCount{0};
	int mTrainedScientistCount{0};
	int mUpskillProgress{0};

	float mStarveRate{0.5f}; /**< Fraction of population that dies during food shortages. */
	std::size_t mStarveRoleIndex{0};

	PopulationTable mPopulation; /**< Current population. */
	PopulationTable mPopulationGrowth; /**< Population growth table. */
	PopulationTable mPopulationDeath; /**< Population death table. */
};
