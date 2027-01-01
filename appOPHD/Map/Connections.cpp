#include "Connections.h"

#include "Tile.h"
#include "TileMap.h"
#include "../MapObjects/Structure.h"

#include <libOPHD/Map/MapCoordinate.h>

#include <array>


namespace
{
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


std::size_t roadConnectionMask(const TileMap& tileMap, const MapCoordinate& mapCoordinate)
{
	return adjacentConnections(tileMap, mapCoordinate, [](const Tile& tile) {
		const auto* structure = tile.structure();
		return structure && structure->isRoad();
	});
}


std::optional<std::size_t> roadDiagonalIndex(const TileMap& tileMap, const MapCoordinate& position, std::size_t mask)
{
	for (std::size_t i = 0; i < DirectionClockwise4.size(); ++i)
	{
		const auto next = (i + 1) % DirectionClockwise4.size();
		if (mask != ((1u << i) | (1u << next))) { continue; }

		// Opposite bends sharing an edge form a staircase.
		const auto opposite = mask ^ 0b1111;
		for (auto side : {i, next})
		{
			const auto neighbor = position.translate(DirectionClockwise4[side]);
			if (roadConnectionMask(tileMap, neighbor) == opposite) { return i; }
		}
		break;
	}
	return std::nullopt;
}


const std::string& connectionAnimationName(std::size_t mask)
{
	// A single neighbor selects a straight segment along its axis.
	static const std::array<std::string, 16> actions = {
		"intersection", "left", "right", "bend-ne",
		"left", "left", "bend-es", "tee-nes",
		"right", "bend-wn", "right", "tee-wne",
		"bend-sw", "tee-swn", "tee-esw", "intersection",
	};
	return actions.at(mask);
}
