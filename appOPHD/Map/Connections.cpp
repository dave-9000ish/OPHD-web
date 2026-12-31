#include "Connections.h"

#include "Tile.h"
#include "TileMap.h"
#include "../MapObjects/Structure.h"

#include <libOPHD/EnumConnectorDir.h>
#include <libOPHD/Map/MapCoordinate.h>


namespace
{
	constexpr std::array roadDirections = {
		ConnectorDir::Intersection, // None
		ConnectorDir::NorthSouth, // North
		ConnectorDir::EastWest, // East
		ConnectorDir::Intersection, // East + North
		ConnectorDir::NorthSouth, // South
		ConnectorDir::NorthSouth, // South + North
		ConnectorDir::Intersection, // South + East
		ConnectorDir::Intersection, // South + East + North
		ConnectorDir::EastWest, // West
		ConnectorDir::Intersection, // West + North
		ConnectorDir::EastWest, // West + East
		ConnectorDir::Intersection, // West + East + North
		ConnectorDir::Intersection, // West + South
		ConnectorDir::Intersection, // West + South + North
		ConnectorDir::Intersection, // West + South + East
		ConnectorDir::Intersection, // West + South + East + North
	};


	template <typename Predicate>
	std::size_t adjacentConnections(const TileMap& tileMap, const MapCoordinate& position, Predicate matches)
	{
		return connectionMask([&](const auto& offset) {
			const auto adjacent = position.translate(offset);
			return tileMap.isValidPosition(adjacent) && matches(tileMap.getTile(adjacent));
		});
	}
}


std::size_t tubeConnectionMask(const TileMap& tileMap, const MapCoordinate& mapCoordinate)
{
	return adjacentConnections(tileMap, mapCoordinate, [](const Tile& tile) { return tile.hasStructure(); });
}


ConnectorDir roadConnectorDir(const TileMap& tileMap, const MapCoordinate& mapCoordinate)
{
	const auto mask = adjacentConnections(tileMap, mapCoordinate, [](const Tile& tile) {
		return tile.hasStructure() && tile.structure()->isRoad();
	});
	return roadDirections.at(mask);
}
