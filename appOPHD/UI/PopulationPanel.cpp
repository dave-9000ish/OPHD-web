#include "PopulationPanel.h"

#include "Sparkline.h"
#include "TrendLabel.h"

#include "../CacheImage.h"
#include "../MoraleString.h"
#include "../Constants/Strings.h"
#include "../Constants/UiConstants.h"

#include <libOPHD/ColonyHistory.h>

#include <libOPHD/EnumMoraleIndex.h>
#include <libOPHD/Population/PopulationModel.h>
#include <libOPHD/Population/PopulationPool.h>
#include <libOPHD/Population/Morale.h>
#include <libOPHD/Population/MoraleChangeEntry.h>

#include <libControls/LoadRectangleSkin.h>

#include <NAS2D/Resource/Font.h>
#include <NAS2D/Renderer/Renderer.h>

#include <algorithm>
#include <array>
#include <string_view>


namespace
{
	static constexpr int IconSize = 32;
	static constexpr int ChartHeight = 54;
	constexpr int ContinuationIndent = 2 * constants::Margin;


	std::vector<std::string> wrapMoraleDescription(const NAS2D::Font& font, std::string_view text, int width)
	{
		std::vector<std::string> lines;
		do
		{
			const int available = lines.empty() ? width : width - ContinuationIndent;
			auto count = font.widthBoundedSubstringLength(text, available);
			if (count < text.size())
			{
				const auto space = text.rfind(' ', count);
				if (space != std::string_view::npos && space > 0) { count = space; }
				if (count == 0) { count = 1; }
			}
			lines.emplace_back(text.substr(0, count));
			text.remove_prefix(count);
			while (text.starts_with(' ')) { text.remove_prefix(1); }
		} while (!text.empty());
		return lines;
	}


	static std::size_t moraleIndex(int morale)
	{
		return static_cast<std::size_t>(std::clamp(morale, 0, 999) / 200);
	}


	static const std::array moraleStringColor
	{
		NAS2D::Color{238, 92, 92},
		NAS2D::Color{242, 152, 74},
		NAS2D::Color{242, 204, 86},
		NAS2D::Color{235, 242, 250},
		NAS2D::Color{82, 224, 146}
	};
}


PopulationPanel::PopulationPanel(const PopulationModel& pop, const PopulationPool& popPool, const Morale& morale) :
	mFont{Control::getDefaultFont()},
	mFontBold{Control::getDefaultFontBold()},
	mIcons{getImage("ui/icons.png")},
	mSkin{loadRectangleSkin("ui/skin/window")},
	mPopulationModel(pop),
	mPopulationPool(popPool),
	mMorale(morale)
{
	constexpr int linesOfText = 17;
	constexpr int edgeBuffer = constants::Margin * 2;
	const int rightColumnHeight = mFontBold.height() + (mFont.height() * linesOfText) + (edgeBuffer * 2);
	const int leftColumnHeight = edgeBuffer + mFontBold.height() + constants::Margin + 5 * (IconSize + constants::Margin) + constants::Margin * 2 + 2 * (mFontBold.height() + constants::Margin) + edgeBuffer;
	mMinimumHeight = std::max(rightColumnHeight, leftColumnHeight) + ChartHeight;

	int largestStringLength = mFontBold.width(constants::MoraleBreakdown);
	for (std::size_t i = 0; i < moraleStringTableCount(); ++i)
	{
		const int lengthCompare = mFont.width(moraleString(i));
		if (lengthCompare > largestStringLength)
		{
			largestStringLength = lengthCompare;
		}
	}

	largestStringLength += edgeBuffer + mFont.width("999999");
	largestStringLength = std::max(largestStringLength, mFont.width("Air Rationing (CHAP Overload)") + edgeBuffer + mFont.width("-999"));
	largestStringLength = std::max(largestStringLength, mFont.width("CHAP Air: 9999 / 9999 [RATIONING]") + constants::Margin);

	mPopulationPanelWidth = mFontBold.width(constants::PopulationBreakdown) + edgeBuffer;
	const int windowWidth = largestStringLength + edgeBuffer + mPopulationPanelWidth;

	size({windowWidth, mMinimumHeight});
}


PopulationPanel::~PopulationPanel()
{
}


void PopulationPanel::refreshMorale()
{
	mMoraleRows.clear();
	const int rowWidth = size().x - mPopulationPanelWidth - 2 * constants::Margin;
	constexpr int summaryLines = 5;
	int lines = summaryLines;
	for (const auto& entry : mMorale.moraleChangeJournal())
	{
		if (entry.value == 0) { continue; }
		const int labelWidth = rowWidth - mFont.width(formatDiff(entry.value)) - 2 * constants::Margin;
		const auto& row = mMoraleRows.emplace_back(wrapMoraleDescription(mFont, entry.description, labelWidth), entry.value);
		lines += static_cast<int>(row.lines.size());
	}
	std::ranges::stable_sort(mMoraleRows, std::ranges::greater{}, &MoraleRow::value);

	// Leave room for the largest penalties at the bottom of long lists.
	const auto moraleHeight = mFontBold.height() + lines * mFont.height() + 4 * constants::Margin;
	height(std::max(mMinimumHeight, moraleHeight + ChartHeight));
}


void PopulationPanel::draw(NAS2D::Renderer& renderer) const
{
	renderer.drawBoxFilled(mRect, NAS2D::Color{18, 24, 34, 245});
	renderer.drawBox(mRect, NAS2D::Color{50, 64, 84});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{mRect.position, {mRect.size.x, 2}}, NAS2D::Color{64, 204, 236});

	const int fontHeight = mFont.height();
	const int fontBoldHeight = mFontBold.height();

	auto position = this->position() + NAS2D::Vector{constants::Margin, constants::Margin};

	// POPULATION Statistics
	renderer.drawText(mFontBold, constants::PopulationBreakdown, position);
	const auto& population = mPopulationModel.getPopulations();
	const std::array populationData
	{
		std::tuple{NAS2D::Rectangle<int>{{0, 96}, {IconSize, IconSize}}, population.child, std::string("Children")},
		std::tuple{NAS2D::Rectangle<int>{{32, 96}, {IconSize, IconSize}}, population.student, std::string("Students")},
		std::tuple{NAS2D::Rectangle<int>{{64, 96}, {IconSize, IconSize}}, population.worker, std::string("Workers")},
		std::tuple{NAS2D::Rectangle<int>{{96, 96}, {IconSize, IconSize}}, population.scientist, std::string("Scientists")},
		std::tuple{NAS2D::Rectangle<int>{{128, 96}, {IconSize, IconSize}}, population.retiree, std::string("Retired")},
	};

	position.y += fontBoldHeight + constants::Margin;
	const auto textOffset = NAS2D::Vector{IconSize + constants::Margin, (IconSize / 2) - (fontHeight / 2)};

	for (const auto& [imageRect, personCount, personRole] : populationData)
	{
		renderer.drawSubImage(mIcons, position, imageRect);

		renderer.drawText(mFont, personRole + ": ", position + textOffset);

		const auto personCountString = std::to_string(personCount);
		const NAS2D::Point<int> labelPosition = {this->position().x + mPopulationPanelWidth - mFont.width(personCountString) - constants::Margin, position.y + textOffset.y};
		renderer.drawText(mFont, personCountString, labelPosition);

		position.y += IconSize + constants::Margin;
	}

	// DIVIDER LINE Between population statistics and population availability statistics
	renderer.drawLine(position, position + NAS2D::Vector<int>{mPopulationPanelWidth - constants::Margin * 2, 0}, NAS2D::Color{44, 58, 76});
	position.y += constants::Margin;

	const std::array populationAvailabilityStatistics{
		std::tuple{"Available Workers: ", mPopulationPool.availableWorkers()},
		std::tuple{"Available Scientists: ", mPopulationPool.availableScientists()},
	};

	for (const auto& [statisticLabel, personCount] : populationAvailabilityStatistics)
	{
		const auto personCountString = std::to_string(personCount);
		const NAS2D::Color statusColor = personCount <= 0 ? NAS2D::Color{238, 92, 92} : NAS2D::Color{235, 242, 250};
		renderer.drawText(mFont, statisticLabel, position, NAS2D::Color::White);
		const NAS2D::Point<int> labelPosition = {this->position().x + mPopulationPanelWidth - mFont.width(personCountString) - constants::Margin, position.y};
		renderer.drawText(mFont, personCountString, labelPosition, statusColor);
		position.y += fontBoldHeight + constants::Margin;
	}

	// DIVIDER LINE Between population statistics and morale statistics
	position = this->position() + NAS2D::Vector{mPopulationPanelWidth, constants::Margin};
	renderer.drawLine(position, position + NAS2D::Vector<int>{0, area().size.y - constants::Margin * 2 - ChartHeight}, NAS2D::Color{44, 58, 76});

	// MORALE
	position.x += constants::Margin;
	renderer.drawText(mFontBold, constants::MoraleBreakdown, position);

	position.y += fontBoldHeight;
	const auto moraleLevel = moraleIndex(mMorale.currentMorale());
	renderer.drawText(mFont, moraleString(MoraleIndexs::Description) + moraleString(moraleLevel), position, moraleStringColor[moraleLevel]);

	position.y += fontHeight;
	renderer.drawText(mFont, "Current: " + std::to_string(mMorale.currentMorale()) + " / Previous: " + std::to_string(mMorale.previousMorale()), position);

	position.y += fontHeight;
	int capacityPercent = (mResidentialCapacity > 0) ? (population.size() * 100 / mResidentialCapacity) : 0;
	const auto housingText = "Housing: " + std::to_string(population.size()) + " / " + std::to_string(mResidentialCapacity) + "  (" + std::to_string(capacityPercent) + "%)";
	renderer.drawText(mFont, housingText, position, NAS2D::Color::White);

	position.y += fontHeight;
	if (mOpenAirWorld)
	{
		renderer.drawText(mFont, "Atmosphere: Breathable [OPEN AIR]", position, NAS2D::Color{82, 224, 146});
	}
	else
	{
		const bool chapOverloaded = (population.size() > mChapCapacity && mChapCapacity > 0);
		const bool chapOffline = (mChapCapacity == 0 && population.size() > 0);
		const std::string chapSuffix = chapOffline ? " [OFFLINE]" : (chapOverloaded ? " [RATIONING]" : "");
		const auto chapText = "CHAP Air: " + std::to_string(population.size()) + " / " + std::to_string(mChapCapacity) + chapSuffix;
		const auto chapColor = (chapOverloaded || chapOffline) ? NAS2D::Color{238, 92, 92} : NAS2D::Color::White;
		renderer.drawText(mFont, chapText, position, chapColor);
	}

	position.y += fontHeight;
	renderer.drawText(mFont, "Mean Crime Rate: " + std::to_string(mCrimeRate) + "%", position, NAS2D::Color::White);

	position.y += fontHeight + constants::Margin;

	// DIVIDER LINE Between morale breakdown and morale change reasons
	renderer.drawLine(position, position + NAS2D::Vector<int>{area().size.x - mPopulationPanelWidth - constants::Margin * 2, 0}, NAS2D::Color{44, 58, 76});

	position.y += constants::Margin;

	for (const auto& row : mMoraleRows)
	{
		const int valueX = area().endPoint().x - constants::Margin - mFont.width(formatDiff(row.value));
		drawTrendLabel(renderer, mFont, row.value, {valueX, position.y});
		int indent = 0;
		for (const auto& line : row.lines)
		{
			renderer.drawText(mFont, line, position + NAS2D::Vector{indent, 0});
			position.y += fontHeight;
			indent = ContinuationIndent;
		}
	}

	// 30-turn quick-glance sparklines
	const int sparkY = area().endPoint().y - ChartHeight + 4;
	const int sparkGap = 8;
	const int sparkW = (area().size.x - constants::Margin * 2 - sparkGap) / 2;
	std::vector<int> moraleVals;
	std::vector<int> crimeVals;
	if (mColonyHistory)
	{
		for (const auto& s : mColonyHistory->snapshots())
		{
			moraleVals.push_back(s.morale);
			crimeVals.push_back(s.meanCrime);
		}
	}
	sparkline::drawSparkline(
		renderer,
		mFont,
		NAS2D::Rectangle<int>{{area().position.x + constants::Margin, sparkY}, {sparkW, 42}},
		"Morale (30t)",
		moraleVals,
		NAS2D::Color{64, 204, 236},
		0,
		1000);
	const auto crimeColor = (!crimeVals.empty() && crimeVals.back() >= 30) ? NAS2D::Color{238, 92, 92} : NAS2D::Color{242, 188, 78};
	sparkline::drawSparkline(
		renderer,
		mFont,
		NAS2D::Rectangle<int>{{area().position.x + constants::Margin + sparkW + sparkGap, sparkY}, {sparkW, 42}},
		"Crime % (30t)",
		crimeVals,
		crimeColor,
		0,
		100);
}
