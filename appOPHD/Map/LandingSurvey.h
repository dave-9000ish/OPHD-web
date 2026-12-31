#pragma once

#include "RouteFinder.h"

#include <libOPHD/DirectionOffset.h>
#include <libOPHD/EnumStructureID.h>
#include <libOPHD/StorableResources.h>

#include <array>
#include <optional>
#include <span>
#include <utility>
#include <vector>


class OreDeposit;


namespace seed
{
	constexpr auto CommandOffset = DirectionNorthEast;
	constexpr auto SmelterOffset = DirectionSouthEast;
	constexpr std::array Structures{
		std::pair{DirectionNorth, StructureID::Tube},
		std::pair{DirectionSouth, StructureID::Tube},
		std::pair{DirectionWest, StructureID::Tube},
		std::pair{DirectionEast, StructureID::Tube},
		std::pair{DirectionNorthWest, StructureID::SeedPower},
		std::pair{CommandOffset, StructureID::CommandCenter},
		std::pair{DirectionSouthWest, StructureID::SeedFactory},
		std::pair{SmelterOffset, StructureID::SeedSmelter},
	};
}


struct LandingSite
{
	enum class Rating { Unsuitable, Poor, Challenging, Good, Excellent };

	struct Mine
	{
		const OreDeposit* deposit;
		int cost;
		int trucks;
		StorableResources firstLevel;
	};

	NAS2D::Point<int> center;
	const char* obstruction = nullptr;
	int inRange = 0;
	int clearTiles = 0;
	int exits = 0;
	std::vector<Mine> mines;

	Rating rating() const;
	int score() const;
	int easyMines() const;
	std::span<const Mine> starterMines() const;
	StorableResources starterReserves() const;
	bool limitedCommonOre() const;
	bool openTerrain() const;
	bool hasDetails() const { return !mines.empty() && exits > 0; }
};


class LandingSurvey
{
public:
	enum class Mode { Start, Suggested, Manual };

	explicit LandingSurvey(TileMap& map);
	static const char* obstruction(const TileMap& map, NAS2D::Point<int> center);
	void suggest();
	void select(std::size_t index);
	void manual();
	void preview(NAS2D::Point<int> center, bool pin);

	const int range;
	Mode mode = Mode::Start;
	std::size_t selected = 0;
	bool pinned = false;
	bool details = false;
	bool surveyed = false;
	std::optional<LandingSite> site;
	std::vector<LandingSite> suggestions;

private:
	LandingSite evaluate(NAS2D::Point<int> center);
	std::vector<NAS2D::Point<int>> candidates() const;

	TileMap& mMap;
	RouteFinder mRoutes;
};
