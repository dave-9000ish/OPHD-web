#include "OreHaulRoutes.h"

#include "Route.h"
#include "Tile.h"
#include "../StructureManager.h"
#include "../MapObjects/Structures/MineFacility.h"

#include <libOPHD/EnumStructureID.h>

#include <algorithm>
#include <map>
#include <stdexcept>
#include <utility>


namespace
{
	/**<
	 * The number of times a truck can traverse the shortest possible path
	 * between a mine and a smelter (adjacent to one another). A truck can move 1
	 * unit of ore per trip. The shortest path cost is 0.50f. This number
	 * represents 100 round trips between the mine/smelter for effectively 100
	 * units of ore transported per turn.
	 */
	constexpr int ShortestPathTraversalCount{1000};
	constexpr int LoadUnloadTime{36};

	std::map<const MineFacility*, Route> routeTable;
}


OreHaulRoutes::OreHaulRoutes(TileMap& tileMap, const StructureManager& structureManager) :
	mRouteFinder{tileMap},
	mStructureManager{structureManager}
{
}


bool OreHaulRoutes::hasRoute(const MineFacility& mineFacility) const
{
	return routeTable.find(&mineFacility) != routeTable.end();
}


bool OreHaulRoutes::blockedBySmelterCapacity(const MineFacility& mineFacility) const
{
	return mAtSmelterCapMines.find(&mineFacility) != mAtSmelterCapMines.end();
}


const Route& OreHaulRoutes::getRoute(const MineFacility& mineFacility) const
{
	if (!hasRoute(mineFacility))
	{
		throw std::runtime_error("Called getRoute when no valid route");
	}
	return routeTable.at(&mineFacility);
}


int OreHaulRoutes::getRouteCost(const MineFacility& mineFacility) const
{
	return getRoute(mineFacility).cost;
}


int OreHaulRoutes::getOreHaulCapacity(const MineFacility& mineFacility) const
{
	if (!hasRoute(mineFacility)) { return 0; }
	const auto routeCost = LoadUnloadTime + getRouteCost(mineFacility);
	return ShortestPathTraversalCount * mineFacility.assignedTrucks() / routeCost;
}


void OreHaulRoutes::removeMine(const MineFacility& mineFacility)
{
	routeTable.erase(&mineFacility);
	mAtSmelterCapMines.erase(&mineFacility);
}


void OreHaulRoutes::clear()
{
	routeTable.clear();
	mAtSmelterCapMines.clear();
}


void OreHaulRoutes::updateRoutes()
{
	routeTable.clear();
	mAtSmelterCapMines.clear();

	const auto structureIsSmelter = [](const Structure& structure) { return structure.isSmelter() && structure.operational(); };
	const auto structureIsOperableMine = [](const Structure& structure) { return structure.isMineFacility() && structure.isOperable(); };
	const auto& smelters = mStructureManager.getStructures(structureIsSmelter);
	if (smelters.empty()) { return; }

	const auto& mines = mStructureManager.getStructures(structureIsOperableMine);

	// Pre-compute shortest route cost so closest mines receive smelter intake bays first
	std::vector<std::pair<int, const MineFacility*>> reachableMines;
	reachableMines.reserve(mines.size());
	for (const auto* minePtr : mines)
	{
		const auto probe = mRouteFinder.findLowestCostRoute(minePtr, smelters);
		if (!probe.isEmpty())
		{
			if (const auto* mine = dynamic_cast<const MineFacility*>(minePtr))
			{
				reachableMines.emplace_back(probe.cost, mine);
			}
		}
	}

	std::sort(reachableMines.begin(), reachableMines.end());

	auto maxBaysFor = [](const Structure& s) -> int
	{
		return (s.structureId() == StructureID::SeedSmelter)
			? MaxMinesPerSeedSmelter
			: MaxMinesPerSmelter;
	};

	std::map<const Structure*, int> smelterAssigned;
	for (const auto* s : smelters)
	{
		smelterAssigned[s] = 0;
	}

	for (const auto& [cost, mine] : reachableMines)
	{
		(void)cost;
		StructureList availableSmelters;
		availableSmelters.reserve(smelters.size());
		for (auto* s : smelters)
		{
			if (smelterAssigned[s] < maxBaysFor(*s))
			{
				availableSmelters.push_back(s);
			}
		}

		if (availableSmelters.empty())
		{
			mAtSmelterCapMines.insert(mine);
			continue;
		}

		auto newRoute = mRouteFinder.findLowestCostRoute(mine, availableSmelters);
		if (!newRoute.isEmpty())
		{
			const auto* assignedSmelter = newRoute.path.back()->structure();
			++smelterAssigned[assignedSmelter];
			routeTable[mine] = std::move(newRoute);
		}
		else
		{
			mAtSmelterCapMines.insert(mine);
		}
	}
}


void OreHaulRoutes::transportOreFromMines()
{
	for (const auto* mineFacilityPtr : mStructureManager.getStructures<MineFacility>())
	{
		auto routeIt = routeTable.find(mineFacilityPtr);
		if (routeIt != routeTable.end())
		{
			const auto& route = routeIt->second;
			auto& smelter = *route.path.back()->structure();
			auto& mineFacility = dynamic_cast<MineFacility&>(*route.path.front()->structure());

			if (!smelter.operational()) { continue; }

			const int oreHaulCapacity = getOreHaulCapacity(mineFacility);
			const auto movementCap = StorableResources{oreHaulCapacity, oreHaulCapacity, oreHaulCapacity, oreHaulCapacity};

			auto& mineStorage = mineFacility.storage();
			auto& smelterStored = smelter.production();

			const auto oreAvailable = smelterStored + mineStorage.cap(movementCap);
			const auto newSmelterStored = oreAvailable.cap(smelter.rawOreStorageCapacity());
			const auto movedOre = newSmelterStored - smelterStored;

			mineStorage -= movedOre;
			smelterStored = newSmelterStored;
		}
	}
}


std::vector<Tile*> OreHaulRoutes::getRouteOverlay() const
{
	std::vector<Tile*> routeTiles;
	for (auto& [_, route] : routeTable)
	{
		for (auto* tile : route.path)
		{
			routeTiles.push_back(tile);
		}
	}
	return routeTiles;
}


std::vector<OreHaulRoutes::ActiveSurfaceRoute> OreHaulRoutes::activeSurfaceRoutePaths() const
{
	std::vector<ActiveSurfaceRoute> paths;
	for (const auto& [mine, route] : routeTable)
	{
		if (!mine || !mine->operational() || mine->assignedTrucks() <= 0 || route.path.size() < 2)
		{
			continue;
		}
		std::vector<NAS2D::Point<int>> pts;
		pts.reserve(route.path.size());
		for (const auto* tile : route.path)
		{
			if (tile && tile->xyz().z == 0)
			{
				pts.push_back(tile->xyz().xy);
			}
		}
		if (pts.size() >= 2)
		{
			paths.push_back({std::move(pts), mine->assignedTrucks()});
		}
	}
	return paths;
}
