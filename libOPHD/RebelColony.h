#pragma once

#include "EnumDifficulty.h"
#include "StorableResources.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>


namespace NAS2D::Xml
{
	class XmlElement;
}


enum class RebelStatus
{
	Dormant,
	Active,
	Reunified,
};


struct RebelTradeOffer
{
	bool active = false;
	int giveType = 0; // 0=CM, 1=CN, 2=RM, 3=RN, 4=Food
	int giveAmount = 0;
	int getType = 2;
	int getAmount = 0;
	int expiresTurn = 0;
};


struct RebelTurnInput
{
	int currentTurn = 0;
	Difficulty difficulty = Difficulty::Medium;
	int playerPopulation = 0;
	int playerMorale = 500;
	int meanCrimeRate = 0;
	int terraformingStage = 0;
	int playerCcX = 150;
	int playerCcY = 75;
	bool hasStrongPolice = false;
	uint32_t roll = 0;
};


struct RebelTurnOutcome
{
	bool justEmerged = false;
	bool organicSchism = false;
	bool justReunified = false;
	bool newTradeOffer = false;
	bool tradeOfferExpired = false;
	int populationToPlayer = 0; // >0 = joined player, <0 = defected to rebels
	bool hostileRaid = false;
	bool raidTargetProcessor = false;
	StorableResources raidedResources{};
	int reunifiedPopulation = 0;
	StorableResources reunifiedResources{};
	std::string title;
	std::string message;
};


class RebelColony
{
public:
	static constexpr std::size_t MaxLogEntries = 8;

	RebelStatus status = RebelStatus::Dormant;
	int foundedTurn = 0;
	int population = 0;
	int attitude = 45; // 0 hostile .. 100 friendly
	int lowMoraleStreak = 0;
	int highMoraleStreak = 0;
	int highCrimeStreak = 0;
	int tradesCompleted = 0;
	int sectorX = 240;
	int sectorY = 110;
	StorableResources stock{120, 120, 60, 60};
	int foodStock = 200;
	RebelTradeOffer standingOffer{};
	int nextOfferTurn = 0;
	int nextRaidTurn = 0;
	std::vector<std::string> recentLog;

	void reset();
	std::string_view statusLabel() const;
	std::string_view attitudeLabel() const;
	bool isHostile() const { return status == RebelStatus::Active && attitude < 25; }

	void addTerraformingAweBonus(int milestonePct);
	void addLog(std::string entry);

	RebelTurnOutcome evaluateTurn(const RebelTurnInput& input);

	bool acceptStandingOffer(StorableResources& playerResources, int& playerFood, int currentTurn, std::string& resultMsg);
	void declineStandingOffer(int currentTurn);
	bool sendAidOrProposeTrade(
		int giveType,
		int giveAmount,
		int getType,
		int getAmount,
		StorableResources& playerResources,
		int& playerFood,
		int currentTurn,
		std::string& resultMsg
	);

	static std::string_view resourceLabel(int typeIndex);
	static int resourceUnitValue(int typeIndex);

	NAS2D::Xml::XmlElement* serialize() const;
	void deserialize(const NAS2D::Xml::XmlElement* element);

private:
	void spawn(const RebelTurnInput& input, bool organic);
	void generateOffer(int currentTurn, uint32_t roll);
	void chooseRemoteSector(int ccX, int ccY);
};
