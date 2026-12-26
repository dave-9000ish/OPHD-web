#include "ResourceBreakdownPanel.h"

#include "TrendLabel.h"

#include "../CacheImage.h"
#include "../Resources.h"
#include "../Constants/UiConstants.h"

#include <libControls/LoadRectangleSkin.h>

#include <NAS2D/Renderer/Renderer.h>

#include <array>


namespace
{
	constexpr std::array changeIconImageRects{
		NAS2D::Rectangle{NAS2D::Point{0, 64},{8, 8}},
		NAS2D::Rectangle{NAS2D::Point{16, 64},{8, 8}},
		NAS2D::Rectangle{NAS2D::Point{8, 64},{8, 8}},
	};
}


ResourceBreakdownPanel::ResourceBreakdownPanel() :
	mFont{Control::getDefaultFont()},
	mIcons{getImage("ui/icons.png")},
	mSkin{loadRectangleSkin("ui/skin/window")}
{
	size({294, 92});
}


void ResourceBreakdownPanel::draw(NAS2D::Renderer& renderer) const
{
	renderer.drawBoxFilled(mRect, NAS2D::Color{18, 24, 34, 245});
	renderer.drawBox(mRect, NAS2D::Color{50, 64, 84});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{mRect.position, {mRect.size.x, 2}}, NAS2D::Color{64, 204, 236});

	const std::array resources
	{
		std::tuple{ResourceImageRectsRefined[0], ResourceNamesRefined[0], mPlayerResources->resources[0], mPreviousResources.resources[0]},
		std::tuple{ResourceImageRectsRefined[1], ResourceNamesRefined[1], mPlayerResources->resources[1], mPreviousResources.resources[1]},
		std::tuple{ResourceImageRectsRefined[2], ResourceNamesRefined[2], mPlayerResources->resources[2], mPreviousResources.resources[2]},
		std::tuple{ResourceImageRectsRefined[3], ResourceNamesRefined[3], mPlayerResources->resources[3], mPreviousResources.resources[3]},
	};

	auto position = mRect.position + NAS2D::Vector{10, 10};
	for (const auto& [imageRect, text, value, oldValue] : resources)
	{
		renderer.drawSubImage(mIcons, position, imageRect);
		renderer.drawText(mFont, text, position + NAS2D::Vector{23, 0}, NAS2D::Color::White);
		const auto valueString = std::to_string(value);
		renderer.drawText(mFont, valueString, position + NAS2D::Vector{206 - mFont.width(valueString), 0}, NAS2D::Color::White);
		const auto diff = value - oldValue;
		drawTrendIcon(renderer, mIcons, changeIconImageRects, diff, position + NAS2D::Vector{218, 3});
		drawTrendLabel(renderer, mFont, diff, position + NAS2D::Vector{232, 0});
		position.y += 20;
	}
}
