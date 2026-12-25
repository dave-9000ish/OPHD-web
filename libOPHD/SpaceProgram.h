#pragma once

#include "StorableResources.h"

#include <string_view>


enum class SatelliteType
{
	Commsat,
	SolarPowerSat,
	SurveySat,
};


struct SpaceProgram
{
	int commSats = 0;
	int solarPowerSats = 0;
	int surveySats = 0;
	int totalLaunches = 0;
	bool victoryAchieved = false;
	int victoryTurn = 0;

	static StorableResources satelliteCost(SatelliteType type);
	static StorableResources orbitalColonyPayloadCost();
	static std::string_view satelliteName(SatelliteType type);
	static std::string_view satelliteDescription(SatelliteType type);

	int totalSatellites() const;
	int satelliteCount(SatelliteType type) const;

	bool hasGlobalComms() const;
	int orbitalEnergyBonus(int operationalSolarReceivers) const;
	int surveyMoraleBonus() const;

	bool canLaunchOrbitalPayload(bool hasOperationalMassDriver) const;

	void recordSatelliteLaunch(SatelliteType type);
	void recordOrbitalPayloadLaunch(int currentTurn);
};
