#include "MiniMap.h"

#include "../CacheImage.h"
#include "../Constants/UiConstants.h"
#include "../Map/OreHaulRoutes.h"
#include "../Map/Route.h"
#include "../Map/Tile.h"
#include "../Map/TileMap.h"
#include "../Map/MapView.h"
#include "../MapObjects/Robot.h"
#include "../MapObjects/Structures/CommTower.h"
#include "../StructureManager.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/MapObjects/OreDeposit.h>

#include <NAS2D/EnumMouseButton.h>
#include <NAS2D/Utility.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Math/Vector.h>
#include <NAS2D/Math/Rectangle.h>
#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Renderer/Renderer.h>

#include <cmath>


namespace
{
	const std::string MapTerrainExtension = "_a.png";
	const std::string MapDisplayExtension = "_b.png";
}


MiniMap::MiniMap(MapView& mapView, TileMap& tileMap, const StructureManager& structureManager, const std::vector<Robot*>& deployedRobots, const OreHaulRoutes& oreHaulRoutes, const std::string& mapName) :
	mMapView{mapView},
	mTileMap{tileMap},
	mStructureManager{structureManager},
	mDeployedRobots{deployedRobots},
	mOreHaulRoutes{oreHaulRoutes},
	mIsOreHaulRoutesVisible{true},
	mIsHeightMapVisible{false},
	mBackgroundSatellite{mapName + MapDisplayExtension},
	mBackgroundHeightMap{mapName + MapTerrainExtension},
	mUiIcons{getImage("ui/icons.png")},
	mHydrology{tileMap}
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.activate().connect({this, &MiniMap::onActivate});
	eventHandler.mouseMotion().connect({this, &MiniMap::onMouseMove});
	eventHandler.mouseButtonDown().connect({this, &MiniMap::onMouseDown});
	eventHandler.mouseButtonUp().connect({this, &MiniMap::onMouseUp});
}


MiniMap::~MiniMap()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.activate().disconnect({this, &MiniMap::onActivate});
	eventHandler.mouseMotion().disconnect({this, &MiniMap::onMouseMove});
	eventHandler.mouseButtonDown().disconnect({this, &MiniMap::onMouseDown});
	eventHandler.mouseButtonUp().disconnect({this, &MiniMap::onMouseUp});
}


bool MiniMap::heightMapVisible() const
{
	return mIsHeightMapVisible;
}


void MiniMap::heightMapVisible(bool isVisible)
{
	mIsHeightMapVisible = isVisible;
}


void MiniMap::rebelBeacon(bool active, NAS2D::Point<int> location, bool hostile)
{
	mRebelBeaconActive = active;
	mRebelBeaconPos = location;
	mRebelBeaconHostile = hostile;
}


void MiniMap::terraformingVisuals(float waterPct, float biomassPct)
{
	if (std::abs(waterPct - mCachedWaterPct) < 2.0f && std::abs(biomassPct - mCachedBiomassPct) < 2.0f)
	{
		return;
	}
	mCachedWaterPct = waterPct;
	mCachedBiomassPct = biomassPct;
	mHydroSpans.clear();

	if (waterPct <= 8.0f && biomassPct <= 5.0f)
	{
		return;
	}

	const int w = mHydrology.width();
	const int h = mHydrology.height();
	for (int y = 0; y < h; ++y)
	{
		int runStart = -1;
		int runKind = 0; // 0=none, 1=shallow water, 2=deep water, 3=light flora, 4=deep flora
		const auto flush = [&](int endX)
		{
			if (runStart < 0 || runKind == 0) { return; }
			NAS2D::Color col{};
			if (runKind == 1) { col = NAS2D::Color{56, 134, 170, 210}; }
			else if (runKind == 2) { col = NAS2D::Color{24, 72, 118, 228}; }
			else if (runKind == 3) { col = NAS2D::Color{74, 112, 50, 120}; }
			else { col = NAS2D::Color{48, 86, 42, 165}; }
			mHydroSpans.push_back({runStart, y, endX - runStart, col});
			runStart = -1;
			runKind = 0;
		};

		for (int x = 0; x < w; ++x)
		{
			int kind = 0;
			if (mHydrology.isWet(x, y, waterPct))
			{
				const float d = mHydrology.waterDepth(x, y, waterPct);
				kind = (d > 0.42f) ? 2 : 1;
			}
			else if (mHydrology.isGreen(x, y, biomassPct))
			{
				const float fd = mHydrology.floraDensity(x, y, biomassPct);
				kind = (fd > 0.48f) ? 4 : 3;
			}

			if (kind != runKind)
			{
				flush(x);
				if (kind != 0)
				{
					runStart = x;
					runKind = kind;
				}
			}
		}
		flush(w);
	}
}


/**
 * Draws the minimap and all icons/overlays for it.
 */
void MiniMap::draw(NAS2D::Renderer& renderer) const
{
	const auto miniMapFloatRect = mRect.to<float>();
	renderer.clipRect(miniMapFloatRect);

	renderer.drawImage((mIsHeightMapVisible ? mBackgroundHeightMap : mBackgroundSatellite), miniMapFloatRect.position);

	const auto miniMapOffset = mRect.position - NAS2D::Point{0, 0};
	if (!mIsHeightMapVisible && !mHydroSpans.empty())
	{
		for (const auto& span : mHydroSpans)
		{
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{miniMapOffset.x + span.x, miniMapOffset.y + span.y}, {span.w, 1}}, span.color);
		}
	}

	const bool globalComms = mStructureManager.spaceProgram().hasGlobalComms();
	for (const auto* tower : mStructureManager.getStructures<CommTower>())
	{
		const auto range = mStructureManager.effectiveCommRange(*tower);
		if (range == 0) { continue; }
		const auto center = tower->xyz().xy + miniMapOffset;
		if (!globalComms)
		{
			renderer.drawCircle(center.to<float>(), static_cast<float>(range), constants::RobotRangeColor, 48);
		}
		renderer.drawPoint(center, constants::RobotRangeColor);
	}

	for (const auto* command : mStructureManager.activeCommandCenters())
	{
		const auto center = command->xyz().xy + miniMapOffset;
		renderer.drawCircle(center.to<float>(), static_cast<float>(command->commRange()), constants::CommandRangeColor, 48);
		renderer.drawBoxFilled(NAS2D::Rectangle{center - NAS2D::Vector{1, 1}, {3, 3}}, NAS2D::Color::White);
	}

	for (const auto* massDriver : mStructureManager.structureList(StructureID::MassDriver))
	{
		if (massDriver->operational())
		{
			const auto mdPos = massDriver->xyz().xy + miniMapOffset;
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{mdPos - NAS2D::Vector{2, 2}, {5, 5}}, NAS2D::Color{242, 188, 78});
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{mdPos - NAS2D::Vector{1, 1}, {3, 3}}, NAS2D::Color{64, 204, 236});
		}
	}

	if (mRebelBeaconActive)
	{
		const auto rp = mRebelBeaconPos + miniMapOffset;
		const NAS2D::Color outerCol = mRebelBeaconHostile ? NAS2D::Color{238, 72, 72} : NAS2D::Color{242, 188, 78};
		const NAS2D::Color coreCol = mRebelBeaconHostile ? NAS2D::Color{255, 190, 190} : NAS2D::Color{255, 240, 190};
		renderer.drawBox(NAS2D::Rectangle<int>{rp - NAS2D::Vector{4, 4}, {9, 9}}, outerCol);
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{rp - NAS2D::Vector{2, 2}, {5, 5}}, outerCol);
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{rp - NAS2D::Vector{1, 1}, {3, 3}}, coreCol);
	}

	for (const auto* oreDeposit : mTileMap.oreDeposits())
	{
		if (!oreDeposit) { break; } // avoids potential race condition where an Ore Deposit is destroyed during an updated cycle.

		const auto& tile = mTileMap.getTile({oreDeposit->location(), 0});
		const auto mineBeaconStatusOffsetX = (!tile.hasStructure() || !tile.structure()->isMineFacility()) ? 0 :
			(!oreDeposit->isExhausted()) ? 8 : 16;
		const auto beaconImageRect = NAS2D::Rectangle<int>{{mineBeaconStatusOffsetX, 0}, {7, 7}};
		renderer.drawSubImage(mUiIcons, oreDeposit->location() + miniMapOffset - NAS2D::Vector{2, 2}, beaconImageRect);
	}

	if (mIsOreHaulRoutesVisible)
	{
		for (auto* tile : mOreHaulRoutes.getRouteOverlay())
		{
			const auto tilePosition = tile->xy();
			renderer.drawPoint(tilePosition + miniMapOffset, NAS2D::Color::Magenta);
		}
	}

	for (const auto* robot : mDeployedRobots)
	{
		const auto robotPosition = robot->tile().xy();
		renderer.drawPoint(robotPosition + miniMapOffset, NAS2D::Color::Cyan);
	}

	const auto& viewTileRect = mMapView.viewTileRect();
	renderer.drawBox(viewTileRect.translate(miniMapOffset + NAS2D::Vector{1, 1}), NAS2D::Color{0, 0, 0, 180});
	renderer.drawBox(viewTileRect.translate(miniMapOffset), NAS2D::Color::White);

	if (globalComms)
	{
		renderer.drawBox(mRect.inset(1), constants::RobotRangeColor);
	}

	renderer.clipRectClear();
}


void MiniMap::onVisibilityChange(bool /*visible*/)
{
	mLeftButtonDown = false;
}


void MiniMap::onActivate(bool /*newActiveValue*/)
{
	mLeftButtonDown = false;
}


void MiniMap::onMouseUp(NAS2D::MouseButton button, NAS2D::Point<int> /*position*/)
{
	if (button == NAS2D::MouseButton::Left)
	{
		mLeftButtonDown = false;
	}
}


void MiniMap::onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!visible() || !enabled()) { return; }

	if (button == NAS2D::MouseButton::Left && mRect.contains(position))
	{
		mLeftButtonDown = true;
		onSetView(position);
	}
}


void MiniMap::onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> /*relative*/)
{
	if (!visible() || !enabled())
	{
		mLeftButtonDown = false;
		return;
	}

	if (mLeftButtonDown && mRect.contains(position))
	{
		onSetView(position);
	}
}


void MiniMap::onSetView(NAS2D::Point<int> mousePixel)
{
	const auto position = NAS2D::Point{0, 0} + (mousePixel - mRect.position);
	mMapView.centerOn(position);
}
