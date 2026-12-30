#include "LandingSurvey.h"

#include "OreHaulRoutes.h"
#include "Tile.h"
#include "TileMap.h"
#include "../MapObjects/Structures/MineFacility.h"
#include "../StructureCatalog.h"

#include <libOPHD/EnumTerrainType.h>
#include <libOPHD/MapObjects/OreDeposit.h>
#include <libOPHD/MapObjects/StructureType.h>

#include <NAS2D/Math/PointInRectangleRange.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>


namespace
{
	using Point = NAS2D::Point<int>;

	NAS2D::Rectangle<int> footprint(Point center)
	{
		return {center + DirectionNorthWest, {3, 3}};
	}


	int estimateDistance(const TileMap& map, Point center, int range)
	{
		const int unavailable = range * 2;
		int first = unavailable;
		int second = unavailable;
		for (const auto* deposit : map.oreDeposits())
		{
			if ((deposit->location() - (center + seed::CommandOffset)).lengthSquared() > range * range) { continue; }
			const auto delta = deposit->location() - (center + seed::SmelterOffset);
			const int distance = std::abs(delta.x) + std::abs(delta.y);
			if (distance < first)
			{
				second = first;
				first = distance;
			}
			else if (distance < second) { second = distance; }
		}
		return first == unavailable ? std::numeric_limits<int>::max() : first * 2 + second;
	}


	int trucksNeeded(int cost)
	{
		int trucks = 1;
		while (trucks <= MineFacility::MaxTruckCount && OreHaulRoutes::haulCapacity(cost, trucks) < MineFacility::BaseMineProductionRate) { ++trucks; }
		return trucks;
	}


	void surveyGround(const TileMap& map, LandingSite& site)
	{
		for (const auto direction : DirectionClockwise4)
		{
			const auto& tile = map.getTile({site.center + direction * 2, 0});
			if (!tile.isImpassable() && !tile.hasOreDeposit()) { ++site.exits; }
		}

		const auto pad = footprint(site.center);
		for (const auto point : NAS2D::PointInRectangleRange{pad.inset(-2)})
		{
			if (pad.contains(point)) { continue; }
			const auto& tile = map.getTile({point, 0});
			if (tile.index() <= TerrainType::Clear && !tile.hasOreDeposit()) { ++site.clearTiles; }
		}
	}
}


bool LandingSite::openTerrain() const
{
	return exits >= 3 && clearTiles >= 20;
}


int LandingSite::easyMines() const
{
	return static_cast<int>(std::ranges::count(mines, 1, &Mine::trucks));
}


std::span<const LandingSite::Mine> LandingSite::starterMines() const
{
	constexpr std::size_t bays = OreHaulRoutes::MaxMinesPerSeedSmelter;
	return std::span{mines}.first(std::min(bays, mines.size()));
}


StorableResources LandingSite::starterReserves() const
{
	StorableResources reserves{};
	for (const auto& mine : starterMines()) { reserves += mine.firstLevel; }
	return reserves;
}


bool LandingSite::limitedCommonOre() const
{
	constexpr int targetTurns = 80;
	const auto reserves = starterReserves();
	const int target = targetTurns * MineFacility::BaseMineProductionRate * static_cast<int>(starterMines().size());
	return std::min(reserves.resources[0], reserves.resources[1]) < target;
}


LandingSite::Rating LandingSite::rating() const
{
	if (obstruction) { return Rating::Unsuitable; }
	if (mines.empty() || exits == 0 || mines.front().trucks > 2) { return Rating::Poor; }
	if (exits < 2 || mines.front().trucks > 1) { return Rating::Challenging; }
	if (mines.size() >= 2 && mines[1].trucks == 1 && openTerrain() && !limitedCommonOre()) { return Rating::Excellent; }
	if (mines.size() >= 2 && mines[1].trucks <= 2) { return Rating::Good; }
	return Rating::Challenging;
}


int LandingSite::score() const
{
	int result = static_cast<int>(rating()) * 1000 + clearTiles + exits * 10;
	const auto starters = starterMines();
	for (std::size_t i = 0; i < starters.size(); ++i)
	{
		result += (i == 0 ? 2 : 1) * (150 - std::min(140, starters[i].cost));
	}
	if (mines.size() > starters.size()) { result += 25; }

	// Complementary veins can cover each other's shortages. Favor the scarcer building material.
	const auto reserves = starterReserves();
	const int metals = reserves.resources[0];
	const int minerals = reserves.resources[1];
	const int balancedSupply = (std::min(metals, minerals) + (metals + minerals) / 2) / 2;
	result += balancedSupply / MineFacility::BaseMineProductionRate;
	return result;
}


LandingSurvey::LandingSurvey(TileMap& map) :
	range{StructureCatalog::getType(StructureID::CommandCenter).commRange},
	mMap{map},
	mRoutes{map}
{}


const char* LandingSurvey::obstruction(const TileMap& map, Point center)
{
	if (!map.area().inset(4).contains(center)) { return "Too close to the map edge"; }
	for (const auto offset : DirectionScan3x3)
	{
		const auto& tile = map.getTile({center + offset, 0});
		if (tile.isImpassable()) { return "Impassable terrain"; }
		if (tile.hasOreDeposit()) { return "Ore deposit in landing area"; }
		if (tile.hasMapObject()) { return "Landing area occupied"; }
	}
	return nullptr;
}


LandingSite LandingSurvey::evaluate(Point center)
{
	LandingSite result{};
	result.center = center;
	result.obstruction = obstruction(mMap, center);
	if (result.obstruction) { return result; }

	surveyGround(mMap, result);
	const auto command = center + seed::CommandOffset;
	auto& smelter = mMap.getTile({center + seed::SmelterOffset, 0});
	for (const auto* deposit : mMap.oreDeposits())
	{
		if ((deposit->location() - command).lengthSquared() > range * range) { continue; }
		++result.inRange;
		auto& mine = mMap.getTile({deposit->location(), 0});
		const int cost = mRoutes.projectedHaulCost(mine, smelter, footprint(center));
		if (cost > 0) { result.mines.push_back({deposit, cost, trucksNeeded(cost), deposit->veinYieldForDepth(1)}); }
	}
	std::ranges::stable_sort(result.mines, {}, &LandingSite::Mine::cost);
	return result;
}


std::vector<Point> LandingSurvey::candidates() const
{
	// Keep the closest approach in each patch, then check actual routes on the shortlist.
	constexpr int patch = 5;
	constexpr std::size_t maxRouteChecks = 120;
	const auto area = mMap.area().inset(4);
	const int columns = (mMap.size().x + patch - 1) / patch;
	const int rows = (mMap.size().y + patch - 1) / patch;
	struct Candidate
	{
		int distance = std::numeric_limits<int>::max();
		Point center{};
	};
	std::vector<Candidate> shortlist(static_cast<std::size_t>(rows * columns));
	for (const auto center : NAS2D::PointInRectangleRange{area})
	{
		const int distance = estimateDistance(mMap, center, range);
		if (distance == std::numeric_limits<int>::max()) { continue; }
		auto& best = shortlist[static_cast<std::size_t>(center.y / patch * columns + center.x / patch)];
		if (distance >= best.distance || obstruction(mMap, center)) { continue; }
		best = {distance, center};
	}

	std::ranges::stable_sort(shortlist, {}, &Candidate::distance);
	std::vector<Point> result;
	for (const auto& candidate : shortlist)
	{
		if (candidate.distance == std::numeric_limits<int>::max() || result.size() >= maxRouteChecks) { break; }
		result.push_back(candidate.center);
	}
	return result;
}


void LandingSurvey::suggest()
{
	if (!surveyed)
	{
		surveyed = true;
		std::vector<LandingSite> sites;
		for (const auto point : candidates())
		{
			auto candidate = evaluate(point);
			if (candidate.hasDetails()) { sites.push_back(std::move(candidate)); }
		}
		std::ranges::stable_sort(sites, std::greater{}, &LandingSite::score);
		for (const auto& candidate : sites)
		{
			if (std::ranges::any_of(suggestions, [&](const LandingSite& other) {
				return (other.center - candidate.center).lengthSquared() < 20 * 20 ||
					other.mines.front().deposit == candidate.mines.front().deposit;
			})) { continue; }
			suggestions.push_back(candidate);
			if (suggestions.size() == 3) { break; }
		}
	}
	if (suggestions.empty()) { manual(); }
	else { select(0); }
}


void LandingSurvey::select(std::size_t index)
{
	mode = Mode::Suggested;
	selected = index;
	site = suggestions.at(index);
	pinned = true;
}


void LandingSurvey::manual()
{
	mode = Mode::Manual;
	site.reset();
	pinned = false;
}


void LandingSurvey::preview(Point center, bool pin)
{
	if (mode != Mode::Manual || (pinned && !pin)) { return; }
	if (!site || center != site->center) { site = evaluate(center); }
	pinned = pin && !site->obstruction;
}
