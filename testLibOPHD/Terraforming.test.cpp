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
		const auto out = t.evaluateTurn({turn, 5, 4, true});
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
