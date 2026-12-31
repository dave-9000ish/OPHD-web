#include "Road.h"

#include "../../Map/Connections.h"

#include <libOPHD/EnumIntegrityLevel.h>


void Road::updateConnections(const TileMap& tileMap)
{
	const auto& action = connectionAnimationName(roadConnectionMask(tileMap, xyz()));
	const auto level = integrityLevel();
	const auto suffix = (level == IntegrityLevel::Destroyed) ? "-destroyed" :
		(level < IntegrityLevel::Good) ? "-decayed" : "";
	mSprite.play(action + suffix);
}
