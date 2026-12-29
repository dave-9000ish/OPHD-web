#include <libOPHD/Terraforming.h>

#include <NAS2D/Xml/XmlElement.h>
#include <gtest/gtest.h>


TEST(Terraforming, PlanetDefaultsAndMapping)
{
	Terraforming t;
	t.resetForPlanet(TerraformingPlanet::Mars);
	EXPECT_EQ(t.planet, TerraformingPlanet::Mars);
	EXPECT_EQ(t.stage(), 0);
	EXPECT_FALSE(t.isShirtSleeveWorld());
	EXPECT_EQ(Terraforming::planetFromTilesetPath("tsets/mars.png"), TerraformingPlanet::Mars);
	EXPECT_EQ(Terraforming::planetFromTilesetPath("tsets/mercury.png"), TerraformingPlanet::Mercury);
	EXPECT_EQ(Terraforming::planetFromTilesetPath("tsets/ganymede.png"), TerraformingPlanet::Ganymede);
	EXPECT_EQ(Terraforming::mirrorLabel(TerraformingPlanet::Mercury), "Orbital Sunshade");
	EXPECT_EQ(Terraforming::mirrorLabel(TerraformingPlanet::Mars), "Orbital Solar Mirror");
}


TEST(Terraforming, ProgressionAndMilestonesToVictory)
{
	Terraforming t;
	t.resetForPlanet(TerraformingPlanet::Mars);
	t.recordOrbitalMirrorLaunch();
	t.recordCometRedirectLaunch();

	int milestonesHit = 0;
	bool won = false;
	for (int turn = 1; turn <= 300; ++turn)
	{
		const auto out = t.evaluateTurn({turn, 6, 4, true});
		if (out.crossedMilestone > 0) { ++milestonesHit; }
		if (out.justAchievedVictory)
		{
			won = true;
			break;
		}
	}

	EXPECT_TRUE(won);
	EXPECT_TRUE(t.isShirtSleeveWorld());
	EXPECT_EQ(t.stage(), 4);
	EXPECT_EQ(t.moraleBonus(), 15);
	EXPECT_GE(milestonesHit, 4);
}


TEST(Terraforming, XmlRoundTrip)
{
	Terraforming t;
	t.resetForPlanet(TerraformingPlanet::Ganymede);
	t.atmosphere = 42.5f;
	t.temperature = 31.25f;
	t.water = 55.0f;
	t.biomass = 18.75f;
	t.orbitalMirrors = 3;
	t.cometRedirects = 2;
	t.highestMilestoneReached = 25;

	auto* xml = t.serialize();
	Terraforming loaded;
	loaded.deserialize(xml);
	delete xml;

	EXPECT_EQ(loaded.planet, TerraformingPlanet::Ganymede);
	EXPECT_NEAR(loaded.atmosphere, 42.5f, 0.05f);
	EXPECT_NEAR(loaded.temperature, 31.25f, 0.05f);
	EXPECT_NEAR(loaded.water, 55.0f, 0.05f);
	EXPECT_NEAR(loaded.biomass, 18.75f, 0.05f);
	EXPECT_EQ(loaded.orbitalMirrors, 3);
	EXPECT_EQ(loaded.cometRedirects, 2);
	EXPECT_EQ(loaded.highestMilestoneReached, 25);
}


TEST(Terraforming, OrbitalMissionTransitRiskAndXml)
{
	EXPECT_GT(Terraforming::mirrorSuccessChancePct(2, 3, true), Terraforming::mirrorSuccessChancePct(0, 0, false));
	EXPECT_GT(Terraforming::cometSuccessChancePct(2, 3, true), Terraforming::cometSuccessChancePct(0, 0, false));

	Terraforming t;
	t.resetForPlanet(TerraformingPlanet::Mars);
	const float startTemp = t.temperature;
	const float startWater = t.water;

	t.startOrbitalMirrorMission();
	t.startCometRedirectMission();
	EXPECT_FALSE(t.canLaunchOrbitalMirror());
	EXPECT_FALSE(t.canLaunchCometRedirect());
	EXPECT_EQ(t.pendingMirrorTurns, Terraforming::MirrorTransitTurns);
	EXPECT_EQ(t.pendingCometTurns, Terraforming::CometTransitTurns);
	EXPECT_FLOAT_EQ(t.temperature, startTemp);
	EXPECT_FLOAT_EQ(t.water, startWater);

	// Step 3 turns: still in transit
	for (int i = 0; i < Terraforming::MirrorTransitTurns - 1; ++i)
	{
		const auto out = t.evaluateTurn({i + 1, 0, 0, false, 1, 1, false, 0u});
		EXPECT_FALSE(out.missionResolved);
	}
	EXPECT_EQ(t.pendingMirrorTurns, 1);

	// Arrival turn with roll=0 -> guaranteed full mirror success
	const auto mirrorOut = t.evaluateTurn({4, 0, 0, false, 1, 1, false, 0u});
	EXPECT_TRUE(mirrorOut.missionResolved);
	EXPECT_TRUE(mirrorOut.missionSuccess);
	EXPECT_EQ(t.orbitalMirrors, 1);
	EXPECT_TRUE(t.canLaunchOrbitalMirror());
	EXPECT_GT(t.temperature, startTemp);

	// Test XML round-trip of pending mission state
	auto* xml = t.serialize();
	Terraforming loaded;
	loaded.deserialize(xml);
	delete xml;
	EXPECT_EQ(loaded.pendingCometTurns, t.pendingCometTurns);
	EXPECT_EQ(loaded.mirrorAttempts, 1);
	EXPECT_EQ(loaded.cometAttempts, 1);
	EXPECT_FALSE(loaded.lastMissionReport.empty());

	// Comet miss test (roll=99*101 -> r=99 >= max chance)
	loaded.pendingCometTurns = 1;
	const int prevComets = loaded.cometRedirects;
	const auto missOut = loaded.evaluateTurn({8, 0, 0, false, 0, 0, false, 99u * 101u});
	EXPECT_TRUE(missOut.missionResolved);
	EXPECT_FALSE(missOut.missionSuccess);
	EXPECT_EQ(loaded.cometRedirects, prevComets);
	EXPECT_TRUE(loaded.canLaunchCometRedirect());
}


TEST(Terraforming, MoreProcessorsAccelerateTerraforming)
{
	Terraforming t;
	t.resetForPlanet(TerraformingPlanet::Mars);
	t.orbitalMirrors = 2;
	t.cometRedirects = 2;

	const int etaOne = t.estimateTurnsToComplete({0, 1, 2, true});
	const int etaSix = t.estimateTurnsToComplete({0, 6, 2, true});
	const int etaZero = t.estimateTurnsToComplete({0, 0, 0, false});

	EXPECT_GT(etaOne, 200);
	EXPECT_GT(etaSix, 0);
	EXPECT_LT(etaSix, etaOne / 2);
	EXPECT_EQ(etaZero, -1);
}
