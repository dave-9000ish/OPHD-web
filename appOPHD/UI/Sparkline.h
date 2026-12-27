#pragma once

#include <NAS2D/Math/Point.h>
#include <NAS2D/Math/Rectangle.h>
#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <algorithm>
#include <string>
#include <vector>


namespace sparkline
{
	inline void drawSparkline(
		NAS2D::Renderer& renderer,
		const NAS2D::Font& font,
		NAS2D::Rectangle<int> rect,
		const std::string& label,
		const std::vector<int>& values,
		NAS2D::Color lineColor,
		int fixedMin = -1,
		int fixedMax = -1)
	{
		renderer.drawBoxFilled(rect, NAS2D::Color{13, 21, 34, 240});
		renderer.drawBox(rect, NAS2D::Color{44, 58, 78});

		const int headerY = rect.position.y + 3;
		renderer.drawText(font, label, NAS2D::Point<int>{rect.position.x + 6, headerY}, NAS2D::Color{150, 170, 194});

		if (values.empty())
		{
			const std::string emptyText = "--";
			renderer.drawText(font, emptyText, NAS2D::Point<int>{rect.endPoint().x - font.width(emptyText) - 6, headerY}, NAS2D::Color{96, 114, 136});
			return;
		}

		const std::string latestStr = std::to_string(values.back());
		renderer.drawText(font, latestStr, NAS2D::Point<int>{rect.endPoint().x - font.width(latestStr) - 6, headerY}, lineColor);

		const int plotTop = rect.position.y + font.height() + 4;
		const int plotBottom = rect.endPoint().y - 5;
		const int plotLeft = rect.position.x + 6;
		const int plotRight = rect.endPoint().x - 6;
		const int plotW = std::max(1, plotRight - plotLeft);
		const int plotH = std::max(4, plotBottom - plotTop);

		// Subtle horizontal midline
		const int midY = plotTop + plotH / 2;
		renderer.drawLine(NAS2D::Point<int>{plotLeft, midY}, NAS2D::Point<int>{plotRight, midY}, NAS2D::Color{28, 38, 54});

		int minVal = fixedMin;
		int maxVal = fixedMax;
		if (fixedMin < 0 || fixedMax < 0)
		{
			const auto [itMin, itMax] = std::minmax_element(values.begin(), values.end());
			minVal = (fixedMin >= 0) ? fixedMin : *itMin;
			maxVal = (fixedMax >= 0) ? fixedMax : *itMax;
		}
		if (maxVal <= minVal)
		{
			maxVal = minVal + 1;
		}

		const std::size_t maxCount = 30;
		const std::size_t startIdx = values.size() > maxCount ? (values.size() - maxCount) : 0;
		const std::size_t count = values.size() - startIdx;

		auto pointFor = [&](std::size_t i) -> NAS2D::Point<int>
		{
			const int val = std::clamp(values[startIdx + i], minVal, maxVal);
			const float fracY = static_cast<float>(val - minVal) / static_cast<float>(maxVal - minVal);
			const int px = (count > 1)
				? (plotLeft + static_cast<int>(static_cast<std::size_t>(plotW) * i / (count - 1)))
				: (plotLeft + plotW / 2);
			const int py = plotBottom - static_cast<int>(fracY * static_cast<float>(plotH));
			return {px, py};
		};

		if (count == 1)
		{
			const auto p = pointFor(0);
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{p.x - 2, p.y - 2}, {4, 4}}, lineColor);
			return;
		}

		NAS2D::Point<int> prev = pointFor(0);
		for (std::size_t i = 1; i < count; ++i)
		{
			const auto curr = pointFor(i);
			renderer.drawLine(prev, curr, lineColor);
			prev = curr;
		}

		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{prev.x - 2, prev.y - 2}, {4, 4}}, lineColor);
	}
}
