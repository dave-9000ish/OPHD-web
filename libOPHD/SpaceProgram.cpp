#include "SpaceProgram.h"

#include <algorithm>


int SpaceProgram::requiredTechForSatellite(SatelliteType type)
{
	switch (type)
	{
	case SatelliteType::Commsat:
		return TechIdCommsat;
	case SatelliteType::SolarPowerSat:
		return TechIdSolarPowerSat;
	case SatelliteType::SurveySat:
		return TechIdSurveySat;
	}

	return 0;
}


std::string_view SpaceProgram::requiredTechNameForSatellite(SatelliteType type)
{
	switch (type)
	{
	case SatelliteType::Commsat:
		return "Transponder Arrays";
	case SatelliteType::SolarPowerSat:
		return "Orbital Mechanics";
	case SatelliteType::SurveySat:
		return "Autonomous Surveyor Platform";
	}

	return "Unknown Tech";
}


StorableResources SpaceProgram::satelliteCost(SatelliteType type)
{
	switch (type)
	{
	case SatelliteType::Commsat:
		return {40, 30, 35, 20};
	case SatelliteType::SolarPowerSat:
		return {55, 40, 45, 35};
	case SatelliteType::SurveySat:
		return {45, 35, 35, 30};
	}

	return {};
}


StorableResources SpaceProgram::orbitalColonyPayloadCost()
{
	return {300, 240, 180, 150};
}


std::string_view SpaceProgram::satelliteName(SatelliteType type)
{
	switch (type)
	{
	case SatelliteType::Commsat:
		return "Commsat";
	case SatelliteType::SolarPowerSat:
		return "Solar PowerSat";
	case SatelliteType::SurveySat:
		return "Survey Satellite";
	}

	return "Unknown Satellite";
}


std::string_view SpaceProgram::satelliteDescription(SatelliteType type)
{
	switch (type)
	{
	case SatelliteType::Commsat:
		return "Provides global planetary communications across the entire map.";
	case SatelliteType::SolarPowerSat:
		return "+250 energy each (+500 per operational Receiver Array, up to 4 sats).";
	case SatelliteType::SurveySat:
		return "+5 colony morale each (capped at +15 morale).";
	}

	return {};
}


int SpaceProgram::totalSatellites() const
{
	return commSats + solarPowerSats + surveySats;
}


int SpaceProgram::satelliteCount(SatelliteType type) const
{
	switch (type)
	{
	case SatelliteType::Commsat:
		return commSats;
	case SatelliteType::SolarPowerSat:
		return solarPowerSats;
	case SatelliteType::SurveySat:
		return surveySats;
	}

	return 0;
}


bool SpaceProgram::hasFullSatelliteNetwork() const
{
	return commSats > 0 && solarPowerSats > 0 && surveySats > 0;
}


bool SpaceProgram::hasGlobalComms() const
{
	return commSats > 0;
}


int SpaceProgram::orbitalEnergyBonus(int operationalSolarReceivers) const
{
	const int baseBonus = solarPowerSats * 250;
	const int receiverBonus = std::max(0, operationalSolarReceivers) * std::min(solarPowerSats, 4) * 500;
	return baseBonus + receiverBonus;
}


int SpaceProgram::surveyMoraleBonus() const
{
	return std::min(surveySats * 5, 15);
}


bool SpaceProgram::canLaunchOrbitalPayload(const OrbitalPayloadRequirements& requirements) const
{
	return requirements.hasOperationalMassDriver &&
		requirements.hasOperationalFusionReactor &&
		requirements.hasOrbitalArchitectureTech &&
		requirements.colonyPopulation >= MinVictoryPopulation &&
		hasFullSatelliteNetwork() &&
		!victoryAchieved;
}


void SpaceProgram::recordSatelliteLaunch(SatelliteType type)
{
	switch (type)
	{
	case SatelliteType::Commsat:
		++commSats;
		break;
	case SatelliteType::SolarPowerSat:
		++solarPowerSats;
		break;
	case SatelliteType::SurveySat:
		++surveySats;
		break;
	}

	++totalLaunches;
}


void SpaceProgram::recordOrbitalPayloadLaunch(int currentTurn)
{
	++totalLaunches;
	if (!victoryAchieved)
	{
		victoryAchieved = true;
		victoryTurn = currentTurn;
	}
}
