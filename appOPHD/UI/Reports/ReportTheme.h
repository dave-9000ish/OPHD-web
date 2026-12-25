#pragma once

#include <NAS2D/Math/Point.h>
#include <NAS2D/Math/Rectangle.h>
#include <NAS2D/Math/Vector.h>
#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <string>
#include <string_view>
#include <vector>


namespace reportTheme
{
	inline const NAS2D::Color CanvasBg{16, 20, 27};
	inline const NAS2D::Color TopBarBg{10, 13, 19};
	inline const NAS2D::Color CardBg{24, 30, 40, 245};
	inline const NAS2D::Color CardBgSubtle{20, 25, 34, 245};
	inline const NAS2D::Color CardBorder{46, 58, 76};
	inline const NAS2D::Color DividerColor{40, 52, 68};

	inline const NAS2D::Color AccentCyan{64, 204, 236};
	inline const NAS2D::Color AccentTeal{42, 178, 152};

	inline const NAS2D::Color StatusGood{82, 224, 146};
	inline const NAS2D::Color StatusWarn{242, 188, 78};
	inline const NAS2D::Color StatusDanger{238, 92, 92};

	inline const NAS2D::Color TextPrimary{235, 242, 250};
	inline const NAS2D::Color TextSecondary{155, 170, 190};
	inline const NAS2D::Color TextMuted{105, 120, 140};

	inline const NAS2D::Color TabActiveBg{24, 34, 48};
	inline const NAS2D::Color TabHoverBg{20, 28, 40};


	inline void drawCard(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& rect, const NAS2D::Color& accentColor = NAS2D::Color{0, 0, 0, 0})
	{
		renderer.drawBoxFilled(rect, CardBg);
		renderer.drawBox(rect, CardBorder);
		if (accentColor.alpha > 0)
		{
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{rect.position, {rect.size.x, 3}}, accentColor);
		}
	}


	inline void drawPanelBox(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& rect)
	{
		renderer.drawBoxFilled(rect, CardBgSubtle);
		renderer.drawBox(rect, CardBorder);
	}


	inline void drawKpiTile(
		NAS2D::Renderer& renderer,
		const NAS2D::Rectangle<int>& rect,
		const NAS2D::Font& labelFont,
		const NAS2D::Font& valueFont,
		const std::string& label,
		const std::string& value,
		const NAS2D::Color& valueColor
	)
	{
		renderer.drawBoxFilled(rect, CardBgSubtle);
		renderer.drawBox(rect, CardBorder);
		renderer.drawText(labelFont, label, NAS2D::Point<int>{rect.position.x + 10, rect.position.y + 6}, TextMuted);
		renderer.drawText(valueFont, value, NAS2D::Point<int>{rect.position.x + 10, rect.position.y + 6 + labelFont.height() + 2}, valueColor);
	}


	inline void drawEmptyStateCard(
		NAS2D::Renderer& renderer,
		const NAS2D::Rectangle<int>& rect,
		const NAS2D::Font& titleFont,
		const NAS2D::Font& bodyFont,
		const std::string& title,
		const std::vector<std::string>& lines,
		const NAS2D::Color& accentColor = AccentCyan
	)
	{
		drawCard(renderer, rect, accentColor);
		renderer.drawText(titleFont, title, NAS2D::Point<int>{rect.position.x + 20, rect.position.y + 20}, TextPrimary);
		renderer.drawLine(
			NAS2D::Point<int>{rect.position.x + 20, rect.position.y + 26 + titleFont.height()},
			NAS2D::Point<int>{rect.endPoint().x - 20, rect.position.y + 26 + titleFont.height()},
			DividerColor
		);

		int y = rect.position.y + 42 + titleFont.height();
		for (const auto& line : lines)
		{
			renderer.drawText(bodyFont, line, NAS2D::Point<int>{rect.position.x + 20, y}, TextSecondary);
			y += bodyFont.height() + 8;
		}
	}


	inline std::string cleanTechDisplayName(std::string_view name)
	{
		if (name == "Oribtal Mechanics")
		{
			return "Orbital Mechanics";
		}
		return std::string{name};
	}
}
