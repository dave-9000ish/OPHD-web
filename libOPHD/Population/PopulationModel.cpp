#include "PopulationModel.h"
#include "Morale.h"

#include "../RandomNumberGenerator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>


namespace
{
	constexpr auto StudentToAdultBase = 150;
	constexpr auto WorkerUpskillThreshold = 35;
	constexpr auto AdultToRetireeBase = 2000;
	constexpr auto MinRetireeGrowthThreshold = 1200; // Prevents retirees for approximately 150 turns

	const std::array MoraleModifierTable {
		MoraleModifier{0, 0, 30, 110},	// Excellent
		MoraleModifier{0, 0, 40, 90},	// Good
		MoraleModifier{0, 0, 50, 70},	// Fair
		MoraleModifier{0, 0, 70, 50},	// Poor
		MoraleModifier{0, 0, 90, 30}	// Terrible
	};


	/**
	 * Convenience function to cast a MoraleLevel enumerator
	 * into an array index.
	 */
	std::size_t moraleIndex(int morale)
	{
		return static_cast<std::size_t>(4 - (std::clamp(morale, 0, 999) / 200));
	}


	void assertNoOverretirement(int retirees, int employable)
	{
		if (retirees > employable)
		{
			throw std::runtime_error("Retiring more people than employable population: Retiring: " + std::to_string(retirees));
		}
	}


	void retireAdults(int toRetire, PopulationTable& population)
	{
		while (toRetire > 0)
		{
			/** Workers retire earlier than scientists. */
			auto& retireRole = (randomNumber.generate(0, 100) <= 45) ? population.scientist : population.worker;

			if (retireRole > 0)
			{
				--retireRole;
				--toRetire;
			}
		}
	}


	int childGrowth(int residences, int nurseries, const PopulationTable& population)
	{
		if (residences <= 0 && nurseries <= 0)
		{
			return 0;
		}
		const int baseGrowth = population.scientist / 4 + population.worker / 2;
		const int nurseryBonusPercent = 15 * std::min(std::max(0, nurseries), 3);
		return (baseGrowth * (100 + nurseryBonusPercent) + 50) / 100;
	}
}


const PopulationTable& PopulationModel::getPopulations() const
{
	return mPopulation;
}


void PopulationModel::addPopulation(const PopulationTable& population)
{
	mPopulation += population;
}

void PopulationModel::removePopulation(const PopulationTable& population)
{
	mPopulation -= population.cap(mPopulation);
}


void PopulationModel::spawnPopulation(int morale, int residences, int nurseries, int universities, float fertilityBonus)
{
	const auto growthChild = childGrowth(residences, nurseries, mPopulation);

	const int clampedUniversities = std::clamp(universities, 0, 3);
	const int convertRate = (clampedUniversities > 0) ? (35 + 5 * clampedUniversities) : 0; // 40%, 45%, 50%
	const int universitySpeedPercent = 100 + 10 * clampedUniversities; // 110%, 120%, 130%
	const int effectiveStudents = (mPopulation.student * universitySpeedPercent + 50) / 100;
	const int growthScientist = (convertRate > 0 && effectiveStudents > 0)
		? std::max(1, (effectiveStudents * convertRate + 50) / 100)
		: 0;
	const int growthWorker = std::max(0, effectiveStudents - growthScientist);

	const int totalAdults = mPopulation.worker + mPopulation.scientist;

	const int baseDivisorChild = MoraleModifierTable[moraleIndex(morale)].fertilityResistance;
	const int divisorChild = std::max(5, static_cast<int>(std::lround(static_cast<float>(baseDivisorChild) / (1.0f + std::max(0.0f, fertilityBonus)))));
	const int divisorStudent = ((std::max(mPopulation.adults(), StudentToAdultBase) / 40) * 3 + 11) * 3;
	const int divisorAdult = ((std::max(mPopulation.adults(), StudentToAdultBase) / 40) * 3 + 26) * 3;
	const int divisorRetiree = (mPopulationGrowth.retiree < MinRetireeGrowthThreshold) ?
		std::numeric_limits<int>::max() : ((std::max(totalAdults, AdultToRetireeBase) / 40) * 3 + 40) * 4;

	const auto newRoles = spawnRoles(
		{ growthChild, mPopulation.child, growthWorker, growthScientist, totalAdults / 10 },
		{ divisorChild, divisorStudent, divisorAdult, divisorAdult, divisorRetiree }
	);

	mBirthCount = newRoles.child;
	mPopulation.child -= newRoles.student;
	mPopulation.student -= (newRoles.worker + newRoles.scientist);

	assertNoOverretirement(newRoles.retiree, mPopulation.employable());
	retireAdults(newRoles.retiree, mPopulation);
}


PopulationTable PopulationModel::spawnRoles(const PopulationTable& growth, const PopulationTable& divisor)
{
	mPopulationGrowth += growth;
	const auto newRoles = mPopulationGrowth / divisor;
	mPopulationGrowth = mPopulationGrowth % divisor;
	mPopulation += newRoles;
	return newRoles;
}


void PopulationModel::killRoles(const PopulationTable& divisor)
{
	mPopulationDeath += mPopulation;

	const auto deaths = (mPopulationDeath / divisor).cap(mPopulation);
	mPopulationDeath = mPopulationDeath % divisor;

	mPopulation -= deaths;
	mDeathCount += deaths.size();

	const auto roleCount = sizeof(PopulationTable) / sizeof(int);
	for (std::size_t role = 0; role < roleCount; ++role)
	{
		if (mPopulation[role] == 0)
		{
			mPopulationDeath[role] = 0;
		}
	}
}


void PopulationModel::killPopulation(int morale, int nurseries, int hospitals, float mortalityReduction)
{
	const auto baseMortalityRate = MoraleModifierTable[moraleIndex(morale)].mortalityResistance;
	const auto mortalityRate = std::max(baseMortalityRate, static_cast<int>(std::lround(static_cast<float>(baseMortalityRate) * (1.0f + std::max(0.0f, mortalityReduction)))));

	const int divisorChild = mortalityRate + (nurseries * 10);
	const int divisorStudent = mortalityRate + (hospitals * 65);
	const int divisorAdult = mortalityRate + 250 + (hospitals * 60);

	killRoles({divisorChild, divisorStudent, divisorAdult * 2 - 50, divisorAdult * 2 + 50, divisorAdult});

	if (mPopulation.child <= 0)
	{
		mPopulationGrowth.student = 0;
	}
	if (mPopulation.student <= 0)
	{
		mPopulationGrowth.worker = 0;
	}
}


void PopulationModel::upskillWorkers(int universities, int surplusWorkers)
{
	if (universities <= 0 || surplusWorkers < 2 || mPopulation.worker <= 0)
	{
		return;
	}

	mUpskillProgress += std::clamp(universities, 1, 3) + (surplusWorkers >= 6 ? 1 : 0);

	while (mUpskillProgress >= WorkerUpskillThreshold && surplusWorkers >= 2 && mPopulation.worker > 0)
	{
		mUpskillProgress -= WorkerUpskillThreshold;
		--mPopulation.worker;
		++mPopulation.scientist;
		--surplusWorkers;
		++mTrainedScientistCount;
	}
}


int PopulationModel::colonistsPerFood(int populationSize, bool enrichedDiet)
{
	int perFood = 10;
	if (populationSize > 120) { perFood = 8; }
	else if (populationSize > 60) { perFood = 9; }
	if (enrichedDiet) { --perFood; }
	return std::max(7, perFood);
}


/**
 * Determine how much food should be consumed and kill off any population that
 * starves.
 *
 * \return	Actual amount of food consumed.
 */
int PopulationModel::consumeFood(int food, bool enrichedDiet)
{
	const int populationPerFood = colonistsPerFood(mPopulation.size(), enrichedDiet);
	const int populationFed = food * populationPerFood;
	const int populationUnfed = mPopulation.size() - populationFed;
	const int minKill = std::clamp(populationUnfed, 0, 1);
	const int populationToKill = std::clamp(static_cast<int>(static_cast<float>(populationUnfed) * mStarveRate), minKill, mPopulation.size());
	mDeathCount += populationToKill;

	for (int i = populationToKill; i > 0; mStarveRoleIndex = (mStarveRoleIndex + 1) % 5)
	{
		if (mPopulation[mStarveRoleIndex] > 0)
		{
			--mPopulation[mStarveRoleIndex];
			--i;
		}
	}

	// Round up food consumption for remaining people
	return (mPopulation.size() + (populationPerFood - 1)) / populationPerFood;
}


/**
 * \return	Actual amount of food consumed.
 */
int PopulationModel::update(const UpdateParameters& paremters)
{
	mBirthCount = 0;
	mDeathCount = 0;
	mTrainedScientistCount = 0;

	spawnPopulation(paremters.morale, paremters.residences, paremters.nurseries, paremters.universities, paremters.fertilityBonus);
	upskillWorkers(paremters.universities, paremters.surplusWorkers);
	killPopulation(paremters.morale, paremters.nurseries, paremters.hospitals, paremters.mortalityReduction);

	return consumeFood(paremters.food, paremters.enrichedDiet);
}
