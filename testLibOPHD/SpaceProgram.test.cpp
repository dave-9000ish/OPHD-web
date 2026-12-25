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
	EXPECT_EQ(program.orbitalEnergyBonus(3), 0);
	EXPECT_EQ(program.surveyMoraleBonus(), 0);
	EXPECT_FALSE(program.canLaunchOrbitalPayload(true));
}


TEST(SpaceProgram, SatelliteLaunchesUpdateCountsAndTotals)
{
	SpaceProgram program{};

	program.recordSatelliteLaunch(SatelliteType::Commsat);
	program.recordSatelliteLaunch(SatelliteType::SolarPowerSat);
	program.recordSatelliteLaunch(SatelliteType::SurveySat);
	program.recordSatelliteLaunch(SatelliteType::SolarPowerSat);

	EXPECT_EQ(program.satelliteCount(SatelliteType::Commsat), 1);
	EXPECT_EQ(program.satelliteCount(SatelliteType::SolarPowerSat), 2);
	EXPECT_EQ(program.satelliteCount(SatelliteType::SurveySat), 1);
	EXPECT_EQ(program.totalSatellites(), 4);
	EXPECT_EQ(program.totalLaunches, 4);
	EXPECT_TRUE(program.hasGlobalComms());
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

	EXPECT_FALSE(program.canLaunchOrbitalPayload(false));
	EXPECT_FALSE(program.canLaunchOrbitalPayload(true));

	program.recordSatelliteLaunch(SatelliteType::Commsat);
	EXPECT_FALSE(program.canLaunchOrbitalPayload(false));
	EXPECT_TRUE(program.canLaunchOrbitalPayload(true));

	program.recordOrbitalPayloadLaunch(142);
	EXPECT_TRUE(program.victoryAchieved);
	EXPECT_EQ(program.victoryTurn, 142);
	EXPECT_EQ(program.totalLaunches, 2);
	EXPECT_FALSE(program.canLaunchOrbitalPayload(true));

	// Subsequent recording does not overwrite initial victory turn
	program.recordOrbitalPayloadLaunch(200);
	EXPECT_EQ(program.victoryTurn, 142);
	EXPECT_EQ(program.totalLaunches, 3);
}
