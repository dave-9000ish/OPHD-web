#include "Road.h"

#include "../../Map/Connections.h"

#include <libOPHD/EnumIntegrityLevel.h>

#include <array>


void Road::updateConnections(const TileMap& tileMap)
{
	static const std::array<std::string, 4> diagonals = {
		"diagonal-ne", "diagonal-es", "diagonal-sw", "diagonal-wn",
	};
	const auto mask = roadConnectionMask(tileMap, xyz());
	const auto diagonal = roadDiagonalIndex(tileMap, xyz(), mask);
	mDiagonalMask = diagonal ? mask : 0;
	const auto& action = diagonal ? diagonals[*diagonal] : connectionAnimationName(mask);
	const auto level = integrityLevel();
	const auto suffix = (level == IntegrityLevel::Destroyed) ? "-destroyed" :
		(level < IntegrityLevel::Good) ? "-decayed" : "";
	mSprite.play(action + suffix);
}


bool Road::connectsDiagonally(NAS2D::Vector<int> from, NAS2D::Vector<int> to) const
{
	return mDiagonalMask && mDiagonalMask == connectionMask([&](const auto& side) {
		return side == from || side == to;
	});
}
