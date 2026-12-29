#include "ResearchEffects.h"

#include "Technology.h"
#include "../StorableResources.h"

#include <algorithm>
#include <cmath>
#include <sstream>


namespace
{
	constexpr int AdministrationFacilityTechId = 5005;

	int toPercent(float value)
	{
		return static_cast<int>(std::lround(value * 100.0f));
	}


	std::string formatPercentLine(const std::string& label, float value, bool negative)
	{
		const int pct = toPercent(value);
		return label + ": " + (negative ? "-" : "+") + std::to_string(pct) + "%";
	}


	void applyModifier(ResearchEffects& effects, const Technology::Modifier& modifier)
	{
		switch (modifier.modifies)
		{
		case Technology::Modifier::Modifies::AgricultureEfficiency:
			effects.agricultureBonus += modifier.value;
			break;
		case Technology::Modifier::Modifies::BreakdownRate:
			effects.breakdownReduction += modifier.value;
			break;
		case Technology::Modifier::Modifies::EducationEfficiency:
			effects.educationBonus += modifier.value;
			break;
		case Technology::Modifier::Modifies::MaintenanceCost:
			effects.maintenanceCostReduction += modifier.value;
			break;
		case Technology::Modifier::Modifies::PopulationFertility:
			effects.populationFertilityBonus += modifier.value;
			break;
		case Technology::Modifier::Modifies::PopulationMorale:
			effects.populationMoraleBonus += modifier.value;
			break;
		case Technology::Modifier::Modifies::PopulationMortality:
			effects.populationMortalityReduction += modifier.value;
			break;
		case Technology::Modifier::Modifies::RecyclingEfficiency:
			effects.recyclingBonus += modifier.value;
			break;
		case Technology::Modifier::Modifies::SmelterEfficiency:
			effects.smelterEfficiencyBonus += modifier.value;
			break;
		case Technology::Modifier::Modifies::StructureCost:
			effects.structureCostReduction += modifier.value;
			break;
		case Technology::Modifier::Modifies::StructureDecay:
			effects.structureDecayReduction += modifier.value;
			break;
		}
	}


	void applyUnlockUpgrade(ResearchEffects& effects, const Technology::Unlock& unlock)
	{
		if (unlock.value == "CommTower2")
		{
			effects.commRangeBonus += 3;
		}
		else if (unlock.value == "CommTower3")
		{
			effects.commRangeBonus += 5;
		}
		else if (unlock.value == "OrbitalCommsLink")
		{
			effects.commRangeBonus += 2;
		}
		else if (unlock.value == "RobotCommand1Boost")
		{
			effects.robotCommandBonusPerCenter += 2;
		}
		else if (unlock.value == "RobotCommand2")
		{
			effects.robotCommandBonusPerCenter += 5;
		}
		else if (unlock.value == "SolarPhysicsBoost")
		{
			effects.solarOutputBonus += 0.10f;
		}
		else if (unlock.value == "SolarPanel2")
		{
			effects.solarOutputBonus += 0.25f;
		}
		else if (unlock.value == "Smelter2")
		{
			effects.smelterOutputBonus += 0.25f;
		}
		else if (unlock.value == "AstrophysicsResearch" || unlock.value == "ExpertSystemsResearch")
		{
			effects.researchSpeedBonus += 0.05f;
		}
		else if (unlock.value == "HumanoidAutomation")
		{
			effects.factorySpeedBonus += 0.15f;
		}
		else if (unlock.value == "AgiColonyOptimization")
		{
			effects.researchSpeedBonus += 0.15f;
			effects.factorySpeedBonus += 0.15f;
		}
		else if (unlock.value == "placeholder_research_speed_upgrade")
		{
			effects.researchSpeedBonus += 0.25f;
		}
		else if (unlock.value == "placeholder_factory_production_upgrade")
		{
			effects.factorySpeedBonus += 0.25f;
		}
		else if (unlock.value == "placeholder_faster_robots" || unlock.value == "placeholder_robots_work_faster")
		{
			effects.robotLifespanBonus += 40;
		}
		else if (unlock.value == "RID_EXPLORER_BOT")
		{
			effects.explorerBotUnlocked = true;
			effects.commRangeBonus += 2;
			effects.robotLifespanBonus += 25;
		}
		else if (unlock.value == "RecyclingReclamation")
		{
			effects.recyclingReclamationUnlocked = true;
		}
		else if (unlock.value == "DeepCoreMining")
		{
			effects.deepCoreMiningUnlocked = true;
		}
		else if (unlock.value == "OrbitalClimateMissions")
		{
			effects.orbitalClimateUnlocked = true;
		}
		else if (unlock.value == "PlanetaryEcoSeeding")
		{
			effects.ecoSeedingUnlocked = true;
		}
	}


	void clampEffects(ResearchEffects& effects)
	{
		effects.maintenanceCostReduction = std::clamp(effects.maintenanceCostReduction, 0.0f, 0.50f);
		effects.recyclingBonus = std::clamp(effects.recyclingBonus, 0.0f, 0.50f);
		effects.structureDecayReduction = std::clamp(effects.structureDecayReduction, 0.0f, 0.75f);
		effects.structureCostReduction = std::clamp(effects.structureCostReduction, 0.0f, 0.50f);
		effects.breakdownReduction = std::clamp(effects.breakdownReduction, 0.0f, 0.75f);
		effects.populationMoraleBonus = std::clamp(effects.populationMoraleBonus, 0.0f, 0.50f);
		effects.populationFertilityBonus = std::clamp(effects.populationFertilityBonus, 0.0f, 0.50f);
		effects.populationMortalityReduction = std::clamp(effects.populationMortalityReduction, 0.0f, 0.50f);
		effects.agricultureBonus = std::clamp(effects.agricultureBonus, 0.0f, 0.50f);
		effects.educationBonus = std::clamp(effects.educationBonus, 0.0f, 0.50f);
		effects.smelterEfficiencyBonus = std::clamp(effects.smelterEfficiencyBonus, 0.0f, 0.75f);
		effects.solarOutputBonus = std::clamp(effects.solarOutputBonus, 0.0f, 1.00f);
		effects.smelterOutputBonus = std::clamp(effects.smelterOutputBonus, 0.0f, 1.00f);
		effects.researchSpeedBonus = std::clamp(effects.researchSpeedBonus, 0.0f, 0.60f);
		effects.factorySpeedBonus = std::clamp(effects.factorySpeedBonus, 0.0f, 1.00f);
	}


	std::string describeSingleModifier(const Technology::Modifier& modifier)
	{
		switch (modifier.modifies)
		{
		case Technology::Modifier::Modifies::AgricultureEfficiency:
			return formatPercentLine("Agriculture Efficiency", modifier.value, false);
		case Technology::Modifier::Modifies::BreakdownRate:
			return formatPercentLine("Breakdown / Collapse Risk", modifier.value, true);
		case Technology::Modifier::Modifies::EducationEfficiency:
			return formatPercentLine("Education Efficiency", modifier.value, false);
		case Technology::Modifier::Modifies::MaintenanceCost:
			return formatPercentLine("Maintenance Cost", modifier.value, true);
		case Technology::Modifier::Modifies::PopulationFertility:
			return formatPercentLine("Population Fertility", modifier.value, false);
		case Technology::Modifier::Modifies::PopulationMorale:
			return formatPercentLine("Colony Morale", modifier.value, false);
		case Technology::Modifier::Modifies::PopulationMortality:
			return formatPercentLine("Population Mortality", modifier.value, true);
		case Technology::Modifier::Modifies::RecyclingEfficiency:
			return formatPercentLine("Recycling Return", modifier.value, false);
		case Technology::Modifier::Modifies::SmelterEfficiency:
			return formatPercentLine("Smelter Output", modifier.value, false);
		case Technology::Modifier::Modifies::StructureCost:
			return formatPercentLine("Structure Build Cost", modifier.value, true);
		case Technology::Modifier::Modifies::StructureDecay:
			return formatPercentLine("Structure Decay", modifier.value, true);
		}
		return {};
	}


	std::string describeSingleUnlock(const Technology::Unlock& unlock)
	{
		if (unlock.value == "HotLaboratory") { return "Unlocks Hot Laboratory (Surface Research)"; }
		if (unlock.value == "Recycling") { return "Unlocks Recycling Facility (Biowaste Processing)"; }
		if (unlock.value == "MedicalCenter") { return "Unlocks Medical Center (Underground)"; }
		if (unlock.value == "RecreationCenter") { return "Unlocks Recreation Center (Underground)"; }
		if (unlock.value == "Nursery") { return "Unlocks Nursery (Underground)"; }
		if (unlock.value == "University") { return "Unlocks University (Underground)"; }
		if (unlock.value == "Commercial") { return "Unlocks Commercial District (Underground)"; }
		if (unlock.value == "MassDriver") { return "Unlocks Electromagnetic Mass Driver (Surface Spaceport)"; }
		if (unlock.value == "FusionReactor") { return "Unlocks Fusion Reactor"; }
		if (unlock.value == "SolarPlant") { return "Unlocks Solar Powersat Receiver Array"; }
		if (unlock.value == "Commsat") { return "Unlocks Commsat Launch (Space Ports)"; }
		if (unlock.value == "SolarPowerSat") { return "Unlocks Solar PowerSat Launch (Space Ports)"; }
		if (unlock.value == "SurveySat") { return "Unlocks Survey Satellite Launch (Space Ports)"; }
		if (unlock.value == "OrbitalColonyPayload") { return "Unlocks Final Orbital Colony Payload Launch"; }
		if (unlock.value == "CommTower2") { return "Upgrade: Comm Tower Range +3"; }
		if (unlock.value == "CommTower3") { return "Upgrade: Comm Tower Range +5"; }
		if (unlock.value == "OrbitalCommsLink") { return "Upgrade: Comm Tower Range +2"; }
		if (unlock.value == "RobotCommand1Boost") { return "Upgrade: Robot Command Capacity +2/center"; }
		if (unlock.value == "RobotCommand2") { return "Upgrade: Robot Command Capacity +5/center"; }
		if (unlock.value == "SolarPhysicsBoost") { return "Upgrade: Solar Panel Output +10%"; }
		if (unlock.value == "SolarPanel2") { return "Upgrade: Solar Panel Output +25%"; }
		if (unlock.value == "Smelter2") { return "Upgrade: Smelter Output +25%"; }
		if (unlock.value == "AstrophysicsResearch" || unlock.value == "ExpertSystemsResearch") { return "Upgrade: Lab Research Speed +5%"; }
		if (unlock.value == "HumanoidAutomation") { return "Upgrade: Factory Production Speed +15%"; }
		if (unlock.value == "AgiColonyOptimization") { return "Upgrade: Lab Speed +15%, Factory Speed +15%"; }
		if (unlock.value == "placeholder_research_speed_upgrade") { return "Upgrade: Lab Research Speed +25%"; }
		if (unlock.value == "placeholder_factory_production_upgrade") { return "Upgrade: Factory Production Speed +25%"; }
		if (unlock.value == "placeholder_faster_robots" || unlock.value == "placeholder_robots_work_faster") { return "Upgrade: Robot Lifespan +40 turns"; }
		if (unlock.value == "RID_EXPLORER_BOT") { return "Recon Telemetry: +2 Comm Range, +25 Robot Lifespan"; }
		if (unlock.value == "RecyclingReclamation") { return "Unlocks Waste Reclamation: +1 CM & +1 CN/t per active Recycling Facility"; }
		if (unlock.value == "DeepCoreMining") { return "Unlocks Deep Core Mining: Mines can drill 1 level past max depth for unlimited core ore"; }
		if (unlock.value == "AtmosphereProcessor") { return "Unlocks Atmosphere Processor (Surface Terraforming Facility)"; }
		if (unlock.value == "OrbitalClimateMissions") { return "Unlocks Orbital Solar Mirrors/Sunshades & Cometary Ice Redirects (Mass Driver)"; }
		if (unlock.value == "PlanetaryEcoSeeding") { return "Unlocks Biosphere Eco-Seeding (O2 & flora generation)"; }
		if (unlock.value == "solar_storm") { return "Event Defense: Solar Storm prediction & shielding"; }
		if (unlock.value == "meteors") { return "Event Defense: Meteor Shower tracking & mitigation"; }
		if (unlock.value == "plague") { return "Event Defense: Outbreak warning & quarantine"; }
		if (unlock.value == "no_more_plagues_placeholder") { return "Event Defense: Permanent Plague immunity"; }
		if (unlock.value == "RobotCommand") { return "Enhances Robot Command integration"; }
		return {};
	}
}


StorableResources ResearchEffects::applyStructureCost(const StorableResources& baseCost) const
{
	if (structureCostReduction <= 0.0f)
	{
		return baseCost;
	}

	const float factor = 1.0f - std::clamp(structureCostReduction, 0.0f, 0.50f);
	StorableResources adjusted = baseCost;
	for (auto& amount : adjusted.resources)
	{
		if (amount > 0)
		{
			amount = std::max(1, static_cast<int>(std::lround(static_cast<float>(amount) * factor)));
		}
	}
	return adjusted;
}


StorableResources ResearchEffects::applyRecyclingBonus(const StorableResources& baseRecycle, const StorableResources& maxCost) const
{
	if (recyclingBonus <= 0.0f)
	{
		return baseRecycle;
	}

	const float factor = 1.0f + std::clamp(recyclingBonus, 0.0f, 0.50f);
	StorableResources adjusted = baseRecycle;
	for (std::size_t i = 0; i < adjusted.resources.size(); ++i)
	{
		if (adjusted.resources[i] > 0)
		{
			const int scaled = static_cast<int>(std::lround(static_cast<float>(adjusted.resources[i]) * factor));
			adjusted.resources[i] = maxCost.isEmpty() ? scaled : std::min(scaled, maxCost.resources[i]);
		}
	}
	return adjusted;
}


int ResearchEffects::moraleBonusPoints() const
{
	if (populationMoraleBonus <= 0.0f)
	{
		return 0;
	}
	return std::clamp(static_cast<int>(std::lround(populationMoraleBonus * 16.0f)), 1, 6);
}


float ResearchEffects::totalSmelterBonus() const
{
	return std::clamp(smelterEfficiencyBonus + smelterOutputBonus, 0.0f, 1.00f);
}


std::vector<std::string> ResearchEffects::activeBonusSummaries() const
{
	std::vector<std::string> lines;
	if (maintenanceCostReduction > 0.0f) { lines.push_back(formatPercentLine("Maintenance Cost", maintenanceCostReduction, true)); }
	if (recyclingBonus > 0.0f) { lines.push_back(formatPercentLine("Recycling Return", recyclingBonus, false)); }
	if (structureDecayReduction > 0.0f) { lines.push_back(formatPercentLine("Structure Decay", structureDecayReduction, true)); }
	if (structureCostReduction > 0.0f) { lines.push_back(formatPercentLine("Structure Build Cost", structureCostReduction, true)); }
	if (breakdownReduction > 0.0f) { lines.push_back(formatPercentLine("Breakdown / Collapse Risk", breakdownReduction, true)); }
	if (populationMoraleBonus > 0.0f) { lines.push_back(formatPercentLine("Colony Morale", populationMoraleBonus, false) + " (+" + std::to_string(moraleBonusPoints()) + " pts/t, cap +6)"); }
	if (enrichedDiet) { lines.emplace_back("Enriched Colony Diet: +1 Morale, richer food demand (-1 pop/food)"); }
	if (populationFertilityBonus > 0.0f) { lines.push_back(formatPercentLine("Population Fertility", populationFertilityBonus, false)); }
	if (populationMortalityReduction > 0.0f) { lines.push_back(formatPercentLine("Population Mortality", populationMortalityReduction, true)); }
	if (agricultureBonus > 0.0f) { lines.push_back(formatPercentLine("Agriculture Efficiency", agricultureBonus, false)); }
	if (educationBonus > 0.0f) { lines.push_back(formatPercentLine("Education Efficiency", educationBonus, false)); }
	if (totalSmelterBonus() > 0.0f) { lines.push_back(formatPercentLine("Smelter Output", totalSmelterBonus(), false)); }
	if (solarOutputBonus > 0.0f) { lines.push_back(formatPercentLine("Solar Panel Output", solarOutputBonus, false)); }
	if (commRangeBonus > 0) { lines.push_back("Comm Tower Range: +" + std::to_string(commRangeBonus)); }
	if (robotCommandBonusPerCenter > 0) { lines.push_back("Robot Command Capacity: +" + std::to_string(robotCommandBonusPerCenter) + "/center"); }
	if (researchSpeedBonus > 0.0f) { lines.push_back(formatPercentLine("Lab Research Speed", researchSpeedBonus, false)); }
	if (factorySpeedBonus > 0.0f) { lines.push_back(formatPercentLine("Factory Production Speed", factorySpeedBonus, false)); }
	if (robotLifespanBonus > 0) { lines.push_back("Robot Lifespan: +" + std::to_string(robotLifespanBonus) + " turns"); }
	if (recyclingReclamationUnlocked) { lines.emplace_back("Waste Reclamation: +1 CM & +1 CN/t per active Recycling Facility"); }
	if (deepCoreMiningUnlocked) { lines.emplace_back("Deep Core Mining: Mines drill past max depth (unlimited ore seam)"); }
	if (orbitalClimateUnlocked) { lines.emplace_back("Orbital Climate Control: Mirrors/Sunshades & Comet Redirects unlocked"); }
	if (ecoSeedingUnlocked) { lines.emplace_back("Planetary Eco-Seeding: Biosphere flora & O2 growth active"); }
	return lines;
}


std::string ResearchEffects::describeTechnologyEffects(const Technology& technology)
{
	std::vector<std::string> lines;
	for (const auto& modifier : technology.modifiers)
	{
		auto line = describeSingleModifier(modifier);
		if (!line.empty()) { lines.push_back(std::move(line)); }
	}
	for (const auto& unlock : technology.unlocks)
	{
		auto line = describeSingleUnlock(unlock);
		if (!line.empty()) { lines.push_back(std::move(line)); }
	}
	if (technology.id == AdministrationFacilityTechId)
	{
		lines.emplace_back("Upgrade: Lab Research Speed +10%");
		lines.emplace_back("Upgrade: Factory Production Speed +10%");
		lines.emplace_back("Enriched Colony Diet: +1 Morale, richer food demand (-1 pop/food)");
	}

	if (lines.empty())
	{
		return {};
	}

	std::ostringstream out;
	out << "Effects:";
	for (const auto& line : lines)
	{
		out << "\n- " << line;
	}
	return out.str();
}


ResearchEffects computeResearchEffects(const std::vector<Technology>& completedTechnologies)
{
	ResearchEffects effects;
	for (const auto& technology : completedTechnologies)
	{
		for (const auto& modifier : technology.modifiers)
		{
			applyModifier(effects, modifier);
		}
		for (const auto& unlock : technology.unlocks)
		{
			applyUnlockUpgrade(effects, unlock);
		}
		if (technology.id == AdministrationFacilityTechId)
		{
			effects.researchSpeedBonus += 0.10f;
			effects.factorySpeedBonus += 0.10f;
			effects.populationMoraleBonus += 0.02f;
			effects.enrichedDiet = true;
		}
	}

	clampEffects(effects);
	return effects;
}
