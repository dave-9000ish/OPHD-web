#include "RebelColony.h"

#include <NAS2D/Dictionary.h>
#include <NAS2D/ParserHelper.h>
#include <NAS2D/Xml/XmlElement.h>

#include <algorithm>


namespace
{
	int getStockAmount(const StorableResources& res, int food, int typeIndex)
	{
		if (typeIndex == 4) { return food; }
		if (typeIndex >= 0 && typeIndex < 4) { return res.resources[static_cast<std::size_t>(typeIndex)]; }
		return 0;
	}


	void addStockAmount(StorableResources& res, int& food, int typeIndex, int delta)
	{
		if (typeIndex == 4)
		{
			food = std::max(0, food + delta);
		}
		else if (typeIndex >= 0 && typeIndex < 4)
		{
			auto& slot = res.resources[static_cast<std::size_t>(typeIndex)];
			slot = std::max(0, slot + delta);
		}
	}
}


void RebelColony::reset()
{
	status = RebelStatus::Dormant;
	foundedTurn = 0;
	population = 0;
	attitude = 45;
	lowMoraleStreak = 0;
	highMoraleStreak = 0;
	highCrimeStreak = 0;
	tradesCompleted = 0;
	sectorX = 240;
	sectorY = 110;
	stock = {120, 120, 60, 60};
	foodStock = 200;
	standingOffer = {};
	nextOfferTurn = 0;
	nextRaidTurn = 0;
	recentLog.clear();
}


std::string_view RebelColony::statusLabel() const
{
	switch (status)
	{
		case RebelStatus::Dormant: return "No Splinter Faction";
		case RebelStatus::Active: return "Active Outpost";
		case RebelStatus::Reunified: return "Reunified";
		default: return "Dormant";
	}
}


std::string_view RebelColony::attitudeLabel() const
{
	if (status == RebelStatus::Reunified) { return "Unified"; }
	if (attitude < 25) { return "Hostile"; }
	if (attitude < 45) { return "Wary"; }
	if (attitude < 65) { return "Neutral"; }
	if (attitude < 85) { return "Cordial"; }
	return "Allied";
}


std::string_view RebelColony::resourceLabel(int typeIndex)
{
	switch (typeIndex)
	{
		case 0: return "Common Metals";
		case 1: return "Common Minerals";
		case 2: return "Rare Metals";
		case 3: return "Rare Minerals";
		case 4: return "Food";
		default: return "Resources";
	}
}


int RebelColony::resourceUnitValue(int typeIndex)
{
	switch (typeIndex)
	{
		case 0: return 10;
		case 1: return 8;
		case 2: return 16;
		case 3: return 18;
		case 4: return 4;
		default: return 10;
	}
}


void RebelColony::addLog(std::string entry)
{
	recentLog.insert(recentLog.begin(), std::move(entry));
	if (recentLog.size() > MaxLogEntries)
	{
		recentLog.resize(MaxLogEntries);
	}
}


void RebelColony::addTerraformingAweBonus(int milestonePct)
{
	if (status != RebelStatus::Active)
	{
		return;
	}
	attitude = std::clamp(attitude + 6, 0, 100);
	addLog("Terraforming " + std::to_string(milestonePct) + "% impressed rebels (+6 attitude).");
}


void RebelColony::chooseRemoteSector(int ccX, int ccY)
{
	// Place remote sector beacon well away from the player's Command Center inside 300x150 minimap
	sectorX = (ccX < 150) ? 248 : 52;
	sectorY = (ccY < 75) ? 116 : 34;
}


void RebelColony::spawn(const RebelTurnInput& input, bool organic)
{
	status = RebelStatus::Active;
	foundedTurn = input.currentTurn;
	population = std::max(14, input.playerPopulation / 10);
	attitude = organic ? 25 : 42;
	stock = {140, 140, 80, 80};
	foodStock = 240;
	standingOffer = {};
	nextOfferTurn = input.currentTurn + 8;
	nextRaidTurn = input.currentTurn + 12;
	chooseRemoteSector(input.playerCcX, input.playerCcY);

	if (organic)
	{
		addLog("T" + std::to_string(input.currentTurn) + ": Discontented colonists broke away to form a rival outpost.");
	}
	else
	{
		addLog("T" + std::to_string(input.currentTurn) + ": A dissident lander established a remote splinter sector.");
	}
}


void RebelColony::generateOffer(int currentTurn, uint32_t roll)
{
	static constexpr int GiveChoices[] = {0, 1, 4};
	static constexpr int GetChoices[] = {2, 3, 4};

	const int giveType = GiveChoices[roll % 3];
	int getType = GetChoices[(roll >> 4) % 3];
	if (getType == giveType) { getType = 3; }

	const int giveAmount = (giveType == 4) ? 60 : 25;
	const int getAmount = (getType == 4) ? 80 : 18;

	standingOffer.active = true;
	standingOffer.giveType = giveType;
	standingOffer.giveAmount = giveAmount;
	standingOffer.getType = getType;
	standingOffer.getAmount = getAmount;
	standingOffer.expiresTurn = currentTurn + 12;

	addLog("T" + std::to_string(currentTurn) + ": Offer - send " +
		std::to_string(giveAmount) + " " + std::string(resourceLabel(giveType)) +
		" for " + std::to_string(getAmount) + " " + std::string(resourceLabel(getType)) + ".");
}


RebelTurnOutcome RebelColony::evaluateTurn(const RebelTurnInput& input)
{
	RebelTurnOutcome outcome{};

	if (status == RebelStatus::Reunified)
	{
		return outcome;
	}

	if (input.playerMorale <= 300) { ++lowMoraleStreak; } else { lowMoraleStreak = 0; }
	if (input.meanCrimeRate >= 25) { ++highCrimeStreak; } else { highCrimeStreak = 0; }
	if (input.playerMorale >= 750) { ++highMoraleStreak; } else { highMoraleStreak = 0; }

	if (status == RebelStatus::Dormant)
	{
		if (input.currentTurn < 40)
		{
			return outcome;
		}

		const bool organicTrigger = (lowMoraleStreak >= 12) || (highCrimeStreak >= 8);
		if (organicTrigger)
		{
			spawn(input, true);
			outcome.justEmerged = true;
			outcome.organicSchism = true;
			outcome.populationToPlayer = -std::min(population, std::max(0, input.playerPopulation / 8));
			outcome.title = "Rebel Schism!";
			outcome.message = "Persistent unrest drove dissidents into a remote sector (" +
				std::to_string(sectorX) + ", " + std::to_string(sectorY) + "). Restore morale or open trade in Reports -> Planetary.";
			return outcome;
		}

		// Optional scripted dissident splinter on Medium/Hard so well-played runs still encounter the faction
		const bool eligibleDifficulty = (input.difficulty == Difficulty::Medium || input.difficulty == Difficulty::Hard);
		if (eligibleDifficulty && input.currentTurn >= 85 && input.currentTurn <= 120)
		{
			const int guaranteeTurn = (input.difficulty == Difficulty::Hard) ? 115 : 120;
			const bool moraledTrigger = (input.playerMorale < 650 && (input.roll % 100u) < 6u);
			const bool guaranteeTrigger = (input.currentTurn >= guaranteeTurn && input.playerMorale < 850);
			if (moraledTrigger || guaranteeTrigger)
			{
				spawn(input, false);
				outcome.justEmerged = true;
				outcome.organicSchism = false;
				outcome.title = "Splinter Colony Detected";
				outcome.message = "An independent dissident outpost has set up in remote sector (" +
					std::to_string(sectorX) + ", " + std::to_string(sectorY) + "). Monitor or trade with them in Reports -> Planetary.";
				return outcome;
			}
		}

		return outcome;
	}

	// ---- ACTIVE REBEL COLONY ----
	// Modest rebel economy growth
	stock.resources[0] += 3;
	stock.resources[1] += 3;
	stock.resources[2] += 2;
	stock.resources[3] += 2;
	foodStock += 5;
	if (input.currentTurn % 10 == 0 && population < 90)
	{
		++population;
	}

	// Gentle attitude drift
	if (input.currentTurn % 6 == 0)
	{
		if (input.playerMorale >= 750 && input.meanCrimeRate <= 5)
		{
			attitude = std::clamp(attitude + 1, 0, 100);
		}
		else if (input.playerMorale <= 350 || input.meanCrimeRate >= 20)
		{
			attitude = std::clamp(attitude - 2, 0, 100);
		}
	}

	// Bidirectional defections (matching original Outpost mechanics)
	if (input.playerMorale <= 250 && input.currentTurn % 4 == 0 && input.playerPopulation > 15)
	{
		const int amount = std::clamp(1 + static_cast<int>(input.roll % 3u), 1, 3);
		outcome.populationToPlayer = -amount;
		population += amount;
		attitude = std::clamp(attitude - 3, 0, 100);
		addLog("T" + std::to_string(input.currentTurn) + ": " + std::to_string(amount) + " colonists defected to the rebels.");
	}
	else if (input.playerMorale >= 800 && population > 0)
	{
		const int cadence = (input.terraformingStage >= 3) ? 4 : 5;
		if (input.currentTurn % cadence == 0)
		{
			const int amount = std::min(population, std::clamp(1 + static_cast<int>(input.roll % 3u), 1, 3));
			outcome.populationToPlayer = amount;
			population -= amount;
			attitude = std::clamp(attitude + 2, 0, 100);
			addLog("T" + std::to_string(input.currentTurn) + ": " + std::to_string(amount) + " rebels defected back to your colony.");
		}
	}

	// Check Peaceful Reunification
	if (attitude >= 85 && highMoraleStreak >= 10 && (tradesCompleted >= 2 || population <= 8))
	{
		status = RebelStatus::Reunified;
		standingOffer = {};
		outcome.justReunified = true;
		outcome.reunifiedPopulation = population;
		outcome.reunifiedResources = {
			stock.resources[0] / 2,
			stock.resources[1] / 2,
			stock.resources[2] / 2,
			stock.resources[3] / 2,
		};
		population = 0;
		outcome.title = "Colony Reunification!";
		outcome.message = "Inspired by your thriving colony, the rival outpost peacefully rejoined! +" +
			std::to_string(outcome.reunifiedPopulation) + " colonists and half their stockpile integrated (+6 unity morale).";
		addLog("T" + std::to_string(input.currentTurn) + ": Rebel colony peacefully reunified.");
		return outcome;
	}

	// Standing trade offers
	if (standingOffer.active && input.currentTurn > standingOffer.expiresTurn)
	{
		standingOffer = {};
		outcome.tradeOfferExpired = true;
		addLog("T" + std::to_string(input.currentTurn) + ": Previous trade offer expired.");
	}

	if (!standingOffer.active && attitude >= 25 && input.currentTurn >= nextOfferTurn)
	{
		generateOffer(input.currentTurn, input.roll);
		nextOfferTurn = input.currentTurn + 18;
		outcome.newTradeOffer = true;
		outcome.title = "Rebel Trade Offer";
		outcome.message = "The remote outpost is broadcasting a resource swap. Open Reports -> Planetary -> Diplomacy & Rebels.";
	}

	// Hostile raids when attitude drops low
	if (attitude < 25 && input.currentTurn >= nextRaidTurn)
	{
		nextRaidTurn = input.currentTurn + 14;
		outcome.hostileRaid = true;
		outcome.raidTargetProcessor = ((input.roll >> 2) % 3u) == 0;
		const float scale = input.hasStrongPolice ? 0.40f : 1.0f;
		outcome.raidedResources = {
			static_cast<int>(10.0f * scale),
			static_cast<int>(8.0f * scale),
			static_cast<int>(5.0f * scale),
			static_cast<int>(5.0f * scale),
		};
		outcome.title = input.hasStrongPolice ? "Rebel Raid Partially Repelled" : "Rebel Sabotage Raid!";
		outcome.message = input.hasStrongPolice
			? "Police patrols blunted a hostile rebel raid. Minor supplies lost."
			: "Hostile rebels raided your perimeter and stole supplies. Improve attitude with aid or boost morale.";
		addLog("T" + std::to_string(input.currentTurn) + ": Hostile rebel raid on colony perimeter.");
	}

	return outcome;
}


bool RebelColony::acceptStandingOffer(StorableResources& playerResources, int& playerFood, int currentTurn, std::string& resultMsg)
{
	if (status != RebelStatus::Active || !standingOffer.active)
	{
		resultMsg = "No active trade offer to accept.";
		return false;
	}

	const int have = getStockAmount(playerResources, playerFood, standingOffer.giveType);
	if (have < standingOffer.giveAmount)
	{
		resultMsg = "Insufficient " + std::string(resourceLabel(standingOffer.giveType)) + ".";
		return false;
	}

	addStockAmount(playerResources, playerFood, standingOffer.giveType, -standingOffer.giveAmount);
	addStockAmount(stock, foodStock, standingOffer.giveType, standingOffer.giveAmount);
	addStockAmount(playerResources, playerFood, standingOffer.getType, standingOffer.getAmount);
	addStockAmount(stock, foodStock, standingOffer.getType, -standingOffer.getAmount);

	standingOffer = {};
	++tradesCompleted;
	attitude = std::clamp(attitude + 8, 0, 100);
	nextOfferTurn = currentTurn + 16;
	resultMsg = "Trade completed! Attitude +8.";
	addLog("T" + std::to_string(currentTurn) + ": Accepted standing trade offer (+8 attitude).");
	return true;
}


void RebelColony::declineStandingOffer(int currentTurn)
{
	if (!standingOffer.active)
	{
		return;
	}
	standingOffer = {};
	attitude = std::clamp(attitude - 2, 0, 100);
	nextOfferTurn = currentTurn + 15;
	addLog("T" + std::to_string(currentTurn) + ": Declined trade offer (-2 attitude).");
}


bool RebelColony::sendAidOrProposeTrade(
	int giveType,
	int giveAmount,
	int getType,
	int getAmount,
	StorableResources& playerResources,
	int& playerFood,
	int currentTurn,
	std::string& resultMsg)
{
	if (status != RebelStatus::Active)
	{
		resultMsg = "No active rebel colony.";
		return false;
	}

	if (giveAmount <= 0 || getStockAmount(playerResources, playerFood, giveType) < giveAmount)
	{
		resultMsg = "Insufficient " + std::string(resourceLabel(giveType)) + ".";
		return false;
	}

	if (getAmount == 0)
	{
		// Goodwill aid gift
		addStockAmount(playerResources, playerFood, giveType, -giveAmount);
		addStockAmount(stock, foodStock, giveType, giveAmount);
		attitude = std::clamp(attitude + 10, 0, 100);
		++tradesCompleted;
		resultMsg = "Sent goodwill aid! Attitude +10.";
		addLog("T" + std::to_string(currentTurn) + ": Sent " + std::to_string(giveAmount) + " " +
			std::string(resourceLabel(giveType)) + " in aid (+10 attitude).");
		return true;
	}

	const int giveValue = giveAmount * resourceUnitValue(giveType);
	const int getValue = getAmount * resourceUnitValue(getType);
	if (giveValue * 100 < getValue * 80)
	{
		resultMsg = "Rebels rejected the offer as unfair.";
		return false;
	}

	if (getStockAmount(stock, foodStock, getType) < getAmount)
	{
		resultMsg = "Rebels lack enough " + std::string(resourceLabel(getType)) + ".";
		return false;
	}

	addStockAmount(playerResources, playerFood, giveType, -giveAmount);
	addStockAmount(stock, foodStock, giveType, giveAmount);
	addStockAmount(playerResources, playerFood, getType, getAmount);
	addStockAmount(stock, foodStock, getType, -getAmount);

	attitude = std::clamp(attitude + 5, 0, 100);
	++tradesCompleted;
	resultMsg = "Trade accepted! Attitude +5.";
	addLog("T" + std::to_string(currentTurn) + ": Traded " + std::to_string(giveAmount) + " " +
		std::string(resourceLabel(giveType)) + " for " + std::to_string(getAmount) + " " +
		std::string(resourceLabel(getType)) + " (+5 attitude).");
	return true;
}


NAS2D::Xml::XmlElement* RebelColony::serialize() const
{
	auto* el = new NAS2D::Xml::XmlElement("rebels");
	el->attribute("status", static_cast<int>(status));
	el->attribute("founded_turn", foundedTurn);
	el->attribute("population", population);
	el->attribute("attitude", attitude);
	el->attribute("low_streak", lowMoraleStreak);
	el->attribute("high_streak", highMoraleStreak);
	el->attribute("crime_streak", highCrimeStreak);
	el->attribute("trades", tradesCompleted);
	el->attribute("sector_x", sectorX);
	el->attribute("sector_y", sectorY);
	el->attribute("cm", stock.resources[0]);
	el->attribute("cn", stock.resources[1]);
	el->attribute("rm", stock.resources[2]);
	el->attribute("rn", stock.resources[3]);
	el->attribute("food", foodStock);
	el->attribute("next_offer", nextOfferTurn);
	el->attribute("next_raid", nextRaidTurn);
	el->attribute("offer_active", standingOffer.active ? 1 : 0);
	el->attribute("offer_give_t", standingOffer.giveType);
	el->attribute("offer_give_a", standingOffer.giveAmount);
	el->attribute("offer_get_t", standingOffer.getType);
	el->attribute("offer_get_a", standingOffer.getAmount);
	el->attribute("offer_exp", standingOffer.expiresTurn);
	return el;
}


void RebelColony::deserialize(const NAS2D::Xml::XmlElement* element)
{
	if (!element)
	{
		reset();
		return;
	}
	const auto dict = NAS2D::attributesToDictionary(*element);
	status = static_cast<RebelStatus>(std::clamp(dict.get<int>("status", 0), 0, 2));
	foundedTurn = std::max(0, dict.get<int>("founded_turn", 0));
	population = std::max(0, dict.get<int>("population", 0));
	attitude = std::clamp(dict.get<int>("attitude", 45), 0, 100);
	lowMoraleStreak = std::max(0, dict.get<int>("low_streak", 0));
	highMoraleStreak = std::max(0, dict.get<int>("high_streak", 0));
	highCrimeStreak = std::max(0, dict.get<int>("crime_streak", 0));
	tradesCompleted = std::max(0, dict.get<int>("trades", 0));
	sectorX = std::clamp(dict.get<int>("sector_x", 240), 10, 290);
	sectorY = std::clamp(dict.get<int>("sector_y", 110), 10, 140);
	stock.resources[0] = std::max(0, dict.get<int>("cm", 120));
	stock.resources[1] = std::max(0, dict.get<int>("cn", 120));
	stock.resources[2] = std::max(0, dict.get<int>("rm", 60));
	stock.resources[3] = std::max(0, dict.get<int>("rn", 60));
	foodStock = std::max(0, dict.get<int>("food", 200));
	nextOfferTurn = std::max(0, dict.get<int>("next_offer", 0));
	nextRaidTurn = std::max(0, dict.get<int>("next_raid", 0));
	standingOffer.active = dict.get<int>("offer_active", 0) != 0;
	standingOffer.giveType = std::clamp(dict.get<int>("offer_give_t", 0), 0, 4);
	standingOffer.giveAmount = std::max(0, dict.get<int>("offer_give_a", 0));
	standingOffer.getType = std::clamp(dict.get<int>("offer_get_t", 2), 0, 4);
	standingOffer.getAmount = std::max(0, dict.get<int>("offer_get_a", 0));
	standingOffer.expiresTurn = std::max(0, dict.get<int>("offer_exp", 0));
	recentLog.clear();
}
