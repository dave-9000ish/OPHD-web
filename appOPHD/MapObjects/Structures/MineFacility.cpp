#include "MineFacility.h"

#include "../../Map/Tile.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/EnumIdleReason.h>
#include <libOPHD/StorableResources.h>
#include <libOPHD/MapObjects/OreDeposit.h>
#include <libOPHD/MapObjects/StructureType.h>

#include <algorithm>
#include <stdexcept>


namespace
{
	constexpr int BaseMineProductionRate{10};
	constexpr int DeepCoreProductionRate{6};
	constexpr int BaseMineExtensionTime{10};
	constexpr int DeepCoreExtensionTime{15};
}


MineFacility::MineFacility(Tile& tile) :
	Structure{StructureID::MineFacility, tile},
	mOreDeposit{tile.oreDeposit()}
{
	if (mOreDeposit == nullptr)
	{
		throw std::runtime_error("Mine Facility is located on a Tile with no Ore Deposit.");
	}
}


void MineFacility::maxDepth(int depth)
{
	mMaxDepth = depth;
}


void MineFacility::deepCoreUnlocked(bool unlocked)
{
	mDeepCoreUnlocked = unlocked;
}


bool MineFacility::isDeepCore() const
{
	return mOreDeposit->digDepth() > mMaxDepth;
}


bool MineFacility::nextExtendIsDeepCore() const
{
	return mDeepCoreUnlocked && (mOreDeposit->digDepth() == mMaxDepth);
}


MineFacility::MinePhase MineFacility::phase() const
{
	if (mDigTurnsRemaining > 0)
	{
		return (mDeepCoreUnlocked && mOreDeposit->digDepth() == mMaxDepth)
			? MinePhase::DeepCoreDrilling
			: MinePhase::Extending;
	}
	if (isDeepCore())
	{
		return MinePhase::DeepCoreActive;
	}
	if (mOreDeposit->isExhausted())
	{
		return MinePhase::Exhausted;
	}
	return MinePhase::Operating;
}


bool MineFacility::isAtMaxStorageCapacity() const
{
	return storage() >= maxCapacity();
}


StorableResources MineFacility::maxCapacity() const
{
	const auto oreCapacity = rawOreStorageCapacity();
	return {oreCapacity, oreCapacity, oreCapacity, oreCapacity};
}


StorableResources MineFacility::maxTransferAmounts() const
{
	const auto availableCapacity = maxCapacity() - storage();
	auto maxTransfer = availableCapacity.cap(BaseMineProductionRate);
	return maxTransfer;
}


void MineFacility::think()
{
	if (isNew())
	{
		mOreDeposit->increaseDepth();
	}

	if (forceIdle()) { return; }

	if (mDigTurnsRemaining > 0)
	{
		--mDigTurnsRemaining;

		if (mDigTurnsRemaining == 0)
		{
			mOreDeposit->increaseDepth();
			if (mExtensionCompleteHandler) { mExtensionCompleteHandler(this); }
		}

		return;
	}

	if (isIdle())
	{
		if (!isAtMaxStorageCapacity())
		{
			enable();
		}
	}

	if (mOreDeposit->isExhausted() && !isDeepCore())
	{
		idle(IdleReason::MineExhausted);
		return;
	}

	if (isAtMaxStorageCapacity())
	{
		idle(IdleReason::InternalStorageFull);
		return;
	}

	const auto transferCap = maxTransferAmounts();
	auto extracted = mOreDeposit->extract(transferCap);
	if (isDeepCore())
	{
		const auto remainingSpace = maxCapacity() - storage() - extracted;
		const auto coreCap = remainingSpace.cap(DeepCoreProductionRate);
		for (std::size_t i = 0; i < 4; ++i)
		{
			if (extracted.resources[i] < DeepCoreProductionRate)
			{
				const int draw = std::min(DeepCoreProductionRate - extracted.resources[i], coreCap.resources[i]);
				extracted.resources[i] += std::max(0, draw);
			}
		}
	}
	storage() += extracted;
}


bool MineFacility::canExtend() const
{
	const int effectiveMax = mDeepCoreUnlocked ? (mMaxDepth + 1) : mMaxDepth;
	return isOperable() && (mOreDeposit->digDepth() < effectiveMax) && (mDigTurnsRemaining == 0);
}


void MineFacility::extend()
{
	if (!canExtend()) { return; }
	mDigTurnsRemaining = nextExtendIsDeepCore() ? DeepCoreExtensionTime : BaseMineExtensionTime;
}


bool MineFacility::extending() const
{
	return mDigTurnsRemaining > 0;
}


int MineFacility::digTimeRemaining() const
{
	return mDigTurnsRemaining;
}


int MineFacility::assignedTrucks() const
{
	return mAssignedTrucks;
}


int MineFacility::maxTruckCount() const
{
	return mMaxTruckCount;
}


void MineFacility::addTruck()
{
	mAssignedTrucks = std::clamp(mAssignedTrucks + 1, 1, mMaxTruckCount);
}


void MineFacility::removeTruck()
{
	mAssignedTrucks = std::clamp(mAssignedTrucks - 1, 1, mMaxTruckCount);
}


OreDeposit& MineFacility::oreDeposit()
{
	return *mOreDeposit;
}


const OreDeposit& MineFacility::oreDeposit() const
{
	return *mOreDeposit;
}


void MineFacility::extensionCompleteHandler(ExtensionCompleteDelegate newExtensionCompleteHandler)
{
	mExtensionCompleteHandler = newExtensionCompleteHandler;
}


void MineFacility::assignedTrucks(int count)
{
	mAssignedTrucks = count;
}


void MineFacility::digTimeRemaining(int count)
{
	mDigTurnsRemaining = count;
}
