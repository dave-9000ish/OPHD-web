#include "TelemetryReport.h"

#include "ReportTheme.h"

#include "../../CacheFont.h"

#include <libOPHD/ColonyHistory.h>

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
	constexpr int GridGap = 14;

	const NAS2D::Color ColorMorale{64, 204, 236};
	const NAS2D::Color ColorCrimeMean{242, 188, 78};
	const NAS2D::Color ColorCrimePeak{238, 92, 92};
	const NAS2D::Color ColorPop{235, 244, 255};
	const NAS2D::Color ColorBirth{82, 224, 146};
	const NAS2D::Color ColorDeath{238, 92, 92};
	const NAS2D::Color ColorFood{82, 224, 146};
	const NAS2D::Color ColorPower{242, 188, 78};
	const NAS2D::Color ColorCM{242, 188, 78};
	const NAS2D::Color ColorCN{112, 168, 255};
	const NAS2D::Color ColorRM{176, 134, 255};
	const NAS2D::Color ColorRN{64, 204, 236};
}


TelemetryReport::TelemetryReport() :
	fontMedium{getFontMedium()},
	fontMediumBold{getFontMediumBold()},
	fontBigBold{getFontHugeBold()},
	btnRange50{"Last 50t", RangeButtonSize, {this, &TelemetryReport::onRange50}},
	btnRange150{"Last 150t", RangeButtonSize, {this, &TelemetryReport::onRange150}},
	btnRangeAll{"All", {52, 24}, {this, &TelemetryReport::onRangeAll}}
{
	btnRange50.type(Button::Type::Toggle);
	btnRange150.type(Button::Type::Toggle);
	btnRangeAll.type(Button::Type::Toggle);
	btnRange50.toggle(true);

	add(btnRange50, {});
	add(btnRange150, {});
	add(btnRangeAll, {});

	NAS2D::Utility<NAS2D::EventHandler>::get().mouseMotion().connect({this, &TelemetryReport::onMouseMove});
}


TelemetryReport::~TelemetryReport()
{
	NAS2D::Utility<NAS2D::EventHandler>::get().mouseMotion().disconnect({this, &TelemetryReport::onMouseMove});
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
	const int topY = area().position.y + 12;
	const int btnRight = area().endPoint().x - OuterPad;
	btnRangeAll.position({btnRight - btnRangeAll.size().x, topY + 2});
	btnRange150.position({btnRangeAll.position().x - btnRange150.size().x - 6, topY + 2});
	btnRange50.position({btnRange150.position().x - btnRange50.size().x - 6, topY + 2});

	const int kpiY = topY + fontBigBold.height() + 8;
	const int kpiH = 42;
	mKpiRect = {{area().position.x + OuterPad, kpiY}, {area().size.x - OuterPad * 2, kpiH}};

	const int gridTop = kpiY + kpiH + GridGap;
	const int gridW = area().size.x - OuterPad * 2;
	const int gridH = std::max(160, area().endPoint().y - gridTop - OuterPad);
	const int cellW = (gridW - GridGap) / 2;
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


void TelemetryReport::drawKpiStrip(NAS2D::Renderer& renderer) const
{
	reportTheme::drawPanelBox(renderer, mKpiRect);
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{mKpiRect.position, {3, mKpiRect.size.y}}, reportTheme::AccentCyan);

	const int segW = mKpiRect.size.x / 5;
	const auto drawKpi = [&](int idx, const std::string& label, const std::string& value, NAS2D::Color valColor)
	{
		const int x = mKpiRect.position.x + 14 + idx * segW;
		if (idx > 0)
		{
			renderer.drawLine(
				NAS2D::Point<int>{x - 8, mKpiRect.position.y + 8},
				NAS2D::Point<int>{x - 8, mKpiRect.endPoint().y - 8},
				reportTheme::DividerColor);
		}
		renderer.drawText(fontMedium, label, NAS2D::Point<int>{x, mKpiRect.position.y + 5}, reportTheme::TextMuted);
		renderer.drawText(fontMediumBold, value, NAS2D::Point<int>{x, mKpiRect.position.y + 21}, valColor);
	};

	if (!mColonyHistory || mColonyHistory->empty())
	{
		drawKpi(0, "Population", "--", reportTheme::TextSecondary);
		drawKpi(1, "Morale", "--", reportTheme::TextSecondary);
		drawKpi(2, "Mean Crime", "--", reportTheme::TextSecondary);
		drawKpi(3, "Food Stored", "--", reportTheme::TextSecondary);
		drawKpi(4, "Power Spare", "--", reportTheme::TextSecondary);
		return;
	}

	const auto& s = mColonyHistory->snapshots().back();
	const auto crimeCol = s.meanCrime >= 35 ? ColorCrimePeak : (s.meanCrime >= 18 ? ColorCrimeMean : ColorFood);
	const auto powerCol = s.powerAvailable < 0 ? ColorCrimePeak : (s.powerAvailable <= 5 ? ColorCrimeMean : ColorFood);
	const auto moraleCol = s.morale < 350 ? ColorCrimePeak : (s.morale < 500 ? ColorCrimeMean : ColorMorale);

	drawKpi(0, "Population (Turn " + std::to_string(s.turn) + ")", std::to_string(s.population), ColorPop);
	drawKpi(1, "Morale", std::to_string(s.morale) + " / 1000", moraleCol);
	drawKpi(2, "Mean / Peak Crime", std::to_string(s.meanCrime) + "% / " + std::to_string(s.maxCrime) + "%", crimeCol);
	drawKpi(3, "Food Stored", std::to_string(s.food) + " / " + std::to_string(s.foodCapacity), ColorFood);
	drawKpi(4, "Power Spare", std::to_string(s.powerAvailable) + " / " + std::to_string(s.powerProduction), powerCol);
}


void TelemetryReport::drawChart(
	NAS2D::Renderer& renderer,
	const NAS2D::Rectangle<int>& cardRect,
	const std::string& title,
	const std::vector<ColonySnapshot>& slice,
	const std::vector<Series>& series,
	int fixedMin,
	int fixedMax,
	int guideLineValue,
	NAS2D::Color guideLineColor,
	const std::vector<int>* barPos,
	const std::vector<int>* barNeg) const
{
	reportTheme::drawPanelBox(renderer, cardRect);
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{cardRect.position, {cardRect.size.x, 2}}, reportTheme::AccentCyan);

	const auto& smallFont = Control::getDefaultFont();
	const int headerY = cardRect.position.y + 8;
	renderer.drawText(fontMediumBold, title, NAS2D::Point<int>{cardRect.position.x + 12, headerY}, reportTheme::TextPrimary);

	// Legend right-aligned in card header
	int lx = cardRect.endPoint().x - 12;
	for (auto it = series.rbegin(); it != series.rend(); ++it)
	{
		const int tw = smallFont.width(it->name);
		lx -= tw;
		renderer.drawText(smallFont, it->name, NAS2D::Point<int>{lx, headerY + 2}, reportTheme::TextSecondary);
		lx -= 11;
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{lx, headerY + 6}, {7, 7}}, it->color);
		lx -= 10;
	}

	const int plotLeft = cardRect.position.x + 44;
	const int plotRight = cardRect.endPoint().x - 14;
	const int plotTop = cardRect.position.y + 40;
	const int plotBottom = cardRect.endPoint().y - 24;
	const int plotW = std::max(20, plotRight - plotLeft);
	const int plotH = std::max(20, plotBottom - plotTop);
	const NAS2D::Rectangle<int> plotRect{{plotLeft, plotTop}, {plotW, plotH}};

	renderer.drawBoxFilled(plotRect, NAS2D::Color{11, 17, 27, 240});
	renderer.drawBox(plotRect, NAS2D::Color{36, 50, 70});

	if (slice.empty())
	{
		const std::string hint = "Advance turns to build colony history";
		renderer.drawText(smallFont, hint, NAS2D::Point<int>{plotLeft + (plotW - smallFont.width(hint)) / 2, plotTop + plotH / 2 - smallFont.height() / 2}, reportTheme::TextMuted);
		return;
	}

	int minVal = fixedMin;
	int maxVal = fixedMax;
	if (fixedMin < 0 || fixedMax < 0)
	{
		int dataMin = 0;
		int dataMax = 10;
		bool first = true;
		for (const auto& s : series)
		{
			for (const int v : s.values)
			{
				if (first)
				{
					dataMin = v;
					dataMax = v;
					first = false;
				}
				else
				{
					dataMin = std::min(dataMin, v);
					dataMax = std::max(dataMax, v);
				}
			}
		}
		if (fixedMin < 0) { minVal = std::min(0, dataMin); }
		if (fixedMax < 0) { maxVal = std::max(dataMax, minVal + 10); }
	}
	if (maxVal <= minVal)
	{
		maxVal = minVal + 1;
	}

	// Horizontal gridlines & Y labels (0%, 50%, 100%)
	for (int step = 0; step <= 2; ++step)
	{
		const int gy = plotBottom - (plotH * step) / 2;
		if (step == 1)
		{
			renderer.drawLine(NAS2D::Point<int>{plotLeft + 1, gy}, NAS2D::Point<int>{plotRight - 1, gy}, NAS2D::Color{24, 34, 48});
		}
		const int val = minVal + (maxVal - minVal) * step / 2;
		const std::string lbl = std::to_string(val);
		renderer.drawText(smallFont, lbl, NAS2D::Point<int>{plotLeft - smallFont.width(lbl) - 6, gy - smallFont.height() / 2}, reportTheme::TextMuted);
	}

	// X-axis turn labels
	const std::string firstTurnLbl = "T" + std::to_string(slice.front().turn);
	const std::string lastTurnLbl = "T" + std::to_string(slice.back().turn);
	renderer.drawText(smallFont, firstTurnLbl, NAS2D::Point<int>{plotLeft, plotBottom + 5}, reportTheme::TextMuted);
	renderer.drawText(smallFont, lastTurnLbl, NAS2D::Point<int>{plotRight - smallFont.width(lastTurnLbl), plotBottom + 5}, reportTheme::TextMuted);

	// Optional threshold guide line
	if (guideLineValue >= minVal && guideLineValue <= maxVal)
	{
		const float frac = static_cast<float>(guideLineValue - minVal) / static_cast<float>(maxVal - minVal);
		const int gy = plotBottom - static_cast<int>(frac * static_cast<float>(plotH));
		for (int gx = plotLeft + 2; gx < plotRight - 2; gx += 10)
		{
			renderer.drawLine(
				NAS2D::Point<int>{gx, gy},
				NAS2D::Point<int>{std::min(plotRight - 2, gx + 5), gy},
				NAS2D::Color{guideLineColor.red, guideLineColor.green, guideLineColor.blue, 140});
		}
	}

	const std::size_t n = slice.size();
	auto xFor = [&](std::size_t i) -> int
	{
		return (n > 1) ? (plotLeft + static_cast<int>(static_cast<std::size_t>(plotW) * i / (n - 1))) : (plotLeft + plotW / 2);
	};
	auto yFor = [&](int val) -> int
	{
		const int clamped = std::clamp(val, minVal, maxVal);
		const float frac = static_cast<float>(clamped - minVal) / static_cast<float>(maxVal - minVal);
		return plotBottom - static_cast<int>(frac * static_cast<float>(plotH));
	};

	// Optional subtle birth/death bars at bottom of plot
	if (barPos && barNeg && barPos->size() == n && barNeg->size() == n)
	{
		int maxBar = 1;
		for (std::size_t i = 0; i < n; ++i)
		{
			maxBar = std::max(maxBar, std::max((*barPos)[i], (*barNeg)[i]));
		}
		const int maxBarH = std::max(10, plotH / 4);
		for (std::size_t i = 0; i < n; ++i)
		{
			const int bx = xFor(i);
			if ((*barPos)[i] > 0)
			{
				const int bh = std::max(2, (*barPos)[i] * maxBarH / maxBar);
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{bx - 2, plotBottom - bh}, {2, bh}}, NAS2D::Color{82, 224, 146, 150});
			}
			if ((*barNeg)[i] > 0)
			{
				const int bh = std::max(2, (*barNeg)[i] * maxBarH / maxBar);
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{bx, plotBottom - bh}, {2, bh}}, NAS2D::Color{238, 92, 92, 165});
			}
		}
	}

	// Draw data series polylines
	for (const auto& s : series)
	{
		if (s.values.size() != n) { continue; }
		if (n == 1)
		{
			const NAS2D::Point<int> p{xFor(0), yFor(s.values[0])};
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{p.x - 3, p.y - 3}, {6, 6}}, s.color);
			continue;
		}
		NAS2D::Point<int> prev{xFor(0), yFor(s.values[0])};
		for (std::size_t i = 1; i < n; ++i)
		{
			const NAS2D::Point<int> curr{xFor(i), yFor(s.values[i])};
			renderer.drawLine(prev, curr, s.color);
			renderer.drawLine(NAS2D::Point<int>{prev.x, prev.y + 1}, NAS2D::Point<int>{curr.x, curr.y + 1}, NAS2D::Color{s.color.red, s.color.green, s.color.blue, 140});
			prev = curr;
		}
	}

	// Interactive hover crosshair & tooltip
	if (plotRect.contains(mMousePos))
	{
		const std::size_t idx = (n > 1)
			? static_cast<std::size_t>(std::clamp(static_cast<int>(std::lround(static_cast<double>(mMousePos.x - plotLeft) * static_cast<double>(n - 1) / static_cast<double>(plotW))), 0, static_cast<int>(n - 1)))
			: 0;
		const int cx = xFor(idx);
		renderer.drawLine(NAS2D::Point<int>{cx, plotTop + 1}, NAS2D::Point<int>{cx, plotBottom - 1}, NAS2D::Color{64, 204, 236, 170});

		for (const auto& s : series)
		{
			if (s.values.size() != n) { continue; }
			const int cy = yFor(s.values[idx]);
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{cx - 3, cy - 3}, {6, 6}}, s.color);
			renderer.drawBox(NAS2D::Rectangle<int>{{cx - 3, cy - 3}, {6, 6}}, NAS2D::Color::White);
		}

		// Tooltip card
		int tipW = smallFont.width("Turn " + std::to_string(slice[idx].turn)) + 16;
		for (const auto& s : series)
		{
			const std::string row = s.name + ": " + std::to_string(s.values[idx]);
			tipW = std::max(tipW, smallFont.width(row) + 22);
		}
		const int tipH = static_cast<int>(series.size() + 1) * (smallFont.height() + 2) + 10;
		int tx = cx + 10;
		if (tx + tipW > plotRight)
		{
			tx = cx - tipW - 10;
		}
		const int ty = plotTop + 8;
		const NAS2D::Rectangle<int> tipRect{{tx, ty}, {tipW, tipH}};
		renderer.drawBoxFilled(tipRect, NAS2D::Color{12, 18, 28, 240});
		renderer.drawBox(tipRect, reportTheme::AccentCyan);

		int ry = ty + 5;
		renderer.drawText(smallFont, "Turn " + std::to_string(slice[idx].turn), NAS2D::Point<int>{tx + 8, ry}, reportTheme::TextPrimary);
		ry += smallFont.height() + 2;
		for (const auto& s : series)
		{
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{tx + 8, ry + 4}, {6, 6}}, s.color);
			renderer.drawText(smallFont, s.name + ": " + std::to_string(s.values[idx]), NAS2D::Point<int>{tx + 18, ry}, s.color);
			ry += smallFont.height() + 2;
		}
	}
}


void TelemetryReport::draw(NAS2D::Renderer& renderer) const
{
	renderer.drawText(fontBigBold, "Colony Telemetry", NAS2D::Point<int>{area().position.x + OuterPad, area().position.y + 10}, reportTheme::TextPrimary);
	drawKpiStrip(renderer);

	std::vector<ColonySnapshot> slice;
	if (mColonyHistory && !mColonyHistory->empty())
	{
		const auto& all = mColonyHistory->snapshots();
		std::size_t count = all.size();
		if (mRange == TimeRange::Last50) { count = std::min<std::size_t>(50, all.size()); }
		else if (mRange == TimeRange::Last150) { count = std::min<std::size_t>(150, all.size()); }
		slice.assign(all.end() - static_cast<std::ptrdiff_t>(count), all.end());
	}

	std::vector<int> moraleVals;
	std::vector<int> crimeMeanScaled;
	std::vector<int> crimePeakScaled;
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
	crimeMeanScaled.reserve(slice.size());
	crimePeakScaled.reserve(slice.size());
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
		crimeMeanScaled.push_back(s.meanCrime * 10);
		crimePeakScaled.push_back(s.maxCrime * 10);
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
		"Morale & Crime (Crime x10)",
		slice,
		{
			{"Morale", ColorMorale, std::move(moraleVals)},
			{"Avg Crime", ColorCrimeMean, std::move(crimeMeanScaled)},
			{"Peak Crime", ColorCrimePeak, std::move(crimePeakScaled)},
		},
		0,
		1000,
		400,
		ColorCrimePeak);

	drawChart(
		renderer,
		mChartRects[1],
		"Population & Births / Deaths",
		slice,
		{
			{"Population", ColorPop, std::move(popVals)},
		},
		0,
		-1,
		-1,
		ColorCrimePeak,
		&birthVals,
		&deathVals);

	drawChart(
		renderer,
		mChartRects[2],
		"Food & Power Reserve",
		slice,
		{
			{"Food", ColorFood, std::move(foodVals)},
			{"Power Spare", ColorPower, std::move(powerVals)},
		});

	drawChart(
		renderer,
		mChartRects[3],
		"Refined Metals",
		slice,
		{
			{"CM", ColorCM, std::move(cmVals)},
			{"CN", ColorCN, std::move(cnVals)},
			{"RM", ColorRM, std::move(rmVals)},
			{"RN", ColorRN, std::move(rnVals)},
		},
		0,
		-1);
}
