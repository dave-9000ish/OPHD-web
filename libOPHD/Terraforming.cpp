#include "Terraforming.h"

#include <NAS2D/Dictionary.h>
#include <NAS2D/ParserHelper.h>
#include <NAS2D/Xml/XmlElement.h>

#include <algorithm>
#include <cmath>


namespace
{
	float clampPct(float v)
	{
		return std::clamp(v, 0.0f, 100.0f);
	}


	float diminishingFactor(float pct)
	{
		return pct >= 80.0f ? 0.72f : 1.0f;
	}
}


void Terraforming::resetForPlanet(TerraformingPlanet targetPlanet)
{
	planet = targetPlanet;
	orbitalMirrors = 0;
	cometRedirects = 0;
	highestMilestoneReached = 0;
	victoryAchieved = false;
	victoryTurn = 0;

	switch (targetPlanet)
	{
		case TerraformingPlanet::Mars:
			atmosphere = 5.0f;
			temperature = 12.0f;
			water = 4.0f;
			biomass = 0.0f;
			break;
		case TerraformingPlanet::Ganymede:
			atmosphere = 1.0f;
			temperature = 0.0f;
			water = 12.0f;
			biomass = 0.0f;
			break;
		case TerraformingPlanet::Mercury:
			atmosphere = 0.0f;
			temperature = 0.0f;
			water = 0.0f;
			biomass = 0.0f;
			break;
	}
}


TerraformingPlanet Terraforming::planetFromTilesetPath(std::string_view tilesetPath)
{
	if (tilesetPath.find("merc") != std::string_view::npos)
	{
		return TerraformingPlanet::Mercury;
	}
	if (tilesetPath.find("gany") != std::string_view::npos)
	{
		return TerraformingPlanet::Ganymede;
	}
	return TerraformingPlanet::Mars;
}


int Terraforming::overallPercent() const
{
	const float score = 0.30f * atmosphere + 0.25f * temperature + 0.25f * water + 0.20f * biomass;
	return std::clamp(static_cast<int>(std::lround(score)), 0, 100);
}


int Terraforming::stage() const
{
	const int pct = overallPercent();
	if (pct >= 100) { return 4; }
	if (pct >= 75) { return 3; }
	if (pct >= 50) { return 2; }
	if (pct >= 25) { return 1; }
	return 0;
}


std::string_view Terraforming::stageName() const
{
	switch (stage())
	{
		case 0: return "Barren";
		case 1: return "Thickened Haze";
		case 2: return "Liquid Hydrosphere";
		case 3: return "Living Tundra";
		case 4: return "Shirt-Sleeve World";
		default: return "Barren";
	}
}


float Terraforming::stormDamageMultiplier() const
{
	return stage() >= 1 ? 0.60f : 1.0f;
}


float Terraforming::chapCapacityMultiplier() const
{
	const int s = stage();
	if (s >= 3) { return 2.00f; }
	if (s >= 2) { return 1.50f; }
	return 1.00f;
}


bool Terraforming::isShirtSleeveWorld() const
{
	return overallPercent() >= 100;
}


float Terraforming::agridomeFoodMultiplier() const
{
	const int s = stage();
	if (s >= 3) { return 1.35f; }
	if (s >= 2) { return 1.20f; }
	return 1.00f;
}


int Terraforming::moraleBonus() const
{
	switch (stage())
	{
		case 2: return 5;
		case 3: return 10;
		case 4: return 15;
		default: return 0;
	}
}


StorableResources Terraforming::orbitalMirrorCost()
{
	return {50, 35, 45, 30};
}


StorableResources Terraforming::cometRedirectCost()
{
	return {45, 30, 50, 35};
}


std::string_view Terraforming::mirrorLabel(TerraformingPlanet p)
{
	return p == TerraformingPlanet::Mercury ? "Orbital Sunshade" : "Orbital Solar Mirror";
}


std::string_view Terraforming::mirrorDescription(TerraformingPlanet p)
{
	if (p == TerraformingPlanet::Mercury)
	{
		return "Reflects excess solar flux to cool Mercury toward habitable range.";
	}
	if (p == TerraformingPlanet::Ganymede)
	{
		return "Focuses sunlight onto ice plains to accelerate warming and melt.";
	}
	return "Focuses sunlight onto polar caps to accelerate greenhouse warming.";
}


bool Terraforming::canLaunchOrbitalMirror() const
{
	return orbitalMirrors < MaxOrbitalMirrors;
}


bool Terraforming::canLaunchCometRedirect() const
{
	return cometRedirects < MaxCometRedirects;
}


void Terraforming::recordOrbitalMirrorLaunch()
{
	if (orbitalMirrors < MaxOrbitalMirrors)
	{
		++orbitalMirrors;
		temperature = clampPct(temperature + (planet == TerraformingPlanet::Mercury ? 4.0f : 5.0f));
	}
}


void Terraforming::recordCometRedirectLaunch()
{
	if (cometRedirects < MaxCometRedirects)
	{
		++cometRedirects;
		const float waterBoost = (planet == TerraformingPlanet::Mercury) ? 6.0f : 8.0f;
		water = clampPct(water + waterBoost);
		atmosphere = clampPct(atmosphere + 3.0f);
	}
}


TerraformingRates Terraforming::estimateRates(const TerraformingTurnInput& input) const
{
	TerraformingRates rates{};
	const float procs = static_cast<float>(std::max(0, input.operationalProcessors));
	const float domes = static_cast<float>(std::max(0, input.operationalAgridomes));
	const float mirrors = static_cast<float>(orbitalMirrors);
	const float comets = static_cast<float>(cometRedirects);

	float atmoBase = 0.0f;
	float tempMirrorRate = 0.0f;
	float waterThawBonus = 0.0f;

	switch (planet)
	{
		case TerraformingPlanet::Mars:
			atmoBase = 1.05f;
			tempMirrorRate = 0.34f;
			waterThawBonus = 0.25f;
			break;
		case TerraformingPlanet::Ganymede:
			atmoBase = 0.90f;
			tempMirrorRate = 0.38f;
			waterThawBonus = 0.70f;
			break;
		case TerraformingPlanet::Mercury:
			atmoBase = 0.80f;
			tempMirrorRate = 0.30f;
			waterThawBonus = 0.05f;
			break;
	}

	if (atmosphere < 100.0f)
	{
		rates.atmosphere = procs * atmoBase * diminishingFactor(atmosphere);
	}

	if (temperature < 100.0f)
	{
		const float greenhouse = atmosphere * 0.008f;
		const float mirrorGain = mirrors * tempMirrorRate;
		const float procHeat = procs * 0.08f;
		rates.temperature = (mirrorGain + greenhouse + procHeat) * diminishingFactor(temperature);
	}

	if (water < 100.0f && atmosphere >= 20.0f && temperature >= 20.0f)
	{
		const float cometGain = comets * 0.30f;
		const float procGain = procs * 0.24f;
		const float thaw = (temperature >= 25.0f) ? waterThawBonus : 0.0f;
		rates.water = (cometGain + procGain + thaw) * diminishingFactor(water);
	}

	if (biomass < 100.0f && input.ecoSeedingUnlocked && water >= 20.0f && atmosphere >= 30.0f && temperature >= 25.0f)
	{
		rates.biomass = (procs * 0.36f + domes * 0.06f) * diminishingFactor(biomass);
	}

	return rates;
}


TerraformingTurnOutcome Terraforming::evaluateTurn(const TerraformingTurnInput& input)
{
	TerraformingTurnOutcome outcome{};
	const auto rates = estimateRates(input);

	atmosphere = clampPct(atmosphere + rates.atmosphere);
	temperature = clampPct(temperature + rates.temperature);
	water = clampPct(water + rates.water);
	biomass = clampPct(biomass + rates.biomass);

	const int pct = overallPercent();
	const int milestone = (pct >= 100) ? 100 : (pct >= 75) ? 75 : (pct >= 50) ? 50 : (pct >= 25) ? 25 : 0;

	if (milestone > highestMilestoneReached)
	{
		highestMilestoneReached = milestone;
		outcome.crossedMilestone = milestone;

		if (milestone == 25)
		{
			outcome.title = "Terraforming Milestone: 25%";
			outcome.message = "Atmospheric density reached Stage 1 (Thickened Haze). Incoming storm and meteor surface damage reduced by 40%.";
		}
		else if (milestone == 50)
		{
			outcome.title = "Terraforming Milestone: 50%";
			outcome.message = "Liquid water stabilizes in low basins (Stage 2). CHAP air capacity boosted +50%, Agridome yield +20%, and colony morale +5.";
		}
		else if (milestone == 75)
		{
			outcome.title = "Terraforming Milestone: 75%";
			outcome.message = "Pioneer flora spreads across sheltered plains (Stage 3). CHAP air capacity doubled (+100%), Agridome yield +35%, and colony morale +10.";
		}
		else if (milestone == 100)
		{
			outcome.title = "Terraforming Complete: 100%";
			outcome.message = "The world is now a breathable Shirt-Sleeve World! CHAP domes are no longer required and colony morale gains +15.";
			if (!victoryAchieved)
			{
				victoryAchieved = true;
				victoryTurn = input.currentTurn;
				outcome.justAchievedVictory = true;
			}
		}
	}

	return outcome;
}


NAS2D::Xml::XmlElement* Terraforming::serialize() const
{
	auto* el = new NAS2D::Xml::XmlElement("terraforming");
	el->attribute("planet", static_cast<int>(planet));
	el->attribute("atmosphere", static_cast<int>(std::lround(atmosphere * 100.0f)));
	el->attribute("temperature", static_cast<int>(std::lround(temperature * 100.0f)));
	el->attribute("water", static_cast<int>(std::lround(water * 100.0f)));
	el->attribute("biomass", static_cast<int>(std::lround(biomass * 100.0f)));
	el->attribute("mirrors", orbitalMirrors);
	el->attribute("comets", cometRedirects);
	el->attribute("milestone", highestMilestoneReached);
	el->attribute("victory", victoryAchieved ? 1 : 0);
	el->attribute("victory_turn", victoryTurn);
	return el;
}


void Terraforming::deserialize(const NAS2D::Xml::XmlElement* element)
{
	if (!element)
	{
		return;
	}
	const auto dict = NAS2D::attributesToDictionary(*element);
	planet = static_cast<TerraformingPlanet>(std::clamp(dict.get<int>("planet", static_cast<int>(planet)), 0, 2));
	atmosphere = clampPct(static_cast<float>(dict.get<int>("atmosphere", static_cast<int>(atmosphere * 100.0f))) / 100.0f);
	temperature = clampPct(static_cast<float>(dict.get<int>("temperature", static_cast<int>(temperature * 100.0f))) / 100.0f);
	water = clampPct(static_cast<float>(dict.get<int>("water", static_cast<int>(water * 100.0f))) / 100.0f);
	biomass = clampPct(static_cast<float>(dict.get<int>("biomass", static_cast<int>(biomass * 100.0f))) / 100.0f);
	orbitalMirrors = std::clamp(dict.get<int>("mirrors", 0), 0, MaxOrbitalMirrors);
	cometRedirects = std::clamp(dict.get<int>("comets", 0), 0, MaxCometRedirects);
	highestMilestoneReached = std::clamp(dict.get<int>("milestone", 0), 0, 100);
	victoryAchieved = dict.get<int>("victory", 0) != 0;
	victoryTurn = std::max(0, dict.get<int>("victory_turn", 0));
}
