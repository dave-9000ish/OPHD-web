#include "PlanetaryHydrology.h"

#include "Tile.h"
#include "TileMap.h"

#include <libOPHD/EnumTerrainType.h>
#include <libOPHD/Map/MapCoordinate.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <queue>


namespace
{
	float hash2D(int x, int y, uint32_t seed)
	{
		uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + seed * 1442695041u;
		h = (h ^ (h >> 13u)) * 1274126177u;
		h = h ^ (h >> 16u);
		return static_cast<float>(h & 0xFFFFu) / 65535.0f;
	}


	float smoothstep(float t)
	{
		return t * t * (3.0f - 2.0f * t);
	}


	float valueNoise(float x, float y, uint32_t seed)
	{
		const int xi = static_cast<int>(std::floor(x));
		const int yi = static_cast<int>(std::floor(y));
		const float fx = smoothstep(x - static_cast<float>(xi));
		const float fy = smoothstep(y - static_cast<float>(yi));

		const float n00 = hash2D(xi, yi, seed);
		const float n10 = hash2D(xi + 1, yi, seed);
		const float n01 = hash2D(xi, yi + 1, seed);
		const float n11 = hash2D(xi + 1, yi + 1, seed);

		const float nx0 = n00 + (n10 - n00) * fx;
		const float nx1 = n01 + (n11 - n01) * fx;
		return nx0 + (nx1 - nx0) * fy;
	}


	float fbm(float x, float y, uint32_t seed)
	{
		return valueNoise(x, y, seed) * 0.62f +
			valueNoise(x * 2.0f + 7.3f, y * 2.0f - 4.1f, seed + 17u) * 0.28f +
			valueNoise(x * 4.0f - 2.7f, y * 4.0f + 11.9f, seed + 43u) * 0.10f;
	}


	std::vector<float> boxBlurSeparable(const std::vector<float>& src, int w, int h, int radius)
	{
		std::vector<float> tmp(src.size(), 0.0f);
		std::vector<float> dst(src.size(), 0.0f);

		for (int y = 0; y < h; ++y)
		{
			const int row = y * w;
			for (int x = 0; x < w; ++x)
			{
				const int x0 = std::max(0, x - radius);
				const int x1 = std::min(w - 1, x + radius);
				float sum = 0.0f;
				for (int ix = x0; ix <= x1; ++ix)
				{
					sum += src[static_cast<std::size_t>(row + ix)];
				}
				tmp[static_cast<std::size_t>(row + x)] = sum / static_cast<float>(x1 - x0 + 1);
			}
		}

		for (int y = 0; y < h; ++y)
		{
			const int y0 = std::max(0, y - radius);
			const int y1 = std::min(h - 1, y + radius);
			const float inv = 1.0f / static_cast<float>(y1 - y0 + 1);
			for (int x = 0; x < w; ++x)
			{
				float sum = 0.0f;
				for (int iy = y0; iy <= y1; ++iy)
				{
					sum += tmp[static_cast<std::size_t>(iy * w + x)];
				}
				dst[static_cast<std::size_t>(y * w + x)] = sum * inv;
			}
		}

		return dst;
	}
}


PlanetaryHydrology::PlanetaryHydrology(const TileMap& tileMap) :
	mWidth{tileMap.size().x},
	mHeight{tileMap.size().y},
	mWaterThreshold(static_cast<std::size_t>(mWidth * mHeight), 2.0f),
	mFloraThreshold(static_cast<std::size_t>(mWidth * mHeight), 2.0f)
{
	const std::size_t count = static_cast<std::size_t>(mWidth * mHeight);
	std::vector<float> rawElev(count, 0.1f);
	std::vector<int> terrainIdx(count, 1);

	for (int y = 0; y < mHeight; ++y)
	{
		for (int x = 0; x < mWidth; ++x)
		{
			const auto idx = static_cast<int>(tileMap.getTile({{x, y}, 0}).index());
			const std::size_t i = static_cast<std::size_t>(y * mWidth + x);
			terrainIdx[i] = idx;
			if (idx <= 1) { rawElev[i] = 0.10f; }
			else if (idx == 2) { rawElev[i] = 0.45f; }
			else if (idx == 3) { rawElev[i] = 0.78f; }
			else { rawElev[i] = 1.00f; }
		}
	}

	const auto localElev = boxBlurSeparable(rawElev, mWidth, mHeight, 2);
	const auto macroElev = boxBlurSeparable(rawElev, mWidth, mHeight, 10);

	std::vector<float> rawWater(count, 2.0f);
	for (int y = 0; y < mHeight; ++y)
	{
		for (int x = 0; x < mWidth; ++x)
		{
			const std::size_t i = static_cast<std::size_t>(y * mWidth + x);
			const int t = terrainIdx[i];
			if (t >= 3)
			{
				rawWater[i] = 2.0f;
				continue;
			}

			// Enclosed crater/basin depression score (makes real basins fill into cohesive lakes FIRST!)
			const float basin = std::clamp((macroElev[i] - localElev[i]) * 2.8f, 0.0f, 1.0f);

			// Domain-warped macro noise & crisp meandering rivulet channels (1-3 tiles wide)
			const float fx = static_cast<float>(x);
			const float fy = static_cast<float>(y);
			const float wx = fbm(fx / 42.0f, fy / 42.0f, 101u) * 18.0f;
			const float wy = fbm(fx / 42.0f + 13.7f, fy / 42.0f - 8.3f, 211u) * 18.0f;

			const float macroNoise = fbm(fx / 34.0f, fy / 34.0f, 307u) * 0.70f + fbm(fx / 17.0f, fy / 17.0f, 409u) * 0.30f;
			const float riverSigned = fbm((fx + wx) / 48.0f, (fy + wy) / 48.0f, 521u) * 2.0f - 1.0f;
			const float rivulet = std::pow(std::clamp(1.0f - std::abs(riverSigned), 0.0f, 1.0f), 9.0f);

			// Lower water priority floods FIRST: crater basins -> meandering rivulets -> broad low plains
			const float elevBase = (t == 2) ? 0.62f : 0.40f;
			float thr = elevBase + (macroNoise - 0.50f) * 0.62f;
			thr -= basin * 0.62f;
			thr -= rivulet * 0.56f;
			rawWater[i] = std::clamp(thr, 0.01f, 1.50f);
		}
	}

	// Smooth floodable score across Clear/Rough so lakes coalesce naturally with zero single-tile speckles
	std::vector<float> smoothWater = rawWater;
	std::vector<float> nextWater(count, 2.0f);
	for (int pass = 0; pass < 2; ++pass)
	{
		nextWater = smoothWater;
		for (int y = 1; y < mHeight - 1; ++y)
		{
			for (int x = 1; x < mWidth - 1; ++x)
			{
				const std::size_t i = static_cast<std::size_t>(y * mWidth + x);
				if (terrainIdx[i] >= 3) { continue; }
				float sum = smoothWater[i] * 2.0f;
				float wt = 2.0f;
				const int nb[4] = {-1, 1, -mWidth, mWidth};
				for (const int d : nb)
				{
					const std::size_t ni = static_cast<std::size_t>(static_cast<int>(i) + d);
					if (terrainIdx[ni] < 3)
					{
						sum += smoothWater[ni];
						wt += 1.0f;
					}
				}
				nextWater[i] = sum / wt;
			}
		}
		smoothWater.swap(nextWater);
	}

	// Quantile-calibrate so 100% Hydrosphere = ~19% of total map (lakes & rivers, ~81% dry land!)
	std::vector<float> waterVals;
	waterVals.reserve(count);
	for (std::size_t i = 0; i < count; ++i)
	{
		if (terrainIdx[i] < 3)
		{
			waterVals.push_back(smoothWater[i]);
		}
	}
	if (!waterVals.empty())
	{
		std::sort(waterVals.begin(), waterVals.end());
		const std::size_t targetWetCount = std::min(waterVals.size() - 1, static_cast<std::size_t>(static_cast<double>(count) * 0.19));
		const float minVal = waterVals.front();
		const float maxWetVal = waterVals[targetWetCount];
		const float span = std::max(0.0001f, maxWetVal - minVal);
		for (std::size_t i = 0; i < count; ++i)
		{
			if (terrainIdx[i] < 3 && smoothWater[i] <= maxWetVal)
			{
				mWaterThreshold[i] = std::clamp((smoothWater[i] - minVal) / span, 0.0f, 1.0f);
			}
			else
			{
				mWaterThreshold[i] = 2.0f;
			}
		}
	}

	// Fast BFS distance from all eventual water tiles (mWaterThreshold <= 1.0) for riparian greenery
	std::vector<int> distToWater(count, 99);
	std::queue<int> q;
	for (int y = 0; y < mHeight; ++y)
	{
		for (int x = 0; x < mWidth; ++x)
		{
			const int i = y * mWidth + x;
			if (mWaterThreshold[static_cast<std::size_t>(i)] <= 1.0f)
			{
				distToWater[static_cast<std::size_t>(i)] = 0;
				q.push(i);
			}
		}
	}

	const int dx4[4] = {1, -1, 0, 0};
	const int dy4[4] = {0, 0, 1, -1};
	while (!q.empty())
	{
		const int cur = q.front();
		q.pop();
		const int cd = distToWater[static_cast<std::size_t>(cur)];
		if (cd >= 16) { continue; }
		const int cx = cur % mWidth;
		const int cy = cur / mWidth;
		for (int k = 0; k < 4; ++k)
		{
			const int nx = cx + dx4[k];
			const int ny = cy + dy4[k];
			if (nx < 0 || ny < 0 || nx >= mWidth || ny >= mHeight) { continue; }
			const int ni = ny * mWidth + nx;
			if (distToWater[static_cast<std::size_t>(ni)] > cd + 1)
			{
				distToWater[static_cast<std::size_t>(ni)] = cd + 1;
				q.push(ni);
			}
		}
	}

	// Quantile-calibrate flora so top 68% of dry non-impassable tiles green in (steep ridges stay rocky!)
	std::vector<float> rawFlora(count, 2.0f);
	std::vector<float> floraVals;
	floraVals.reserve(count);
	for (int y = 0; y < mHeight; ++y)
	{
		for (int x = 0; x < mWidth; ++x)
		{
			const std::size_t i = static_cast<std::size_t>(y * mWidth + x);
			const int t = terrainIdx[i];
			if (t >= 4 || mWaterThreshold[i] <= 1.0f)
			{
				continue;
			}
			const float dNorm = std::min(1.0f, static_cast<float>(distToWater[i]) / 12.0f);
			const float floraNoise = fbm(static_cast<float>(x) / 28.0f, static_cast<float>(y) / 28.0f, 733u);
			const float elevPen = (t == 3) ? 0.42f : ((t == 2) ? 0.16f : 0.0f);
			const float score = dNorm * 0.62f + (floraNoise - 0.5f) * 0.30f + elevPen;
			rawFlora[i] = score;
			floraVals.push_back(score);
		}
	}
	if (!floraVals.empty())
	{
		std::sort(floraVals.begin(), floraVals.end());
		const std::size_t targetGreenCount = std::min(floraVals.size() - 1, static_cast<std::size_t>(static_cast<double>(floraVals.size()) * 0.68));
		const float minF = floraVals.front();
		const float maxF = floraVals[targetGreenCount];
		const float spanF = std::max(0.0001f, maxF - minF);
		for (std::size_t i = 0; i < count; ++i)
		{
			if (terrainIdx[i] < 4 && mWaterThreshold[i] > 1.0f && rawFlora[i] <= maxF)
			{
				mFloraThreshold[i] = std::clamp((rawFlora[i] - minF) / spanF, 0.0f, 1.0f);
			}
			else
			{
				mFloraThreshold[i] = 2.0f;
			}
		}
	}
}


bool PlanetaryHydrology::isWet(int x, int y, float waterPct) const
{
	if (waterPct <= 8.0f || x < 0 || y < 0 || x >= mWidth || y >= mHeight)
	{
		return false;
	}
	const float level = (waterPct - 8.0f) / 92.0f;
	return mWaterThreshold[static_cast<std::size_t>(index(x, y))] <= level;
}


float PlanetaryHydrology::waterDepth(int x, int y, float waterPct) const
{
	if (!isWet(x, y, waterPct)) { return 0.0f; }
	const float level = (waterPct - 8.0f) / 92.0f;
	return std::clamp((level - mWaterThreshold[static_cast<std::size_t>(index(x, y))]) * 2.4f, 0.0f, 1.0f);
}


bool PlanetaryHydrology::isGreen(int x, int y, float biomassPct) const
{
	if (biomassPct <= 5.0f || x < 0 || y < 0 || x >= mWidth || y >= mHeight)
	{
		return false;
	}
	const float level = (biomassPct - 5.0f) / 95.0f;
	return mFloraThreshold[static_cast<std::size_t>(index(x, y))] <= level;
}


float PlanetaryHydrology::floraDensity(int x, int y, float biomassPct) const
{
	if (!isGreen(x, y, biomassPct)) { return 0.0f; }
	const float level = (biomassPct - 5.0f) / 95.0f;
	return std::clamp((level - mFloraThreshold[static_cast<std::size_t>(index(x, y))]) * 2.6f, 0.0f, 1.0f);
}
