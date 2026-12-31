#pragma once

#include "RouteFinder.h"

#include <NAS2D/Math/Point.h>

#include <set>
#include <vector>


struct Route;
class Tile;
class TileMap;
class MineFacility;
class StructureManager;


class OreHaulRoutes
{
public:
	static constexpr int MaxMinesPerSeedSmelter{2};
	static constexpr int MaxMinesPerSmelter{3};

	OreHaulRoutes(TileMap& tileMap, const StructureManager& structureManager);

	bool hasRoute(const MineFacility& mineFacility) const;
	bool blockedBySmelterCapacity(const MineFacility& mineFacility) const;
	const Route& getRoute(const MineFacility& mineFacility) const;
	int getRouteCost(const MineFacility& mineFacility) const;
	int getOreHaulCapacity(const MineFacility& mineFacility) const;

	static int haulCapacity(int routeCost, int trucks);
	void removeMine(const MineFacility& mineFacility);
	void clear();

	void updateRoutes();
	void transportOreFromMines();

	struct ActiveSurfaceRoute
	{
		std::vector<NAS2D::Point<int>> tiles;
		int assignedTrucks{0};
	};

	std::vector<Tile*> getRouteOverlay() const;
	std::vector<ActiveSurfaceRoute> activeSurfaceRoutePaths() const;

private:
	RouteFinder mRouteFinder;
	const StructureManager& mStructureManager;
	std::set<const MineFacility*> mAtSmelterCapMines;
};
