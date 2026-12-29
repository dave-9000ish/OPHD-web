#include <libOPHD/RebelColony.h>

#include <NAS2D/Xml/XmlElement.h>
#include <gtest/gtest.h>


TEST(RebelColony, OrganicSchismTriggersOnLowMorale)
{
	RebelColony rebels;
	rebels.reset();
	EXPECT_EQ(rebels.status, RebelStatus::Dormant);

	bool emerged = false;
	for (int turn = 1; turn <= 60; ++turn)
	{
		const auto out = rebels.evaluateTurn({turn, Difficulty::Easy, 80, 220, 10, 0, 100, 50, false, 99u});
		if (out.justEmerged)
		{
			emerged = true;
			EXPECT_TRUE(out.organicSchism);
			EXPECT_LT(out.populationToPlayer, 0);
			break;
		}
	}

	EXPECT_TRUE(emerged);
	EXPECT_EQ(rebels.status, RebelStatus::Active);
	EXPECT_TRUE(rebels.isHostile() || rebels.attitude <= 30);
}


TEST(RebelColony, TradeAidAndPeacefulReunification)
{
	RebelColony rebels;
	rebels.reset();
	rebels.status = RebelStatus::Active;
	rebels.population = 12;
	rebels.attitude = 72;
	rebels.highMoraleStreak = 12;

	StorableResources playerRes{200, 200, 100, 100};
	int playerFood = 400;
	std::string msg;

	EXPECT_TRUE(rebels.sendAidOrProposeTrade(4, 50, 0, 0, playerRes, playerFood, 100, msg));
	EXPECT_EQ(playerFood, 350);
	EXPECT_EQ(rebels.attitude, 82);
	EXPECT_TRUE(rebels.sendAidOrProposeTrade(4, 50, 0, 0, playerRes, playerFood, 101, msg));
	EXPECT_GE(rebels.attitude, 85);

	const auto out = rebels.evaluateTurn({102, Difficulty::Medium, 120, 880, 0, 2, 100, 50, true, 1u});
	EXPECT_TRUE(out.justReunified);
	EXPECT_EQ(rebels.status, RebelStatus::Reunified);
	EXPECT_EQ(out.reunifiedPopulation, 12);
}


TEST(RebelColony, XmlRoundTrip)
{
	RebelColony rebels;
	rebels.reset();
	rebels.status = RebelStatus::Active;
	rebels.foundedTurn = 92;
	rebels.population = 24;
	rebels.attitude = 61;
	rebels.tradesCompleted = 3;
	rebels.sectorX = 248;
	rebels.sectorY = 116;
	rebels.standingOffer = {true, 0, 25, 2, 18, 120};

	auto* xml = rebels.serialize();
	RebelColony loaded;
	loaded.deserialize(xml);
	delete xml;

	EXPECT_EQ(loaded.status, RebelStatus::Active);
	EXPECT_EQ(loaded.foundedTurn, 92);
	EXPECT_EQ(loaded.population, 24);
	EXPECT_EQ(loaded.attitude, 61);
	EXPECT_EQ(loaded.tradesCompleted, 3);
	EXPECT_EQ(loaded.sectorX, 248);
	EXPECT_TRUE(loaded.standingOffer.active);
	EXPECT_EQ(loaded.standingOffer.getAmount, 18);
}
