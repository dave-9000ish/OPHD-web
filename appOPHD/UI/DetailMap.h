#pragma once

#include "TutorialHighlight.h"

#include "../Map/PlanetaryHydrology.h"

#include <libControls/Control.h>

#include <libOPHD/Map/MapCoordinate.h>

#include <NAS2D/Timer.h>
#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Resource/Image.h>

#include <optional>
#include <string>
#include <vector>


struct MapCoordinate;
class Tile;
class TileMap;
class MapView;
class OreHaulRoutes;
class LandingSurvey;


class DetailMap : public Control
{
public:
	DetailMap(MapView& mapView, TileMap& tileMap, const std::string& tilesetPath);
	~DetailMap() override;

	bool isMouseOverTile() const;

	MapCoordinate mouseTilePosition() const;
	Tile& mouseTile();

	void updateMousePosition(NAS2D::Point<int> position);

	float zoom() const;
	void zoom(float newZoom);
	void zoomIn();
	void zoomOut();
	void resetZoom();

	void oreHaulRoutes(const OreHaulRoutes* routes) { mOreHaulRoutes = routes; }
	void ambientEffects(bool enabled) { mAmbientEffects = enabled; }
	bool ambientEffects() const { return mAmbientEffects; }
	void showRange(bool show, bool globalComms) { mShowRange = show; mGlobalComms = globalComms; }
	void showIntegrityBars(bool show) { mShowIntegrityBars = show; }
	bool showIntegrityBars() const { return mShowIntegrityBars; }
	void leggedRobots(bool enabled) { mLeggedRobots = enabled; }
	bool leggedRobots() const { return mLeggedRobots; }
	void classicTerrain(bool classic) { mClassicTerrain = classic; }
	bool classicTerrain() const { return mClassicTerrain; }
	void terraformingVisuals(float atmospherePct, float waterPct, float biomassPct)
	{
		mTerraformAtmoPct = atmospherePct;
		mTerraformWaterPct = waterPct;
		mTerraformBiomassPct = biomassPct;
	}
	void surfaceDustTint(NAS2D::Color tint) { mSurfaceDustTint = tint; }
	void highlightTile(const MapCoordinate& coord, uint64_t durationMs = 4500);
	void clearHighlight();
	void landingSurvey(const LandingSurvey* survey) { mLandingSurvey = survey; }
	void tutorialTarget(std::optional<MapCoordinate> target);

	struct DragPreviewTile
	{
		MapCoordinate coord{};
		bool valid{true};
	};
	void setDragPreview(std::vector<DragPreviewTile> tiles, std::string badgeText);
	void clearDragPreview();

	void update() override;
	void draw(NAS2D::Renderer& renderer) const override;

protected:
	void onResize() override;
	void onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> relative);

	void drawLandingPreview(NAS2D::Renderer& renderer) const;
	void drawRange(NAS2D::Renderer& renderer) const;
	void drawRangeLabel(NAS2D::Renderer& renderer) const;
	void drawGrid(NAS2D::Renderer& renderer) const;
	void updateLayout(bool preserveCenter);

private:
	MapView& mMapView;
	TileMap& mTileMap;
	const NAS2D::Image mClassicTileset;
	std::optional<NAS2D::Image> mSeamlessTileset;
	std::optional<NAS2D::Image> mSeamlessTilesetHi;
	std::optional<NAS2D::Image> mSeamlessBlendDiff;
	std::optional<NAS2D::Image> mTerraformOverlay;
	std::optional<NAS2D::Image> mTerraformProps;
	std::optional<NAS2D::Image> mTerraformBuoys;
	std::optional<NAS2D::Image> mTerraformSeawallAccents;
	PlanetaryHydrology mHydrology;
	const NAS2D::Image mMineBeacon;
	const NAS2D::Image mOreTruck;
	const NAS2D::Image mOreWalker;
	std::optional<NAS2D::Image> mOreSkimmer;
	const OreHaulRoutes* mOreHaulRoutes{nullptr};

	NAS2D::Point<int> mOriginPixelPosition; // Top pixel at top of diamond
	NAS2D::Point<int> mMouseTilePosition;
	float mZoom = 1.0f;
	bool mAmbientEffects = true;
	bool mShowRange = false;
	bool mGlobalComms = false;
	bool mShowIntegrityBars = false;
	bool mLeggedRobots = false;
	bool mClassicTerrain = false;
	float mTerraformAtmoPct = 0.0f;
	float mTerraformWaterPct = 0.0f;
	float mTerraformBiomassPct = 0.0f;
	NAS2D::Color mSurfaceDustTint{215, 165, 128};
	const LandingSurvey* mLandingSurvey = nullptr;
	std::optional<MapCoordinate> mTutorialTarget;
	TutorialHighlight mTileHighlight;
	MapCoordinate mHighlightCoord{{-1, -1}, -1};
	mutable NAS2D::Timer mHighlightTimer;
	uint64_t mHighlightDurationMs{0};
	mutable bool mHighlightActive{false};
	std::vector<DragPreviewTile> mDragPreviewTiles{};
	std::string mDragPreviewBadge{};
};
