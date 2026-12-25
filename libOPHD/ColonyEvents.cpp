#include "ColonyEvents.h"

#include <algorithm>


namespace
{
	constexpr int SolarStormPredictionTechId = 6020;
	constexpr int MeteorPredictionTechId = 6110;
	constexpr int PlaguePredictionTechId = 7010;
	constexpr int PlagueImmunityTechId = 7020;
}


void ColonyEvents::addModifier(TransientModifier modifier)
{
	if (modifier.turnsRemaining <= 0 || modifier.label.empty())
	{
		return;
	}

	for (auto& existing : mModifiers)
	{
		if (existing.label == modifier.label)
		{
			existing.moraleDelta = modifier.moraleDelta;
			existing.fertilityDelta = modifier.fertilityDelta;
			existing.turnsRemaining = std::max(existing.turnsRemaining, modifier.turnsRemaining);
			return;
		}
	}

	mModifiers.push_back(std::move(modifier));
}


void ColonyEvents::tickModifiers()
{
	for (auto& modifier : mModifiers)
	{
		--modifier.turnsRemaining;
	}

	std::erase_if(mModifiers, [](const TransientModifier& m) {
		return m.turnsRemaining <= 0;
	});
}


int ColonyEvents::totalMoraleModifier() const
{
	int total = 0;
	for (const auto& modifier : mModifiers)
	{
		total += modifier.moraleDelta;
	}
	return std::clamp(total, -25, 25);
}


float ColonyEvents::totalFertilityModifier() const
{
	float total = 0.0f;
	for (const auto& modifier : mModifiers)
	{
		total += modifier.fertilityDelta;
	}
	return std::clamp(total, -0.25f, 0.40f);
}


void ColonyEvents::restoreState(
	int cooldown,
	int lastTurn,
	int survived,
	PendingColonyEvent pending,
	std::vector<TransientModifier> modifiers
)
{
	mCooldownTurns = std::max(0, cooldown);
	mLastEventTurn = std::max(0, lastTurn);
	mEventsSurvived = std::max(0, survived);
	mPending = pending;
	mModifiers = std::move(modifiers);
	std::erase_if(mModifiers, [](const TransientModifier& m) {
		return m.turnsRemaining <= 0 || m.label.empty();
	});
}


std::string_view ColonyEvents::eventName(ColonyEventType type)
{
	switch (type)
	{
	case ColonyEventType::None:
		return "None";
	case ColonyEventType::SolarStorm:
		return "Solar Storm";
	case ColonyEventType::MeteorShower:
		return "Meteor Shower";
	case ColonyEventType::PlagueOutbreak:
		return "Epidemic Outbreak";
	case ColonyEventType::DustStorm:
		return "Planetary Dust Storm";
	case ColonyEventType::SeismicTremor:
		return "Seismic Tremor";
	case ColonyEventType::ScientificBreakthrough:
		return "Scientific Breakthrough";
	case ColonyEventType::MineralDiscovery:
		return "Mineral Discovery";
	}
	return "Unknown Event";
}


EventCountermeasures ColonyEvents::countermeasuresFromTechIds(const std::vector<int>& completedTechIds)
{
	EventCountermeasures cm{};
	for (const int id : completedTechIds)
	{
		if (id == SolarStormPredictionTechId) { cm.solarStormPrediction = true; }
		else if (id == MeteorPredictionTechId) { cm.meteorPrediction = true; }
		else if (id == PlaguePredictionTechId) { cm.plaguePrediction = true; }
		else if (id == PlagueImmunityTechId) { cm.plagueImmunity = true; }
	}
	return cm;
}


ColonyEventOutcome ColonyEvents::resolvePendingEvent(
	int currentTurn,
	uint32_t roll,
	const EventCountermeasures& countermeasures
)
{
	ColonyEventOutcome outcome{};
	outcome.triggered = mPending.type;
	mPending = PendingColonyEvent{};
	++mEventsSurvived;
	mLastEventTurn = currentTurn;
	mCooldownTurns = 16 + static_cast<int>(roll % 9);

	switch (outcome.triggered)
	{
	case ColonyEventType::PlagueOutbreak:
		if (countermeasures.plagueImmunity)
		{
			outcome.prevented = true;
			outcome.moraleDelta = 3;
			addModifier({"Nano-Immunology Defense", 3, 0.0f, 6});
			outcome.title = "Outbreak Prevented";
			outcome.message = "Nano-Immunology neutralized a viral outbreak before symptoms could spread! Colony morale boosted.";
		}
		else if (countermeasures.plaguePrediction)
		{
			outcome.mitigated = true;
			outcome.moraleDelta = -3;
			addModifier({"Quarantine Active", -3, 0.0f, 4});
			outcome.title = "Epidemic Contained";
			outcome.message = "Colonial Epidemiology protocols quarantined the outbreak early. Minimal morale impact.";
		}
		else
		{
			outcome.moraleDelta = -8;
			addModifier({"Epidemic Outbreak", -8, -0.10f, 6});
			outcome.title = "Epidemic Outbreak";
			outcome.message = "Disease has spread through colony habitats. Research Colonial Epidemiology or Nano-Immunology to protect colonists.";
		}
		break;

	case ColonyEventType::SolarStorm:
		if (countermeasures.solarStormPrediction)
		{
			outcome.mitigated = true;
			outcome.surfaceDamage = 6;
			outcome.moraleDelta = -2;
			addModifier({"Solar Storm Shielded", -2, 0.0f, 3});
			outcome.title = "Solar Storm Mitigated";
			outcome.message = "Advance warning allowed crews to shield surface systems. Light damage only.";
		}
		else
		{
			outcome.surfaceDamage = 18;
			outcome.moraleDelta = -6;
			addModifier({"Solar Storm Aftermath", -6, 0.0f, 5});
			outcome.title = "Solar Storm Impact";
			outcome.message = "Intense solar radiation damaged exposed surface structures! Research Solar Storm Prediction to mitigate future storms.";
		}
		break;

	case ColonyEventType::MeteorShower:
		if (countermeasures.meteorPrediction)
		{
			outcome.mitigated = true;
			outcome.surfaceDamage = 8;
			outcome.moraleDelta = -2;
			addModifier({"Meteor Defense Alert", -2, 0.0f, 3});
			outcome.title = "Meteor Shower Mitigated";
			outcome.message = "Celestial Mechanics tracking allowed emergency bracing. Surface damage was reduced.";
		}
		else
		{
			outcome.surfaceDamage = 22;
			outcome.moraleDelta = -6;
			addModifier({"Meteor Impact Damage", -6, 0.0f, 5});
			outcome.title = "Meteor Shower Impact";
			outcome.message = "Micrometeors struck surface facilities! Research Celestial Mechanics for advance warnings and mitigation.";
		}
		break;

	case ColonyEventType::DustStorm:
		outcome.surfaceDamage = 10;
		outcome.moraleDelta = -4;
		addModifier({"Planetary Dust Storm", -4, 0.0f, 4});
		outcome.title = "Planetary Dust Storm";
		outcome.message = "Abrasive dust swept across the colony, wearing down surface structures.";
		break;

	case ColonyEventType::SeismicTremor:
		outcome.undergroundDamage = 12;
		outcome.moraleDelta = -4;
		addModifier({"Seismic Tremor", -4, 0.0f, 4});
		outcome.title = "Seismic Tremor";
		outcome.message = "A subsurface quake rattled underground caverns and stressed facility foundations.";
		break;

	case ColonyEventType::None:
	case ColonyEventType::ScientificBreakthrough:
	case ColonyEventType::MineralDiscovery:
		break;
	}

	return outcome;
}


ColonyEventOutcome ColonyEvents::evaluateTurn(
	int currentTurn,
	uint32_t roll,
	const EventCountermeasures& countermeasures
)
{
	tickModifiers();

	if (currentTurn < GracePeriodTurns)
	{
		return {};
	}

	if (mPending.type != ColonyEventType::None)
	{
		--mPending.turnsUntilImpact;
		if (mPending.turnsUntilImpact > 0)
		{
			return {};
		}
		return resolvePendingEvent(currentTurn, roll, countermeasures);
	}

	if (mCooldownTurns > 0)
	{
		--mCooldownTurns;
		return {};
	}

	const uint32_t bucket = roll % 100;
	ColonyEventOutcome outcome{};

	if (bucket < 18)
	{
		outcome.triggered = ColonyEventType::ScientificBreakthrough;
		outcome.bonusResearch = 10;
		outcome.moraleDelta = 4;
		mLastEventTurn = currentTurn;
		mCooldownTurns = 14;
		addModifier({"Scientific Breakthrough", 4, 0.0f, 6});
		outcome.title = "Scientific Breakthrough";
		outcome.message = "Colony researchers achieved an unexpected breakthrough! +10 progress to active research and +4 morale.";
		return outcome;
	}

	if (bucket < 35)
	{
		outcome.triggered = ColonyEventType::MineralDiscovery;
		outcome.bonusResources = 18;
		outcome.moraleDelta = 3;
		mLastEventTurn = currentTurn;
		mCooldownTurns = 14;
		addModifier({"Rich Vein Discovered", 3, 0.0f, 5});
		outcome.title = "Mineral Discovery";
		outcome.message = "Surveyors uncovered a rich surface vein! Refined resources delivered to colony storage (+3 morale).";
		return outcome;
	}

	if (bucket < 50)
	{
		const int lead = countermeasures.solarStormPrediction ? 3 : 1;
		mPending = PendingColonyEvent{ColonyEventType::SolarStorm, lead, true};
		outcome.triggered = ColonyEventType::SolarStorm;
		outcome.isWarning = true;
		outcome.title = countermeasures.solarStormPrediction ? "Solar Storm Predicted" : "Solar Storm Warning";
		outcome.message = countermeasures.solarStormPrediction
			? "Solar Storm Prediction detected a CME " + std::to_string(lead) + " turns out. Crew bracing protocols active."
			: "Solar radiation spike detected! Impact in " + std::to_string(lead) + " turn.";
		return outcome;
	}

	if (bucket < 65)
	{
		const int lead = countermeasures.meteorPrediction ? 3 : 1;
		mPending = PendingColonyEvent{ColonyEventType::MeteorShower, lead, true};
		outcome.triggered = ColonyEventType::MeteorShower;
		outcome.isWarning = true;
		outcome.title = countermeasures.meteorPrediction ? "Meteor Shower Tracked" : "Meteor Shower Warning";
		outcome.message = countermeasures.meteorPrediction
			? "Celestial Mechanics tracked incoming debris " + std::to_string(lead) + " turns out. Sheltering active."
			: "Incoming meteor stream detected! Impact in " + std::to_string(lead) + " turn.";
		return outcome;
	}

	if (bucket < 78)
	{
		if (countermeasures.plagueImmunity)
		{
			mPending = PendingColonyEvent{ColonyEventType::PlagueOutbreak, 0, true};
			return resolvePendingEvent(currentTurn, roll, countermeasures);
		}
		const int lead = countermeasures.plaguePrediction ? 3 : 1;
		mPending = PendingColonyEvent{ColonyEventType::PlagueOutbreak, lead, true};
		outcome.triggered = ColonyEventType::PlagueOutbreak;
		outcome.isWarning = true;
		outcome.title = countermeasures.plaguePrediction ? "Pathogen Alert (Quarantine)" : "Medical Outbreak Warning";
		outcome.message = countermeasures.plaguePrediction
			? "Colonial Epidemiology flagged an emerging pathogen " + std::to_string(lead) + " turns early. Quarantine active."
			: "Unusual illness detected in habitats. Outbreak risk in " + std::to_string(lead) + " turn.";
		return outcome;
	}

	if (bucket < 89)
	{
		mPending = PendingColonyEvent{ColonyEventType::DustStorm, 2, true};
		outcome.triggered = ColonyEventType::DustStorm;
		outcome.isWarning = true;
		outcome.title = "Dust Storm Approaching";
		outcome.message = "Heavy dust front approaching colony perimeter. Impact in 2 turns.";
		return outcome;
	}

	mPending = PendingColonyEvent{ColonyEventType::SeismicTremor, 2, true};
	outcome.triggered = ColonyEventType::SeismicTremor;
	outcome.isWarning = true;
	outcome.title = "Seismic Activity Detected";
	outcome.message = "Subsurface sensors detect rising tectonic stress. Tremor expected in 2 turns.";
	return outcome;
}
