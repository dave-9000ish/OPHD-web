#include "Tube.h"

#include "../../Map/Connections.h"

#include <libOPHD/EnumStructureID.h>

#include <array>


Tube::Tube(Tile& tile) :
	Structure{StructureID::Tube, tile}
{
}


const std::string& Tube::animationName(std::size_t mask)
{
	// A single neighbor gets a straight tube along the same axis.
	static const std::array<std::string, 16> actions = {
		"intersection", "left", "right", "bend-ne",
		"left", "left", "bend-es", "tee-nes",
		"right", "bend-wn", "right", "tee-wne",
		"bend-sw", "tee-swn", "tee-esw", "intersection",
	};
	return actions.at(mask);
}


void Tube::updateConnections(const TileMap& tileMap)
{
	mSprite.play(animationName(tubeConnectionMask(tileMap, xyz())));
}
