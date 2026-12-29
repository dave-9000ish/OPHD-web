#pragma once

#include "StorableResources.h"

#include <string>
#include <string_view>


namespace NAS2D::Xml
{
	class XmlElement;
}


enum class TerraformingPlanet
{
	Mars,
	Mercury,
	Ganymede,
};


struct TerraformingTurnInput
{
	int currentTurn = 0;
	int operationalProcessors = 0;
	int operationalAgridomes = 0;
	bool ecoSeedingUnlocked = false;
};


struct TerraformingRates
{
	float atmosphere = 0.0f;
	float temperature = 0.0f;
	float water = 0.0f;
	float biomass = 0.0f;
};


struct TerraformingTurnOutcome
{
	int crossedMilestone = 0; // 0, 25, 50, 75, or 100
	bool justAchievedVictory = false;
	std::string title;
	std::string message;
};


struct Terraforming
{
	static constexpr int TechIdAtmosphericEngineering = 4030;
	static constexpr int TechIdOrbitalClimateControl = 4040;
	static constexpr int TechIdPlanetaryEcoSeeding = 4050;
	static constexpr int MaxOrbitalMirrors = 6;
	static constexpr int MaxCometRedirects = 6;

	TerraformingPlanet planet = TerraformingPlanet::Mars;
	float atmosphere = 5.0f;
	float temperature = 12.0f;
	float water = 4.0f;
	float biomass = 0.0f;

	int orbitalMirrors = 0;
	int cometRedirects = 0;
	int highestMilestoneReached = 0;
	bool victoryAchieved = false;
	int victoryTurn = 0;

	void resetForPlanet(TerraformingPlanet targetPlanet);
	static TerraformingPlanet planetFromTilesetPath(std::string_view tilesetPath);

	int overallPercent() const;
	int stage() const;
	std::string_view stageName() const;

	// Gameplay payoff accessors
	float stormDamageMultiplier() const;
	float chapCapacityMultiplier() const;
	bool isShirtSleeveWorld() const;
	float agridomeFoodMultiplier() const;
	int moraleBonus() const;

	// Orbital climate missions (launched via Mass Driver)
	static StorableResources orbitalMirrorCost();
	static StorableResources cometRedirectCost();
	static std::string_view mirrorLabel(TerraformingPlanet p);
	static std::string_view mirrorDescription(TerraformingPlanet p);
	bool canLaunchOrbitalMirror() const;
	bool canLaunchCometRedirect() const;
	void recordOrbitalMirrorLaunch();
	void recordCometRedirectLaunch();

	TerraformingRates estimateRates(const TerraformingTurnInput& input) const;
	TerraformingTurnOutcome evaluateTurn(const TerraformingTurnInput& input);

	NAS2D::Xml::XmlElement* serialize() const;
	void deserialize(const NAS2D::Xml::XmlElement* element);
};
