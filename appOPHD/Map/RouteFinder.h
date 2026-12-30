#pragma once

#include <NAS2D/Math/Rectangle.h>

#include <vector>
#include <memory>


namespace micropather
{
	class MicroPather;
}


struct Route;
class Structure;
class Tile;
class TileMap;
class TileMapGraph;


class RouteFinder
{
public:
	RouteFinder(TileMap& tileMap);
	~RouteFinder();

	Route findLowestCostRoute(const Structure* mineFacility, const std::vector<Structure*>& smelters);

	int projectedHaulCost(Tile& deposit, Tile& smelter, NAS2D::Rectangle<int> footprint);

private:
	std::unique_ptr<TileMapGraph> mTileMapGraph;
	std::unique_ptr<micropather::MicroPather> mPathSolver;
};
