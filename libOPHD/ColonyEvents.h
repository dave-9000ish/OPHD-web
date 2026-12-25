#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>


enum class ColonyEventType
{
	None,
	SolarStorm,
	MeteorShower,
	PlagueOutbreak,
	DustStorm,
	SeismicTremor,
	ScientificBreakthrough,
	MineralDiscovery,
};


struct TransientModifier
{
	std::string label;
	int moraleDelta = 0;
	float fertilityDelta = 0.0f;
	int turnsRemaining = 0;
};


struct PendingColonyEvent
{
	ColonyEventType type = ColonyEventType::None;
	int turnsUntilImpact = 0;
	bool warned = false;
};


struct EventCountermeasures
{
	bool solarStormPrediction = false;
	bool meteorPrediction = false;
	bool plaguePrediction = false;
	bool plagueImmunity = false;
};


struct ColonyEventOutcome
{
	ColonyEventType triggered = ColonyEventType::None;
	bool isWarning = false;
	bool prevented = false;
	bool mitigated = false;
	int moraleDelta = 0;
	int surfaceDamage = 0;
	int undergroundDamage = 0;
	int bonusResources = 0;
	int bonusResearch = 0;
	std::string title;
	std::string message;
};


class ColonyEvents
{
public:
	static constexpr int GracePeriodTurns = 20;

	void addModifier(TransientModifier modifier);
	void tickModifiers();

	int totalMoraleModifier() const;
	float totalFertilityModifier() const;

	const std::vector<TransientModifier>& modifiers() const { return mModifiers; }
	const PendingColonyEvent& pendingEvent() const { return mPending; }
	int cooldownTurns() const { return mCooldownTurns; }
	int lastEventTurn() const { return mLastEventTurn; }
	int eventsSurvived() const { return mEventsSurvived; }

	void restoreState(
		int cooldown,
		int lastTurn,
		int survived,
		PendingColonyEvent pending,
		std::vector<TransientModifier> modifiers
	);

	ColonyEventOutcome evaluateTurn(
		int currentTurn,
		uint32_t roll,
		const EventCountermeasures& countermeasures
	);

	static std::string_view eventName(ColonyEventType type);
	static EventCountermeasures countermeasuresFromTechIds(const std::vector<int>& completedTechIds);

private:
	ColonyEventOutcome resolvePendingEvent(
		int currentTurn,
		uint32_t roll,
		const EventCountermeasures& countermeasures
	);

	std::vector<TransientModifier> mModifiers;
	PendingColonyEvent mPending{};
	int mCooldownTurns = 18;
	int mLastEventTurn = 0;
	int mEventsSurvived = 0;
};
