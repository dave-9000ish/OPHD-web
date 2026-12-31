#include "Tube.h"

#include "../../Map/Connections.h"

#include <libOPHD/EnumStructureID.h>


Tube::Tube(Tile& tile) :
	Structure{StructureID::Tube, tile}
{
}


void Tube::updateConnections(const TileMap& tileMap)
{
	mSprite.play(connectionAnimationName(tubeConnectionMask(tileMap, xyz())));
}
