#include <libOPHD/Population/PopulationModel.h>
#include <libOPHD/ProductCatalog.h>
#include <libOPHD/SpaceProgram.h>
#include <libOPHD/StorableResources.h>
#include <libOPHD/Technology/ResearchEffects.h>
#include <libOPHD/Technology/Technology.h>
#include <libOPHD/Technology/TechnologyCatalog.h>

#include <NAS2D/Filesystem.h>
#include <NAS2D/Utility.h>
#include <NAS2D/Xml/XmlDocument.h>

#include <gtest/gtest.h>

#include <fstream>
#include <map>
#include <queue>
#include <set>
#include <sstream>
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
	EXPECT_TRUE(effects.enrichedDiet);
	EXPECT_EQ(effects.moraleBonusPoints(), 1);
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
	mega.modifiers.push_back({Technology::Modifier::Modifies::PopulationMorale, 1.0f});
	mega.modifiers.push_back({Technology::Modifier::Modifies::SmelterEfficiency, 1.0f});
	mega.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "Smelter2"});
	mega.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "placeholder_research_speed_upgrade"});
	mega.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "placeholder_research_speed_upgrade"});
	mega.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "placeholder_research_speed_upgrade"});

	const auto effects = computeResearchEffects({mega});
	EXPECT_FLOAT_EQ(effects.maintenanceCostReduction, 0.50f);
	EXPECT_FLOAT_EQ(effects.structureDecayReduction, 0.75f);
	EXPECT_FLOAT_EQ(effects.structureCostReduction, 0.50f);
	EXPECT_FLOAT_EQ(effects.researchSpeedBonus, 0.60f);
	EXPECT_FLOAT_EQ(effects.totalSmelterBonus(), 0.50f);
	EXPECT_EQ(effects.moraleBonusPoints(), 4);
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


TEST(ResearchEffects, NurseryBoostsChildGrowth)
{
	PopulationModel noNurseries;
	noNurseries.addPopulation({0, 0, 20, 10, 0});
	PopulationModel withNurseries;
	withNurseries.addPopulation({0, 0, 20, 10, 0});

	for (int turn = 0; turn < 20; ++turn)
	{
		noNurseries.update({500, 700, 2, 0, 0, 0, 0.0f, 0.0f});
		withNurseries.update({500, 700, 2, 0, 2, 0, 0.0f, 0.0f});
	}

	EXPECT_GT(withNurseries.getPopulations().child, noNurseries.getPopulations().child);
}


TEST(ResearchEffects, HappyColonyGrowsWorkforce)
{
	PopulationModel colony;
	colony.addPopulation({8, 8, 20, 10, 0});

	for (int turn = 0; turn < 180; ++turn)
	{
		colony.update({1000, 750, 3, 1, 1, 1, 0.0f, 0.0f});
	}

	EXPECT_GE(colony.getPopulations().size(), 75);
	EXPECT_GT(colony.getPopulations().worker, 20);
	EXPECT_GT(colony.getPopulations().scientist, 10);
}


TEST(ResearchEffects, UniversityScalesScientistGraduation)
{
	PopulationModel noUni;
	PopulationModel oneUni;
	PopulationModel twoUni;
	noUni.addPopulation({0, 8, 20, 10, 0});
	oneUni.addPopulation({0, 8, 20, 10, 0});
	twoUni.addPopulation({0, 8, 20, 10, 0});

	for (int turn = 0; turn < 50; ++turn)
	{
		noUni.update({750, 1000, 3, 0, 1, 1, 0.0f, 0.0f, 0});
		oneUni.update({750, 1000, 3, 1, 1, 1, 0.0f, 0.0f, 0});
		twoUni.update({750, 1000, 3, 2, 1, 1, 0.0f, 0.0f, 0});
	}

	EXPECT_GT(oneUni.getPopulations().scientist, noUni.getPopulations().scientist);
	EXPECT_GE(twoUni.getPopulations().scientist, oneUni.getPopulations().scientist);
	EXPECT_GT(twoUni.getPopulations().scientist, 10);
}


TEST(ResearchEffects, UniversityUpskillsSurplusWorkersWithoutStarvingColony)
{
	PopulationModel surplus;
	surplus.addPopulation({0, 0, 25, 10, 0});
	int totalTrained = 0;
	for (int turn = 0; turn < 45; ++turn)
	{
		surplus.update({700, 1000, 2, 1, 0, 0, 0.0f, 0.0f, 4});
		totalTrained += surplus.trainedScientistCount();
	}
	EXPECT_GT(totalTrained, 0);
	EXPECT_GT(surplus.getPopulations().scientist, 10);
	EXPECT_LT(surplus.getPopulations().worker, 25);

	PopulationModel tight;
	tight.addPopulation({0, 0, 25, 10, 0});
	for (int turn = 0; turn < 40; ++turn)
	{
		tight.update({700, 1000, 2, 1, 0, 0, 0.0f, 0.0f, 1});
		EXPECT_EQ(tight.trainedScientistCount(), 0);
	}
	EXPECT_LE(tight.getPopulations().scientist, 10);
}


TEST(ResearchEffects, DynamicFoodComplexityScalesWithPopAndTech)
{
	EXPECT_EQ(PopulationModel::colonistsPerFood(50, false), 10);
	EXPECT_EQ(PopulationModel::colonistsPerFood(60, false), 10);
	EXPECT_EQ(PopulationModel::colonistsPerFood(61, false), 9);
	EXPECT_EQ(PopulationModel::colonistsPerFood(120, false), 9);
	EXPECT_EQ(PopulationModel::colonistsPerFood(121, false), 8);
	EXPECT_EQ(PopulationModel::colonistsPerFood(50, true), 9);
	EXPECT_EQ(PopulationModel::colonistsPerFood(100, true), 8);
	EXPECT_EQ(PopulationModel::colonistsPerFood(160, true), 7);

	PopulationModel simple;
	simple.addPopulation({0, 0, 80, 0, 0});
	const int simpleFood = simple.update({600, 1000, 0, 0, 0, 0, 0.0f, 0.0f, 0, false});

	PopulationModel enriched;
	enriched.addPopulation({0, 0, 80, 0, 0});
	const int enrichedFood = enriched.update({600, 1000, 0, 0, 0, 0, 0.0f, 0.0f, 0, true});

	EXPECT_EQ(simpleFood, 9);   // ceil(80 / 9)
	EXPECT_EQ(enrichedFood, 10); // ceil(80 / 8)
	EXPECT_GT(enrichedFood, simpleFood);
}


TEST(ResearchEffects, ProductCatalogRegistersNewLuxuryGoods)
{
	auto& filesystem = NAS2D::Utility<NAS2D::Filesystem>::init<NAS2D::Filesystem>("OutpostHD", "LairWorks");
	filesystem.mount(NAS2D::RealPath{"data"});
	ProductCatalog::init("ProductTypes.xml");

	for (const auto productType : {ProductType::PRODUCT_TOYS, ProductType::PRODUCT_ELECTRONICS, ProductType::PRODUCT_SPORTING_GOODS})
	{
		ASSERT_TRUE(ProductCatalog::has(productType));
		const auto& product = ProductCatalog::get(productType);
		EXPECT_FALSE(product.name.empty());
		EXPECT_EQ(product.storageSpace, 1);
	}
}


TEST(ResearchEffects, NewOverhaulUpgradeTokensApplyAndDescribe)
{
	auto comm = makeTech(1020, "Radio Signal Amplification");
	comm.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "OrbitalCommsLink"});

	auto rcc1 = makeTech(5082, "Cybernetic Teleoperation");
	rcc1.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "RobotCommand1Boost"});

	auto astro = makeTech(6000, "Astrophysics");
	astro.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "AstrophysicsResearch"});

	auto expert = makeTech(5081, "Autonomous Expert Systems");
	expert.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "ExpertSystemsResearch"});

	auto solar = makeTech(6010, "Solar Physics");
	solar.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "SolarPhysicsBoost"});

	auto humanoid = makeTech(5070, "Humanoid Workers");
	humanoid.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "HumanoidAutomation"});

	auto agi = makeTech(5069, "Artificial General Intelligence");
	agi.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "AgiColonyOptimization"});

	const auto effects = computeResearchEffects({comm, rcc1, astro, expert, solar, humanoid, agi});
	EXPECT_EQ(effects.commRangeBonus, 2);
	EXPECT_EQ(effects.robotCommandBonusPerCenter, 2);
	EXPECT_FLOAT_EQ(effects.researchSpeedBonus, 0.25f);
	EXPECT_FLOAT_EQ(effects.factorySpeedBonus, 0.30f);
	EXPECT_FLOAT_EQ(effects.solarOutputBonus, 0.10f);

	EXPECT_NE(ResearchEffects::describeTechnologyEffects(agi).find("Lab Speed +15%"), std::string::npos);
	EXPECT_NE(ResearchEffects::describeTechnologyEffects(solar).find("Solar Panel Output +10%"), std::string::npos);
}


TEST(TechTreeOverhaul, FullCatalogIntegrityAndVictoryClosure)
{
	std::ifstream file{"data/tech0-1.xml"};
	ASSERT_TRUE(file.is_open()) << "Could not open data/tech0-1.xml";
	std::ostringstream buffer;
	buffer << file.rdbuf();
	const std::string xmlText = buffer.str();

	NAS2D::Xml::XmlDocument doc;
	doc.parse(xmlText.c_str());
	ASSERT_FALSE(doc.error()) << doc.errorDesc();

	TechnologyCatalog catalog{doc};
	std::map<int, const Technology*> byId;
	std::map<int, std::string> catById;
	std::size_t categoryCount = 0;

	for (const auto& category : catalog.categories())
	{
		++categoryCount;
		for (const auto& tech : category.technologies)
		{
			EXPECT_TRUE(byId.emplace(tech.id, &tech).second) << "Duplicate tech ID: " << tech.id;
			catById.emplace(tech.id, category.name);
			EXPECT_GE(tech.cost, 50) << "Tech cost too low for " << tech.id;
			EXPECT_FALSE(tech.description.empty()) << "Missing description for " << tech.id;
			EXPECT_EQ(tech.name.find("Oribtal"), std::string::npos);
			EXPECT_EQ(tech.description.find("egineers"), std::string::npos);
			EXPECT_EQ(tech.description.find("ruidmentary"), std::string::npos);
			EXPECT_EQ(tech.description.find("Aritficial"), std::string::npos);
			EXPECT_EQ(tech.description.find("Offpsring"), std::string::npos);
		}
	}

	EXPECT_EQ(categoryCount, 6u);
	EXPECT_EQ(byId.size(), 64u);

	// Topological sort to prove DAG has no missing prereqs and no cycles
	std::map<int, int> indegree;
	std::map<int, std::vector<int>> adj;
	for (const auto& [id, tech] : byId)
	{
		indegree.emplace(id, 0);
	}
	for (const auto& [id, tech] : byId)
	{
		for (const int req : tech->requiredTechnologies)
		{
			ASSERT_TRUE(byId.contains(req)) << "Missing prerequisite " << req << " for " << id;
			adj[req].push_back(id);
			++indegree[id];
		}
	}
	std::queue<int> q;
	for (const auto& [id, deg] : indegree)
	{
		if (deg == 0) { q.push(id); }
	}
	std::size_t visited = 0;
	while (!q.empty())
	{
		const int cur = q.front();
		q.pop();
		++visited;
		for (const int next : adj[cur])
		{
			if (--indegree[next] == 0) { q.push(next); }
		}
	}
	EXPECT_EQ(visited, byId.size()) << "Cycle detected in tech tree!";

	// Helper to gather transitive prerequisite closure
	const auto closure = [&](int rootId) {
		std::set<int> seen;
		std::queue<int> bfs;
		bfs.push(rootId);
		seen.insert(rootId);
		while (!bfs.empty())
		{
			const int cur = bfs.front();
			bfs.pop();
			for (const int req : byId.at(cur)->requiredTechnologies)
			{
				if (seen.insert(req).second)
				{
					bfs.push(req);
				}
			}
		}
		return seen;
	};

	// Hot Laboratory unlock (1100) and all its prerequisites must be Standard Lab (no soft-lock)
	const auto hotLabClosure = closure(1100);
	for (const int id : hotLabClosure)
	{
		EXPECT_EQ(byId.at(id)->labType, LabType::Standard) << "Soft-lock: tech " << id << " requires Hot Lab";
	}

	// Mass Driver closure: >= 25 techs across >= 5 categories
	const auto massDriverClosure = closure(SpaceProgram::TechIdMassDriver);
	std::set<std::string> mdCats;
	for (const int id : massDriverClosure) { mdCats.insert(catById.at(id)); }
	EXPECT_GE(massDriverClosure.size(), 25u);
	EXPECT_GE(mdCats.size(), 5u);

	// Orbital Colony Architecture closure: >= 35 techs across all 6 categories
	const auto victoryClosure = closure(SpaceProgram::TechIdOrbitalArchitecture);
	std::set<std::string> vCats;
	for (const int id : victoryClosure) { vCats.insert(catById.at(id)); }
	EXPECT_GE(victoryClosure.size(), 35u);
	EXPECT_EQ(vCats.size(), 6u);
}


TEST(ResearchEffects, WasteReclamationAndDeepCoreMiningUnlockAndDescribe)
{
	auto reclaim = makeTech(3055, "Closed-Loop Waste Reclamation");
	reclaim.modifiers.push_back({Technology::Modifier::Modifies::RecyclingEfficiency, 0.05f});
	reclaim.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "RecyclingReclamation"});

	auto deepCore = makeTech(4020, "Deep Core Mining");
	deepCore.unlocks.push_back({Technology::Unlock::Unlocks::Structure, "DeepCoreMining"});

	const auto effects = computeResearchEffects({reclaim, deepCore});
	EXPECT_TRUE(effects.recyclingReclamationUnlocked);
	EXPECT_TRUE(effects.deepCoreMiningUnlocked);
	EXPECT_FLOAT_EQ(effects.recyclingBonus, 0.05f);

	EXPECT_NE(ResearchEffects::describeTechnologyEffects(reclaim).find("Waste Reclamation"), std::string::npos);
	EXPECT_NE(ResearchEffects::describeTechnologyEffects(deepCore).find("Deep Core Mining"), std::string::npos);

	const auto summaries = effects.activeBonusSummaries();
	bool foundReclaim = false;
	bool foundDeepCore = false;
	for (const auto& line : summaries)
	{
		if (line.find("Waste Reclamation") != std::string::npos) { foundReclaim = true; }
		if (line.find("Deep Core Mining") != std::string::npos) { foundDeepCore = true; }
	}
	EXPECT_TRUE(foundReclaim);
	EXPECT_TRUE(foundDeepCore);
}
