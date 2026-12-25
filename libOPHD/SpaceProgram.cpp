#include "SpaceProgram.h"

#include <algorithm>


StorableResources SpaceProgram::satelliteCost(SatelliteType type)
{
	switch (type)
	{
	case SatelliteType::Commsat:
		return {30, 20, 25, 15};
	case SatelliteType::SolarPowerSat:
		return {40, 30, 35, 25};
	case SatelliteType::SurveySat:
		return {25, 25, 20, 20};
	}

	return {};
}


StorableResources SpaceProgram::orbitalColonyPayloadCost()
{
	return {150, 120, 100, 80};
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


bool SpaceProgram::canLaunchOrbitalPayload(bool hasOperationalMassDriver) const
{
	return hasOperationalMassDriver && totalSatellites() > 0 && !victoryAchieved;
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
