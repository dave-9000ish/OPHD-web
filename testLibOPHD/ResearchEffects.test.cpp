#include <libOPHD/Population/PopulationModel.h>
#include <libOPHD/StorableResources.h>
#include <libOPHD/Technology/ResearchEffects.h>
#include <libOPHD/Technology/Technology.h>

#include <gtest/gtest.h>

#include <string>
#include <utility>


namespace
{
	Technology makeTech(int id, std::string name)
	{
		Technology tech{};
		tech.id = id;
		tech.name = std::move(name);
		return tech;
	}
}


TEST(ResearchEffects, EmptyListHasNoBonuses)
{
	const auto effects = computeResearchEffects({});

	EXPECT_FLOAT_EQ(effects.maintenanceCostReduction, 0.0f);
	EXPECT_FLOAT_EQ(effects.recyclingBonus, 0.0f);
	EXPECT_FLOAT_EQ(effects.structureDecayReduction, 0.0f);
	EXPECT_FLOAT_EQ(effects.structureCostReduction, 0.0f);
	EXPECT_FLOAT_EQ(effects.breakdownReduction, 0.0f);
	EXPECT_FLOAT_EQ(effects.populationMoraleBonus, 0.0f);
	EXPECT_FLOAT_EQ(effects.populationFertilityBonus, 0.0f);
	EXPECT_FLOAT_EQ(effects.populationMortalityReduction, 0.0f);
	EXPECT_EQ(effects.commRangeBonus, 0);
	EXPECT_EQ(effects.robotCommandBonusPerCenter, 0);
	EXPECT_FLOAT_EQ(effects.solarOutputBonus, 0.0f);
	EXPECT_FLOAT_EQ(effects.totalSmelterBonus(), 0.0f);
	EXPECT_TRUE(effects.activeBonusSummaries().empty());
}


TEST(ResearchEffects, StacksModifiersAndUpgrades)
{
	auto comm2 = makeTech(1000, "Communications");
	comm2.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "CommTower2"});

	auto comm3 = makeTech(1010, "Harsh Env Signal Processing");
	comm3.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "CommTower3"});

	auto maint1 = makeTech(3040, "Plasma Spray");
	maint1.modifiers.push_back({Technology::Modifier::Modifies::MaintenanceCost, 0.05f});

	auto maint2 = makeTech(3060, "Plasma Electrolytic Oxidation");
	maint2.modifiers.push_back({Technology::Modifier::Modifies::MaintenanceCost, 0.05f});

	auto recycle = makeTech(3050, "Plasma Gasification");
	recycle.modifiers.push_back({Technology::Modifier::Modifies::RecyclingEfficiency, 0.05f});

	auto decay = makeTech(3070, "Plasma Polymerization");
	decay.modifiers.push_back({Technology::Modifier::Modifies::StructureDecay, 0.10f});

	auto cost = makeTech(5000, "Xeno Electronics");
	cost.modifiers.push_back({Technology::Modifier::Modifies::StructureCost, 0.01f});

	auto breakdown = makeTech(5040, "Self-Repairing Circuits");
	breakdown.modifiers.push_back({Technology::Modifier::Modifies::BreakdownRate, 0.20f});

	auto solar = makeTech(3300, "Photovoltaic Cells");
	solar.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "SolarPanel2"});

	auto smelter = makeTech(3230, "Smelter Mark II");
	smelter.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "Smelter2"});

	auto rcc2 = makeTech(5055, "Advanced Computer Guidance");
	rcc2.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "RobotCommand2"});

	auto eff = makeTech(5003, "Efficiency Engineering");
	eff.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "placeholder_factory_production_upgrade"});

	auto res = makeTech(5004, "Researcher Optimization");
	res.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "placeholder_research_speed_upgrade"});

	auto admin = makeTech(5005, "Administration Facility");

	auto offspring = makeTech(7060, "Offspring Enhancement");
	offspring.modifiers.push_back({Technology::Modifier::Modifies::PopulationFertility, 0.10f});
	offspring.modifiers.push_back({Technology::Modifier::Modifies::PopulationMorale, 0.02f});
	offspring.modifiers.push_back({Technology::Modifier::Modifies::PopulationMortality, 0.02f});

	const auto effects = computeResearchEffects({comm2, comm3, maint1, maint2, recycle, decay, cost, breakdown, solar, smelter, rcc2, eff, res, admin, offspring});
	EXPECT_EQ(effects.commRangeBonus, 8);
	EXPECT_FLOAT_EQ(effects.maintenanceCostReduction, 0.10f);
	EXPECT_FLOAT_EQ(effects.recyclingBonus, 0.05f);
	EXPECT_FLOAT_EQ(effects.structureDecayReduction, 0.10f);
	EXPECT_FLOAT_EQ(effects.structureCostReduction, 0.01f);
	EXPECT_FLOAT_EQ(effects.breakdownReduction, 0.20f);
	EXPECT_FLOAT_EQ(effects.solarOutputBonus, 0.25f);
	EXPECT_FLOAT_EQ(effects.totalSmelterBonus(), 0.25f);
	EXPECT_EQ(effects.robotCommandBonusPerCenter, 5);
	EXPECT_FLOAT_EQ(effects.researchSpeedBonus, 0.35f);
	EXPECT_FLOAT_EQ(effects.factorySpeedBonus, 0.35f);
	EXPECT_EQ(effects.moraleBonusPoints(), 2);
	EXPECT_FLOAT_EQ(effects.populationFertilityBonus, 0.10f);
	EXPECT_FLOAT_EQ(effects.populationMortalityReduction, 0.02f);
	EXPECT_FALSE(effects.activeBonusSummaries().empty());
}


TEST(ResearchEffects, ClampsExcessiveModifiers)
{
	auto mega = makeTech(9999, "Mega Tech");
	mega.modifiers.push_back({Technology::Modifier::Modifies::MaintenanceCost, 2.0f});
	mega.modifiers.push_back({Technology::Modifier::Modifies::StructureDecay, 2.0f});
	mega.modifiers.push_back({Technology::Modifier::Modifies::StructureCost, 2.0f});

	const auto effects = computeResearchEffects({mega});
	EXPECT_FLOAT_EQ(effects.maintenanceCostReduction, 0.50f);
	EXPECT_FLOAT_EQ(effects.structureDecayReduction, 0.75f);
	EXPECT_FLOAT_EQ(effects.structureCostReduction, 0.50f);
}


TEST(ResearchEffects, ApplyStructureCostPreservesZeroAndMinOne)
{
	ResearchEffects effects;
	effects.structureCostReduction = 0.50f;

	const StorableResources base{10, 1, 0, 20};
	const auto adjusted = effects.applyStructureCost(base);

	EXPECT_EQ(adjusted.resources[0], 5);
	EXPECT_EQ(adjusted.resources[1], 1);
	EXPECT_EQ(adjusted.resources[2], 0);
	EXPECT_EQ(adjusted.resources[3], 10);
}


TEST(ResearchEffects, ApplyRecyclingBonusCapsAtBuildCost)
{
	ResearchEffects effects;
	effects.recyclingBonus = 0.25f;

	const StorableResources buildCost{10, 10, 10, 0};
	const StorableResources baseRecycle{9, 6, 4, 0};
	const auto adjusted = effects.applyRecyclingBonus(baseRecycle, buildCost);

	EXPECT_EQ(adjusted.resources[0], 10);
	EXPECT_EQ(adjusted.resources[1], 8);
	EXPECT_EQ(adjusted.resources[2], 5);
	EXPECT_EQ(adjusted.resources[3], 0);
}


TEST(ResearchEffects, DescribeTechnologyEffectsFormatsLines)
{
	auto offspring = makeTech(7060, "Offspring Enhancement");
	offspring.modifiers.push_back({Technology::Modifier::Modifies::PopulationFertility, 0.10f});
	offspring.modifiers.push_back({Technology::Modifier::Modifies::PopulationMorale, 0.02f});
	offspring.modifiers.push_back({Technology::Modifier::Modifies::PopulationMortality, 0.02f});

	const auto desc = ResearchEffects::describeTechnologyEffects(offspring);
	EXPECT_NE(desc.find("Effects:"), std::string::npos);
	EXPECT_NE(desc.find("Population Fertility"), std::string::npos);
	EXPECT_NE(desc.find("Colony Morale"), std::string::npos);
	EXPECT_NE(desc.find("Population Mortality"), std::string::npos);
}


TEST(ResearchEffects, PopulationModelAcceptsFertilityAndMortalityModifiers)
{
	PopulationModel baseline;
	baseline.addPopulation({0, 0, 50, 50, 0});
	PopulationModel boosted;
	boosted.addPopulation({0, 0, 50, 50, 0});

	for (int turn = 0; turn < 10; ++turn)
	{
		baseline.update({500, 1000, 10, 0, 0, 0, 0.0f, 0.0f});
		boosted.update({500, 1000, 10, 0, 0, 0, 0.50f, 0.50f});
	}

	EXPECT_GE(boosted.getPopulations().child, baseline.getPopulations().child);
}
