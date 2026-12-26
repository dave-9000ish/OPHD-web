#include <libOPHD/SpaceProgram.h>

#include <gtest/gtest.h>


TEST(SpaceProgram, InitialStateHasNoSatellitesOrVictory)
{
	const SpaceProgram program{};

	EXPECT_EQ(program.commSats, 0);
	EXPECT_EQ(program.solarPowerSats, 0);
	EXPECT_EQ(program.surveySats, 0);
	EXPECT_EQ(program.totalSatellites(), 0);
	EXPECT_EQ(program.totalLaunches, 0);
	EXPECT_FALSE(program.victoryAchieved);
	EXPECT_EQ(program.victoryTurn, 0);
	EXPECT_FALSE(program.hasGlobalComms());
	EXPECT_FALSE(program.hasFullSatelliteNetwork());
	EXPECT_EQ(program.orbitalEnergyBonus(3), 0);
	EXPECT_EQ(program.surveyMoraleBonus(), 0);
	EXPECT_FALSE(program.canLaunchOrbitalPayload({true, true, true, 100}));
	EXPECT_EQ(SpaceProgram::requiredTechForSatellite(SatelliteType::Commsat), SpaceProgram::TechIdCommsat);
	EXPECT_EQ(SpaceProgram::requiredTechForSatellite(SatelliteType::SolarPowerSat), SpaceProgram::TechIdSolarPowerSat);
	EXPECT_EQ(SpaceProgram::requiredTechForSatellite(SatelliteType::SurveySat), SpaceProgram::TechIdSurveySat);
}


TEST(SpaceProgram, SatelliteLaunchesUpdateCountsAndTotals)
{
	SpaceProgram program{};

	program.recordSatelliteLaunch(SatelliteType::Commsat);
	program.recordSatelliteLaunch(SatelliteType::SolarPowerSat);
	EXPECT_FALSE(program.hasFullSatelliteNetwork());
	program.recordSatelliteLaunch(SatelliteType::SurveySat);
	program.recordSatelliteLaunch(SatelliteType::SolarPowerSat);

	EXPECT_EQ(program.satelliteCount(SatelliteType::Commsat), 1);
	EXPECT_EQ(program.satelliteCount(SatelliteType::SolarPowerSat), 2);
	EXPECT_EQ(program.satelliteCount(SatelliteType::SurveySat), 1);
	EXPECT_EQ(program.totalSatellites(), 4);
	EXPECT_EQ(program.totalLaunches, 4);
	EXPECT_TRUE(program.hasGlobalComms());
	EXPECT_TRUE(program.hasFullSatelliteNetwork());
}


TEST(SpaceProgram, OrbitalEnergyScalesWithReceiversAndCapsAtFourSats)
{
	SpaceProgram program{};

	program.recordSatelliteLaunch(SatelliteType::SolarPowerSat);
	EXPECT_EQ(program.orbitalEnergyBonus(0), 250);
	EXPECT_EQ(program.orbitalEnergyBonus(2), 1250);

	// Negative receiver counts are ignored
	EXPECT_EQ(program.orbitalEnergyBonus(-1), 250);

	// 5 satellites: base scales for all 5, receiver bonus caps at 4
	for (int i = 0; i < 4; ++i)
	{
		program.recordSatelliteLaunch(SatelliteType::SolarPowerSat);
	}
	EXPECT_EQ(program.solarPowerSats, 5);
	EXPECT_EQ(program.orbitalEnergyBonus(2), 5 * 250 + 2 * 4 * 500);
}


TEST(SpaceProgram, SurveyMoraleBonusCapsAtFifteen)
{
	SpaceProgram program{};

	program.recordSatelliteLaunch(SatelliteType::SurveySat);
	EXPECT_EQ(program.surveyMoraleBonus(), 5);

	program.recordSatelliteLaunch(SatelliteType::SurveySat);
	EXPECT_EQ(program.surveyMoraleBonus(), 10);

	program.recordSatelliteLaunch(SatelliteType::SurveySat);
	EXPECT_EQ(program.surveyMoraleBonus(), 15);

	program.recordSatelliteLaunch(SatelliteType::SurveySat);
	EXPECT_EQ(program.surveyMoraleBonus(), 15);
}


TEST(SpaceProgram, PayloadPrerequisitesAndVictoryRecording)
{
	SpaceProgram program{};
	const OrbitalPayloadRequirements allMet{true, true, true, SpaceProgram::MinVictoryPopulation};

	// Missing satellites
	EXPECT_FALSE(program.canLaunchOrbitalPayload(allMet));

	program.recordSatelliteLaunch(SatelliteType::Commsat);
	program.recordSatelliteLaunch(SatelliteType::SolarPowerSat);
	// Still missing SurveySat
	EXPECT_FALSE(program.canLaunchOrbitalPayload(allMet));

	program.recordSatelliteLaunch(SatelliteType::SurveySat);
	EXPECT_TRUE(program.hasFullSatelliteNetwork());

	// Each individual requirement blocks victory
	EXPECT_FALSE(program.canLaunchOrbitalPayload({false, true, true, SpaceProgram::MinVictoryPopulation}));
	EXPECT_FALSE(program.canLaunchOrbitalPayload({true, false, true, SpaceProgram::MinVictoryPopulation}));
	EXPECT_FALSE(program.canLaunchOrbitalPayload({true, true, false, SpaceProgram::MinVictoryPopulation}));
	EXPECT_FALSE(program.canLaunchOrbitalPayload({true, true, true, SpaceProgram::MinVictoryPopulation - 1}));
	EXPECT_TRUE(program.canLaunchOrbitalPayload(allMet));

	program.recordOrbitalPayloadLaunch(284);
	EXPECT_TRUE(program.victoryAchieved);
	EXPECT_EQ(program.victoryTurn, 284);
	EXPECT_EQ(program.totalLaunches, 4);
	EXPECT_FALSE(program.canLaunchOrbitalPayload(allMet));

	// Subsequent recording does not overwrite initial victory turn
	program.recordOrbitalPayloadLaunch(320);
	EXPECT_EQ(program.victoryTurn, 284);
	EXPECT_EQ(program.totalLaunches, 5);
}
