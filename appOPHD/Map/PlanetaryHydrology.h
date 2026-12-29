#pragma once

#include <NAS2D/Math/Vector.h>

#include <vector>


class TileMap;


class PlanetaryHydrology
{
public:
	explicit PlanetaryHydrology(const TileMap& tileMap);

	bool isWet(int x, int y, float waterPct) const;
	float waterDepth(int x, int y, float waterPct) const;

	bool isGreen(int x, int y, float biomassPct) const;
	float floraDensity(int x, int y, float biomassPct) const;

	int width() const { return mWidth; }
	int height() const { return mHeight; }

private:
	int index(int x, int y) const { return y * mWidth + x; }

	int mWidth = 0;
	int mHeight = 0;
	std::vector<float> mWaterThreshold;
	std::vector<float> mFloraThreshold;
};
