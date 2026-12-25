#include <libOPHD/ColonyEvents.h>

#include <gtest/gtest.h>


TEST(ColonyEvents, GracePeriodPreventsEarlyEvents)
{
	ColonyEvents events{};
	events.restoreState(0, 0, 0, {}, {});

	const auto outcome = events.evaluateTurn(10, 40, {});
	EXPECT_EQ(outcome.triggered, ColonyEventType::None);
	EXPECT_FALSE(outcome.isWarning);
}


TEST(ColonyEvents, ModifiersMergeTickAndClamp)
{
	ColonyEvents events{};
	events.addModifier({"Survived the Voyage", 4, 0.15f, 2});
	events.addModifier({"Survived the Voyage", 4, 0.15f, 3});
	events.addModifier({"Huge Boost", 30, 0.50f, 1});

	EXPECT_EQ(events.totalMoraleModifier(), 25);
	EXPECT_FLOAT_EQ(events.totalFertilityModifier(), 0.40f);

	events.tickModifiers();
	EXPECT_EQ(events.modifiers().size(), 1u);
	EXPECT_EQ(events.modifiers()[0].turnsRemaining, 2);
	EXPECT_EQ(events.totalMoraleModifier(), 4);
}


TEST(ColonyEvents, CountermeasuresMapFromTechIds)
{
	const auto cm = ColonyEvents::countermeasuresFromTechIds({6020, 6110, 7010, 7020});
	EXPECT_TRUE(cm.solarStormPrediction);
	EXPECT_TRUE(cm.meteorPrediction);
	EXPECT_TRUE(cm.plaguePrediction);
	EXPECT_TRUE(cm.plagueImmunity);
}


TEST(ColonyEvents, NanoImmunologyPreventsPlagueImmediately)
{
	ColonyEvents events{};
	events.restoreState(0, 0, 0, {}, {});

	const auto cm = ColonyEvents::countermeasuresFromTechIds({7020});
	const auto outcome = events.evaluateTurn(30, 70, cm);

	EXPECT_EQ(outcome.triggered, ColonyEventType::PlagueOutbreak);
	EXPECT_TRUE(outcome.prevented);
	EXPECT_FALSE(outcome.isWarning);
	EXPECT_GT(outcome.moraleDelta, 0);
	EXPECT_EQ(events.eventsSurvived(), 1);
}


TEST(ColonyEvents, SolarStormPredictionIncreasesLeadTimeAndMitigatesDamage)
{
	ColonyEvents predicted{};
	predicted.restoreState(0, 0, 0, {}, {});
	const auto cm = ColonyEvents::countermeasuresFromTechIds({6020});
	const auto warn = predicted.evaluateTurn(30, 40, cm);
	EXPECT_EQ(warn.triggered, ColonyEventType::SolarStorm);
	EXPECT_TRUE(warn.isWarning);
	EXPECT_EQ(predicted.pendingEvent().turnsUntilImpact, 3);

	EXPECT_EQ(predicted.evaluateTurn(31, 1, cm).triggered, ColonyEventType::None);
	EXPECT_EQ(predicted.evaluateTurn(32, 1, cm).triggered, ColonyEventType::None);
	const auto mitigated = predicted.evaluateTurn(33, 1, cm);
	EXPECT_EQ(mitigated.triggered, ColonyEventType::SolarStorm);
	EXPECT_TRUE(mitigated.mitigated);

	ColonyEvents unpredicted{};
	unpredicted.restoreState(0, 0, 0, {}, {});
	const auto shortWarn = unpredicted.evaluateTurn(30, 40, {});
	EXPECT_TRUE(shortWarn.isWarning);
	EXPECT_EQ(unpredicted.pendingEvent().turnsUntilImpact, 1);
	const auto fullHit = unpredicted.evaluateTurn(31, 1, {});
	EXPECT_FALSE(fullHit.mitigated);
	EXPECT_GT(fullHit.surfaceDamage, mitigated.surfaceDamage);
}


TEST(ColonyEvents, PositiveDiscoveriesGrantBonuses)
{
	ColonyEvents events{};
	events.restoreState(0, 0, 0, {}, {});
	const auto sci = events.evaluateTurn(25, 5, {});
	EXPECT_EQ(sci.triggered, ColonyEventType::ScientificBreakthrough);
	EXPECT_GT(sci.bonusResearch, 0);

	events.restoreState(0, 0, 0, {}, {});
	const auto ore = events.evaluateTurn(25, 25, {});
	EXPECT_EQ(ore.triggered, ColonyEventType::MineralDiscovery);
	EXPECT_GT(ore.bonusResources, 0);
}


TEST(ColonyEvents, RestoreStateRoundTrip)
{
	ColonyEvents events{};
	events.restoreState(
		7,
		42,
		3,
		PendingColonyEvent{ColonyEventType::DustStorm, 2, true},
		{TransientModifier{"Orbital Milestone", 5, 0.0f, 8}}
	);

	EXPECT_EQ(events.cooldownTurns(), 7);
	EXPECT_EQ(events.lastEventTurn(), 42);
	EXPECT_EQ(events.eventsSurvived(), 3);
	EXPECT_EQ(events.pendingEvent().type, ColonyEventType::DustStorm);
	EXPECT_EQ(events.pendingEvent().turnsUntilImpact, 2);
	EXPECT_EQ(events.totalMoraleModifier(), 5);
}
