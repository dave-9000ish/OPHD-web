#include <libOPHD/EnumDifficulty.h>
#include <libOPHD/EnumOreDepositYield.h>
#include <libOPHD/MapObjects/OreDeposit.h>

#include <gtest/gtest.h>

#include <set>
#include <tuple>


TEST(OreDeposit, DeterministicYieldForSameLocationDepthAndDifficulty)
{
	const OreDeposit a{OreDepositYield::Medium, {12, 34}, Difficulty::Medium};
	const OreDeposit b{OreDepositYield::Medium, {12, 34}, Difficulty::Medium};

	EXPECT_EQ(a.veinYieldForDepth(0).resources, (std::array<int, 4>{0, 0, 0, 0}));
	EXPECT_EQ(a.veinYieldForDepth(1).resources, b.veinYieldForDepth(1).resources);
	EXPECT_EQ(a.veinYieldForDepth(2).resources, b.veinYieldForDepth(2).resources);
	EXPECT_EQ(a.veinYieldForDepth(3).resources, b.veinYieldForDepth(3).resources);
}


TEST(OreDeposit, CompositionVariesAcrossLocationsAndDepths)
{
	std::set<std::array<int, 4>> depth1Mixes;
	bool sawDepthChange = false;

	for (int x = 1; x <= 20; ++x)
	{
		for (int y = 1; y <= 6; ++y)
		{
			const OreDeposit deposit{OreDepositYield::Medium, {x * 5, y * 7}, Difficulty::Medium};
			const auto d1 = deposit.veinYieldForDepth(1).resources;
			const auto d2 = deposit.veinYieldForDepth(2).resources;
			depth1Mixes.insert(d1);
			if (d1 != d2)
			{
				sawDepthChange = true;
			}
		}
	}

	EXPECT_GE(depth1Mixes.size(), 4u);
	EXPECT_TRUE(sawDepthChange);
}


TEST(OreDeposit, PartialDepletionAllowsContinuedExtractionOfRemainingResources)
{
	OreDeposit deposit{{50, 40, 10, 0}, OreDepositYield::Low, {3, 4}, 1, Difficulty::Medium};
	EXPECT_FALSE(deposit.isExhausted());

	const auto first = deposit.extract({10, 10, 10, 10});
	EXPECT_EQ(first.resources, (std::array<int, 4>{10, 10, 10, 0}));
	EXPECT_FALSE(deposit.isExhausted());

	const auto second = deposit.extract({10, 10, 10, 10});
	EXPECT_EQ(second.resources, (std::array<int, 4>{10, 10, 0, 0}));
	EXPECT_FALSE(deposit.isExhausted());

	const auto rest = deposit.extract({100, 100, 100, 100});
	EXPECT_EQ(rest.resources, (std::array<int, 4>{30, 20, 0, 0}));
	EXPECT_TRUE(deposit.isExhausted());
}


TEST(OreDeposit, DifficultyLeverScalesCommonAndRareYields)
{
	const OreDeposit beginner{OreDepositYield::Medium, {18, 22}, Difficulty::Beginner};
	const OreDeposit easy{OreDepositYield::Medium, {18, 22}, Difficulty::Easy};
	const OreDeposit medium{OreDepositYield::Medium, {18, 22}, Difficulty::Medium};
	const OreDeposit hard{OreDepositYield::Medium, {18, 22}, Difficulty::Hard};

	const auto b = beginner.veinYieldForDepth(1).resources;
	const auto e = easy.veinYieldForDepth(1).resources;
	const auto m = medium.veinYieldForDepth(1).resources;
	const auto h = hard.veinYieldForDepth(1).resources;

	for (std::size_t i = 0; i < 4; ++i)
	{
		EXPECT_GE(b[i], e[i]);
		EXPECT_GE(e[i], m[i]);
		EXPECT_GE(m[i], h[i]);
	}

	EXPECT_GT(b[2], h[2]);
	EXPECT_GT(b[3], h[3]);
}


TEST(OreDeposit, TotalYieldMatchesCumulativeDepthYields)
{
	OreDeposit deposit{OreDepositYield::High, {7, 19}, Difficulty::Medium};
	const auto d1 = deposit.veinYieldForDepth(1);
	const auto d2 = deposit.veinYieldForDepth(2);

	deposit.increaseDepth();
	EXPECT_EQ(deposit.digDepth(), 1);
	EXPECT_EQ(deposit.totalYield().resources, d1.resources);
	EXPECT_EQ(deposit.availableResources().resources, d1.resources);

	deposit.increaseDepth();
	EXPECT_EQ(deposit.digDepth(), 2);
	EXPECT_EQ(deposit.totalYield().resources, (d1 + d2).resources);
	EXPECT_EQ(deposit.availableResources().resources, (d1 + d2).resources);
}
