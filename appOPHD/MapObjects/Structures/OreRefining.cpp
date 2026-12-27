#include "OreRefining.h"

#include <libOPHD/EnumIdleReason.h>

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
	if (isIdle() && storage() < storageCapacities())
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
	StorableResources converted{0};
	auto& ore = production();

	for (size_t i = 0; i < ore.resources.size(); ++i)
	{
		if (ore.resources[i] >= SmeltingMinimumResourcesCount)
		{
			const int baseOutput = (i == 0) ? 11 : (SmeltingMinimumResourcesCount / OreConversionDivisor[i]);
			const int boostedOutput = (mOutputBonus > 0.0f)
				? std::max(baseOutput, static_cast<int>(std::lround(static_cast<float>(baseOutput) * (1.0f + mOutputBonus))))
				: baseOutput;
			converted.resources[i] = boostedOutput;
			ore.resources[i] = ore.resources[i] - SmeltingMinimumResourcesCount;
		}
	}

	auto& stored = storage();
	auto total = stored + converted;
	auto capped = total.cap(refinedOreStorageCapacity());
	auto overflow = total - capped;

	stored = capped;

	if (!overflow.isEmpty())
	{
		StorableResources deconvertedResources{
			overflow.resources[0] * OreConversionDivisor[0],
			overflow.resources[1] * OreConversionDivisor[1],
			overflow.resources[2] * OreConversionDivisor[2],
			overflow.resources[3] * OreConversionDivisor[3]
		};

		ore += deconvertedResources;

		if (ore >= storageCapacities())
		{
			idle(IdleReason::InternalStorageFull);
		}
	}
}
