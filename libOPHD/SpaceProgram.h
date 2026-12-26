#pragma once

#include "StorableResources.h"

#include <string_view>


enum class SatelliteType
{
	Commsat,
	SolarPowerSat,
	SurveySat,
};


struct OrbitalPayloadRequirements
{
	bool hasOperationalMassDriver = false;
	bool hasOperationalFusionReactor = false;
	bool hasOrbitalArchitectureTech = false;
	int colonyPopulation = 0;
};


struct SpaceProgram
{
	static constexpr int TechIdCommsat = 1030;
	static constexpr int TechIdSolarPowerSat = 6120;
	static constexpr int TechIdSurveySat = 5084;
	static constexpr int TechIdMassDriver = 6130;
	static constexpr int TechIdOrbitalArchitecture = 6140;
	static constexpr int MinVictoryPopulation = 75;

	int commSats = 0;
	int solarPowerSats = 0;
	int surveySats = 0;
	int totalLaunches = 0;
	bool victoryAchieved = false;
	int victoryTurn = 0;

	static int requiredTechForSatellite(SatelliteType type);
	static std::string_view requiredTechNameForSatellite(SatelliteType type);
	static StorableResources satelliteCost(SatelliteType type);
	static StorableResources orbitalColonyPayloadCost();
	static std::string_view satelliteName(SatelliteType type);
	static std::string_view satelliteDescription(SatelliteType type);

	int totalSatellites() const;
	int satelliteCount(SatelliteType type) const;
	bool hasFullSatelliteNetwork() const;

	bool hasGlobalComms() const;
	int orbitalEnergyBonus(int operationalSolarReceivers) const;
	int surveyMoraleBonus() const;

	bool canLaunchOrbitalPayload(const OrbitalPayloadRequirements& requirements) const;

	void recordSatelliteLaunch(SatelliteType type);
	void recordOrbitalPayloadLaunch(int currentTurn);
};
