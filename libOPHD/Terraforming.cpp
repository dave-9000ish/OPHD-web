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
	pendingMirrorTurns = 0;
	pendingCometTurns = 0;
	mirrorAttempts = 0;
	cometAttempts = 0;
	lastMissionReport.clear();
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
		case 2: return 2;
		case 3: return 5;
		case 4: return 8;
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


int Terraforming::mirrorSuccessChancePct(int commSats, int surveySats, bool hasAgi)
{
	const int raw = 76 + std::min(3, std::max(0, surveySats)) * 5 + std::min(2, std::max(0, commSats)) * 3 + (hasAgi ? 4 : 0);
	return std::clamp(raw, 76, 96);
}


int Terraforming::cometSuccessChancePct(int commSats, int surveySats, bool hasAgi)
{
	const int raw = 68 + std::min(3, std::max(0, surveySats)) * 6 + std::min(2, std::max(0, commSats)) * 3 + (hasAgi ? 4 : 0);
	return std::clamp(raw, 68, 94);
}


bool Terraforming::canLaunchOrbitalMirror() const
{
	return orbitalMirrors < MaxOrbitalMirrors && pendingMirrorTurns == 0;
}


bool Terraforming::canLaunchCometRedirect() const
{
	return cometRedirects < MaxCometRedirects && pendingCometTurns == 0;
}


void Terraforming::startOrbitalMirrorMission()
{
	if (canLaunchOrbitalMirror())
	{
		pendingMirrorTurns = MirrorTransitTurns;
		++mirrorAttempts;
		lastMissionReport = std::string{mirrorLabel(planet)} + " in transit (" + std::to_string(pendingMirrorTurns) + "t remaining).";
	}
}


void Terraforming::startCometRedirectMission()
{
	if (canLaunchCometRedirect())
	{
		pendingCometTurns = CometTransitTurns;
		++cometAttempts;
		lastMissionReport = "Ice Comet Redirect in transit (" + std::to_string(pendingCometTurns) + "t remaining).";
	}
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
			atmoBase = 0.28f;
			tempMirrorRate = 0.22f;
			waterThawBonus = 0.12f;
			break;
		case TerraformingPlanet::Ganymede:
			atmoBase = 0.24f;
			tempMirrorRate = 0.25f;
			waterThawBonus = 0.35f;
			break;
		case TerraformingPlanet::Mercury:
			atmoBase = 0.22f;
			tempMirrorRate = 0.20f;
			waterThawBonus = 0.04f;
			break;
	}

	if (atmosphere < 100.0f)
	{
		rates.atmosphere = procs * atmoBase * diminishingFactor(atmosphere);
	}

	if (temperature < 100.0f)
	{
		const float greenhouse = atmosphere * 0.005f;
		const float mirrorGain = mirrors * tempMirrorRate;
		const float procHeat = procs * 0.06f;
		rates.temperature = (mirrorGain + greenhouse + procHeat) * diminishingFactor(temperature);
	}

	if (water < 100.0f && atmosphere >= 20.0f && temperature >= 20.0f)
	{
		const float cometGain = comets * 0.20f;
		const float procGain = procs * 0.14f;
		const float thaw = (temperature >= 25.0f) ? waterThawBonus : 0.0f;
		rates.water = (cometGain + procGain + thaw) * diminishingFactor(water);
	}

	if (biomass < 100.0f && input.ecoSeedingUnlocked && water >= 20.0f && atmosphere >= 30.0f && temperature >= 25.0f)
	{
		rates.biomass = (procs * 0.20f + domes * 0.04f) * diminishingFactor(biomass);
	}

	return rates;
}


int Terraforming::estimateTurnsToComplete(const TerraformingTurnInput& input) const
{
	if (overallPercent() >= 100)
	{
		return 0;
	}

	Terraforming sim = *this;
	sim.pendingMirrorTurns = 0;
	sim.pendingCometTurns = 0;
	TerraformingTurnInput stepInput = input;
	stepInput.ecoSeedingUnlocked = true; // assume player unlocks Eco-Seeding during terraforming

	for (int turn = 1; turn <= 999; ++turn)
	{
		const auto rates = sim.estimateRates(stepInput);
		sim.atmosphere = clampPct(sim.atmosphere + rates.atmosphere);
		sim.temperature = clampPct(sim.temperature + rates.temperature);
		sim.water = clampPct(sim.water + rates.water);
		sim.biomass = clampPct(sim.biomass + rates.biomass);
		if (sim.overallPercent() >= 100)
		{
			return turn;
		}
		if (rates.atmosphere + rates.temperature + rates.water + rates.biomass <= 0.0001f)
		{
			return -1;
		}
	}

	return -1;
}


TerraformingTurnOutcome Terraforming::evaluateTurn(const TerraformingTurnInput& input)
{
	TerraformingTurnOutcome outcome{};

	// Resolve in-transit orbital climate missions before integrating turn rates
	if (pendingMirrorTurns > 0)
	{
		--pendingMirrorTurns;
		if (pendingMirrorTurns == 0)
		{
			const int chance = mirrorSuccessChancePct(input.commSats, input.surveySats, input.hasAgi);
			const int r = static_cast<int>(input.roll % 100u);
			const std::string label{mirrorLabel(planet)};
			outcome.missionResolved = true;
			if (r < chance)
			{
				recordOrbitalMirrorLaunch();
				outcome.missionSuccess = true;
				outcome.missionTitle = label + " Deployed";
				outcome.missionMessage = label + " unfolded on target orbit (" + std::to_string(orbitalMirrors) + "/" + std::to_string(MaxOrbitalMirrors) + "). Temperature boosted.";
				lastMissionReport = label + " deployed successfully (" + std::to_string(orbitalMirrors) + "/" + std::to_string(MaxOrbitalMirrors) + ").";
			}
			else if (r < chance + (100 - chance) / 2)
			{
				temperature = clampPct(temperature + 2.0f);
				outcome.missionSuccess = false;
				outcome.missionTitle = label + " Partial Unfold";
				outcome.missionMessage = "Mirror array partially jammed during deployment (+2% temp). Slot preserved for retry.";
				lastMissionReport = label + " partial unfold (+2% temp). Retry available.";
			}
			else
			{
				outcome.missionSuccess = false;
				outcome.missionTitle = label + " Failed";
				outcome.missionMessage = "Orbital deployment malfunctioned and drifted off-station. Slot preserved for retry.";
				lastMissionReport = label + " failed to deploy. Retry available.";
			}
		}
	}

	if (pendingCometTurns > 0)
	{
		--pendingCometTurns;
		if (pendingCometTurns == 0)
		{
			const int chance = cometSuccessChancePct(input.commSats, input.surveySats, input.hasAgi);
			const int r = static_cast<int>((input.roll / 101u) % 100u);
			const bool wasAlreadyResolved = outcome.missionResolved;
			outcome.missionResolved = true;
			if (r < chance)
			{
				recordCometRedirectLaunch();
				outcome.missionSuccess = !wasAlreadyResolved ? true : outcome.missionSuccess;
				const std::string title = "Ice Comet Impact Confirmed";
				const std::string msg = "Redirected comet vaporized in target basin (" + std::to_string(cometRedirects) + "/" + std::to_string(MaxCometRedirects) + "). Hydrosphere & atmosphere boosted.";
				if (!wasAlreadyResolved)
				{
					outcome.missionTitle = title;
					outcome.missionMessage = msg;
				}
				else
				{
					outcome.missionMessage += " | " + msg;
				}
				lastMissionReport = "Comet impact confirmed (" + std::to_string(cometRedirects) + "/" + std::to_string(MaxCometRedirects) + ").";
			}
			else if (r < chance + (100 - chance) / 2)
			{
				water = clampPct(water + 3.0f);
				atmosphere = clampPct(atmosphere + 1.5f);
				const std::string title = "Comet Partial Airburst";
				const std::string msg = "Ice body fragmented high in atmosphere (+3% water, +1.5% atmo). Slot preserved for retry.";
				if (!wasAlreadyResolved)
				{
					outcome.missionSuccess = false;
					outcome.missionTitle = title;
					outcome.missionMessage = msg;
				}
				else
				{
					outcome.missionMessage += " | " + msg;
				}
				lastMissionReport = "Comet partial airburst (+3% water). Retry available.";
			}
			else
			{
				const std::string title = "Comet Trajectory Missed";
				const std::string msg = "Redirect burn drifted wide and bypassed the planet. Slot preserved for retry.";
				if (!wasAlreadyResolved)
				{
					outcome.missionSuccess = false;
					outcome.missionTitle = title;
					outcome.missionMessage = msg;
				}
				else
				{
					outcome.missionMessage += " | " + msg;
				}
				lastMissionReport = "Comet trajectory missed. Retry available.";
			}
		}
	}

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
			outcome.message = "Liquid water stabilizes in low basins (Stage 2). CHAP air capacity boosted +50%, Agridome yield +20%, planetary hostility eases, and colony morale +2.";
		}
		else if (milestone == 75)
		{
			outcome.title = "Terraforming Milestone: 75%";
			outcome.message = "Pioneer flora spreads across sheltered plains (Stage 3). CHAP air capacity doubled (+100%), Agridome yield +35%, planetary hostility eases further, and colony morale +5.";
		}
		else if (milestone == 100)
		{
			outcome.title = "Terraforming Complete: 100%";
			outcome.message = "The world is now a breathable Shirt-Sleeve World! CHAP domes are no longer required, planetary hostility ends, and colony morale gains +8.";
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
	el->attribute("pending_mirror", pendingMirrorTurns);
	el->attribute("pending_comet", pendingCometTurns);
	el->attribute("mirror_attempts", mirrorAttempts);
	el->attribute("comet_attempts", cometAttempts);
	if (!lastMissionReport.empty())
	{
		el->attribute("last_mission", lastMissionReport);
	}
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
	pendingMirrorTurns = std::clamp(dict.get<int>("pending_mirror", 0), 0, MirrorTransitTurns);
	pendingCometTurns = std::clamp(dict.get<int>("pending_comet", 0), 0, CometTransitTurns);
	mirrorAttempts = std::max(0, dict.get<int>("mirror_attempts", orbitalMirrors));
	cometAttempts = std::max(0, dict.get<int>("comet_attempts", cometRedirects));
	lastMissionReport = dict.get("last_mission", std::string{});
	highestMilestoneReached = std::clamp(dict.get<int>("milestone", 0), 0, 100);
	victoryAchieved = dict.get<int>("victory", 0) != 0;
	victoryTurn = std::max(0, dict.get<int>("victory_turn", 0));
}
