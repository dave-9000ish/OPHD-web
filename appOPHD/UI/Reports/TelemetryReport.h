#pragma once

#include "Report.h"

#include <libControls/Button.h>

#include <NAS2D/Math/Point.h>
#include <NAS2D/Math/Rectangle.h>
#include <NAS2D/Math/Vector.h>
#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Signal/Delegate.h>

#include <string>
#include <vector>


namespace NAS2D
{
	class Font;
}

class ColonyHistory;
class Structure;
class StructureManager;
struct ColonySnapshot;


class TelemetryReport : public Report
{
public:
	using TakeMeThereDelegate = NAS2D::Delegate<void(const Structure*)>;

	TelemetryReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler);
	~TelemetryReport() override;

	bool canView(const Structure&) override { return false; }
	void selectStructure(Structure&) override {}
	void clearSelected() override {}
	void fillLists() override {}
	void refresh() override {}

	void update() override;

	void injectColonyHistory(const ColonyHistory& history);

private:
	enum class TimeRange
	{
		Last50,
		Last150,
		All,
	};

	enum class ViewMode
	{
		Trends,
		Aging,
	};

	struct AgingRow
	{
		const Structure* structure{nullptr};
		NAS2D::Rectangle<int> rect{};
	};

	struct Series
	{
		std::string name{};
		NAS2D::Color color{};
		std::vector<int> values{};
		bool rightAxis{false};
		bool areaFill{false};
		std::string unitSuffix{};
	};

	struct ChartConfig
	{
		std::string title{};
		NAS2D::Color accent{};
		std::vector<Series> series{};
		int fixedMin{-1};
		int fixedMax{-1};
		bool dualAxis{false};
		int rightMin{0};
		int rightMax{100};
		int guideValue{-1};
		bool guideOnRightAxis{false};
		NAS2D::Color guideColor{238, 92, 92};
		std::string guideLabel{};
		const std::vector<int>* barPos{nullptr};
		const std::vector<int>* barNeg{nullptr};
		bool showLiveValuesInLegend{false};
		bool autoZoomMin{false};
	};

	void onResize() override;
	void onVisibilityChange(bool visible) override;
	void onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> relative);
	void onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position);

	void setViewMode(ViewMode mode);
	void onViewTrends();
	void onViewAging();

	void setRange(TimeRange range);
	void onRange50();
	void onRange150();
	void onRangeAll();

	void updateLayout();
	void draw(NAS2D::Renderer& renderer) const override;
	void drawKpiCards(NAS2D::Renderer& renderer, const std::vector<ColonySnapshot>& slice) const;
	void drawAgingView(NAS2D::Renderer& renderer) const;
	void drawChart(
		NAS2D::Renderer& renderer,
		const NAS2D::Rectangle<int>& cardRect,
		const std::vector<ColonySnapshot>& slice,
		const ChartConfig& cfg) const;

private:
	const NAS2D::Font& fontMedium;
	const NAS2D::Font& fontMediumBold;
	const NAS2D::Font& fontBigBold;
	const StructureManager& mStructureManager;
	TakeMeThereDelegate mTakeMeThereHandler;

	Button btnViewTrends;
	Button btnViewAging;
	Button btnRange50;
	Button btnRange150;
	Button btnRangeAll;

	ViewMode mViewMode{ViewMode::Trends};
	TimeRange mRange{TimeRange::Last50};
	const ColonyHistory* mColonyHistory{nullptr};
	NAS2D::Point<int> mMousePos{-1, -1};

	NAS2D::Rectangle<int> mKpiCards[6]{};
	NAS2D::Rectangle<int> mChartRects[4]{};
	mutable std::vector<AgingRow> mAgingRows{};
};
