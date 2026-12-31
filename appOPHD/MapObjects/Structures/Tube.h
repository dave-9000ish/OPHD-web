#pragma once

#include "../Structure.h"

#include <cstddef>
#include <string>


class TileMap;


class Tube : public Structure
{
public:
	Tube(Tile& tile);

	static const std::string& animationName(std::size_t mask);

	void updateConnections(const TileMap& tileMap) override;
};
