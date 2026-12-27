#include "TelemetryReport.h"

#include "ReportTheme.h"

#include "../../CacheFont.h"
#include "../../StructureManager.h"
#include "../../MapObjects/Structure.h"

#include <libOPHD/ColonyHistory.h>
#include <libOPHD/Map/MapCoordinate.h>

#include <NAS2D/EnumMouseButton.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Utility.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>


namespace
{
	constexpr NAS2D::Vector<int> RangeButtonSize{68, 24};
	constexpr int OuterPad = 14;
	constexpr int GridGap = 12;
	constexpr int KpiGap = 10;

	const NAS2D::Color ColorMorale{64, 204, 236};
	const NAS2D::Color ColorCrimeMean{242, 188, 78};
	const NAS2D::Color ColorCrimePeak{238, 92, 92};
	const NAS2D::Color ColorPop{142, 206, 255};
	const NAS2D::Color ColorBirth{82, 224, 146};
	const NAS2D::Color ColorDeath{238, 92, 92};
	const NAS2D::Color ColorFood{82, 224, 146};
	const NAS2D::Color ColorPower{242, 188, 78};
	const NAS2D::Color ColorCM{242, 188, 78};
	const NAS2D::Color ColorCN{112, 168, 255};
	const NAS2D::Color ColorRM{176, 134, 255};
	const NAS2D::Color ColorRN{64, 204, 236};


	int niceCeil(int rawValue)
	{
		if (rawValue <= 0) { return 10; }
		const double padded = static_cast<double>(rawValue) * 1.12;
		const double exp10 = std::pow(10.0, std::floor(std::log10(padded)));
		const double frac = padded / exp10;
		double nice = 10.0;
		if (frac <= 1.0) { nice = 1.0; }
		else if (frac <= 2.0) { nice = 2.0; }
		else if (frac <= 2.5) { nice = 2.5; }
		else if (frac <= 5.0) { nice = 5.0; }
		else { nice = 10.0; }
		return std::max(1, static_cast<int>(std::ceil(nice * exp10)));
	}


	int niceFloor(int rawValue)
	{
		if (rawValue <= 0) { return 0; }
		const int step = std::max(1, niceCeil(rawValue) / 5);
		return std::max(0, (rawValue / step) * step);
	}


	std::string formatSigned(int v)
	{
		return (v > 0 ? "+" : "") + std::to_string(v);
	}


	std::string moraleLabel(int m)
	{
		if (m >= 800) { return "Excellent"; }
		if (m >= 600) { return "Good"; }
		if (m >= 400) { return "Fair"; }
		if (m >= 200) { return "Poor"; }
		return "Critical";
	}
}


TelemetryReport::TelemetryReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler) :
	fontMedium{getFontMedium()},
	fontMediumBold{getFontMediumBold()},
	fontBigBold{getFontHugeBold()},
	mStructureManager{structureManager},
	mTakeMeThereHandler{takeMeThereHandler},
	btnViewTrends{"Trends", {64, 24}, {this, &TelemetryReport::onViewTrends}},
	btnViewAging{"Aging", {64, 24}, {this, &TelemetryReport::onViewAging}},
	btnRange50{"Last 50t", RangeButtonSize, {this, &TelemetryReport::onRange50}},
	btnRange150{"Last 150t", RangeButtonSize, {this, &TelemetryReport::onRange150}},
	btnRangeAll{"All", {52, 24}, {this, &TelemetryReport::onRangeAll}}
{
	btnViewTrends.type(Button::Type::Toggle);
	btnViewAging.type(Button::Type::Toggle);
	btnViewTrends.toggle(true);

	btnRange50.type(Button::Type::Toggle);
	btnRange150.type(Button::Type::Toggle);
	btnRangeAll.type(Button::Type::Toggle);
	btnRange50.toggle(true);

	add(btnViewTrends, {});
	add(btnViewAging, {});
	add(btnRange50, {});
	add(btnRange150, {});
	add(btnRangeAll, {});

	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseMotion().connect({this, &TelemetryReport::onMouseMove});
	eventHandler.mouseButtonDown().connect({this, &TelemetryReport::onMouseDown});
}


TelemetryReport::~TelemetryReport()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseMotion().disconnect({this, &TelemetryReport::onMouseMove});
	eventHandler.mouseButtonDown().disconnect({this, &TelemetryReport::onMouseDown});
}


void TelemetryReport::injectColonyHistory(const ColonyHistory& history)
{
	mColonyHistory = &history;
}


void TelemetryReport::onResize()
{
	updateLayout();
}


void TelemetryReport::onVisibilityChange(bool isVisible)
{
	Report::onVisibilityChange(isVisible);
	if (isVisible)
	{
		updateLayout();
	}
}


void TelemetryReport::onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> /*relative*/)
{
	mMousePos = position;
}


void TelemetryReport::onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!visible() || button != NAS2D::MouseButton::Left)
	{
		return;
	}

	if (mKpiCards[5].contains(position))
	{
		setViewMode(ViewMode::Aging);
		return;
	}

	if (mViewMode == ViewMode::Aging && mTakeMeThereHandler)
	{
		for (const auto& row : mAgingRows)
		{
			if (row.structure && row.rect.contains(position))
			{
				mTakeMeThereHandler(row.structure);
				return;
			}
		}
	}
}


void TelemetryReport::setViewMode(ViewMode mode)
{
	mViewMode = mode;
	btnViewTrends.toggle(mode == ViewMode::Trends);
	btnViewAging.toggle(mode == ViewMode::Aging);
	const bool showRanges = visible() && (mode == ViewMode::Trends);
	btnRange50.visible(showRanges);
	btnRange150.visible(showRanges);
	btnRangeAll.visible(showRanges);
}


void TelemetryReport::onViewTrends() { setViewMode(ViewMode::Trends); }
void TelemetryReport::onViewAging() { setViewMode(ViewMode::Aging); }


void TelemetryReport::setRange(TimeRange range)
{
	mRange = range;
	btnRange50.toggle(range == TimeRange::Last50);
	btnRange150.toggle(range == TimeRange::Last150);
	btnRangeAll.toggle(range == TimeRange::All);
}


void TelemetryReport::onRange50() { setRange(TimeRange::Last50); }
void TelemetryReport::onRange150() { setRange(TimeRange::Last150); }
void TelemetryReport::onRangeAll() { setRange(TimeRange::All); }


void TelemetryReport::updateLayout()
{
	const int topY = area().position.y + 10;
	const int btnRight = area().endPoint().x - OuterPad;
	btnRangeAll.position({btnRight - btnRangeAll.size().x, topY + 3});
	btnRange150.position({btnRangeAll.position().x - btnRange150.size().x - 6, topY + 3});
	btnRange50.position({btnRange150.position().x - btnRange50.size().x - 6, topY + 3});

	const int modeLeft = area().position.x + OuterPad + fontBigBold.width("Colony Telemetry") + 18;
	btnViewTrends.position({modeLeft, topY + 3});
	btnViewAging.position({modeLeft + btnViewTrends.size().x + 6, topY + 3});

	const bool showRanges = visible() && (mViewMode == ViewMode::Trends);
	btnRange50.visible(showRanges);
	btnRange150.visible(showRanges);
	btnRangeAll.visible(showRanges);

	const int kpiY = topY + fontBigBold.height() + 8;
	const int kpiH = 68;
	const int totalW = area().size.x - OuterPad * 2;
	constexpr int kpiCount = 6;
	const int cardW = (totalW - KpiGap * (kpiCount - 1)) / kpiCount;
	for (int i = 0; i < kpiCount; ++i)
	{
		const int w = (i == kpiCount - 1) ? (totalW - (cardW + KpiGap) * (kpiCount - 1)) : cardW;
		mKpiCards[i] = {{area().position.x + OuterPad + i * (cardW + KpiGap), kpiY}, {w, kpiH}};
	}

	const int gridTop = kpiY + kpiH + GridGap;
	const int gridH = std::max(180, area().endPoint().y - gridTop - OuterPad);
	const int cellW = (totalW - GridGap) / 2;
	const int cellH = (gridH - GridGap) / 2;

	const int x0 = area().position.x + OuterPad;
	const int x1 = x0 + cellW + GridGap;
	const int y0 = gridTop;
	const int y1 = y0 + cellH + GridGap;

	mChartRects[0] = {{x0, y0}, {cellW, cellH}};
	mChartRects[1] = {{x1, y0}, {cellW, cellH}};
	mChartRects[2] = {{x0, y1}, {cellW, cellH}};
	mChartRects[3] = {{x1, y1}, {cellW, cellH}};
}


void TelemetryReport::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);
	ControlContainer::update();
}


void TelemetryReport::drawKpiCards(NAS2D::Renderer& renderer, const std::vector<ColonySnapshot>& slice) const
{
	const auto& smallFont = Control::getDefaultFont();
	const auto drawCard = [&](int idx, NAS2D::Color accent, const std::string& label, const std::string& value, NAS2D::Color valColor, const std::string& sub, NAS2D::Color subColor)
	{
		const auto& r = mKpiCards[idx];
		renderer.drawBoxFilled(r, NAS2D::Color{17, 24, 36, 245});
		renderer.drawBox(r, NAS2D::Color{42, 56, 76});
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{r.position, {r.size.x, 2}}, accent);

		renderer.drawText(smallFont, label, NAS2D::Point<int>{r.position.x + 12, r.position.y + 7}, reportTheme::TextMuted);
		renderer.drawText(fontMediumBold, value, NAS2D::Point<int>{r.position.x + 12, r.position.y + 24}, valColor);
		renderer.drawText(smallFont, sub, NAS2D::Point<int>{r.position.x + 12, r.position.y + 48}, subColor);
	};

	if (slice.empty())
	{
		drawCard(0, ColorPop, "POPULATION", "--", reportTheme::TextSecondary, "No history yet", reportTheme::TextMuted);
		drawCard(1, ColorMorale, "MORALE", "--", reportTheme::TextSecondary, "Advance turns", reportTheme::TextMuted);
		drawCard(2, ColorCrimeMean, "CRIME", "--", reportTheme::TextSecondary, "--", reportTheme::TextMuted);
		drawCard(3, ColorFood, "FOOD STORED", "--", reportTheme::TextSecondary, "--", reportTheme::TextMuted);
		drawCard(4, ColorPower, "POWER SPARE", "--", reportTheme::TextSecondary, "--", reportTheme::TextMuted);
	}
	else
	{

	const auto& first = slice.front();
	const auto& last = slice.back();

	// Population card
	const int popDelta = last.population - first.population;
	const std::string popSub = "Turn " + std::to_string(last.turn) + "  |  " + formatSigned(popDelta) + " window";
	const NAS2D::Color popSubCol = popDelta > 0 ? ColorFood : (popDelta < 0 ? ColorCrimePeak : reportTheme::TextMuted);
	drawCard(0, ColorPop, "POPULATION", std::to_string(last.population), reportTheme::TextPrimary, popSub, popSubCol);

	// Morale card
	const auto moraleCol = last.morale < 350 ? ColorCrimePeak : (last.morale < 550 ? ColorCrimeMean : ColorMorale);
	const int moraleDelta = last.morale - first.morale;
	drawCard(
		1,
		moraleCol,
		"MORALE",
		std::to_string(last.morale) + " / 1000",
		moraleCol,
		moraleLabel(last.morale) + "  |  " + formatSigned(moraleDelta),
		moraleDelta >= 0 ? reportTheme::TextSecondary : ColorCrimeMean);

	// Crime card
	const auto crimeCol = last.meanCrime >= 35 ? ColorCrimePeak : (last.meanCrime >= 18 ? ColorCrimeMean : ColorFood);
	const int crimeDelta = last.meanCrime - first.meanCrime;
	const std::string crimeStatus = (last.meanCrime >= 40) ? "High" : (crimeDelta > 2 ? "Rising" : (crimeDelta < -2 ? "Falling" : "Stable"));
	drawCard(
		2,
		crimeCol,
		"CRIME (AVG / PEAK)",
		std::to_string(last.meanCrime) + "% / " + std::to_string(last.maxCrime) + "%",
		crimeCol,
		crimeStatus + "  |  " + formatSigned(crimeDelta) + "%",
		crimeDelta > 0 ? ColorCrimePeak : reportTheme::TextSecondary);

	// Food card
	const int foodDelta = last.food - first.food;
	const int turnsSpan = std::max(1, last.turn - first.turn);
	const int foodPerTurn = (slice.size() > 1) ? static_cast<int>(std::lround(static_cast<double>(foodDelta) / static_cast<double>(turnsSpan))) : 0;
	const int runway = (mColonyHistory) ? mColonyHistory->estimatedFoodTurnsLeft() : -1;
	const std::string foodSub = (runway > 0)
		? (formatSigned(foodPerTurn) + "/t  |  ~" + std::to_string(runway) + "t left")
		: (formatSigned(foodPerTurn) + "/t avg");
	const auto foodCol = (runway > 0 && runway <= 15) ? ColorCrimePeak : (foodPerTurn < 0 ? ColorCrimeMean : ColorFood);
	drawCard(
		3,
		foodCol,
		"FOOD STORED",
		std::to_string(last.food) + " / " + std::to_string(last.foodCapacity),
		ColorFood,
		foodSub,
		foodPerTurn < 0 ? ColorCrimeMean : reportTheme::TextSecondary);

	// Power card
	const int marginPct = (last.powerProduction > 0) ? (last.powerAvailable * 100 / last.powerProduction) : 0;
	const auto powerCol = last.powerAvailable < 0 ? ColorCrimePeak : (marginPct < 10 ? ColorCrimeMean : ColorFood);
	drawCard(
		4,
		powerCol,
		"POWER SPARE",
		std::to_string(last.powerAvailable) + " / " + std::to_string(last.powerProduction),
		powerCol,
		std::to_string(marginPct) + "% grid margin",
		marginPct < 10 ? ColorCrimeMean : reportTheme::TextSecondary);
	}

	// Aging KPI card (always live, clickable to open Aging view)
	int agingUrgent = 0;
	int agingCritical = 0;
	for (const auto* s : mStructureManager.allStructures())
	{
		if (!s || s->destroyed() || !s->ages()) { continue; }
		const int rem = s->maxAge() - s->age();
		if (rem < 75) { ++agingUrgent; }
		if (rem < 25) { ++agingCritical; }
	}
	const auto ageCol = (agingCritical > 0) ? ColorCrimePeak : (agingUrgent > 0 ? ColorCrimeMean : ColorFood);
	const std::string ageSub = (agingCritical > 0)
		? (std::to_string(agingCritical) + " crit (<25t) | Click")
		: (agingUrgent > 0 ? "Replace soon | Click" : "View forecast");
	drawCard(
		5,
		ageCol,
		"AGING (<75t)",
		std::to_string(agingUrgent),
		ageCol,
		ageSub,
		agingCritical > 0 ? ColorCrimePeak : reportTheme::TextSecondary);
}


void TelemetryReport::drawAgingView(NAS2D::Renderer& renderer) const
{
	mAgingRows.clear();
	const auto& smallFont = Control::getDefaultFont();

	std::vector<const Structure*> aging;
	int buckets[5]{0, 0, 0, 0, 0}; // <25, 25-75, 75-150, 150-300, 300+
	int forecast[8]{0, 0, 0, 0, 0, 0, 0, 0}; // 8 windows of 25 turns (0..200t)

	for (const auto* s : mStructureManager.allStructures())
	{
		if (!s || s->destroyed() || !s->ages()) { continue; }
		const int rem = std::max(0, s->maxAge() - s->age());
		aging.push_back(s);
		if (rem < 25) { ++buckets[0]; }
		else if (rem < 75) { ++buckets[1]; }
		else if (rem < 150) { ++buckets[2]; }
		else if (rem < 300) { ++buckets[3]; }
		else { ++buckets[4]; }

		if (rem < 200)
		{
			forecast[std::min(7, rem / 25)] += 1;
		}
	}

	std::sort(aging.begin(), aging.end(), [](const Structure* a, const Structure* b) {
		return (a->maxAge() - a->age()) < (b->maxAge() - b->age());
	});

	const int gridTop = mKpiCards[0].endPoint().y + GridGap;
	const int gridH = std::max(240, area().endPoint().y - gridTop - OuterPad);
	const int totalW = area().size.x - OuterPad * 2;
	const int leftW = (totalW - GridGap) * 52 / 100;
	const int rightW = totalW - GridGap - leftW;
	const int leftX = area().position.x + OuterPad;
	const int rightX = leftX + leftW + GridGap;

	const int distH = (gridH - GridGap) / 2;
	const int foreH = gridH - GridGap - distH;

	const NAS2D::Rectangle<int> distRect{{leftX, gridTop}, {leftW, distH}};
	const NAS2D::Rectangle<int> foreRect{{leftX, gridTop + distH + GridGap}, {leftW, foreH}};
	const NAS2D::Rectangle<int> listRect{{rightX, gridTop}, {rightW, gridH}};

	const auto drawPanelBg = [&](const NAS2D::Rectangle<int>& r, NAS2D::Color accent, const std::string& title) {
		renderer.drawBoxFilled(r, NAS2D::Color{15, 22, 33, 245});
		renderer.drawBox(r, NAS2D::Color{40, 54, 74});
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{r.position, {r.size.x, 2}}, accent);
		renderer.drawText(fontMediumBold, title, NAS2D::Point<int>{r.position.x + 12, r.position.y + 9}, reportTheme::TextPrimary);
	};

	// Left-top: Remaining Lifespan Distribution (horizontal bars)
	drawPanelBg(distRect, ColorCrimeMean, "Remaining Lifespan Distribution");
	const int totalAging = std::max(1, static_cast<int>(aging.size()));
	const int maxBucket = std::max(1, *std::max_element(std::begin(buckets), std::end(buckets)));
	const char* bucketLabels[5] = {"Critical (<25t)", "Urgent (25-75t)", "Watch (75-150t)", "Mid-Life (150-300t)", "Young (300t+)"};
	const NAS2D::Color bucketCols[5] = {ColorCrimePeak, ColorCrimeMean, NAS2D::Color{230, 210, 96}, ColorMorale, ColorFood};
	const int barAreaTop = distRect.position.y + 38;
	const int barRowH = std::max(22, (distRect.size.y - 48) / 5);
	const int labelW = 132;
	const int valW = 68;
	const int barMaxW = std::max(40, distRect.size.x - labelW - valW - 36);

	for (int i = 0; i < 5; ++i)
	{
		const int ry = barAreaTop + i * barRowH;
		renderer.drawText(smallFont, bucketLabels[i], NAS2D::Point<int>{distRect.position.x + 12, ry + 3}, reportTheme::TextSecondary);
		const int bx = distRect.position.x + 12 + labelW;
		const int bh = std::max(12, barRowH - 8);
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{bx, ry + 2}, {barMaxW, bh}}, NAS2D::Color{24, 34, 48});
		if (buckets[i] > 0)
		{
			const int bw = std::max(4, barMaxW * buckets[i] / maxBucket);
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{bx, ry + 2}, {bw, bh}}, bucketCols[i]);
		}
		const int pct = buckets[i] * 100 / totalAging;
		const std::string vt = std::to_string(buckets[i]) + " (" + std::to_string(pct) + "%)";
		renderer.drawText(smallFont, vt, NAS2D::Point<int>{bx + barMaxW + 8, ry + 3}, buckets[i] > 0 ? bucketCols[i] : reportTheme::TextMuted);
	}

	// Left-bottom: 200-Turn Collapse Forecast (vertical histogram)
	drawPanelBg(foreRect, ColorCrimePeak, "200-Turn Collapse Forecast (25-Turn Windows)");
	const int maxFore = std::max(1, *std::max_element(std::begin(forecast), std::end(forecast)));
	const int plotTop = foreRect.position.y + 56;
	const int plotBottom = foreRect.endPoint().y - 28;
	const int plotH = std::max(40, plotBottom - plotTop);
	const int plotLeft = foreRect.position.x + 20;
	const int plotW = std::max(120, foreRect.size.x - 40);
	const int colW = plotW / 8;
	const char* foreLabels[8] = {"0-25", "25-50", "50-75", "75-100", "100-125", "125-150", "150-175", "175-200"};

	renderer.drawLine(NAS2D::Point<int>{plotLeft, plotBottom}, NAS2D::Point<int>{plotLeft + plotW, plotBottom}, NAS2D::Color{56, 72, 96});
	for (int i = 0; i < 8; ++i)
	{
		const int count = forecast[i];
		const int cx = plotLeft + i * colW + 6;
		const int cw = std::max(10, colW - 12);
		const int ch = (count > 0) ? std::max(4, plotH * count / maxFore) : 0;
		const NAS2D::Color col = (i == 0) ? ColorCrimePeak : (i <= 2 ? ColorCrimeMean : (i <= 4 ? NAS2D::Color{230, 210, 96} : ColorMorale));
		if (ch > 0)
		{
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{cx, plotBottom - ch}, {cw, ch}}, col);
			const std::string ct = std::to_string(count);
			renderer.drawText(smallFont, ct, NAS2D::Point<int>{cx + (cw - smallFont.width(ct)) / 2, plotBottom - ch - smallFont.height() - 2}, col);
		}
		renderer.drawText(smallFont, foreLabels[i], NAS2D::Point<int>{cx + (cw - smallFont.width(foreLabels[i])) / 2, plotBottom + 6}, reportTheme::TextMuted);
	}

	// Right panel: Oldest Structures - Replace Soon (clickable -> Take Me There)
	drawPanelBg(listRect, ColorMorale, "Oldest Structures - Replace Soon (Click to Jump)");
	const int rowStartY = listRect.position.y + 56;
	const int rowH = 24;
	const int colNameX = listRect.position.x + 12;
	const int colLocX = listRect.endPoint().x - 224;
	const int colAgeX = listRect.endPoint().x - 148;
	const int colLeftX = listRect.endPoint().x - 82;
	const int colIntX = listRect.endPoint().x - 36;

	renderer.drawText(smallFont, "STRUCTURE", NAS2D::Point<int>{colNameX, listRect.position.y + 34}, reportTheme::TextMuted);
	renderer.drawText(smallFont, "LOC", NAS2D::Point<int>{colLocX, listRect.position.y + 34}, reportTheme::TextMuted);
	renderer.drawText(smallFont, "AGE/MAX", NAS2D::Point<int>{colAgeX, listRect.position.y + 34}, reportTheme::TextMuted);
	renderer.drawText(smallFont, "LEFT", NAS2D::Point<int>{colLeftX, listRect.position.y + 34}, reportTheme::TextMuted);
	renderer.drawText(smallFont, "HP", NAS2D::Point<int>{colIntX, listRect.position.y + 34}, reportTheme::TextMuted);
	renderer.drawLine(NAS2D::Point<int>{listRect.position.x + 10, rowStartY - 4}, NAS2D::Point<int>{listRect.endPoint().x - 10, rowStartY - 4}, NAS2D::Color{44, 60, 82});

	const int maxRows = std::max(1, (listRect.endPoint().y - rowStartY - 8) / rowH);
	const int shown = std::min(maxRows, static_cast<int>(aging.size()));
	for (int i = 0; i < shown; ++i)
	{
		const auto* s = aging[static_cast<std::size_t>(i)];
		const int rem = std::max(0, s->maxAge() - s->age());
		const NAS2D::Rectangle<int> rowRect{{listRect.position.x + 8, rowStartY + i * rowH}, {listRect.size.x - 16, rowH - 2}};
		const bool hovered = rowRect.contains(mMousePos);
		if (hovered)
		{
			renderer.drawBoxFilled(rowRect, NAS2D::Color{30, 48, 68});
			renderer.drawBox(rowRect, ColorMorale);
		}
		else if (i % 2 == 1)
		{
			renderer.drawBoxFilled(rowRect, NAS2D::Color{20, 28, 40, 150});
		}

		const NAS2D::Color leftCol = (rem < 25) ? ColorCrimePeak : (rem < 75 ? ColorCrimeMean : (rem < 150 ? NAS2D::Color{230, 210, 96} : ColorMorale));
		const std::string depthTag = (s->xyz().z == 0) ? "S" : ("D" + std::to_string(s->xyz().z));
		const std::string locStr = depthTag + " (" + std::to_string(s->xyz().xy.x) + "," + std::to_string(s->xyz().xy.y) + ")";
		const std::string ageStr = std::to_string(s->age()) + "/" + std::to_string(s->maxAge());
		const std::string remStr = std::to_string(rem) + "t";
		const std::string hpStr = std::to_string(s->integrity()) + "%";

		const int ty = rowRect.position.y + (rowRect.size.y - smallFont.height()) / 2;
		std::string nameStr = s->name();
		const int maxNameW = std::max(40, colLocX - colNameX - 8);
		if (smallFont.width(nameStr) > maxNameW)
		{
			while (!nameStr.empty() && smallFont.width(nameStr + "..") > maxNameW)
			{
				nameStr.pop_back();
			}
			nameStr += "..";
		}

		renderer.drawText(smallFont, nameStr, NAS2D::Point<int>{colNameX, ty}, hovered ? reportTheme::TextPrimary : reportTheme::TextSecondary);
		renderer.drawText(smallFont, locStr, NAS2D::Point<int>{colLocX, ty}, reportTheme::TextMuted);
		renderer.drawText(smallFont, ageStr, NAS2D::Point<int>{colAgeX, ty}, reportTheme::TextSecondary);
		renderer.drawText(smallFont, remStr, NAS2D::Point<int>{colLeftX, ty}, leftCol);
		renderer.drawText(smallFont, hpStr, NAS2D::Point<int>{colIntX, ty}, s->integrity() < 60 ? ColorCrimeMean : reportTheme::TextMuted);

		mAgingRows.push_back({s, rowRect});
	}
}


void TelemetryReport::drawChart(
	NAS2D::Renderer& renderer,
	const NAS2D::Rectangle<int>& cardRect,
	const std::vector<ColonySnapshot>& slice,
	const ChartConfig& cfg) const
{
	renderer.drawBoxFilled(cardRect, NAS2D::Color{15, 22, 33, 245});
	renderer.drawBox(cardRect, NAS2D::Color{40, 54, 74});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{cardRect.position, {cardRect.size.x, 2}}, cfg.accent);

	const auto& smallFont = Control::getDefaultFont();
	const int headerY = cardRect.position.y + 9;
	renderer.drawText(fontMediumBold, cfg.title, NAS2D::Point<int>{cardRect.position.x + 12, headerY}, reportTheme::TextPrimary);

	// Small window-delta badge next to title for primary series
	if (!slice.empty() && !cfg.series.empty() && cfg.series.front().values.size() == slice.size() && slice.size() > 1)
	{
		const auto& prim = cfg.series.front();
		const int delta = prim.values.back() - prim.values.front();
		const std::string badgeText = formatSigned(delta) + prim.unitSuffix;
		const int bx = cardRect.position.x + 12 + fontMediumBold.width(cfg.title) + 10;
		const int bw = smallFont.width(badgeText) + 10;
		const NAS2D::Color bCol = (delta > 0) ? ColorFood : ((delta < 0) ? ColorCrimePeak : reportTheme::TextMuted);
		const NAS2D::Rectangle<int> bRect{{bx, headerY + 1}, {bw, smallFont.height() + 2}};
		if (bRect.endPoint().x < cardRect.endPoint().x - 160)
		{
			renderer.drawBoxFilled(
				bRect,
				NAS2D::Color{
					static_cast<uint8_t>(bCol.red / 5),
					static_cast<uint8_t>(bCol.green / 5),
					static_cast<uint8_t>(bCol.blue / 5),
					220});
			renderer.drawBox(bRect, NAS2D::Color{bCol.red, bCol.green, bCol.blue, 140});
			renderer.drawText(smallFont, badgeText, NAS2D::Point<int>{bx + 5, headerY + 2}, bCol);
		}
	}

	// Legend right-aligned in header
	int lx = cardRect.endPoint().x - 12;
	if (cfg.barPos && cfg.barNeg)
	{
		const std::string dl = "Deaths";
		lx -= smallFont.width(dl);
		renderer.drawText(smallFont, dl, NAS2D::Point<int>{lx, headerY + 2}, reportTheme::TextSecondary);
		lx -= 10;
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{lx, headerY + 5}, {6, 8}}, ColorDeath);
		lx -= 10;

		const std::string bl = "Births";
		lx -= smallFont.width(bl);
		renderer.drawText(smallFont, bl, NAS2D::Point<int>{lx, headerY + 2}, reportTheme::TextSecondary);
		lx -= 10;
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{lx, headerY + 5}, {6, 8}}, ColorBirth);
		lx -= 10;
	}

	for (auto it = cfg.series.rbegin(); it != cfg.series.rend(); ++it)
	{
		std::string lbl = it->name;
		if (cfg.showLiveValuesInLegend && !it->values.empty())
		{
			lbl += " " + std::to_string(it->values.back()) + it->unitSuffix;
		}
		const int tw = smallFont.width(lbl);
		lx -= tw;
		renderer.drawText(smallFont, lbl, NAS2D::Point<int>{lx, headerY + 2}, cfg.showLiveValuesInLegend ? it->color : reportTheme::TextSecondary);
		lx -= 10;
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{lx, headerY + 6}, {7, 7}}, it->color);
		lx -= 10;
	}

	const int plotLeft = cardRect.position.x + 48;
	const int plotRight = cardRect.endPoint().x - (cfg.dualAxis ? 42 : 14);
	const int plotTop = cardRect.position.y + 40;
	const int plotBottom = cardRect.endPoint().y - 26;
	const int plotW = std::max(24, plotRight - plotLeft);
	const int plotH = std::max(24, plotBottom - plotTop);
	const NAS2D::Rectangle<int> plotRect{{plotLeft, plotTop}, {plotW, plotH}};

	renderer.drawBoxFilled(plotRect, NAS2D::Color{10, 15, 24, 245});
	renderer.drawBox(plotRect, NAS2D::Color{34, 48, 68});

	if (slice.empty())
	{
		const std::string hint = "Advance turns to build colony history";
		renderer.drawText(
			smallFont,
			hint,
			NAS2D::Point<int>{plotLeft + (plotW - smallFont.width(hint)) / 2, plotTop + plotH / 2 - smallFont.height() / 2},
			reportTheme::TextMuted);
		return;
	}

	// Compute left axis range with nice rounding & 12% top headroom
	int minL = cfg.fixedMin;
	int maxL = cfg.fixedMax;
	if (cfg.fixedMin < 0 || cfg.fixedMax < 0)
	{
		int dataMin = 0;
		int dataMax = 10;
		bool first = true;
		for (const auto& s : cfg.series)
		{
			if (s.rightAxis) { continue; }
			for (const int v : s.values)
			{
				if (first) { dataMin = v; dataMax = v; first = false; }
				else { dataMin = std::min(dataMin, v); dataMax = std::max(dataMax, v); }
			}
		}
		if (cfg.fixedMin < 0)
		{
			minL = cfg.autoZoomMin ? niceFloor(std::max(0, dataMin - std::max(2, (dataMax - dataMin) / 4))) : std::min(0, dataMin);
		}
		if (cfg.fixedMax < 0)
		{
			maxL = niceCeil(std::max(dataMax, minL + 8));
		}
	}
	if (maxL <= minL) { maxL = minL + 10; }

	const int minR = cfg.rightMin;
	const int maxR = std::max(minR + 1, cfg.rightMax);

	// 4 horizontal gridlines (0%, 25%, 50%, 75%, 100%)
	for (int step = 0; step <= 4; ++step)
	{
		const int gy = plotBottom - (plotH * step) / 4;
		if (step > 0 && step < 4)
		{
			renderer.drawLine(NAS2D::Point<int>{plotLeft + 1, gy}, NAS2D::Point<int>{plotRight - 1, gy}, NAS2D::Color{22, 32, 46});
		}
		if (step % 2 == 0)
		{
			const int valL = minL + (maxL - minL) * step / 4;
			const std::string lblL = std::to_string(valL);
			renderer.drawText(
				smallFont,
				lblL,
				NAS2D::Point<int>{plotLeft - smallFont.width(lblL) - 6, gy - smallFont.height() / 2},
				cfg.dualAxis ? ColorMorale : reportTheme::TextMuted);

			if (cfg.dualAxis)
			{
				const int valR = minR + (maxR - minR) * step / 4;
				const std::string lblR = std::to_string(std::min(100, valR)) + "%";
				renderer.drawText(
					smallFont,
					lblR,
					NAS2D::Point<int>{plotRight + 6, gy - smallFont.height() / 2},
					ColorCrimeMean);
			}
		}
	}

	const std::size_t n = slice.size();
	auto xFor = [&](std::size_t i) -> int
	{
		return (n > 1) ? (plotLeft + static_cast<int>(static_cast<std::size_t>(plotW) * i / (n - 1))) : (plotLeft + plotW / 2);
	};
	auto yFor = [&](int val, bool rightAxis) -> int
	{
		const int mn = rightAxis ? minR : minL;
		const int mx = rightAxis ? maxR : maxL;
		const int clamped = std::clamp(val, mn, mx);
		const float frac = static_cast<float>(clamped - mn) / static_cast<float>(mx - mn);
		return plotBottom - static_cast<int>(frac * static_cast<float>(plotH));
	};

	// Intermediate X-axis turn ticks & subtle vertical gridlines
	const int tickCount = (n <= 4) ? static_cast<int>(n) : 5;
	for (int t = 0; t < tickCount; ++t)
	{
		const std::size_t idx = (tickCount > 1 && n > 1) ? (static_cast<std::size_t>(t) * (n - 1) / static_cast<std::size_t>(tickCount - 1)) : 0;
		const int tx = xFor(idx);
		if (t > 0 && t < tickCount - 1)
		{
			renderer.drawLine(NAS2D::Point<int>{tx, plotTop + 1}, NAS2D::Point<int>{tx, plotBottom - 1}, NAS2D::Color{18, 27, 40});
		}
		const std::string tl = "T" + std::to_string(slice[idx].turn);
		int lxPos = tx - smallFont.width(tl) / 2;
		if (t == 0) { lxPos = plotLeft; }
		else if (t == tickCount - 1) { lxPos = plotRight - smallFont.width(tl); }
		renderer.drawText(smallFont, tl, NAS2D::Point<int>{lxPos, plotBottom + 5}, reportTheme::TextMuted);
	}

	// Optional dashed threshold line
	if (cfg.guideValue >= (cfg.guideOnRightAxis ? minR : minL) && cfg.guideValue <= (cfg.guideOnRightAxis ? maxR : maxL))
	{
		const int gy = yFor(cfg.guideValue, cfg.guideOnRightAxis);
		for (int gx = plotLeft + 2; gx < plotRight - 2; gx += 10)
		{
			renderer.drawLine(
				NAS2D::Point<int>{gx, gy},
				NAS2D::Point<int>{std::min(plotRight - 2, gx + 5), gy},
				NAS2D::Color{cfg.guideColor.red, cfg.guideColor.green, cfg.guideColor.blue, 145});
		}
		if (!cfg.guideLabel.empty())
		{
			renderer.drawText(
				smallFont,
				cfg.guideLabel,
				NAS2D::Point<int>{plotLeft + 6, gy - smallFont.height() - 1},
				NAS2D::Color{cfg.guideColor.red, cfg.guideColor.green, cfg.guideColor.blue, 200});
		}
	}

	// Optional soft translucent gradient area fills under primary curve(s)
	if (n > 1)
	{
		for (const auto& s : cfg.series)
		{
			if (!s.areaFill || s.values.size() != n) { continue; }
			const int stepPx = 3;
			for (int px = plotLeft + 1; px < plotRight - 1; px += stepPx)
			{
				const float tPos = static_cast<float>(px - plotLeft) * static_cast<float>(n - 1) / static_cast<float>(plotW);
				const std::size_t i0 = std::min(n - 2, static_cast<std::size_t>(tPos));
				const float frac = tPos - static_cast<float>(i0);
				const float vInterp = static_cast<float>(s.values[i0]) * (1.0f - frac) + static_cast<float>(s.values[i0 + 1]) * frac;
				const int py = yFor(static_cast<int>(std::lround(vInterp)), s.rightAxis);
				const int h = std::max(0, plotBottom - py);
				if (h <= 2) { continue; }
				const int band1 = std::max(1, h / 4);
				const int band2 = std::max(1, h / 4);
				const int band3 = std::max(1, h / 4);
				const int band4 = std::max(0, h - band1 - band2 - band3);
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{px, py}, {stepPx, band1}}, NAS2D::Color{s.color.red, s.color.green, s.color.blue, 44});
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{px, py + band1}, {stepPx, band2}}, NAS2D::Color{s.color.red, s.color.green, s.color.blue, 26});
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{px, py + band1 + band2}, {stepPx, band3}}, NAS2D::Color{s.color.red, s.color.green, s.color.blue, 14});
				if (band4 > 0)
				{
					renderer.drawBoxFilled(NAS2D::Rectangle<int>{{px, py + band1 + band2 + band3}, {stepPx, band4}}, NAS2D::Color{s.color.red, s.color.green, s.color.blue, 6});
				}
			}
		}
	}

	// Optional crisp Births / Deaths mini-bars along bottom band
	if (cfg.barPos && cfg.barNeg && cfg.barPos->size() == n && cfg.barNeg->size() == n)
	{
		int maxBar = 1;
		for (std::size_t i = 0; i < n; ++i)
		{
			maxBar = std::max(maxBar, std::max((*cfg.barPos)[i], (*cfg.barNeg)[i]));
		}
		const int maxBarH = std::max(14, plotH * 28 / 100);
		for (std::size_t i = 0; i < n; ++i)
		{
			const int bx = std::clamp(xFor(i), plotLeft + 5, plotRight - 6);
			if ((*cfg.barPos)[i] > 0)
			{
				const int bh = std::max(3, (*cfg.barPos)[i] * maxBarH / maxBar);
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{bx - 4, plotBottom - bh}, {4, bh}}, NAS2D::Color{ColorBirth.red, ColorBirth.green, ColorBirth.blue, 165});
			}
			if ((*cfg.barNeg)[i] > 0)
			{
				const int bh = std::max(3, (*cfg.barNeg)[i] * maxBarH / maxBar);
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{bx + 1, plotBottom - bh}, {4, bh}}, NAS2D::Color{ColorDeath.red, ColorDeath.green, ColorDeath.blue, 175});
			}
		}
	}

	// Crisp double-stroke polylines + live end dot
	for (const auto& s : cfg.series)
	{
		if (s.values.size() != n) { continue; }
		if (n == 1)
		{
			const NAS2D::Point<int> p{xFor(0), yFor(s.values[0], s.rightAxis)};
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{p.x - 3, p.y - 3}, {6, 6}}, s.color);
			continue;
		}
		NAS2D::Point<int> prev{xFor(0), yFor(s.values[0], s.rightAxis)};
		for (std::size_t i = 1; i < n; ++i)
		{
			const NAS2D::Point<int> curr{xFor(i), yFor(s.values[i], s.rightAxis)};
			renderer.drawLine(NAS2D::Point<int>{prev.x, prev.y + 1}, NAS2D::Point<int>{curr.x, curr.y + 1}, NAS2D::Color{s.color.red, s.color.green, s.color.blue, 95});
			renderer.drawLine(prev, curr, s.color);
			prev = curr;
		}
		// Terminal live point dot
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{prev.x - 3, prev.y - 3}, {7, 7}}, NAS2D::Color{s.color.red, s.color.green, s.color.blue, 90});
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{prev.x - 2, prev.y - 2}, {5, 5}}, s.color);
	}

	// Interactive hover crosshair & tooltip
	if (plotRect.contains(mMousePos))
	{
		const std::size_t idx = (n > 1)
			? static_cast<std::size_t>(std::clamp(static_cast<int>(std::lround(static_cast<double>(mMousePos.x - plotLeft) * static_cast<double>(n - 1) / static_cast<double>(plotW))), 0, static_cast<int>(n - 1)))
			: 0;
		const int cx = xFor(idx);
		renderer.drawLine(NAS2D::Point<int>{cx, plotTop + 1}, NAS2D::Point<int>{cx, plotBottom - 1}, NAS2D::Color{64, 204, 236, 175});

		for (const auto& s : cfg.series)
		{
			if (s.values.size() != n) { continue; }
			const int cy = yFor(s.values[idx], s.rightAxis);
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{cx - 3, cy - 3}, {7, 7}}, s.color);
			renderer.drawBox(NAS2D::Rectangle<int>{{cx - 3, cy - 3}, {7, 7}}, NAS2D::Color::White);
		}

		std::vector<std::pair<std::string, NAS2D::Color>> tipRows;
		for (const auto& s : cfg.series)
		{
			tipRows.push_back({s.name + ": " + std::to_string(s.values[idx]) + s.unitSuffix, s.color});
		}
		if (cfg.barPos && cfg.barNeg && cfg.barPos->size() == n && cfg.barNeg->size() == n)
		{
			tipRows.push_back({"Births: +" + std::to_string((*cfg.barPos)[idx]), ColorBirth});
			tipRows.push_back({"Deaths: -" + std::to_string((*cfg.barNeg)[idx]), ColorDeath});
		}

		int tipW = smallFont.width("Turn " + std::to_string(slice[idx].turn)) + 20;
		for (const auto& [txt, _] : tipRows)
		{
			tipW = std::max(tipW, smallFont.width(txt) + 26);
		}
		const int tipH = static_cast<int>(tipRows.size() + 1) * (smallFont.height() + 3) + 10;
		int tx = cx + 12;
		if (tx + tipW > plotRight)
		{
			tx = cx - tipW - 12;
		}
		const int ty = plotTop + 8;
		const NAS2D::Rectangle<int> tipRect{{tx, ty}, {tipW, tipH}};
		renderer.drawBoxFilled(tipRect, NAS2D::Color{11, 16, 26, 245});
		renderer.drawBox(tipRect, reportTheme::AccentCyan);

		int ry = ty + 5;
		renderer.drawText(smallFont, "Turn " + std::to_string(slice[idx].turn), NAS2D::Point<int>{tx + 9, ry}, reportTheme::TextPrimary);
		ry += smallFont.height() + 3;
		for (const auto& [txt, col] : tipRows)
		{
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{tx + 9, ry + 4}, {6, 6}}, col);
			renderer.drawText(smallFont, txt, NAS2D::Point<int>{tx + 20, ry}, col);
			ry += smallFont.height() + 3;
		}
	}
}


void TelemetryReport::draw(NAS2D::Renderer& renderer) const
{
	std::vector<ColonySnapshot> slice;
	if (mColonyHistory && !mColonyHistory->empty())
	{
		const auto& all = mColonyHistory->snapshots();
		std::size_t count = all.size();
		if (mRange == TimeRange::Last50) { count = std::min<std::size_t>(50, all.size()); }
		else if (mRange == TimeRange::Last150) { count = std::min<std::size_t>(150, all.size()); }
		slice.assign(all.end() - static_cast<std::ptrdiff_t>(count), all.end());
	}

	renderer.drawText(fontBigBold, "Colony Telemetry", NAS2D::Point<int>{area().position.x + OuterPad, area().position.y + 10}, reportTheme::TextPrimary);
	drawKpiCards(renderer, slice);

	if (mViewMode == ViewMode::Aging)
	{
		drawAgingView(renderer);
		return;
	}

	std::vector<int> moraleVals;
	std::vector<int> crimeMeanVals;
	std::vector<int> crimePeakVals;
	std::vector<int> popVals;
	std::vector<int> birthVals;
	std::vector<int> deathVals;
	std::vector<int> foodVals;
	std::vector<int> powerVals;
	std::vector<int> cmVals;
	std::vector<int> cnVals;
	std::vector<int> rmVals;
	std::vector<int> rnVals;

	moraleVals.reserve(slice.size());
	crimeMeanVals.reserve(slice.size());
	crimePeakVals.reserve(slice.size());
	popVals.reserve(slice.size());
	birthVals.reserve(slice.size());
	deathVals.reserve(slice.size());
	foodVals.reserve(slice.size());
	powerVals.reserve(slice.size());
	cmVals.reserve(slice.size());
	cnVals.reserve(slice.size());
	rmVals.reserve(slice.size());
	rnVals.reserve(slice.size());

	for (const auto& s : slice)
	{
		moraleVals.push_back(s.morale);
		crimeMeanVals.push_back(s.meanCrime);
		crimePeakVals.push_back(s.maxCrime);
		popVals.push_back(s.population);
		birthVals.push_back(s.births);
		deathVals.push_back(s.deaths);
		foodVals.push_back(s.food);
		powerVals.push_back(s.powerAvailable);
		cmVals.push_back(s.commonMetals);
		cnVals.push_back(s.commonMinerals);
		rmVals.push_back(s.rareMetals);
		rnVals.push_back(s.rareMinerals);
	}

	drawChart(
		renderer,
		mChartRects[0],
		slice,
		ChartConfig{
			.title = "Morale & Crime",
			.accent = ColorMorale,
			.series = {
				{"Morale", ColorMorale, std::move(moraleVals), false, true, ""},
				{"Avg Crime", ColorCrimeMean, std::move(crimeMeanVals), true, false, "%"},
				{"Peak Crime", ColorCrimePeak, std::move(crimePeakVals), true, false, "%"},
			},
			.fixedMin = 0,
			.fixedMax = 1000,
			.dualAxis = true,
			.rightMin = 0,
			.rightMax = 100,
			.guideValue = 40,
			.guideOnRightAxis = true,
			.guideColor = ColorCrimePeak,
			.guideLabel = "40% crime threshold",
		});

	drawChart(
		renderer,
		mChartRects[1],
		slice,
		ChartConfig{
			.title = "Population & Demographics",
			.accent = ColorPop,
			.series = {
				{"Population", ColorPop, std::move(popVals), false, true, ""},
			},
			.barPos = &birthVals,
			.barNeg = &deathVals,
			.autoZoomMin = true,
		});

	drawChart(
		renderer,
		mChartRects[2],
		slice,
		ChartConfig{
			.title = "Food & Power Reserve",
			.accent = ColorFood,
			.series = {
				{"Food", ColorFood, std::move(foodVals), false, true, ""},
				{"Power Spare", ColorPower, std::move(powerVals), false, false, ""},
			},
		});

	drawChart(
		renderer,
		mChartRects[3],
		slice,
		ChartConfig{
			.title = "Refined Metals",
			.accent = ColorCM,
			.series = {
				{"CM", ColorCM, std::move(cmVals), false, true, ""},
				{"CN", ColorCN, std::move(cnVals), false, false, ""},
				{"RM", ColorRM, std::move(rmVals), false, false, ""},
				{"RN", ColorRN, std::move(rnVals), false, false, ""},
			},
			.fixedMin = 0,
			.showLiveValuesInLegend = true,
		});
}
