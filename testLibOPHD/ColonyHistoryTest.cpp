#include <libOPHD/ColonyHistory.h>

#include <NAS2D/Xml/XmlElement.h>

#include <gtest/gtest.h>

#include <memory>


TEST(ColonyHistoryTest, RecordAndOverwriteSameTurn)
{
	ColonyHistory history;
	EXPECT_TRUE(history.empty());

	history.record(ColonySnapshot{.turn = 1, .population = 10, .morale = 500});
	history.record(ColonySnapshot{.turn = 1, .population = 12, .morale = 520});
	EXPECT_EQ(history.size(), 1u);
	EXPECT_EQ(history.snapshots().back().population, 12);
	EXPECT_EQ(history.snapshots().back().morale, 520);
}


TEST(ColonyHistoryTest, CapsAtMaxSnapshots)
{
	ColonyHistory history;
	for (int t = 1; t <= static_cast<int>(ColonyHistory::MaxSnapshots) + 25; ++t)
	{
		history.record(ColonySnapshot{.turn = t, .population = t});
	}

	EXPECT_EQ(history.size(), ColonyHistory::MaxSnapshots);
	EXPECT_EQ(history.snapshots().front().turn, 26);
	EXPECT_EQ(history.snapshots().back().turn, static_cast<int>(ColonyHistory::MaxSnapshots) + 25);
}


TEST(ColonyHistoryTest, CrimeRisingStreak)
{
	ColonyHistory history;
	history.record(ColonySnapshot{.turn = 1, .meanCrime = 10});
	history.record(ColonySnapshot{.turn = 2, .meanCrime = 14});
	history.record(ColonySnapshot{.turn = 3, .meanCrime = 18});
	history.record(ColonySnapshot{.turn = 4, .meanCrime = 22});
	history.record(ColonySnapshot{.turn = 5, .meanCrime = 26});

	EXPECT_EQ(history.crimeRisingStreak(20), 4);
	EXPECT_EQ(history.crimeRisingStreak(30), 0);
}


TEST(ColonyHistoryTest, FoodDeficitAndTurnsLeft)
{
	ColonyHistory history;
	history.record(ColonySnapshot{.turn = 1, .food = 100});
	history.record(ColonySnapshot{.turn = 2, .food = 90});
	history.record(ColonySnapshot{.turn = 3, .food = 80});
	history.record(ColonySnapshot{.turn = 4, .food = 70});

	EXPECT_EQ(history.foodDeficitStreak(), 3);
	EXPECT_EQ(history.estimatedFoodTurnsLeft(), 7);
}


TEST(ColonyHistoryTest, SerializeDeserializeRoundTrip)
{
	ColonyHistory original;
	original.record(ColonySnapshot{
		.turn = 12,
		.population = 84,
		.births = 2,
		.deaths = 1,
		.morale = 640,
		.meanCrime = 17,
		.maxCrime = 42,
		.food = 310,
		.foodCapacity = 1000,
		.powerAvailable = 15,
		.powerProduction = 120,
		.commonMetals = 55,
		.commonMinerals = 60,
		.rareMetals = 20,
		.rareMinerals = 18,
	});

	std::unique_ptr<NAS2D::Xml::XmlElement> xml{original.serialize()};
	ASSERT_NE(xml, nullptr);

	ColonyHistory restored;
	restored.deserialize(xml.get());
	ASSERT_EQ(restored.size(), 1u);
	const auto& s = restored.snapshots().front();
	EXPECT_EQ(s.turn, 12);
	EXPECT_EQ(s.population, 84);
	EXPECT_EQ(s.births, 2);
	EXPECT_EQ(s.deaths, 1);
	EXPECT_EQ(s.morale, 640);
	EXPECT_EQ(s.meanCrime, 17);
	EXPECT_EQ(s.maxCrime, 42);
	EXPECT_EQ(s.food, 310);
	EXPECT_EQ(s.foodCapacity, 1000);
	EXPECT_EQ(s.powerAvailable, 15);
	EXPECT_EQ(s.powerProduction, 120);
	EXPECT_EQ(s.commonMetals, 55);
	EXPECT_EQ(s.commonMinerals, 60);
	EXPECT_EQ(s.rareMetals, 20);
	EXPECT_EQ(s.rareMinerals, 18);

	// Null safety
	restored.deserialize(nullptr);
	EXPECT_TRUE(restored.empty());
}
