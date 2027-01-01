#pragma once

#include "../Structure.h"

#include <libOPHD/EnumStructureID.h>

#include <NAS2D/Math/Vector.h>

#include <cstddef>


class TileMap;


class Road : public Structure
{
public:
	Road(Tile& tile) :
		Structure{StructureID::Road, tile}
	{
	}


	void updateConnections(const TileMap& tileMap) override;
	bool connectsDiagonally(NAS2D::Vector<int> from, NAS2D::Vector<int> to) const;

private:
	std::size_t mDiagonalMask = 0;
};
