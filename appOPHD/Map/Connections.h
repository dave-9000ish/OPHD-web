#pragma once

#include <libOPHD/DirectionOffset.h>

#include <cstddef>
#include <optional>
#include <string>


struct MapCoordinate;
class TileMap;


// Bits 0 through 3 represent north, east, south and west.
template <typename Predicate>
constexpr std::size_t connectionMask(Predicate isConnected)
{
	std::size_t mask = 0;
	for (std::size_t i = 0; i < DirectionClockwise4.size(); ++i)
	{
		if (isConnected(DirectionClockwise4[i])) { mask |= std::size_t{1} << i; }
	}
	return mask;
}


std::size_t tubeConnectionMask(const TileMap& tileMap, const MapCoordinate& mapCoordinate);
std::size_t roadConnectionMask(const TileMap& tileMap, const MapCoordinate& mapCoordinate);
std::optional<std::size_t> roadDiagonalIndex(const TileMap& tileMap, const MapCoordinate& position, std::size_t mask);
const std::string& connectionAnimationName(std::size_t mask);
