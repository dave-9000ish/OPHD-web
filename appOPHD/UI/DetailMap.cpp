#include "DetailMap.h"

#include "../Map/Tile.h"
#include "../Map/TileMap.h"
#include "../Map/MapView.h"
#include "../Map/OreHaulRoutes.h"
#include "../MapObjects/MapObject.h"
#include "../MapObjects/Structure.h"

#include <libOPHD/EnumStructureID.h>

#include <NAS2D/Timer.h>
#include <NAS2D/Utility.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Math/PointInRectangleRange.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>


namespace {
	const auto TileSize = NAS2D::Vector{128, 55};
	const auto TileDrawSize = NAS2D::Vector{128, 64};
	const auto TileDrawOffset = NAS2D::Vector{TileDrawSize.x / 2, TileDrawSize.y - TileSize.y};
	constexpr std::array<float, 7> ZoomLevels{0.45f, 0.55f, 0.70f, 0.85f, 1.00f, 1.25f, 1.50f};

	const std::map<Tile::Overlay, NAS2D::Color> OverlayColors =
	{
		{Tile::Overlay::None, NAS2D::Color::Normal},
		{Tile::Overlay::Communications, {125, 200, 255}},
		{Tile::Overlay::Connectedness, NAS2D::Color::Green},
		{Tile::Overlay::TruckingRoutes, NAS2D::Color::Orange},
		{Tile::Overlay::Police, NAS2D::Color::Red}
	};

	const std::map<Tile::Overlay, NAS2D::Color> OverlayHighlightColors =
	{
		{Tile::Overlay::None, NAS2D::Color{125, 200, 255}},
		{Tile::Overlay::Communications, {100, 180, 230}},
		{Tile::Overlay::Connectedness, NAS2D::Color{71, 224, 146}},
		{Tile::Overlay::TruckingRoutes, NAS2D::Color{125, 200, 255}},
		{Tile::Overlay::Police, NAS2D::Color{100, 180, 230}}
	};


	const NAS2D::Color& overlayColor(Tile::Overlay overlay, bool isHighlighted)
	{
		return (isHighlighted ? OverlayHighlightColors : OverlayColors).at(overlay);
	}


	uint8_t glow()
	{
		static NAS2D::Timer throbTimer;
		constexpr int throbCycleTime = 2000;
		constexpr int glowAmplitude = 120;
		constexpr int glowOffset = 120;

		int sawtooth = static_cast<int>(throbTimer.tick()) % throbCycleTime;
		int triangle = sawtooth < throbCycleTime / 2 ? sawtooth : (throbCycleTime - sawtooth);
		return static_cast<uint8_t>(triangle * glowAmplitude / (throbCycleTime / 2) + glowOffset);
	}


	NAS2D::Color glowColor()
	{
		uint8_t glowValue = glow();
		return NAS2D::Color{glowValue, glowValue, glowValue};
	}


	double tilePhase(NAS2D::Point<int> tilePos)
	{
		const uint32_t h = static_cast<uint32_t>(tilePos.x) * 374761393u + static_cast<uint32_t>(tilePos.y) * 668265263u;
		return static_cast<double>(h & 0xFFFFu) / 65535.0;
	}


	void drawPulsingDot(NAS2D::Renderer& renderer, NAS2D::Point<int> center, NAS2D::Color color, uint8_t coreAlpha, int radius = 2)
	{
		const uint8_t haloAlpha = static_cast<uint8_t>(coreAlpha / 3);
		renderer.drawBoxFilled(
			NAS2D::Rectangle<int>{{center.x - radius - 2, center.y - radius - 2}, {radius * 2 + 4, radius * 2 + 4}},
			NAS2D::Color{color.red, color.green, color.blue, haloAlpha});
		renderer.drawBoxFilled(
			NAS2D::Rectangle<int>{{center.x - radius, center.y - radius}, {radius * 2, radius * 2}},
			NAS2D::Color{color.red, color.green, color.blue, coreAlpha});
	}


	void drawAmbientStarfield(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& rect, double tSec)
	{
		constexpr int StarCount = 54;
		for (int i = 0; i < StarCount; ++i)
		{
			const uint32_t seed = static_cast<uint32_t>(i + 1) * 2654435761u;
			const int sx = rect.position.x + static_cast<int>((seed >> 8) % static_cast<uint32_t>(std::max(1, rect.size.x)));
			const int sy = rect.position.y + static_cast<int>((seed >> 20) % static_cast<uint32_t>(std::max(1, rect.size.y)));
			const double freq = 0.7 + static_cast<double>(seed & 0x1Fu) * 0.05;
			const double phase = static_cast<double>((seed >> 4) & 0xFFu) * 0.024;
			const double tw = 0.5 + 0.5 * std::sin(tSec * freq + phase);
			const uint8_t alpha = static_cast<uint8_t>(28.0 + tw * 78.0);
			const int sz = (i % 7 == 0) ? 2 : 1;
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{sx, sy}, {sz, sz}}, NAS2D::Color{215, 228, 255, alpha});
		}
	}


	void drawAmbientDustMotes(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& rect, double tSec, NAS2D::Color tint)
	{
		constexpr int MoteCount = 24;
		const float w = static_cast<float>(std::max(1, rect.size.x));
		const float h = static_cast<float>(std::max(1, rect.size.y));
		for (int i = 0; i < MoteCount; ++i)
		{
			const uint32_t seed = static_cast<uint32_t>(i + 17) * 1597334677u;
			const float speed = 7.0f + static_cast<float>(seed & 0xFu) * 1.1f;
			const float baseX = static_cast<float>((seed >> 6) % 1000u) * 0.001f * w;
			const float baseY = static_cast<float>((seed >> 16) % 1000u) * 0.001f * h;
			const float px = std::fmod(baseX + static_cast<float>(tSec) * speed, w);
			const float py = std::fmod(baseY + std::sin(static_cast<float>(tSec) * 0.45f + static_cast<float>(i)) * 14.0f + h, h);
			const uint8_t alpha = static_cast<uint8_t>(18 + (i % 3) * 10);
			const int sz = (i % 5 == 0) ? 2 : 1;
			renderer.drawBoxFilled(
				NAS2D::Rectangle<int>{{rect.position.x + static_cast<int>(px), rect.position.y + static_cast<int>(py)}, {sz, sz}},
				NAS2D::Color{tint.red, tint.green, tint.blue, alpha});
		}
	}


	void drawStructureEffects(NAS2D::Renderer& renderer, const Structure& structure, NAS2D::Point<int> tileTopLeft, NAS2D::Point<int> tilePos, double tSec)
	{
		if (structure.destroyed())
		{
			return;
		}

		const double phase = tilePhase(tilePos);
		const int cx = tileTopLeft.x + 64;
		const int cy = tileTopLeft.y + 32;

		// Under construction welding-arc flashes
		if (structure.underConstruction())
		{
			const double cycle = std::fmod(tSec * 1.6 + phase * 5.0, 1.0);
			if (cycle < 0.08 || (cycle > 0.14 && cycle < 0.19))
			{
				const int wx = cx + static_cast<int>(std::sin(phase * 19.0) * 18.0);
				const int wy = cy - 6 + static_cast<int>(std::cos(phase * 13.0) * 8.0);
				drawPulsingDot(renderer, {wx, wy}, NAS2D::Color{170, 236, 255}, 240, 2);
			}
			return;
		}

		// Damaged structure visual indicator (visible even while maintenance auto-repairs)
		const int integrity = structure.integrity();
		if (integrity < 85)
		{
			const bool critical = (integrity < 50);
			// Subtle dark scorch / crack marks on structure silhouette
			renderer.drawLine(NAS2D::Point<int>{cx - 10, cy - 12}, NAS2D::Point<int>{cx - 3, cy - 3}, NAS2D::Color{24, 20, 18, critical ? uint8_t{200} : uint8_t{145}});
			renderer.drawLine(NAS2D::Point<int>{cx - 3, cy - 3}, NAS2D::Point<int>{cx + 2, cy - 1}, NAS2D::Color{24, 20, 18, critical ? uint8_t{190} : uint8_t{130}});
			if (critical)
			{
				renderer.drawLine(NAS2D::Point<int>{cx + 8, cy - 16}, NAS2D::Point<int>{cx + 14, cy - 6}, NAS2D::Color{24, 20, 18, 195});
			}

			// Rising low-alpha smoke wisps
			const int puffs = critical ? 4 : 2;
			const double speed = critical ? 0.55 : 0.32;
			for (int p = 0; p < puffs; ++p)
			{
				const double u = std::fmod(tSec * speed + phase + static_cast<double>(p) / static_cast<double>(puffs), 1.0);
				const int sx = cx - 4 + static_cast<int>(std::sin(u * 5.2 + static_cast<double>(p)) * 7.0) + p * 3;
				const int sy = cy - 10 - static_cast<int>(u * (critical ? 36.0 : 24.0));
				const uint8_t alpha = static_cast<uint8_t>((1.0 - u) * (critical ? 130.0 : 85.0));
				const int sz = (u > 0.45) ? 6 : 4;
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{sx, sy}, {sz, sz}}, NAS2D::Color{92, 96, 102, alpha});
			}

			// Critical damage (<50%): intermittent sparks + amber/red pulsing pip
			if (critical)
			{
				const double sparkCycle = std::fmod(tSec * 2.4 + phase * 7.0, 1.0);
				if (sparkCycle < 0.09)
				{
					drawPulsingDot(renderer, {cx + 6, cy - 10}, NAS2D::Color{255, 194, 72}, 235, 1);
				}
				const double pulse = 0.5 + 0.5 * std::sin(tSec * 5.0 + phase * 6.28);
				const uint8_t pipAlpha = static_cast<uint8_t>(110.0 + pulse * 140.0);
				drawPulsingDot(renderer, {cx + 22, cy - 22}, NAS2D::Color{245, 92, 72}, pipAlpha, 2);
			}
		}

		// Tier 1 operational overlays
		if (!structure.operational())
		{
			return;
		}

		const auto id = structure.structureId();
		const double breathe = 0.5 + 0.5 * std::sin(tSec * 2.2 + phase * 6.28);

		switch (id)
		{
		case StructureID::CommandCenter:
			drawPulsingDot(renderer, {cx, cy - 36}, NAS2D::Color{64, 214, 245}, static_cast<uint8_t>(90.0 + breathe * 155.0), 2);
			break;
		case StructureID::CommTower:
		{
			const double strobe = std::fmod(tSec * 0.9 + phase * 3.0, 1.0);
			const uint8_t alpha = (strobe < 0.25) ? static_cast<uint8_t>(225.0 - strobe * 500.0) : uint8_t{45};
			drawPulsingDot(renderer, {cx - 1, cy - 42}, NAS2D::Color{255, 96, 68}, alpha, 2);
			break;
		}
		case StructureID::MassDriver:
			drawPulsingDot(renderer, {cx, cy - 48}, NAS2D::Color{76, 224, 255}, static_cast<uint8_t>(100.0 + breathe * 150.0), 2);
			break;
		case StructureID::Smelter:
		case StructureID::SeedSmelter:
		{
			// Warm furnace glow
			drawPulsingDot(renderer, {cx + 2, cy - 6}, NAS2D::Color{255, 134, 48}, static_cast<uint8_t>(65.0 + breathe * 95.0), 3);
			// Faint rising steam/ember puffs
			for (int p = 0; p < 2; ++p)
			{
				const double u = std::fmod(tSec * 0.35 + phase + static_cast<double>(p) * 0.5, 1.0);
				const int sx = cx - 2 + static_cast<int>(std::sin(u * 4.5 + p) * 5.0);
				const int sy = cy - 22 - static_cast<int>(u * 20.0);
				const uint8_t alpha = static_cast<uint8_t>((1.0 - u) * 65.0);
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{sx, sy}, {3, 3}}, NAS2D::Color{215, 195, 178, alpha});
			}
			break;
		}
		case StructureID::FusionReactor:
		case StructureID::HotLaboratory:
			drawPulsingDot(renderer, {cx, cy - 12}, NAS2D::Color{96, 214, 255}, static_cast<uint8_t>(80.0 + breathe * 130.0), 3);
			break;
		case StructureID::SolarPanel1:
		case StructureID::SolarPlant:
		{
			const double sweep = std::fmod(tSec * 0.22 + phase * 4.0, 1.0);
			if (sweep < 0.20)
			{
				const float frac = static_cast<float>(sweep / 0.20);
				const int gx = tileTopLeft.x + 36 + static_cast<int>(frac * 52.0f);
				renderer.drawLine(
					NAS2D::Point<int>{gx, tileTopLeft.y + 18},
					NAS2D::Point<int>{gx - 14, tileTopLeft.y + 40},
					NAS2D::Color{185, 232, 255, 85});
			}
			break;
		}
		default:
			break;
		}
	}
}


DetailMap::DetailMap(MapView& mapView, TileMap& tileMap, const std::string& tilesetPath) :
	mMapView{mapView},
	mTileMap{tileMap},
	mTileset{tilesetPath},
	mMineBeacon{"structures/mine_beacon.png"}
{
	size(NAS2D::Utility<NAS2D::Renderer>::get().size());

	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseMotion().connect({this, &DetailMap::onMouseMove});
}


DetailMap::~DetailMap()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseMotion().disconnect({this, &DetailMap::onMouseMove});
}


void DetailMap::updateLayout(bool preserveCenter)
{
	const auto prevCenter = mMapView.viewTileRect().center();

	const auto zoomedSize = this->size().to<float>() / mZoom;
	const auto playfieldSize = NAS2D::Vector<float>{zoomedSize.x, zoomedSize.y - static_cast<float>(TileDrawOffset.y)};
	const auto sizeInTiles = NAS2D::Vector<int>{
		std::max(3, static_cast<int>(playfieldSize.x / static_cast<float>(TileSize.x))),
		std::max(3, static_cast<int>(playfieldSize.y / static_cast<float>(TileSize.y))),
	};
	mMapView.viewSize(std::min(sizeInTiles.x, sizeInTiles.y));

	const auto center = mRect.center();
	mOriginPixelPosition = NAS2D::Point<int>{
		center.x,
		center.y - (mMapView.viewSize() * TileSize.y) / 2 + TileDrawOffset.y / 2
	};

	if (preserveCenter)
	{
		mMapView.centerOn(prevCenter);
	}
}


void DetailMap::onResize()
{
	updateLayout(false);
}


float DetailMap::zoom() const
{
	return mZoom;
}


void DetailMap::zoom(float newZoom)
{
	const float clamped = std::clamp(newZoom, ZoomLevels.front(), ZoomLevels.back());
	if (std::abs(clamped - mZoom) < 0.001f)
	{
		return;
	}
	mZoom = clamped;
	updateLayout(true);
}


void DetailMap::zoomIn()
{
	for (const float level : ZoomLevels)
	{
		if (level > mZoom + 0.001f)
		{
			zoom(level);
			return;
		}
	}
}


void DetailMap::zoomOut()
{
	for (auto it = ZoomLevels.rbegin(); it != ZoomLevels.rend(); ++it)
	{
		if (*it < mZoom - 0.001f)
		{
			zoom(*it);
			return;
		}
	}
}


void DetailMap::resetZoom()
{
	zoom(1.0f);
}


/**
 * Returns true if the current tile highlight is actually within the visible diamond map.
 */
bool DetailMap::isMouseOverTile() const
{
	return mMapView.isVisibleTile(mouseTilePosition());
}


MapCoordinate DetailMap::mouseTilePosition() const
{
	return {mMouseTilePosition, mMapView.currentDepth()};
}


Tile& DetailMap::mouseTile()
{
	if (!isMouseOverTile())
	{
		throw std::runtime_error("Mouse not over a tile");
	}
	return mTileMap.getTile(mouseTilePosition());
}


void DetailMap::update()
{
	for (const auto tilePosition : NAS2D::PointInRectangleRange{mMapView.viewTileRect()})
	{
		auto& tile = mTileMap.getTile({tilePosition, mMapView.currentDepth()});

		if (tile.mapObject())
		{
			tile.mapObject()->updateAnimation();
		}
	}
}


void DetailMap::draw(NAS2D::Renderer& renderer) const
{
	const double tSec = static_cast<double>(NAS2D::Timer::tick()) / 1000.0;
	int tsetOffset = mMapView.currentDepth() > 0 ? TileDrawSize.y : 0;
	const bool zoomed = std::abs(mZoom - 1.0f) > 0.001f;

	if (mAmbientEffects)
	{
		renderer.clipRect(mRect.to<float>());
		drawAmbientStarfield(renderer, mRect, tSec);
		renderer.clipRectClear();
	}

	if (zoomed)
	{
		renderer.clipRect(mRect.to<float>());
		const auto screenSize = renderer.size().to<float>();
		const auto center = mRect.center().to<float>();
		const auto orthoPos = NAS2D::Point<float>{
			center.x - center.x / mZoom,
			center.y - center.y / mZoom
		};
		renderer.setOrthoProjection({orthoPos, screenSize / mZoom});
	}

	const auto viewRect = mMapView.viewTileRect();
	for (const auto tilePosition : NAS2D::PointInRectangleRange{viewRect})
	{
		auto& tile = mTileMap.getTile({tilePosition, mMapView.currentDepth()});

		if (tile.excavated())
		{
			const auto offset = tilePosition - viewRect.position;
			const auto position = mOriginPixelPosition - TileDrawOffset + NAS2D::Vector{(offset.x - offset.y) * TileSize.x / 2, (offset.x + offset.y) * TileSize.y / 2};
			const auto subImageRect = NAS2D::Rectangle{{static_cast<int>(tile.index()) * TileDrawSize.x, tsetOffset}, TileDrawSize};
			const bool isTileHighlighted = tilePosition == mMouseTilePosition;

			renderer.drawSubImage(mTileset, position, subImageRect, overlayColor(tile.overlay(), isTileHighlighted));

			// Draw a beacon on an unoccupied tile with a mine
			if (mTileMap.hasOreDeposit(tile.xyz()) && !tile.mapObject())
			{
				constexpr NAS2D::Vector<int> beaconOffsetInTile{0, -64};
				constexpr NAS2D::Vector<int> beaconLightOffsetInTile{59, 15};
				constexpr NAS2D::Rectangle<int> beaconLightSubImageRect{{59, 79}, {10, 7}};
				renderer.drawImage(mMineBeacon, position + beaconOffsetInTile);
				renderer.drawSubImage(mMineBeacon, position + beaconLightOffsetInTile, beaconLightSubImageRect, glowColor());
			}

			if (tile.mapObject())
			{
				tile.mapObject()->draw(position);
				if (const auto* structure = dynamic_cast<const Structure*>(tile.mapObject()))
				{
					drawStructureEffects(renderer, *structure, position, tilePosition, tSec);
				}
			}
		}
	}

	// Tier 1: Animated cargo truck dots gliding along active surface Mine -> Smelter routes
	if (mOreHaulRoutes && mMapView.currentDepth() == 0)
	{
		const auto paths = mOreHaulRoutes->activeSurfaceRoutePaths();
		auto tileCenter = [&](NAS2D::Point<int> tp) -> NAS2D::Point<float>
		{
			const auto off = tp - viewRect.position;
			return NAS2D::Point<float>{
				static_cast<float>(mOriginPixelPosition.x + (off.x - off.y) * TileSize.x / 2),
				static_cast<float>(mOriginPixelPosition.y + (off.x + off.y) * TileSize.y / 2 + TileSize.y / 2)
			};
		};

		for (std::size_t r = 0; r < paths.size(); ++r)
		{
			const auto& pts = paths[r];
			if (pts.size() < 2) { continue; }
			const std::size_t segs = pts.size() - 1;
			const int trucks = (segs >= 5) ? 2 : 1;
			for (int k = 0; k < trucks; ++k)
			{
				const double raw = std::fmod(tSec * 0.85 + static_cast<double>(r) * 0.37 + static_cast<double>(k) * (static_cast<double>(segs) * 0.5), static_cast<double>(segs));
				const std::size_t idx = std::min(segs - 1, static_cast<std::size_t>(raw));
				const float frac = static_cast<float>(raw - static_cast<double>(idx));
				const auto a = tileCenter(pts[idx]);
				const auto b = tileCenter(pts[idx + 1]);
				const int px = static_cast<int>(a.x + (b.x - a.x) * frac);
				const int py = static_cast<int>(a.y + (b.y - a.y) * frac);
				if (viewRect.contains(pts[idx]) || viewRect.contains(pts[idx + 1]))
				{
					renderer.drawBoxFilled(NAS2D::Rectangle<int>{{px - 2, py}, {5, 3}}, NAS2D::Color{12, 16, 22, 160});
					renderer.drawBoxFilled(NAS2D::Rectangle<int>{{px - 2, py - 2}, {4, 3}}, NAS2D::Color{246, 198, 92, 235});
				}
			}
		}
	}

	if (zoomed)
	{
		renderer.setOrthoProjection({{0.0f, 0.0f}, renderer.size().to<float>()});
		renderer.clipRectClear();
	}

	if (mAmbientEffects && mMapView.currentDepth() == 0)
	{
		renderer.clipRect(mRect.to<float>());
		drawAmbientDustMotes(renderer, mRect, tSec, mSurfaceDustTint);
		renderer.clipRectClear();
	}
}


void DetailMap::drawGrid(NAS2D::Renderer& renderer) const
{
	const auto viewSize = mMapView.viewSize();
	const auto incrementY = NAS2D::Vector{-TileSize.x, TileSize.y};
	const auto leftEdge = mOriginPixelPosition + incrementY * viewSize / 2;
	const auto rightEdge = mOriginPixelPosition + TileSize * viewSize / 2;
	for (int index = 0; index <= viewSize; ++index)
	{
		const auto offsetX = TileSize * index / 2;
		const auto offsetY = incrementY * index / 2;
		renderer.drawLine(leftEdge + offsetX, mOriginPixelPosition + offsetX);
		renderer.drawLine(mOriginPixelPosition + offsetY, rightEdge + offsetY);
	}
}


void DetailMap::updateMousePosition(NAS2D::Point<int> position)
{
	const auto center = mRect.center().to<float>();
	const auto worldPos = NAS2D::Point<float>{
		center.x + (static_cast<float>(position.x) - center.x) / mZoom,
		center.y + (static_cast<float>(position.y) - center.y) / mZoom
	};
	const auto pixelOffset = worldPos - mOriginPixelPosition.to<float>();
	const float tileW = static_cast<float>(TileSize.x);
	const float tileH = static_cast<float>(TileSize.y);
	const float denom = tileW * tileH;
	const int tileX = static_cast<int>(std::floor((pixelOffset.x * tileH + pixelOffset.y * tileW) / denom));
	const int tileY = static_cast<int>(std::floor((pixelOffset.y * tileW - pixelOffset.x * tileH) / denom));
	mMouseTilePosition = mMapView.viewTileRect().position + NAS2D::Vector<int>{tileX, tileY};
}


void DetailMap::onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> /*relative*/)
{
	updateMousePosition(position);
}
