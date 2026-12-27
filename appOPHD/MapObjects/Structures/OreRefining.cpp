#include "OreRefining.h"

#include <libOPHD/EnumIdleReason.h>

#include <algorithm>
#include <array>
#include <cmath>


namespace
{
	constexpr int SmeltingMinimumResourcesCount{20};

	std::array<int, 4> OreConversionDivisor{2, 2, 3, 3};
}


OreRefining::OreRefining(StructureID id, Tile& tile) :
	Structure{id, tile}
{
}


int OreRefining::oreConversionDivisor(std::size_t index) const
{
	return OreConversionDivisor.at(index);
}


StorableResources OreRefining::storageCapacities() const
{
	return {
		refinedOreStorageCapacity(),
		refinedOreStorageCapacity(),
		refinedOreStorageCapacity(),
		refinedOreStorageCapacity(),
	};
}


void OreRefining::think()
{
	if (forceIdle()) { return; }

	if (isIdle() && !(storage() >= storageCapacities()))
	{
		enable();
	}

	if (operational())
	{
		updateProduction();
	}
}


void OreRefining::updateProduction()
{
	auto& ore = production();
	auto& stored = storage();
	const int refinedCap = refinedOreStorageCapacity();

	for (size_t i = 0; i < ore.resources.size(); ++i)
	{
		if (stored.resources[i] >= refinedCap)
		{
			continue;
		}

		if (ore.resources[i] >= SmeltingMinimumResourcesCount)
		{
			const int baseOutput = (i == 0) ? 11 : (SmeltingMinimumResourcesCount / OreConversionDivisor[i]);
			const int boostedOutput = (mOutputBonus > 0.0f)
				? std::max(baseOutput, static_cast<int>(std::lround(static_cast<float>(baseOutput) * (1.0f + mOutputBonus))))
				: baseOutput;

			const int freeSpace = refinedCap - stored.resources[i];
			if (boostedOutput <= freeSpace)
			{
				stored.resources[i] += boostedOutput;
				ore.resources[i] -= SmeltingMinimumResourcesCount;
			}
			else
			{
				const int rawConsumed = std::min(ore.resources[i], freeSpace * OreConversionDivisor[i]);
				stored.resources[i] = refinedCap;
				ore.resources[i] -= rawConsumed;
			}
		}
	}

	if (stored >= storageCapacities())
	{
		idle(IdleReason::InternalStorageFull);
	}
}
