#include "DetailMap.h"

#include "../Map/Connections.h"
#include "../Map/Tile.h"
#include "../Map/TileMap.h"
#include "../Map/MapView.h"
#include "../Map/OreHaulRoutes.h"
#include "../MapObjects/MapObject.h"
#include "../MapObjects/Structure.h"
#include "../MapObjects/Structures/Road.h"
#include "../CacheFont.h"
#include "../Constants/UiConstants.h"
#include "../CacheImage.h"
#include "../Map/LandingSurvey.h"

#include <libOPHD/MapObjects/OreDeposit.h>

#include <libOPHD/EnumStructureID.h>

#include <NAS2D/Timer.h>
#include <NAS2D/Duration.h>
#include <NAS2D/Filesystem.h>
#include <NAS2D/Utility.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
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
	constexpr std::array<float, 9> ZoomLevels{0.45f, 0.55f, 0.70f, 0.85f, 1.00f, 1.25f, 1.50f, 1.75f, 2.00f};

	const std::map<Tile::Overlay, NAS2D::Color> OverlayColors =
	{
		{Tile::Overlay::None, NAS2D::Color::Normal},
		{Tile::Overlay::Command, {125, 215, 255}},
		{Tile::Overlay::Communications, {255, 203, 107}},
		{Tile::Overlay::Connectedness, NAS2D::Color::Green},
		{Tile::Overlay::TruckingRoutes, NAS2D::Color::Orange},
		{Tile::Overlay::Police, NAS2D::Color::Red}
	};

	const std::map<Tile::Overlay, NAS2D::Color> OverlayHighlightColors =
	{
		{Tile::Overlay::None, NAS2D::Color{232, 244, 255}},
		{Tile::Overlay::Command, {100, 180, 230}},
		{Tile::Overlay::Communications, {255, 181, 73}},
		{Tile::Overlay::Connectedness, NAS2D::Color{71, 224, 146}},
		{Tile::Overlay::TruckingRoutes, NAS2D::Color{125, 200, 255}},
		{Tile::Overlay::Police, NAS2D::Color{100, 180, 230}}
	};

	const std::map<Tile::Overlay, NAS2D::Color> ClassicOverlayHighlightColors =
	{
		{Tile::Overlay::None, NAS2D::Color{125, 200, 255}},
		{Tile::Overlay::Command, {100, 180, 230}},
		{Tile::Overlay::Communications, {255, 181, 73}},
		{Tile::Overlay::Connectedness, NAS2D::Color{71, 224, 146}},
		{Tile::Overlay::TruckingRoutes, NAS2D::Color{125, 200, 255}},
		{Tile::Overlay::Police, NAS2D::Color{100, 180, 230}}
	};


	// Both placement rules use surface coordinates, even underground.
	Tile::Overlay rangeAt(const TileMap& map, NAS2D::Point<int> point, bool globalComms)
	{
		if (!map.area().contains(point)) { return Tile::Overlay::None; }
		const auto overlay = map.getTile({point, 0}).overlay();
		if (overlay == Tile::Overlay::Command) { return overlay; }
		return globalComms ? Tile::Overlay::Communications : overlay;
	}


	const NAS2D::Color& overlayColor(Tile::Overlay overlay, bool isHighlighted, bool useSeamless)
	{
		if (!isHighlighted) { return OverlayColors.at(overlay); }
		return (useSeamless ? OverlayHighlightColors : ClassicOverlayHighlightColors).at(overlay);
	}


	std::string resolveSeamlessTilesetPath(const std::string& tilesetPath)
	{
		constexpr std::string_view prefix = "tsets/";
		if (tilesetPath.rfind(prefix, 0) == 0)
		{
			const std::string hdPath = "tsets_hd/" + tilesetPath.substr(prefix.size());
			if (NAS2D::Utility<NAS2D::Filesystem>::get().exists(NAS2D::VirtualPath{hdPath}))
			{
				return hdPath;
			}
		}
		return {};
	}


	std::string resolveSeamlessTilesetHiPath(const std::string& tilesetPath)
	{
		constexpr std::string_view prefix = "tsets/";
		if (tilesetPath.rfind(prefix, 0) == 0)
		{
			std::string stem = tilesetPath.substr(prefix.size());
			if (stem.size() > 4 && stem.substr(stem.size() - 4) == ".png")
			{
				stem = stem.substr(0, stem.size() - 4);
			}
			const std::string hiPath = "tsets_hd/" + stem + "_hi.png";
			if (NAS2D::Utility<NAS2D::Filesystem>::get().exists(NAS2D::VirtualPath{hiPath}))
			{
				return hiPath;
			}
		}
		return {};
	}


	std::string resolveSeamlessBlendDiffPath(const std::string& tilesetPath)
	{
		constexpr std::string_view prefix = "tsets/";
		if (tilesetPath.rfind(prefix, 0) == 0)
		{
			std::string stem = tilesetPath.substr(prefix.size());
			if (stem.size() > 4 && stem.substr(stem.size() - 4) == ".png")
			{
				stem = stem.substr(0, stem.size() - 4);
			}
			const std::string path = "tsets_hd/" + stem + "_blend_diff.png";
			if (NAS2D::Utility<NAS2D::Filesystem>::get().exists(NAS2D::VirtualPath{path}))
			{
				return path;
			}
		}
		return {};
	}


	std::string resolveTerraformOverlayPath(const std::string& tilesetPath)
	{
		constexpr std::string_view prefix = "tsets/";
		if (tilesetPath.rfind(prefix, 0) == 0)
		{
			const std::string path = "tsets_hd/terraform_" + tilesetPath.substr(prefix.size());
			if (NAS2D::Utility<NAS2D::Filesystem>::get().exists(NAS2D::VirtualPath{path}))
			{
				return path;
			}
		}
		return {};
	}


	std::string resolveTerraformPropsPath(const std::string& tilesetPath)
	{
		auto& fs = NAS2D::Utility<NAS2D::Filesystem>::get();
		constexpr std::string_view prefix = "tsets/";
		if (tilesetPath.rfind(prefix, 0) == 0)
		{
			const std::string path = "tsets_hd/terraform_props_" + tilesetPath.substr(prefix.size());
			if (fs.exists(NAS2D::VirtualPath{path}))
			{
				return path;
			}
		}
		if (fs.exists(NAS2D::VirtualPath{"tsets_hd/terraform_props.png"}))
		{
			return "tsets_hd/terraform_props.png";
		}
		return {};
	}


	std::string resolveTerraformSeawallAccentsPath(const std::string& tilesetPath)
	{
		constexpr std::string_view prefix = "tsets/";
		if (tilesetPath.rfind(prefix, 0) == 0)
		{
			const std::string path = "tsets_hd/terraform_seawall_accents_" + tilesetPath.substr(prefix.size());
			if (NAS2D::Utility<NAS2D::Filesystem>::get().exists(NAS2D::VirtualPath{path}))
			{
				return path;
			}
		}
		return {};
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


	void drawSoftGlow(NAS2D::Renderer& renderer, NAS2D::Point<int> center, NAS2D::Color color, uint8_t coreAlpha)
	{
		const uint8_t haloAlpha = static_cast<uint8_t>(coreAlpha / 4);
		// Delicate cross-shaped halo (zero chunky squares)
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{center.x - 2, center.y}, {5, 1}}, NAS2D::Color{color.red, color.green, color.blue, haloAlpha});
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{center.x, center.y - 2}, {1, 5}}, NAS2D::Color{color.red, color.green, color.blue, haloAlpha});
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{center.x - 1, center.y - 1}, {3, 3}}, NAS2D::Color{color.red, color.green, color.blue, haloAlpha});
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{center.x, center.y}, {2, 2}}, NAS2D::Color{color.red, color.green, color.blue, coreAlpha});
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


	void drawStructureEffects(NAS2D::Renderer& renderer, const Structure& structure, NAS2D::Point<int> tileTopLeft, NAS2D::Point<int> tilePos, double tSec, bool showIntegrityBars, bool animationsEnabled)
	{
		if (structure.destroyed())
		{
			return;
		}

		const double phase = tilePhase(tilePos);
		const int cx = tileTopLeft.x + 64;
		const int cy = tileTopLeft.y + 32;

		// Integrity bars remain independent of the animation toggle
		const int integrity = structure.integrity();
		if (integrity < 85 && !structure.underConstruction() && showIntegrityBars)
		{
			const bool critical = (integrity < 50);
			const int barW = 28;
			const int barH = 4;
			const int barX = cx - barW / 2;
			const int barY = tileTopLeft.y + 4;
			const int fillW = std::max(1, barW * std::clamp(integrity, 0, 100) / 100);
			const double pulse = animationsEnabled ? (0.5 + 0.5 * std::sin(tSec * 4.5 + phase * 6.28)) : 0.5;
			const NAS2D::Color fillColor = critical
				? NAS2D::Color{245, static_cast<uint8_t>(78.0 + pulse * 48.0), 72, 235}
				: NAS2D::Color{242, 188, 78, 225};
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{barX - 1, barY - 1}, {barW + 2, barH + 2}}, NAS2D::Color{10, 15, 24, 210});
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{barX, barY}, {fillW, barH}}, fillColor);
		}

		if (!animationsEnabled)
		{
			return;
		}

		// Under construction welding-arc flashes
		if (structure.underConstruction())
		{
			const double cycle = std::fmod(tSec * 1.6 + phase * 5.0, 1.0);
			if (cycle < 0.08 || (cycle > 0.14 && cycle < 0.19))
			{
				const int wx = cx + static_cast<int>(std::sin(phase * 19.0) * 18.0);
				const int wy = cy - 6 + static_cast<int>(std::cos(phase * 13.0) * 8.0);
				drawSoftGlow(renderer, {wx, wy}, NAS2D::Color{170, 236, 255}, 235);
			}
			return;
		}

		// Damaged structure indicator: subtle soft smoke & critical sparks
		if (integrity < 85)
		{
			const bool critical = (integrity < 50);

			if (integrity < 70)
			{
				const int puffs = critical ? 3 : 2;
				const double speed = critical ? 0.50 : 0.30;
				for (int p = 0; p < puffs; ++p)
				{
					const double u = std::fmod(tSec * speed + phase + static_cast<double>(p) / static_cast<double>(puffs), 1.0);
					const int sx = cx - 4 + static_cast<int>(std::sin(u * 4.8 + static_cast<double>(p)) * 6.0) + p * 3;
					const int sy = cy - 10 - static_cast<int>(u * (critical ? 30.0 : 22.0));
					const uint8_t outerA = static_cast<uint8_t>((1.0 - u) * (critical ? 58.0 : 38.0));
					const uint8_t innerA = static_cast<uint8_t>((1.0 - u) * (critical ? 85.0 : 54.0));
					// Soft rounded cross puff (never a hard block)
					renderer.drawBoxFilled(NAS2D::Rectangle<int>{{sx - 2, sy - 1}, {5, 3}}, NAS2D::Color{106, 110, 118, outerA});
					renderer.drawBoxFilled(NAS2D::Rectangle<int>{{sx - 1, sy - 2}, {3, 5}}, NAS2D::Color{106, 110, 118, outerA});
					renderer.drawBoxFilled(NAS2D::Rectangle<int>{{sx - 1, sy - 1}, {3, 3}}, NAS2D::Color{132, 136, 144, innerA});
				}
			}

			if (critical)
			{
				const double sparkCycle = std::fmod(tSec * 2.4 + phase * 7.0, 1.0);
				if (sparkCycle < 0.08)
				{
					drawSoftGlow(renderer, {cx + 5, cy - 10}, NAS2D::Color{255, 200, 88}, 225);
				}
			}
		}

		// Tier 1 operational overlays (CommTower, MineFacility, Smelter, SeedSmelter are animated via Tier 3 .sprite)
		if (!structure.operational())
		{
			return;
		}

		const auto id = structure.structureId();
		const double breathe = 0.5 + 0.5 * std::sin(tSec * 2.2 + phase * 6.28);

		switch (id)
		{
		case StructureID::CommandCenter:
			drawSoftGlow(renderer, {cx, cy - 36}, NAS2D::Color{64, 214, 245}, static_cast<uint8_t>(80.0 + breathe * 145.0));
			break;
		case StructureID::MassDriver:
			drawSoftGlow(renderer, {cx, cy - 48}, NAS2D::Color{76, 224, 255}, static_cast<uint8_t>(90.0 + breathe * 145.0));
			break;
		case StructureID::AtmosphereProcessor:
			drawSoftGlow(renderer, {cx, cy - 60}, NAS2D::Color{96, 240, 248}, static_cast<uint8_t>(95.0 + breathe * 140.0));
			drawSoftGlow(renderer, {cx - 19, cy - 36}, NAS2D::Color{72, 220, 232}, static_cast<uint8_t>(60.0 + breathe * 95.0));
			drawSoftGlow(renderer, {cx + 19, cy - 36}, NAS2D::Color{72, 220, 232}, static_cast<uint8_t>(60.0 + breathe * 95.0));
			break;
		case StructureID::FusionReactor:
		case StructureID::HotLaboratory:
			drawSoftGlow(renderer, {cx, cy - 12}, NAS2D::Color{96, 214, 255}, static_cast<uint8_t>(65.0 + breathe * 115.0));
			break;
		default:
			break;
		}
	}
}


DetailMap::DetailMap(MapView& mapView, TileMap& tileMap, const std::string& tilesetPath) :
	mMapView{mapView},
	mTileMap{tileMap},
	mClassicTileset{tilesetPath},
	mHydrology{tileMap},
	mMineBeacon{"structures/mine_beacon.png"},
	mOreTruck{"robots/ore_truck.png"},
	mOreWalker{"robots/ore_walker.png"}
{
	if (const auto hdPath = resolveSeamlessTilesetPath(tilesetPath); !hdPath.empty())
	{
		mSeamlessTileset.emplace(hdPath);
	}
	if (const auto hiPath = resolveSeamlessTilesetHiPath(tilesetPath); !hiPath.empty())
	{
		mSeamlessTilesetHi.emplace(hiPath);
	}
	if (const auto bdPath = resolveSeamlessBlendDiffPath(tilesetPath); !bdPath.empty())
	{
		mSeamlessBlendDiff.emplace(bdPath);
	}
	if (const auto tfPath = resolveTerraformOverlayPath(tilesetPath); !tfPath.empty())
	{
		mTerraformOverlay.emplace(tfPath);
	}
	if (const auto propsPath = resolveTerraformPropsPath(tilesetPath); !propsPath.empty())
	{
		mTerraformProps.emplace(propsPath);
	}
	if (NAS2D::Utility<NAS2D::Filesystem>::get().exists(NAS2D::VirtualPath{"tsets_hd/terraform_buoys.png"}))
	{
		mTerraformBuoys.emplace("tsets_hd/terraform_buoys.png");
	}
	if (NAS2D::Utility<NAS2D::Filesystem>::get().exists(NAS2D::VirtualPath{"robots/ore_skimmer.png"}))
	{
		mOreSkimmer.emplace("robots/ore_skimmer.png");
	}
	if (const auto accentsPath = resolveTerraformSeawallAccentsPath(tilesetPath); !accentsPath.empty())
	{
		mTerraformSeawallAccents.emplace(accentsPath);
	}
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


void DetailMap::highlightTile(const MapCoordinate& coord, uint64_t durationMs)
{
	mHighlightCoord = coord;
	mHighlightDurationMs = durationMs;
	mHighlightTimer.reset();
	mHighlightActive = true;
}


void DetailMap::clearHighlight()
{
	mHighlightActive = false;
}


void DetailMap::setDragPreview(std::vector<DragPreviewTile> tiles, std::string badgeText)
{
	mDragPreviewTiles = std::move(tiles);
	mDragPreviewBadge = std::move(badgeText);
}


void DetailMap::clearDragPreview()
{
	mDragPreviewTiles.clear();
	mDragPreviewBadge.clear();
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
	if (!mAmbientEffects)
	{
		return;
	}

	for (const auto tilePosition : NAS2D::PointInRectangleRange{mMapView.viewTileRect()})
	{
		auto& tile = mTileMap.getTile({tilePosition, mMapView.currentDepth()});

		if (tile.mapObject())
		{
			tile.mapObject()->updateAnimation();
		}
	}
}


void DetailMap::tutorialTarget(std::optional<MapCoordinate> target)
{
	if (target && (!mTutorialTarget || target->xy != mTutorialTarget->xy || target->z != mTutorialTarget->z))
	{
		mTileHighlight.restart();
	}
	mTutorialTarget = target;
}


void DetailMap::draw(NAS2D::Renderer& renderer) const
{
	const double tSec = static_cast<double>(NAS2D::Timer::tick()) / 1000.0;
	const int currentDepth = mMapView.currentDepth();
	const bool useSeamless = !mClassicTerrain && mSeamlessTileset.has_value();
	const NAS2D::Image& activeTileset = useSeamless ? *mSeamlessTileset : mClassicTileset;
	const bool hasSplitHdTileset = useSeamless && mSeamlessTilesetHi.has_value()
		&& (activeTileset.size().x >= TileDrawSize.x * 16)
		&& (activeTileset.size().y >= TileDrawSize.y * 32);
	const bool isToroidalBlendSheet = hasSplitHdTileset
		|| (useSeamless && (activeTileset.size().x >= TileDrawSize.x * 16) && (activeTileset.size().y >= TileDrawSize.y * 16));
	const bool isSeamlessSheet = useSeamless && (activeTileset.size().x >= TileDrawSize.x * 16) && (activeTileset.size().y >= TileDrawSize.y * 10);
	const int terrainScale = (hasSplitHdTileset
		|| (isToroidalBlendSheet && activeTileset.size().x >= TileDrawSize.x * 32 && activeTileset.size().y >= TileDrawSize.y * 32)) ? 2 : 1;
	const int legacyRowOffset = currentDepth > 0 ? TileDrawSize.y : 0;
	const bool zoomed = std::abs(mZoom - 1.0f) > 0.001f;

	if (mAmbientEffects)
	{
		renderer.clipRect(mRect.to<float>());
		drawAmbientStarfield(renderer, mRect, tSec);
		renderer.clipRectClear();
	}

	const auto screenSize = renderer.size().to<float>();
	auto activeOrtho = NAS2D::Rectangle<float>{{0.0f, 0.0f}, screenSize};
	if (zoomed)
	{
		renderer.clipRect(mRect.to<float>());
		const auto center = mRect.center().to<float>();
		const auto orthoPos = NAS2D::Point<float>{
			center.x - center.x / mZoom,
			center.y - center.y / mZoom
		};
		activeOrtho = {orthoPos, screenSize / mZoom};
		renderer.setOrthoProjection(activeOrtho);
	}

	const auto tilePositionScaled = [&](NAS2D::Vector<int> offset, int scale) -> NAS2D::Point<int>
	{
		return {
			(mOriginPixelPosition.x - TileDrawOffset.x) * scale + (offset.x - offset.y) * TileSize.x * scale / 2,
			(mOriginPixelPosition.y - TileDrawOffset.y) * scale + (offset.x + offset.y) * TileSize.y * scale / 2
		};
	};

	const auto drawActiveTileCell = [&](NAS2D::Point<int> pos1x, NAS2D::Point<int> pos2x, int col, int row, NAS2D::Color colTint)
	{
		if (terrainScale > 1)
		{
			const float sf = static_cast<float>(terrainScale);
			const auto cellSize = TileDrawSize * terrainScale;
			const NAS2D::Image& tex = (hasSplitHdTileset && col >= 8) ? *mSeamlessTilesetHi : activeTileset;
			const int localCol = (hasSplitHdTileset && col >= 8) ? (col - 8) : col;
			renderer.setOrthoProjection({{activeOrtho.position.x * sf, activeOrtho.position.y * sf}, activeOrtho.size * sf});
			renderer.drawSubImage(tex, pos2x, NAS2D::Rectangle{{localCol * cellSize.x, row * cellSize.y}, cellSize}, colTint);
			renderer.setOrthoProjection(activeOrtho);
		}
		else
		{
			renderer.drawSubImage(activeTileset, pos1x, NAS2D::Rectangle{{col * TileDrawSize.x, row * TileDrawSize.y}, TileDrawSize}, colTint);
		}
	};

	const bool isHdTerraformOverlay = mTerraformOverlay.has_value()
		&& (mTerraformOverlay->size().y >= TileDrawSize.y * 28);
	const auto drawTerraformOverlayCell = [&](NAS2D::Point<int> pos1x, NAS2D::Point<int> pos2x, int col, int row, NAS2D::Color colTint)
	{
		if (isHdTerraformOverlay)
		{
			constexpr float sf = 2.0f;
			const auto cellSize = TileDrawSize * 2;
			const int localCol = col & 7;
			const int localRow = row * 2 + (col >> 3);
			renderer.setOrthoProjection({{activeOrtho.position.x * sf, activeOrtho.position.y * sf}, activeOrtho.size * sf});
			renderer.drawSubImage(*mTerraformOverlay, pos2x, NAS2D::Rectangle{{localCol * cellSize.x, localRow * cellSize.y}, cellSize}, colTint);
			renderer.setOrthoProjection(activeOrtho);
		}
		else
		{
			renderer.drawSubImage(*mTerraformOverlay, pos1x, NAS2D::Rectangle{{col * TileDrawSize.x, row * TileDrawSize.y}, TileDrawSize}, colTint);
		}
	};

	const auto drawSeamlessTerrain = [&](NAS2D::Point<int> tilePosition, NAS2D::Vector<int> offset, const Tile& tile, NAS2D::Point<int> position, NAS2D::Color tint)
	{
		if (!isSeamlessSheet)
		{
			const auto subImageRect = NAS2D::Rectangle{{static_cast<int>(tile.index()) * TileDrawSize.x, legacyRowOffset}, TileDrawSize};
			renderer.drawSubImage(activeTileset, position, subImageRect, tint);
			return;
		}

		const auto pos2x = tilePositionScaled(offset, terrainScale);

		const int rowBase = currentDepth > 0 ? 5 : 0;
		const int terrainIdx = static_cast<int>(tile.index());
		const int tx = ((tilePosition.x % 4) + 4) % 4;
		const int ty = ((tilePosition.y % 4) + 4) % 4;

		const auto computeMask = [&](auto&& predicate) -> int
		{
			int mask = 0;
			const auto matches = [&](int dx, int dy) -> bool
			{
				const MapCoordinate nc{{tilePosition.x + dx, tilePosition.y + dy}, currentDepth};
				if (!mTileMap.isValidPosition(nc)) { return false; }
				const auto& neighbor = mTileMap.getTile(nc);
				return neighbor.excavated() && predicate(static_cast<int>(neighbor.index()));
			};
			if (matches(1, 0))  { mask |= 1; }
			if (matches(-1, 0)) { mask |= 2; }
			if (matches(0, 1))  { mask |= 4; }
			if (matches(0, -1)) { mask |= 8; }
			return mask;
		};

		if (isToroidalBlendSheet)
		{
			// v64 16x16 atlas: every tier is its own 4x4 toroidal landscape + organic edge blends
			const int blendBase = currentDepth > 0 ? 13 : 10;

			// Short-circuit opaque deep water BEFORE drawing mars.png underneath to prevent 1px brown seam bleed
			const bool hasTerraform = (currentDepth == 0 && mTerraformOverlay.has_value() && terrainIdx <= 3);
			const auto isTileWet = [&](int px, int py) -> bool
			{
				if (mTerraformWaterPct <= 8.0f) { return false; }
				const MapCoordinate c{{px, py}, 0};
				if (!mTileMap.isValidPosition(c)) { return false; }
				const auto& t = mTileMap.getTile(c);
				if (static_cast<int>(t.index()) == 0 || t.hasMapObject() || t.hasOreDeposit()) { return false; }
				return mHydrology.isWet(px, py, mTerraformWaterPct);
			};
			const auto buildHydroMask = [&](auto&& pred) -> int
			{
				int mask = 0;
				if (pred(tilePosition.x + 1, tilePosition.y)) { mask |= 1; }
				if (pred(tilePosition.x - 1, tilePosition.y)) { mask |= 2; }
				if (pred(tilePosition.x, tilePosition.y + 1)) { mask |= 4; }
				if (pred(tilePosition.x, tilePosition.y - 1)) { mask |= 8; }
				return mask;
			};

			if (hasTerraform && terrainIdx >= 1 && isTileWet(tilePosition.x, tilePosition.y))
			{
				drawTerraformOverlayCell(position, pos2x, ty * 4 + tx, 0, tint);

				const auto isDryNb = [&](int px, int py) -> bool { return !isTileWet(px, py); };
				const int dryMask = buildHydroMask(isDryNb);
				if (dryMask != 0)
				{
					drawTerraformOverlayCell(position, pos2x, dryMask, 1, tint);
				}

				// Vertical retaining walls are drawn in a dedicated post-terrain pass below
				// so adjacent foreground water tiles never clip their lower-left/lower-right corners.

				if (mAmbientEffects)
				{
					const uint32_t ph = (static_cast<uint32_t>(tilePosition.x) * 73856093u) ^ (static_cast<uint32_t>(tilePosition.y) * 19349663u);
					const double phase = static_cast<double>(ph & 255u) / 255.0 * 6.28318;
					const double wave = std::sin(tSec * 1.35 + phase);
					if (wave > 0.45)
					{
						const uint8_t glintA = static_cast<uint8_t>(std::min(88.0, (wave - 0.45) * 145.0));
						const int gx = position.x + 36 + static_cast<int>((ph >> 8) % 52u) + static_cast<int>(std::sin(tSec * 0.65 + phase) * 3.0);
						const int gy = position.y + 20 + static_cast<int>((ph >> 14) % 28u);
						renderer.drawBoxFilled(NAS2D::Rectangle<int>{{gx, gy}, {3, 1}}, NAS2D::Color{156, 186, 202, glintA});
					}
				}
				return;
			}

			drawActiveTileCell(position, pos2x, ty * 4 + tx, rowBase + terrainIdx, tint);

			// One-sided priority edge blending: eliminates inverted swaps across tile boundaries
			if (terrainIdx == 4 && mSeamlessBlendDiff.has_value())
			{
				const auto cellSize = TileDrawSize * terrainScale;
				if (mSeamlessBlendDiff->size().y >= cellSize.y * 4)
				{
					const int maskDiff = computeMask([](int idx) { return idx == 3; });
					if (maskDiff != 0)
					{
						const int dCol = maskDiff & 7;
						const int dRow = (currentDepth > 0 ? 2 : 0) + (maskDiff >> 3);
						if (terrainScale > 1)
						{
							const float sf = static_cast<float>(terrainScale);
							renderer.setOrthoProjection({{activeOrtho.position.x * sf, activeOrtho.position.y * sf}, activeOrtho.size * sf});
							renderer.drawSubImage(*mSeamlessBlendDiff, pos2x, NAS2D::Rectangle{{dCol * cellSize.x, dRow * cellSize.y}, cellSize}, tint);
							renderer.setOrthoProjection(activeOrtho);
						}
						else
						{
							renderer.drawSubImage(*mSeamlessBlendDiff, position, NAS2D::Rectangle{{dCol * TileDrawSize.x, dRow * TileDrawSize.y}, TileDrawSize}, tint);
						}
					}
				}
			}
			if (terrainIdx >= 2)
			{
				const int maskClear = computeMask([](int idx) { return idx == 1; });
				if (maskClear != 0)
				{
					drawActiveTileCell(position, pos2x, maskClear, blendBase + 0, tint);
				}
			}
			if (terrainIdx >= 3)
			{
				const int maskRough = computeMask([](int idx) { return idx == 2; });
				if (maskRough != 0)
				{
					drawActiveTileCell(position, pos2x, maskRough, blendBase + 1, tint);
				}
			}
			if (terrainIdx >= 1)
			{
				const int maskDozed = computeMask([](int idx) { return idx == 0; });
				if (maskDozed != 0)
				{
					drawActiveTileCell(position, pos2x, maskDozed, blendBase + 2, tint);
				}
			}

			// Live hard sci-fi biome, seawall & bathymetry terraforming (dry tiles)
			if (hasTerraform)
			{
				const auto isTileGreen = [&](int px, int py) -> bool
				{
					if (mTerraformBiomassPct <= 5.0f) { return false; }
					if (isTileWet(px, py)) { return false; }
					const MapCoordinate c{{px, py}, 0};
					if (!mTileMap.isValidPosition(c)) { return false; }
					const auto& t = mTileMap.getTile(c);
					const int idx = static_cast<int>(t.index());
					if (idx < 1 || idx > 3 || t.hasMapObject()) { return false; }
					return mHydrology.isGreen(px, py, mTerraformBiomassPct);
				};

				{
					// Crisp rugged boreal tundra replaces bare rock on green non-dozed tiles
					if (terrainIdx >= 1 && mTerraformBiomassPct > 5.0f)
					{
						if (isTileGreen(tilePosition.x, tilePosition.y))
						{
							const float fd = mHydrology.floraDensity(tilePosition.x, tilePosition.y, mTerraformBiomassPct);
							float baseAlpha = 205.0f + fd * 50.0f;
							if (terrainIdx == 2)
							{
								baseAlpha = 135.0f + fd * 60.0f;
							}
							else if (terrainIdx == 3)
							{
								baseAlpha = 75.0f + fd * 55.0f;
							}
							const NAS2D::Color btint{tint.red, tint.green, tint.blue, static_cast<uint8_t>(std::clamp(baseAlpha, 0.0f, 255.0f))};
							drawTerraformOverlayCell(position, pos2x, ty * 4 + tx, 3, btint);
						}
						else
						{
							const int greenMask = buildHydroMask(isTileGreen);
							if (greenMask != 0)
							{
								const NAS2D::Color btint{tint.red, tint.green, tint.blue, 232};
								drawTerraformOverlayCell(position, pos2x, greenMask, 4, btint);
							}
						}

						// Re-apply Dozed dirt feather over adjacent tundra edges so colony pads blend naturally
						const int maskDozedOver = computeMask([](int idx) { return idx == 0; });
						if (maskDozedOver != 0)
						{
							drawActiveTileCell(position, pos2x, maskDozedOver, blendBase + 2, tint);
						}
					}

					// Waterfront edges: flat concrete coping deck on Dozed colony pads, dark wet rock on wilderness
					// (For Road tiles on Dozed pads, coping decks are drawn AFTER the road sprite so guardrails cap asphalt.)
					if (mTerraformWaterPct > 8.0f)
					{
						const int wetMask = buildHydroMask(isTileWet);
						const bool isRoadTile = (terrainIdx == 0) && tile.hasStructure() && tile.structure()->isRoad();
						if (!isRoadTile)
						{
							if (wetMask != 0)
							{
								const int shoreRow = (terrainIdx == 0 && mTerraformOverlay->size().y >= TileDrawSize.y * 6) ? 5 : 2;
								drawTerraformOverlayCell(position, pos2x, wetMask, shoreRow, tint);
							}
							if (terrainIdx == 0 && mTerraformOverlay->size().y >= TileDrawSize.y * 7)
							{
								if (isTileWet(tilePosition.x + 1, tilePosition.y + 1))
								{
									drawTerraformOverlayCell(position, pos2x, 4, 6, tint);
								}
								if (isTileWet(tilePosition.x - 1, tilePosition.y + 1))
								{
									drawTerraformOverlayCell(position, pos2x, 5, 6, tint);
								}
								if (isTileWet(tilePosition.x + 1, tilePosition.y - 1))
								{
									drawTerraformOverlayCell(position, pos2x, 6, 6, tint);
								}
								if (isTileWet(tilePosition.x - 1, tilePosition.y - 1))
								{
									drawTerraformOverlayCell(position, pos2x, 7, 6, tint);
								}
							}
						}
					}
				}
			}
			return;
		}

		// Legacy v63 16x10 layered fallback
		renderer.drawSubImage(activeTileset, position, NAS2D::Rectangle{{(ty * 4 + tx) * TileDrawSize.x, (rowBase + 1) * TileDrawSize.y}, TileDrawSize}, tint);
		if (terrainIdx == 0)
		{
			const int mask = computeMask([](int idx) { return idx == 0; });
			renderer.drawSubImage(activeTileset, position, NAS2D::Rectangle{{mask * TileDrawSize.x, (rowBase + 0) * TileDrawSize.y}, TileDrawSize}, tint);
		}
		if (terrainIdx >= 2)
		{
			const int mask = computeMask([](int idx) { return idx >= 2; });
			renderer.drawSubImage(activeTileset, position, NAS2D::Rectangle{{mask * TileDrawSize.x, (rowBase + 2) * TileDrawSize.y}, TileDrawSize}, tint);
		}
		if (terrainIdx >= 3)
		{
			const int mask = computeMask([](int idx) { return idx >= 3; });
			renderer.drawSubImage(activeTileset, position, NAS2D::Rectangle{{mask * TileDrawSize.x, (rowBase + 3) * TileDrawSize.y}, TileDrawSize}, tint);
		}
		if (terrainIdx == 4)
		{
			const int mask = computeMask([](int idx) { return idx == 4; });
			renderer.drawSubImage(activeTileset, position, NAS2D::Rectangle{{mask * TileDrawSize.x, (rowBase + 4) * TileDrawSize.y}, TileDrawSize}, tint);
		}
	};

	const auto terrainColor = [&](const Tile& tile, bool highlighted) {
		const auto overlay = mShowRange ? rangeAt(mTileMap, tile.xy(), mGlobalComms) : tile.overlay();
		return overlayColor(overlay, highlighted, useSeamless);
	};

	const auto viewRect = mMapView.viewTileRect();
	// Pass 1: draw all non-Dozed terrain tiles (water, coastal shelves, wilderness rock/tundra/shorelines)
	for (const auto tilePosition : NAS2D::PointInRectangleRange{viewRect})
	{
		auto& tile = mTileMap.getTile({tilePosition, currentDepth});

		if (tile.excavated())
		{
			if (useSeamless && currentDepth == 0 && static_cast<int>(tile.index()) == 0) { continue; }
			const auto offset = tilePosition - viewRect.position;
			const auto position = mOriginPixelPosition - TileDrawOffset + NAS2D::Vector{(offset.x - offset.y) * TileSize.x / 2, (offset.x + offset.y) * TileSize.y / 2};
			const bool isTileHighlighted = tilePosition == mMouseTilePosition;

			drawSeamlessTerrain(tilePosition, offset, tile, position, terrainColor(tile, isTileHighlighted));
		}
	}

	// Pass 2: draw all true 3D vertical retaining walls AFTER water fills so adjacent water never clips them
	if (useSeamless && currentDepth == 0 && mTerraformOverlay.has_value()
		&& mTerraformOverlay->size().y >= TileDrawSize.y * 7 && mTerraformWaterPct > 8.0f)
	{
		const auto isDozedAt = [&](int px, int py) -> bool
		{
			const MapCoordinate c{{px, py}, 0};
			return mTileMap.isValidPosition(c) && static_cast<int>(mTileMap.getTile(c).index()) == 0;
		};
		for (const auto tilePosition : NAS2D::PointInRectangleRange{viewRect})
		{
			const auto& tile = mTileMap.getTile({tilePosition, 0});
			if (!tile.excavated()) { continue; }
			const int tIdx = static_cast<int>(tile.index());
			if (tIdx < 1 || tIdx > 3 || tile.hasMapObject() || tile.hasOreDeposit()) { continue; }
			if (!mHydrology.isWet(tilePosition.x, tilePosition.y, mTerraformWaterPct)) { continue; }
			int vWallMask = 0;
			if (isDozedAt(tilePosition.x - 1, tilePosition.y)) { vWallMask |= 1; }
			if (isDozedAt(tilePosition.x, tilePosition.y - 1)) { vWallMask |= 2; }
			if (vWallMask != 0)
			{
				const auto offset = tilePosition - viewRect.position;
				const auto position = mOriginPixelPosition - TileDrawOffset + NAS2D::Vector{(offset.x - offset.y) * TileSize.x / 2, (offset.x + offset.y) * TileSize.y / 2};
				const bool isTileHighlighted = tilePosition == mMouseTilePosition;
				drawTerraformOverlayCell(position, tilePositionScaled(offset, 2), vWallMask, 6, terrainColor(tile, isTileHighlighted));
			}
		}
	}

	// Pass 2.5: draw all elevated Dozed plateau tiles + flat coping decks + inner-elbow caps
	// ON TOP of vertical walls so wall bottoms never bleed onto adjacent Dozed dirt at concave corners.
	if (useSeamless && currentDepth == 0)
	{
		for (const auto tilePosition : NAS2D::PointInRectangleRange{viewRect})
		{
			auto& tile = mTileMap.getTile({tilePosition, 0});
			if (!tile.excavated() || static_cast<int>(tile.index()) != 0) { continue; }
			const auto offset = tilePosition - viewRect.position;
			const auto position = mOriginPixelPosition - TileDrawOffset + NAS2D::Vector{(offset.x - offset.y) * TileSize.x / 2, (offset.x + offset.y) * TileSize.y / 2};
			const bool isTileHighlighted = tilePosition == mMouseTilePosition;

			drawSeamlessTerrain(tilePosition, offset, tile, position, terrainColor(tile, isTileHighlighted));
		}
	}

	// Pass 3: beacons, structures, roads, harbor accents, buoys, and forest canopies
	for (const auto tilePosition : NAS2D::PointInRectangleRange{viewRect})
	{
		auto& tile = mTileMap.getTile({tilePosition, currentDepth});

		if (tile.excavated())
		{
			const auto offset = tilePosition - viewRect.position;
			const auto position = mOriginPixelPosition - TileDrawOffset + NAS2D::Vector{(offset.x - offset.y) * TileSize.x / 2, (offset.x + offset.y) * TileSize.y / 2};
			const bool isTileHighlighted = tilePosition == mMouseTilePosition;

			// Draw a beacon on an unoccupied tile with a mine
			if (mTileMap.hasOreDeposit(tile.xyz()) && !tile.mapObject())
			{
				constexpr NAS2D::Vector<int> beaconOffsetInTile{0, -64};
				constexpr NAS2D::Vector<int> beaconLightOffsetInTile{59, 15};
				constexpr NAS2D::Rectangle<int> beaconLightSubImageRect{{59, 79}, {10, 7}};
				renderer.drawImage(mMineBeacon, position + beaconOffsetInTile);
				renderer.drawSubImage(mMineBeacon, position + beaconLightOffsetInTile, beaconLightSubImageRect, mAmbientEffects ? glowColor() : NAS2D::Color::Normal);
			}

			if (tile.mapObject())
			{
				const int spriteScale = tile.mapObject()->spriteScale();
				if (spriteScale > 1)
				{
					const float sf = static_cast<float>(spriteScale);
					renderer.setOrthoProjection({{activeOrtho.position.x * sf, activeOrtho.position.y * sf}, activeOrtho.size * sf});
					tile.mapObject()->draw(tilePositionScaled(offset, spriteScale));
					renderer.setOrthoProjection(activeOrtho);
				}
				else
				{
					// Half of a 55-pixel tile rounds down on odd rows. Align both halves of a horizontal legacy 1x road.
					auto drawPosition = position;
					if ((offset.x + offset.y) % 2 != 0)
					{
						const auto* road = dynamic_cast<const Road*>(tile.mapObject());
						if (road && road->connectsDiagonally(DirectionWest, DirectionNorth)) { ++drawPosition.y; }
					}
					tile.mapObject()->draw(drawPosition);
				}
				if (const auto* structure = dynamic_cast<const Structure*>(tile.mapObject()))
				{
					// Cap Road edges bordering water with concrete seawall guardrails so asphalt never overhangs
					if (structure->isRoad() && useSeamless && currentDepth == 0 && mTerraformOverlay.has_value()
						&& mTerraformOverlay->size().y >= TileDrawSize.y * 6 && static_cast<int>(tile.index()) == 0
						&& mTerraformWaterPct > 8.0f)
					{
						const auto wetNb = [&](int dx, int dy) -> bool
						{
							const MapCoordinate nc{{tilePosition.x + dx, tilePosition.y + dy}, 0};
							if (!mTileMap.isValidPosition(nc)) { return false; }
							const auto& nt = mTileMap.getTile(nc);
							return static_cast<int>(nt.index()) >= 1 && !nt.hasMapObject() && !nt.hasOreDeposit() && mHydrology.isWet(nc.xy.x, nc.xy.y, mTerraformWaterPct);
						};
						int wetMask = 0;
						if (wetNb(1, 0))  { wetMask |= 1; }
						if (wetNb(-1, 0)) { wetMask |= 2; }
						if (wetNb(0, 1))  { wetMask |= 4; }
						if (wetNb(0, -1)) { wetMask |= 8; }
						if (wetMask != 0)
						{
							drawTerraformOverlayCell(position, tilePositionScaled(offset, 2), wetMask, 5, terrainColor(tile, isTileHighlighted));
						}
					}
					drawStructureEffects(renderer, *structure, position, tilePosition, tSec, mShowIntegrityBars, mAmbientEffects);
				}
			}
			else if (useSeamless && currentDepth == 0 && (mTerraformProps.has_value() || mTerraformBuoys.has_value() || mTerraformSeawallAccents.has_value()) && !mTileMap.hasOreDeposit(tile.xyz()))
			{
				const int tIdx = static_cast<int>(tile.index());
				const bool selfWet = (tIdx >= 1) && (mTerraformWaterPct > 8.0f) && mHydrology.isWet(tilePosition.x, tilePosition.y, mTerraformWaterPct);
				const auto wetNb = [&](int dx, int dy) -> bool
				{
					if (mTerraformWaterPct <= 8.0f) { return false; }
					const MapCoordinate nc{{tilePosition.x + dx, tilePosition.y + dy}, 0};
					if (!mTileMap.isValidPosition(nc)) { return false; }
					const auto& nt = mTileMap.getTile(nc);
					return static_cast<int>(nt.index()) >= 1 && !nt.hasMapObject() && !nt.hasOreDeposit() && mHydrology.isWet(nc.xy.x, nc.xy.y, mTerraformWaterPct);
				};
				const bool nearWater = wetNb(1, 0) || wetNb(-1, 0) || wetNb(0, 1) || wetNb(0, -1);
				const uint32_t h = (static_cast<uint32_t>(tilePosition.x) * 374761393u + static_cast<uint32_t>(tilePosition.y) * 668265263u) ^ 0x9E3779B9u;
				const uint32_t roll = ((h ^ (h >> 13u)) * 1274126177u) % 100u;

				if (selfWet)
				{
					// Sparse industrial floating ocean hydro-telemetry buoys in open deep water
					const bool allWet = wetNb(1, 0) && wetNb(-1, 0) && wetNb(0, 1) && wetNb(0, -1);
					if (allWet && mTerraformBuoys.has_value() && roll < 2u)
					{
						const int slot = static_cast<int>(h & 1u);
						const int jx = static_cast<int>((h >> 4u) % 11u) - 5;
						const int jy = static_cast<int>((h >> 9u) % 5u) - 2;
						const NAS2D::Point<int> buoyPos{position.x + 32 + jx, position.y + 4 + jy};
						const bool isHdBuoySheet = (mTerraformBuoys->size().x >= 256 && mTerraformBuoys->size().y >= 128);
						if (isHdBuoySheet)
						{
							constexpr float sf = 2.0f;
							renderer.setOrthoProjection({{activeOrtho.position.x * sf, activeOrtho.position.y * sf}, activeOrtho.size * sf});
							renderer.drawSubImage(*mTerraformBuoys, tilePositionScaled(offset, 2) + NAS2D::Vector{(32 + jx) * 2, (4 + jy) * 2}, NAS2D::Rectangle<int>{{slot * 128, 0}, {128, 128}});
							renderer.setOrthoProjection(activeOrtho);
						}
						else
						{
							renderer.drawSubImage(*mTerraformBuoys, buoyPos, NAS2D::Rectangle<int>{{slot * 64, 0}, {64, 64}});
						}
						if (mAmbientEffects)
						{
							const double blink = std::fmod(tSec * 0.8 + static_cast<double>(h & 63u) * 0.1, 2.0);
							if (blink < 0.28)
							{
								const NAS2D::Color navColor = (slot == 0) ? NAS2D::Color{255, 168, 64, 210} : NAS2D::Color{96, 224, 248, 200};
								renderer.drawBoxFilled(NAS2D::Rectangle<int>{{buoyPos.x + 31, buoyPos.y + 20}, {2, 2}}, navColor);
							}
						}
					}
				}
				else if (tIdx == 0 && nearWater && mTerraformSeawallAccents.has_value() && mTerraformSeawallAccents->size().x >= 768)
				{
					// Skip legacy v78 sloped-wall accents (sluice/culvert/pump/pipeline) so they never double-wall
					// against v81's true vertical retaining walls. Keep only the vertical watchtower bastion on SE+SW corners?
					// Disabled entirely for v82 for a 100% clean, unified seawall perimeter.
				}
				else if (mTerraformProps.has_value() && tIdx >= 1 && tIdx <= 3 && (mTerraformBiomassPct >= 15.0f || nearWater))
				{
					const bool isFullTileCanopySheet = (mTerraformProps->size().x >= 1024 && mTerraformProps->size().y >= 80);
					const bool isGreen = (mTerraformBiomassPct >= 15.0f) && mHydrology.isGreen(tilePosition.x, tilePosition.y, mTerraformBiomassPct);
					const float fd = isGreen ? mHydrology.floraDensity(tilePosition.x, tilePosition.y, mTerraformBiomassPct) : 0.0f;

					// Coarse 3x3 grove pockets so dense boreal forests cluster organically with breathing clearings
					const uint32_t gx = static_cast<uint32_t>(tilePosition.x >= 0 ? tilePosition.x / 3 : (tilePosition.x - 2) / 3);
					const uint32_t gy = static_cast<uint32_t>(tilePosition.y >= 0 ? tilePosition.y / 3 : (tilePosition.y - 2) / 3);
					const uint32_t groveHash = ((gx * 73856093u) ^ (gy * 19349663u)) % 100u;
					const bool inGrove = (groveHash < 62u);

					if (isFullTileCanopySheet)
					{
						int slot = -1;
						if (nearWater && roll < 36u)
						{
							slot = 6 + static_cast<int>(h & 1u); // Slots 6-7: sculpted coastal basalt/ironstone outcrops
						}
						else if (isGreen && tIdx == 3 && roll < 32u)
						{
							slot = ((h & 1u) == 0u) ? 0 : 6; // Canyon pioneer scrub or rock outcrop
						}
						else if (isGreen && tIdx <= 2)
						{
							if (mTerraformBiomassPct >= 60.0f && fd > 0.42f && (inGrove ? roll < 76u : roll < 44u))
							{
								slot = 4 + static_cast<int>(h & 1u); // Slots 4-5: dense -> mature boreal spruce/larch/birch forest
							}
							else if (mTerraformBiomassPct >= 35.0f && fd > 0.24f && (inGrove ? roll < 70u : roll < 40u))
							{
								slot = 2 + static_cast<int>(h & 1u); // Slots 2-3: Bristlecone Pine, Siberian Larch & Silver Birch
							}
							else if (mTerraformBiomassPct >= 15.0f && roll < 56u)
							{
								slot = static_cast<int>(h & 1u); // Slots 0-1: Dwarf Arctic Willow & Dwarf Birch/Krummholz
							}
						}

						if (slot >= 0)
						{
							const bool isHd256CanopySheet = (mTerraformProps->size().x >= 2048 && mTerraformProps->size().y >= 256);
							const bool isHdCanopySheet = (mTerraformProps->size().x >= 2048 && mTerraformProps->size().y >= 160);
							if (isHd256CanopySheet)
							{
								constexpr float sf = 2.0f;
								renderer.setOrthoProjection({{activeOrtho.position.x * sf, activeOrtho.position.y * sf}, activeOrtho.size * sf});
								renderer.drawSubImage(*mTerraformProps, tilePositionScaled(offset, 2) + NAS2D::Vector{0, -128}, NAS2D::Rectangle<int>{{slot * 256, 0}, {256, 256}});
								renderer.setOrthoProjection(activeOrtho);
							}
							else if (isHdCanopySheet)
							{
								constexpr float sf = 2.0f;
								renderer.setOrthoProjection({{activeOrtho.position.x * sf, activeOrtho.position.y * sf}, activeOrtho.size * sf});
								renderer.drawSubImage(*mTerraformProps, tilePositionScaled(offset, 2) + NAS2D::Vector{0, -32}, NAS2D::Rectangle<int>{{slot * 256, 0}, {256, 160}});
								renderer.setOrthoProjection(activeOrtho);
							}
							else
							{
								const NAS2D::Point<int> canopyPos{position.x, position.y - 16};
								renderer.drawSubImage(*mTerraformProps, canopyPos, NAS2D::Rectangle<int>{{slot * 128, 0}, {128, 80}});
							}
						}
					}
				}
			}
		}
	}

	if (mShowRange) { drawRange(renderer); }

	// Subtle Factorio-style hover diamond outline & soft neighbor grid ticks (seamless mode only)
	if (useSeamless && isMouseOverTile() && mDragPreviewTiles.empty() && mTileMap.getTile(mouseTilePosition()).excavated())
	{
		const auto off = mMouseTilePosition - viewRect.position;
		const auto topPt = mOriginPixelPosition + NAS2D::Vector{(off.x - off.y) * TileSize.x / 2, (off.x + off.y) * TileSize.y / 2};
		const auto rightPt = topPt + NAS2D::Vector{TileSize.x / 2, TileSize.y / 2};
		const auto bottomPt = topPt + NAS2D::Vector{0, TileSize.y};
		const auto leftPt = topPt + NAS2D::Vector{-TileSize.x / 2, TileSize.y / 2};

		// Delicate dark contrast shadow 1px outside for readability on bright ice or ochre
		const NAS2D::Color shadowCol{12, 18, 26, 70};
		renderer.drawLine(topPt + NAS2D::Vector{0, -1}, rightPt + NAS2D::Vector{1, 0}, shadowCol);
		renderer.drawLine(rightPt + NAS2D::Vector{1, 0}, bottomPt + NAS2D::Vector{0, 1}, shadowCol);
		renderer.drawLine(bottomPt + NAS2D::Vector{0, 1}, leftPt + NAS2D::Vector{-1, 0}, shadowCol);
		renderer.drawLine(leftPt + NAS2D::Vector{-1, 0}, topPt + NAS2D::Vector{0, -1}, shadowCol);

		// Crisp primary diamond outline
		const NAS2D::Color outlineCol{210, 238, 255, 165};
		renderer.drawLine(topPt, rightPt, outlineCol);
		renderer.drawLine(rightPt, bottomPt, outlineCol);
		renderer.drawLine(bottomPt, leftPt, outlineCol);
		renderer.drawLine(leftPt, topPt, outlineCol);

		// Faint neighbor grid continuation ticks extending softly from the 4 vertices
		const NAS2D::Color tickCol{210, 238, 255, 52};
		renderer.drawLine(topPt, topPt + NAS2D::Vector{14, -6}, tickCol);
		renderer.drawLine(topPt, topPt + NAS2D::Vector{-14, -6}, tickCol);
		renderer.drawLine(rightPt, rightPt + NAS2D::Vector{14, -6}, tickCol);
		renderer.drawLine(rightPt, rightPt + NAS2D::Vector{14, 6}, tickCol);
		renderer.drawLine(bottomPt, bottomPt + NAS2D::Vector{14, 6}, tickCol);
		renderer.drawLine(bottomPt, bottomPt + NAS2D::Vector{-14, 6}, tickCol);
		renderer.drawLine(leftPt, leftPt + NAS2D::Vector{-14, 6}, tickCol);
		renderer.drawLine(leftPt, leftPt + NAS2D::Vector{-14, -6}, tickCol);
	}

	// Tier 1: Animated round-trip haul trucks (or hexapod walkers after Legged Robots tech 5060)
	if (mAmbientEffects && mOreHaulRoutes && mMapView.currentDepth() == 0)
	{
		const auto paths = mOreHaulRoutes->activeSurfaceRoutePaths();
		auto tileCenter = [&](NAS2D::Point<int> tp) -> NAS2D::Point<float>
		{
			const auto off = tp - viewRect.position;
			return NAS2D::Point<float>{
				static_cast<float>(mOriginPixelPosition.x) + static_cast<float>(off.x - off.y) * (static_cast<float>(TileSize.x) * 0.5f),
				static_cast<float>(mOriginPixelPosition.y) + static_cast<float>(off.x + off.y + 1) * (static_cast<float>(TileSize.y) * 0.5f)
			};
		};

		// Exact 8 heading unit vectors aligned to OPHD's 128x55 isometric road axis
		constexpr double IsoLen = 69.65809357138623; // sqrt(64^2 + 27.5^2)
		constexpr double IsoUx = 64.0 / IsoLen;
		constexpr double IsoUy = 27.5 / IsoLen;
		constexpr std::array<std::pair<double, double>, 8> DirVectors{{
			{ 1.0,    0.0  }, // E
			{ IsoUx,  IsoUy}, // SE
			{ 0.0,    1.0  }, // S
			{-IsoUx,  IsoUy}, // SW
			{-1.0,    0.0  }, // W
			{-IsoUx, -IsoUy}, // NW
			{ 0.0,   -1.0  }, // N
			{ IsoUx, -IsoUy}, // NE
		}};

		const auto isHaulerTileWet = [&](NAS2D::Point<int> tp) -> bool
		{
			if (!useSeamless || !mTerraformOverlay.has_value() || mTerraformWaterPct <= 8.0f) { return false; }
			const MapCoordinate c{tp, 0};
			if (!mTileMap.isValidPosition(c)) { return false; }
			const auto& t = mTileMap.getTile(c);
			if (static_cast<int>(t.index()) == 0 || t.hasMapObject() || t.hasOreDeposit()) { return false; }
			return mHydrology.isWet(tp.x, tp.y, mTerraformWaterPct);
		};

		for (std::size_t r = 0; r < paths.size(); ++r)
		{
			const auto& route = paths[r];
			const auto& pts = route.tiles;
			if (pts.size() < 2) { continue; }
			const std::size_t segs = pts.size() - 1;
			const double segsD = static_cast<double>(segs);
			constexpr double dwell = 0.6;
			const double cycleLen = segsD * 2.0 + dwell * 2.0;
			const int trucks = std::clamp(route.assignedTrucks, 1, 5);
			const double bayMargin = (segs == 1) ? 0.32 : 0.42;

			for (int k = 0; k < trucks; ++k)
			{
				const double phasePos = std::fmod(
					tSec * 0.85 + static_cast<double>(r) * 1.37 + static_cast<double>(k) * (cycleLen / static_cast<double>(trucks)),
					cycleLen);

				bool loaded = true;
				double pathT = 0.0;
				if (phasePos < segsD)
				{
					loaded = true;
					pathT = phasePos;
				}
				else if (phasePos < segsD + dwell)
				{
					continue; // Unloading inside Smelter
				}
				else if (phasePos < segsD * 2.0 + dwell)
				{
					loaded = false;
					pathT = segsD - (phasePos - (segsD + dwell));
				}
				else
				{
					continue; // Loading inside Mine
				}

				// Hide while entering/exiting the Mine or Smelter bay
				if (pathT < bayMargin || pathT > segsD - bayMargin)
				{
					continue;
				}

				const std::size_t idx = std::min(segs - 1, static_cast<std::size_t>(pathT));
				const float frac = static_cast<float>(pathT - static_cast<double>(idx));

				// Hide when passing under/through tubes or non-road structures
				const auto nearest = (frac < 0.5f) ? idx : idx + 1;
				const auto* structure = mTileMap.getTile({pts[nearest], 0}).structure();
				if (structure && !structure->isRoad())
				{
					continue;
				}

				const float fx = static_cast<float>(pts[idx].x) + static_cast<float>(pts[idx + 1].x - pts[idx].x) * frac;
				const float fy = static_cast<float>(pts[idx].y) + static_cast<float>(pts[idx + 1].y - pts[idx].y) * frac;
				constexpr float edgeMargin = 0.35f;
				if (fx < static_cast<float>(viewRect.position.x) - edgeMargin ||
					fx > static_cast<float>(viewRect.position.x + viewRect.size.x - 1) + edgeMargin ||
					fy < static_cast<float>(viewRect.position.y) - edgeMargin ||
					fy > static_cast<float>(viewRect.position.y + viewRect.size.y - 1) + edgeMargin)
				{
					continue;
				}

				auto a = tileCenter(pts[idx]);
				auto b = tileCenter(pts[idx + 1]);
				float progress = frac;
				const auto* road = dynamic_cast<const Road*>(structure);
				const bool diagonal = road && nearest > 0 && nearest < segs &&
					road->connectsDiagonally(pts[nearest - 1] - pts[nearest], pts[nearest + 1] - pts[nearest]);
				if (diagonal)
				{
					// Cross the tile between edge midpoints, keeping the same travel time.
					const auto center = tileCenter(pts[nearest]);
					a = center + (tileCenter(pts[nearest - 1]) - center) * 0.5f;
					b = center + (tileCenter(pts[nearest + 1]) - center) * 0.5f;
					progress = static_cast<float>(pathT - static_cast<double>(nearest) + 0.5);
				}
				const float dirSign = loaded ? 1.0f : -1.0f;
				const float dx = (b.x - a.x) * dirSign;
				const float dy = (b.y - a.y) * dirSign;
				const float len = std::max(1.0f, std::sqrt(dx * dx + dy * dy));
				const float ux = dx / len;
				const float uy = dy / len;

				// Compute true tile-space travel unit vector so right-hand lane respects 128x55 foreshortening
				NAS2D::Vector<float> tileDir{};
				if (diagonal)
				{
					const auto d = pts[nearest + 1] - pts[nearest - 1];
					tileDir = {static_cast<float>(d.x) * dirSign, static_cast<float>(d.y) * dirSign};
				}
				else
				{
					const auto d = pts[idx + 1] - pts[idx];
					tileDir = {static_cast<float>(d.x) * dirSign, static_cast<float>(d.y) * dirSign};
				}
				const float tLen = std::max(1e-4f, std::sqrt(tileDir.x * tileDir.x + tileDir.y * tileDir.y));
				const float vx = tileDir.x / tLen;
				const float vy = tileDir.y / tLen;
				// Right-hand perpendicular in tile coordinates: (-vy, vx)
				const float rx = -vy;
				const float ry = vx;
				// Tarmac inside-curb half-width is 0.112 world units; 0.040 keeps both lanes inside curbs
				const float laneWorld = road ? 0.040f : 0.055f;
				const float laneX = (rx - ry) * (static_cast<float>(TileSize.x) * 0.5f) * laneWorld;
				const float laneY = (rx + ry) * (static_cast<float>(TileSize.y) * 0.5f) * laneWorld;

				const float fxPos = a.x + (b.x - a.x) * progress + laneX;
				const float fyPos = a.y + (b.y - a.y) * progress + laneY;
				const int px = static_cast<int>(fxPos);
				const int py = static_cast<int>(fyPos);

				const NAS2D::Point<int> interpTile{
					static_cast<int>(std::lround(fx)),
					static_cast<int>(std::lround(fy))
				};
				const bool onWater = !road && isHaulerTileWet(interpTile);
				const NAS2D::Image& haulerSprite = (onWater && mOreSkimmer.has_value())
					? *mOreSkimmer
					: (mLeggedRobots ? mOreWalker : mOreTruck);

				// Subtle trailing V-wake ripples on water, or terracotta dust puffs on dry land
				if (onWater)
				{
					const float perpX = -uy;
					const float perpY = ux * 0.65f;
					for (int p = 0; p < 3; ++p)
					{
						const float drift = std::fmod(static_cast<float>(tSec) * 2.0f + static_cast<float>(p) * 0.333f, 1.0f);
						const float dist = 6.0f + drift * 12.0f;
						const float spread = 2.0f + drift * 4.5f;
						const float baseX = fxPos - ux * dist;
						const float baseY = fyPos + 1.0f - uy * dist;
						const uint8_t wakeAlpha = static_cast<uint8_t>((1.0f - drift) * 145.0f);
						const uint8_t coreAlpha = static_cast<uint8_t>((1.0f - drift) * 195.0f);
						for (const float sgn : {-1.0f, 1.0f})
						{
							const int wx = static_cast<int>(std::lround(baseX + perpX * spread * sgn));
							const int wy = static_cast<int>(std::lround(baseY + perpY * spread * sgn));
							renderer.drawBoxFilled(
								NAS2D::Rectangle<int>{{wx - 2, wy - 1}, {4, 2}},
								NAS2D::Color{198, 236, 248, wakeAlpha});
							renderer.drawBoxFilled(
								NAS2D::Rectangle<int>{{wx - 1, wy}, {2, 1}},
								NAS2D::Color{235, 250, 255, coreAlpha});
						}
						const int cx = static_cast<int>(std::lround(baseX));
						const int cy = static_cast<int>(std::lround(baseY));
						renderer.drawBoxFilled(
							NAS2D::Rectangle<int>{{cx - 2, cy}, {5, 2}},
							NAS2D::Color{110, 210, 238, static_cast<uint8_t>((1.0f - drift) * 62.0f)});
					}
				}
				else
				{
					for (int p = 0; p < 2; ++p)
					{
						const float drift = std::fmod(static_cast<float>(tSec) * 2.2f + static_cast<float>(p) * 0.5f, 1.0f);
						const float dist = 7.5f + drift * 7.5f;
						const int dustX = px - static_cast<int>(ux * dist);
						const int dustY = py + 1 - static_cast<int>(uy * dist);
						const uint8_t dAlpha = static_cast<uint8_t>((1.0f - drift) * 36.0f);
						renderer.drawBoxFilled(
							NAS2D::Rectangle<int>{{dustX - 2, dustY - 1}, {5, 3}},
							NAS2D::Color{mSurfaceDustTint.red, mSurfaceDustTint.green, mSurfaceDustTint.blue, dAlpha});
						renderer.drawBoxFilled(
							NAS2D::Rectangle<int>{{dustX - 1, dustY - 2}, {3, 5}},
							NAS2D::Color{mSurfaceDustTint.red, mSurfaceDustTint.green, mSurfaceDustTint.blue, dAlpha});
					}
				}

				// Select exact nearest heading via max dot product against isometric road axis vectors
				int dirIndex = 0;
				double bestDot = -2.0;
				for (int dIdx = 0; dIdx < 8; ++dIdx)
				{
					const double dot = static_cast<double>(ux) * DirVectors[static_cast<std::size_t>(dIdx)].first
						+ static_cast<double>(uy) * DirVectors[static_cast<std::size_t>(dIdx)].second;
					if (dot > bestDot)
					{
						bestDot = dot;
						dirIndex = dIdx;
					}
				}
				const int animFrame = static_cast<int>(std::floor(tSec * 9.0 + static_cast<double>(r) * 3.0 + static_cast<double>(k))) % 4;
				const int row = (loaded ? 0 : 8) + dirIndex;

				constexpr int TruckW = 40;
				constexpr int TruckH = 32;
				const int haulerScale = (haulerSprite.size().x >= 320) ? 2 : 1;
				const int cellW = TruckW * haulerScale;
				const int cellH = TruckH * haulerScale;
				const NAS2D::Rectangle<int> slice{{animFrame * cellW, row * cellH}, {cellW, cellH}};
				if (haulerScale > 1)
				{
					const float sf = static_cast<float>(haulerScale);
					renderer.setOrthoProjection({{activeOrtho.position.x * sf, activeOrtho.position.y * sf}, activeOrtho.size * sf});
					const NAS2D::Point<int> drawPt{
						static_cast<int>(std::lround((fxPos - static_cast<float>(TruckW) * 0.5f) * sf)),
						static_cast<int>(std::lround((fyPos - 20.0f) * sf))
					};
					renderer.drawSubImage(haulerSprite, drawPt, slice);
					renderer.setOrthoProjection(activeOrtho);
				}
				else
				{
					renderer.drawSubImage(haulerSprite, NAS2D::Point<int>{px - TruckW / 2, py - 20}, slice);
				}
			}
		}
	}

	if (mLandingSurvey && currentDepth == 0) { drawLandingPreview(renderer); }

	const auto target = mTutorialTarget.value_or(mHighlightCoord);
	if ((mTutorialTarget || mHighlightActive) && target.z == mMapView.currentDepth() && viewRect.contains(target.xy))
	{
		const auto elapsed = mHighlightTimer.elapsedTicks().milliseconds;
		if (!mTutorialTarget && elapsed >= mHighlightDurationMs)
		{
			mHighlightActive = false;
		}
		else
		{
			const float fade = (!mTutorialTarget && elapsed + 1000 > mHighlightDurationMs)
				? (static_cast<float>(mHighlightDurationMs - elapsed) / 1000.0f)
				: 1.0f;
			const float pulse = 0.65f + 0.35f * static_cast<float>(std::sin(tSec * 7.0));
			const uint8_t alpha = static_cast<uint8_t>(std::clamp(fade * pulse * 255.0f, 0.0f, 255.0f));
			const auto [expansion, border] = mTutorialTarget ? mTileHighlight.frame() : TutorialHighlight::Frame{0, {255, 72, 72, alpha}};
			const auto outerBorder = mTutorialTarget ? NAS2D::Color{35, 24, 8, border.alpha} : NAS2D::Color{255, 120, 120, static_cast<uint8_t>(alpha / 2)};

			const auto offset = target.xy - viewRect.position;
			const auto topPt = mOriginPixelPosition + NAS2D::Vector{(offset.x - offset.y) * TileSize.x / 2, (offset.x + offset.y) * TileSize.y / 2};
			const auto rightPt = topPt + NAS2D::Vector{TileSize.x / 2, TileSize.y / 2};
			const auto bottomPt = topPt + NAS2D::Vector{0, TileSize.y};
			const auto leftPt = topPt + NAS2D::Vector{-TileSize.x / 2, TileSize.y / 2};

			const auto drawDiamond = [&](NAS2D::Vector<int> grow, NAS2D::Color col)
			{
				const auto t = topPt - NAS2D::Vector{0, grow.y};
				const auto r = rightPt + NAS2D::Vector{grow.x, 0};
				const auto b = bottomPt + NAS2D::Vector{0, grow.y};
				const auto l = leftPt - NAS2D::Vector{grow.x, 0};
				renderer.drawLine(t, r, col);
				renderer.drawLine(r, b, col);
				renderer.drawLine(b, l, col);
				renderer.drawLine(l, t, col);
			};

			const auto padding = NAS2D::Vector{expansion * 2, expansion};
			drawDiamond(padding, border);
			drawDiamond(padding + NAS2D::Vector{2, 1}, border);
			drawDiamond(padding + NAS2D::Vector{4, 2}, outerBorder);

			// Corner brackets framing the building footprint
			const auto box = NAS2D::Rectangle<int>{{topPt.x - 44, topPt.y - 26}, {88, 72}}.inset(-expansion);
			constexpr int arm = 12;
			renderer.drawLine(box.position, box.position + NAS2D::Vector{arm, 0}, border);
			renderer.drawLine(box.position, box.position + NAS2D::Vector{0, arm}, border);
			renderer.drawLine(box.crossXPoint(), box.crossXPoint() + NAS2D::Vector{-arm, 0}, border);
			renderer.drawLine(box.crossXPoint(), box.crossXPoint() + NAS2D::Vector{0, arm}, border);
			renderer.drawLine(box.crossYPoint(), box.crossYPoint() + NAS2D::Vector{arm, 0}, border);
			renderer.drawLine(box.crossYPoint(), box.crossYPoint() + NAS2D::Vector{0, -arm}, border);
			renderer.drawLine(box.endPoint(), box.endPoint() + NAS2D::Vector{-arm, 0}, border);
			renderer.drawLine(box.endPoint(), box.endPoint() + NAS2D::Vector{0, -arm}, border);
		}
	}

	// Multi-tile click-and-drag build preview overlays (Tubes, Roads, RoboDozers)
	if (!mDragPreviewTiles.empty())
	{
		for (const auto& preview : mDragPreviewTiles)
		{
			if (preview.coord.z != mMapView.currentDepth() || !viewRect.contains(preview.coord.xy))
			{
				continue;
			}
			const auto off = preview.coord.xy - viewRect.position;
			const auto topPt = mOriginPixelPosition + NAS2D::Vector{(off.x - off.y) * TileSize.x / 2, (off.x + off.y) * TileSize.y / 2};
			const auto rightPt = topPt + NAS2D::Vector{TileSize.x / 2, TileSize.y / 2};
			const auto bottomPt = topPt + NAS2D::Vector{0, TileSize.y};
			const auto leftPt = topPt + NAS2D::Vector{-TileSize.x / 2, TileSize.y / 2};
			const NAS2D::Color lineCol = preview.valid ? NAS2D::Color{64, 224, 240, 235} : NAS2D::Color{245, 78, 78, 235};
			const NAS2D::Color innerCol = preview.valid ? NAS2D::Color{82, 224, 146, 150} : NAS2D::Color{245, 78, 78, 130};

			renderer.drawLine(topPt, rightPt, lineCol);
			renderer.drawLine(rightPt, bottomPt, lineCol);
			renderer.drawLine(bottomPt, leftPt, lineCol);
			renderer.drawLine(leftPt, topPt, lineCol);

			const auto ti = topPt + NAS2D::Vector{0, 6};
			const auto ri = rightPt + NAS2D::Vector{-14, 0};
			const auto bi = bottomPt + NAS2D::Vector{0, -6};
			const auto li = leftPt + NAS2D::Vector{14, 0};
			renderer.drawLine(ti, ri, innerCol);
			renderer.drawLine(ri, bi, innerCol);
			renderer.drawLine(bi, li, innerCol);
			renderer.drawLine(li, ti, innerCol);
		}
	}

	if (zoomed)
	{
		renderer.setOrthoProjection({{0.0f, 0.0f}, renderer.size().to<float>()});
		renderer.clipRectClear();
	}

	if (mShowRange) { drawRangeLabel(renderer); }

	if (!mDragPreviewBadge.empty())
	{
		const auto& font = getFontBold();
		const int bw = font.width(mDragPreviewBadge) + 14;
		const int bh = font.height() + 8;
		const int mx = mOriginPixelPosition.x + ((mMouseTilePosition.x - viewRect.position.x) - (mMouseTilePosition.y - viewRect.position.y)) * TileSize.x / 2;
		const int my = mOriginPixelPosition.y + ((mMouseTilePosition.x - viewRect.position.x) + (mMouseTilePosition.y - viewRect.position.y)) * TileSize.y / 2;
		const int sx = mRect.center().x + static_cast<int>(static_cast<float>(mx - mRect.center().x) * mZoom);
		const int sy = mRect.center().y + static_cast<int>(static_cast<float>(my - mRect.center().y) * mZoom);
		const int bx = std::clamp(sx + 18, mRect.position.x + 8, std::max(mRect.position.x + 8, mRect.endPoint().x - bw - 8));
		const int by = std::clamp(sy - bh - 12, mRect.position.y + 8, std::max(mRect.position.y + 8, mRect.endPoint().y - bh - 8));
		const NAS2D::Rectangle<int> bRect{{bx, by}, {bw, bh}};
		renderer.drawBoxFilled(bRect, NAS2D::Color{14, 22, 34, 240});
		renderer.drawBox(bRect, NAS2D::Color{64, 204, 236});
		renderer.drawText(font, mDragPreviewBadge, NAS2D::Point<int>{bx + 7, by + 4}, NAS2D::Color{232, 244, 252});
	}

	if (mAmbientEffects && mMapView.currentDepth() == 0)
	{
		renderer.clipRect(mRect.to<float>());
		drawAmbientDustMotes(renderer, mRect, tSec, mSurfaceDustTint);
		renderer.clipRectClear();
	}
}


void DetailMap::drawRange(NAS2D::Renderer& renderer) const
{
	const auto view = mMapView.viewTileRect();
	for (const auto point : NAS2D::PointInRectangleRange{view})
	{
		const auto range = rangeAt(mTileMap, point, mGlobalComms);
		if (range == Tile::Overlay::None) { continue; }

		const auto offset = point - view.position;
		const auto top = mOriginPixelPosition + NAS2D::Vector{(offset.x - offset.y) * TileSize.x / 2, (offset.x + offset.y) * TileSize.y / 2};
		const auto right = top + NAS2D::Vector{TileSize.x / 2, TileSize.y / 2};
		const auto bottom = top + NAS2D::Vector{0, TileSize.y};
		const auto left = top + NAS2D::Vector{-TileSize.x / 2, TileSize.y / 2};

		const auto edge = [&](NAS2D::Vector<int> step, NAS2D::Point<int> a, NAS2D::Point<int> b) {
			const auto neighbor = rangeAt(mTileMap, point + step, mGlobalComms);
			if (neighbor == range || neighbor == Tile::Overlay::Command) { return; }
			const auto color = range == Tile::Overlay::Command ? constants::CommandRangeColor : constants::RobotRangeColor;
			const auto pixel = NAS2D::Vector{0, 1};
			renderer.drawLine(a - pixel, b - pixel, NAS2D::Color::Black);
			renderer.drawLine(a, b, color);
			renderer.drawLine(a + pixel, b + pixel, color);
		};
		edge({0, -1}, top, right);
		edge({1, 0}, right, bottom);
		edge({0, 1}, bottom, left);
		edge({-1, 0}, left, top);
	}
}


void DetailMap::drawRangeLabel(NAS2D::Renderer& renderer) const
{
	const auto hovered = isMouseOverTile();
	const auto point = hovered ? mMouseTilePosition : mMapView.viewTileRect().center();
	const auto range = rangeAt(mTileMap, point, mGlobalComms);
	const auto color = range == Tile::Overlay::Command ? constants::CommandRangeColor :
		range == Tile::Overlay::Communications ? constants::RobotRangeColor : NAS2D::Color::White;
	const std::string location = hovered ? "Tile " : "Center ";
	const auto label = location + std::to_string(point.x) + ", " + std::to_string(point.y) +
		(range == Tile::Overlay::Command ? "   Command Center + robot range" :
			range == Tile::Overlay::Communications ? "   Robot range only" : "   Out of range");
	const auto& font = getFontBold();
	const auto width = font.width(label) + 24;
	const auto box = NAS2D::Rectangle<int>{{mRect.center().x - width / 2, mRect.position.y + 8}, {width, font.height() + 10}};
	renderer.drawBoxFilled(box, NAS2D::Color{14, 22, 34, 240});
	renderer.drawBox(box, color);
	renderer.drawText(font, label, box.position + NAS2D::Vector{12, 5}, color);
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


void DetailMap::drawLandingPreview(NAS2D::Renderer& renderer) const
{
	const auto& survey = *mLandingSurvey;
	const auto view = mMapView.viewTileRect();
	const auto tileTop = [&](NAS2D::Point<int> tile) {
		const auto delta = tile - view.position;
		return mOriginPixelPosition + NAS2D::Vector{(delta.x - delta.y) * TileSize.x / 2, (delta.x + delta.y) * TileSize.y / 2};
	};
	const auto outline = [&](NAS2D::Point<int> tile, NAS2D::Color color) {
		if (!view.contains(tile)) { return; }
		const auto top = tileTop(tile);
		const auto left = top + NAS2D::Vector{-TileSize.x / 2, TileSize.y / 2};
		const auto right = top + TileSize / 2;
		const auto bottom = top + NAS2D::Vector{0, TileSize.y};
		renderer.drawLine(top, right, color);
		renderer.drawLine(right, bottom, color);
		renderer.drawLine(bottom, left, color);
		renderer.drawLine(left, top, color);
	};

	const bool zoomed = std::abs(mZoom - 1.0f) > 0.001f;
	const auto screenSize = renderer.size().to<float>();
	auto activeOrtho = NAS2D::Rectangle<float>{{0.0f, 0.0f}, screenSize};
	if (zoomed)
	{
		const auto center = mRect.center().to<float>();
		activeOrtho = {{center.x - center.x / mZoom, center.y - center.y / mZoom}, screenSize / mZoom};
	}

	constexpr NAS2D::Color gold{255, 216, 96};
	if (survey.site)
	{
		const auto& site = *survey.site;
		for (const auto offset : DirectionScan3x3)
		{
			outline(site.center + offset, site.obstruction ? NAS2D::Color{255, 104, 90} : NAS2D::Color{102, 222, 248});
		}
		if (!site.obstruction)
		{
			for (const auto& [offset, id] : seed::Structures)
			{
				const auto tile = site.center + offset;
				if (!view.contains(tile)) { continue; }
				const auto position = tileTop(tile) - TileDrawOffset;
				constexpr NAS2D::Color tint{170, 235, 255, 174};
				if (id == StructureID::Tube)
				{
					// Only the outward side of each tube is open in the lander's 3x3 footprint.
					const auto mask = connectionMask([&](const auto& direction) { return direction != offset; });
					NAS2D::Sprite sprite{getAnimationSet("structures/tubes.sprite"), connectionAnimationName(mask)};
					sprite.color(tint);
					if (sprite.size().x >= 256)
					{
						renderer.setOrthoProjection({{activeOrtho.position.x * 2.0f, activeOrtho.position.y * 2.0f}, activeOrtho.size * 2.0f});
						sprite.draw({position.x * 2, position.y * 2});
						renderer.setOrthoProjection(activeOrtho);
					}
					else
					{
						sprite.draw(position);
					}
					continue;
				}
				const auto image = id == StructureID::CommandCenter ? "structures/command_center.png" :
					id == StructureID::SeedSmelter ? "structures/seed_smelter.png" :
					id == StructureID::SeedFactory ? "structures/seed_factory.png" : "structures/seed_1.png";
				const auto& img = getImage(image);
				if (img.size().x >= 256 && img.size().y >= 256)
				{
					renderer.setOrthoProjection({{activeOrtho.position.x * 2.0f, activeOrtho.position.y * 2.0f}, activeOrtho.size * 2.0f});
					renderer.drawSubImage(img, {static_cast<float>(position.x * 2), static_cast<float>((position.y - 64) * 2)}, NAS2D::Rectangle<float>{{0.0f, 0.0f}, {256.0f, 256.0f}}, tint);
					renderer.setOrthoProjection(activeOrtho);
				}
				else
				{
					renderer.drawSubImage(img, position - NAS2D::Vector{0, 64}, NAS2D::Rectangle<int>{{0, 0}, {128, 128}}, tint);
				}
			}
			if (survey.mode == LandingSurvey::Mode::Manual && view.contains(site.center))
			{
				const auto position = tileTop(site.center) - TileDrawOffset - NAS2D::Vector{0, 64};
				const auto& seedImg = getImage("structures/seed_0.png");
				const float imgScale = (seedImg.size().x >= 256) ? 0.5f : 1.0f;
				renderer.drawImage(seedImg, position, imgScale, NAS2D::Color{170, 235, 255, 174});
			}
			for (const auto& mine : site.mines)
			{
				outline(mine.deposit->location(), gold);
			}
		}
	}

	if (survey.mode != LandingSurvey::Mode::Suggested) { return; }
	for (std::size_t i = 0; i < survey.suggestions.size(); ++i)
	{
		const auto center = survey.suggestions[i].center;
		if (!view.contains(center)) { continue; }
		const NAS2D::Rectangle<int> badge{tileTop(center) + NAS2D::Vector{-14, 12}, {28, 30}};
		renderer.drawBoxFilled(badge, NAS2D::Color{14, 24, 36});
		renderer.drawBox(badge, gold);
		const auto label = std::to_string(i + 1);
		const auto& font = getFontMediumBold();
		renderer.drawText(font, label, badge.position + (badge.size - font.size(label)) / 2, gold);
	}
}
