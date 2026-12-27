#include "ResourceBreakdownPanel.h"

#include "Sparkline.h"
#include "TrendLabel.h"

#include "../CacheImage.h"
#include "../Resources.h"
#include "../Constants/UiConstants.h"

#include <libOPHD/ColonyHistory.h>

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
	size({404, 170});
}


void ResourceBreakdownPanel::economyStatus(std::string text, NAS2D::Color color)
{
	mEconomyStatus = std::move(text);
	mEconomyStatusColor = color;
}


void ResourceBreakdownPanel::draw(NAS2D::Renderer& renderer) const
{
	renderer.drawBoxFilled(mRect, NAS2D::Color{18, 24, 34, 245});
	renderer.drawBox(mRect, NAS2D::Color{50, 64, 84});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{mRect.position, {mRect.size.x, 2}}, NAS2D::Color{64, 204, 236});

	const std::array resources
	{
		std::tuple{ResourceImageRectsRefined[0], ResourceNamesRefined[0], mPlayerResources->resources[0], mPreviousResources.resources[0], mOperationalUpkeep.resources[0]},
		std::tuple{ResourceImageRectsRefined[1], ResourceNamesRefined[1], mPlayerResources->resources[1], mPreviousResources.resources[1], mOperationalUpkeep.resources[1]},
		std::tuple{ResourceImageRectsRefined[2], ResourceNamesRefined[2], mPlayerResources->resources[2], mPreviousResources.resources[2], mOperationalUpkeep.resources[2]},
		std::tuple{ResourceImageRectsRefined[3], ResourceNamesRefined[3], mPlayerResources->resources[3], mPreviousResources.resources[3], mOperationalUpkeep.resources[3]},
	};

	auto position = mRect.position + NAS2D::Vector{10, 10};
	for (const auto& [imageRect, text, value, oldValue, upkeep] : resources)
	{
		renderer.drawSubImage(mIcons, position, imageRect);
		renderer.drawText(mFont, text, position + NAS2D::Vector{23, 0}, NAS2D::Color::White);
		const auto valueString = std::to_string(value);
		renderer.drawText(mFont, valueString, position + NAS2D::Vector{224 - mFont.width(valueString), 0}, NAS2D::Color::White);
		const auto diff = value - oldValue;
		drawTrendIcon(renderer, mIcons, changeIconImageRects, diff, position + NAS2D::Vector{236, 3});
		drawTrendLabel(renderer, mFont, diff, position + NAS2D::Vector{250, 0});
		const std::string upkeepStr = (upkeep > 0) ? ("-" + std::to_string(upkeep) + "/t") : "0/t";
		const auto upkeepColor = (upkeep > 0) ? NAS2D::Color{242, 188, 78} : NAS2D::Color{110, 128, 148};
		renderer.drawText(mFont, upkeepStr, NAS2D::Point<int>{mRect.endPoint().x - 10 - mFont.width(upkeepStr), position.y}, upkeepColor);
		position.y += 20;
	}

	renderer.drawLine(
		NAS2D::Point<int>{mRect.position.x + 10, mRect.position.y + 92},
		NAS2D::Point<int>{mRect.endPoint().x - 10, mRect.position.y + 92},
		NAS2D::Color{44, 58, 76}
	);
	if (!mEconomyStatus.empty())
	{
		renderer.drawText(mFont, mEconomyStatus, NAS2D::Point<int>{mRect.position.x + 10, mRect.position.y + 98}, mEconomyStatusColor);
	}

	// 30-turn quick-glance sparklines
	const int sparkY = mRect.position.y + 120;
	const int sparkGap = 8;
	const int sparkW = (mRect.size.x - 20 - sparkGap) / 2;
	std::vector<int> foodVals;
	std::vector<int> cmVals;
	if (mColonyHistory)
	{
		for (const auto& s : mColonyHistory->snapshots())
		{
			foodVals.push_back(s.food);
			cmVals.push_back(s.commonMetals);
		}
	}
	sparkline::drawSparkline(
		renderer,
		mFont,
		NAS2D::Rectangle<int>{{mRect.position.x + 10, sparkY}, {sparkW, 42}},
		"Food (30t)",
		foodVals,
		NAS2D::Color{82, 224, 146});
	sparkline::drawSparkline(
		renderer,
		mFont,
		NAS2D::Rectangle<int>{{mRect.position.x + 10 + sparkW + sparkGap, sparkY}, {sparkW, 42}},
		"Common Metals (30t)",
		cmVals,
		NAS2D::Color{242, 188, 78});
}
