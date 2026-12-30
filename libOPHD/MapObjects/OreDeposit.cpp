#include "OreDeposit.h"

#include "../EnumOreDepositYield.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>


namespace
{
	const std::map<OreDepositYield, int> BaseYieldTable =
	{
		{OreDepositYield::Low, 800},
		{OreDepositYield::Medium, 1000},
		{OreDepositYield::High, 1250}
	};

	// Geological vein archetypes: percentages of base yield for {CM, CN, RM, RN}
	constexpr std::array<std::array<int, 4>, 6> VeinArchetypes = {{
		{{120, 110, 50, 50}},  // Common-Heavy Seam
		{{135, 90, 45, 55}},   // Common Metals Pocket
		{{90, 135, 55, 45}},   // Common Minerals Pocket
		{{100, 100, 75, 75}},  // Balanced Seam
		{{70, 70, 125, 70}},   // Rare Metals Vein
		{{70, 70, 70, 125}},   // Rare Minerals Vein
	}};

	// Depth 1 favors common/balanced seams; deeper levels shift toward rare-rich veins
	constexpr std::array<std::size_t, 8> ShallowSelection = {0, 0, 1, 2, 3, 3, 4, 5};
	constexpr std::array<std::size_t, 8> DeepSelection = {0, 1, 2, 3, 4, 4, 5, 5};

	std::array<int, 2> difficultyMultipliers(Difficulty difficulty)
	{
		switch (difficulty)
		{
			case Difficulty::Beginner: return {115, 120};
			case Difficulty::Easy: return {105, 110};
			case Difficulty::Medium: return {100, 100};
			case Difficulty::Hard: return {90, 80};
		}
		return {100, 100};
	}
}


OreDeposit::OreDeposit(OreDepositYield yield, NAS2D::Point<int> location, Difficulty difficulty) :
	mYield{yield},
	mLocation{location},
	mDigDepth{0},
	mDifficulty{difficulty}
{
}


OreDeposit::OreDeposit(const StorableResources& availableReserves, OreDepositYield yield, NAS2D::Point<int> location, int digDepth, Difficulty difficulty) :
	mTappedReserves{availableReserves},
	mYield{yield},
	mLocation{location},
	mDigDepth{digDepth},
	mDifficulty{difficulty}
{
}


NAS2D::Point<int> OreDeposit::location() const
{
	return mLocation;
}


Difficulty OreDeposit::difficulty() const
{
	return mDifficulty;
}


StorableResources OreDeposit::veinYieldForDepth(int depth) const
{
	if (depth <= 0)
	{
		return {};
	}

	uint32_t h = static_cast<uint32_t>(mLocation.x) * 73856093u ^
		static_cast<uint32_t>(mLocation.y) * 19349663u ^
		static_cast<uint32_t>(depth) * 83492791u;
	h ^= (h >> 16);
	h *= 0x7feb352du;
	h ^= (h >> 15);

	const auto& table = (depth == 1) ? ShallowSelection : DeepSelection;
	const auto& archetype = VeinArchetypes[table[h & 7u]];
	const int base = BaseYieldTable.at(mYield);
	const auto diffMult = difficultyMultipliers(mDifficulty);

	StorableResources result{};
	for (std::size_t i = 0; i < 4; ++i)
	{
		const int diffPct = (i < 2) ? diffMult[0] : diffMult[1];
		const int raw = (base * archetype[i] * diffPct) / 10000;
		result.resources[i] = std::max(100, ((raw + 5) / 10) * 10);
	}
	return result;
}


/**
 * Increases the depth of the mine.
 *
 * \note	This function only modifies the OreDeposit. It has no knowledge of the
 *			maximum digging depth of a planet and doesn't modify any tiles.
 */
void OreDeposit::increaseDepth()
{
	mDigDepth++;
	mTappedReserves += veinYieldForDepth(mDigDepth);
}


int OreDeposit::digDepth() const
{
	return mDigDepth;
}


OreDepositYield OreDeposit::yield() const
{
	return mYield;
}


StorableResources OreDeposit::totalYield() const
{
	StorableResources total{};
	for (int depth = 1; depth <= mDigDepth; ++depth)
	{
		total += veinYieldForDepth(depth);
	}
	return total;
}


StorableResources OreDeposit::availableResources() const
{
	return mTappedReserves;
}


/**
 * Extracts the specified quantities of Ore from the OreDeposit. If
 * insufficient ore is available, only pulls what's available.
 */
StorableResources OreDeposit::extract(const StorableResources& maxTransfer)
{
	const auto transferAmount = mTappedReserves.cap(maxTransfer);
	mTappedReserves -= transferAmount;

	return transferAmount;
}


bool OreDeposit::isExhausted() const
{
	return mTappedReserves.isEmpty();
}
