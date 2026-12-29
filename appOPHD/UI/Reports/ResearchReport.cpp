#include "ResearchReport.h"

#include "ReportTheme.h"
#include "../ProgressBar.h"

#include "../../CacheImage.h"
#include "../../CacheFont.h"
#include "../../CacheSound.h"
#include "../../StructureManager.h"

#include "../../Constants/Strings.h"
#include "../../Constants/UiConstants.h"

#include "../../MapObjects/StructureState.h"
#include "../../MapObjects/Structures/HotLaboratory.h"
#include "../../MapObjects/Structures/Laboratory.h"

#include <libOPHD/Technology/ResearchEffects.h>
#include <libOPHD/Technology/ResearchTracker.h>
#include <libOPHD/Technology/TechnologyCatalog.h>

#include <NAS2D/EnumMouseButton.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Timer.h>
#include <NAS2D/Utility.h>

#include <NAS2D/Math/Angle.h>
#include <NAS2D/Math/Vector.h>

#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Resource/Image.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>


namespace
{
	constexpr NAS2D::Vector<int> LabTypeIconSize{32, 32};
	constexpr NAS2D::Vector<int> CategoryIconSize{64, 64};
	constexpr NAS2D::Vector<int> TopicIconSize{128, 128};
	constexpr NAS2D::Vector<int> MiniTopicIconSize{36, 36};
	constexpr NAS2D::Vector<int> StartResearchButtonSize{122, 30};
	constexpr NAS2D::Vector<int> ViewTreeButtonSize{56, 22};
	constexpr NAS2D::Vector<int> ViewListButtonSize{52, 22};
	constexpr NAS2D::Vector<int> FullTreeButtonSize{82, 22};
	constexpr NAS2D::Vector<int> FilterAllButtonSize{46, 22};
	constexpr NAS2D::Vector<int> FilterAvailButtonSize{58, 22};
	constexpr NAS2D::Vector<int> FilterDoneButtonSize{54, 22};
	constexpr auto TopicProgressBarHeight = 20;
	constexpr auto MarginSize = 10;

	// Tree canvas layout constants
	constexpr NAS2D::Vector<int> NodeSize{166, 66};
	constexpr int ChipHeight = 18;
	constexpr int ChipGap = 2;
	constexpr int ColGap = 20;
	constexpr int RowGap = 14;
	constexpr NAS2D::Vector<int> TreePadding{10, 18};
	constexpr int LaneHeaderH = 26;
	constexpr int LaneBottomPad = 14;
	constexpr int TreeLegendReserveH = 34;
	constexpr int TopicAtlasColumns = 8;

	constexpr NAS2D::Rectangle<int> HotLabIconRect = {{32, 224}, LabTypeIconSize};
	constexpr NAS2D::Rectangle<int> StandardLabIconRect = {{0, 224}, LabTypeIconSize};

	constexpr NAS2D::Rectangle<int> TopicCompleteIconRect = {{0, 192}, {24, 24}};
	constexpr NAS2D::Rectangle<int> TopicInProgressIconRect = {{24, 192}, {24, 24}};
	constexpr uint64_t TopicInProgressIconSpinPeriod = 2500;

	constexpr NAS2D::Vector<int> CategorySelectorPadding{2, 2};
	constexpr NAS2D::Vector<int> SectionPadding{10, 10};

	const NAS2D::Color StatusActiveColor{64, 204, 236};
	const NAS2D::Color StatusQueuedColor{242, 188, 78};
	const NAS2D::Color StatusAvailableColor{235, 242, 250};
	const NAS2D::Color StatusLockedColor{115, 130, 150};
	const NAS2D::Color StatusCompletedColor{82, 224, 146};

	const NAS2D::Color TreeBgColor{11, 17, 27};
	const NAS2D::Color TreeGridDotColor{26, 38, 56};
	const NAS2D::Color EdgeDimLocked{48, 64, 86};
	const NAS2D::Color EdgeDimDone{38, 105, 76};
	const NAS2D::Color EdgeVeryDim{28, 38, 52};

	// Canonical 64 tech IDs mapped to atlas slots 0..63 (MUST match tools/build_tech_icons.py & build_v67_assets.py)
	constexpr std::array<int, 64> CanonicalTechIds = {
		// Physics (0..7)
		1000, 1010, 1020, 1030, 1100, 1110, 1120, 1130,
		// Astronomy (8..15)
		6000, 6010, 6020, 6100, 6110, 6120, 6130, 6140,
		// Material Science (16..28)
		3000, 3010, 3020, 3030, 3040, 3050, 3060, 3070,
		3200, 3210, 3220, 3230, 3300,
		// Planetary Science (29..30)
		4000, 4010,
		// Health and Wellness (31..38)
		7010, 7020, 7030, 7040, 7050, 7060, 7070, 8011,
		// Computer Science & Engineering (39..58)
		5000, 5001, 5002, 5003, 5004, 5005, 5010, 5020,
		5030, 5040, 5050, 5055, 5060, 5069, 5070, 5080,
		5081, 5082, 5083, 5084,
		// Expansion slots (59..63): Waste Reclamation, Deep Core Mining, Terraforming techs
		3055, 4020, 4030, 4040, 4050,
	};


	int categoryAtlasIndex(std::string_view categoryName)
	{
		if (categoryName == "Astronomy") { return 0; }
		if (categoryName == "Computer Science & Engineering") { return 1; }
		if (categoryName == "Health and Wellness") { return 2; }
		if (categoryName == "Material Science") { return 3; }
		if (categoryName == "Physics") { return 4; }
		if (categoryName == "Planetary Science") { return 5; }
		return 0;
	}


	NAS2D::Color categoryAccentColor(std::string_view categoryName)
	{
		if (categoryName == "Astronomy") { return NAS2D::Color{110, 165, 255}; }
		if (categoryName == "Computer Science & Engineering") { return NAS2D::Color{64, 204, 236}; }
		if (categoryName == "Health and Wellness") { return NAS2D::Color{78, 224, 152}; }
		if (categoryName == "Material Science") { return NAS2D::Color{246, 162, 68}; }
		if (categoryName == "Physics") { return NAS2D::Color{168, 134, 255}; }
		if (categoryName == "Planetary Science") { return NAS2D::Color{236, 202, 86}; }
		return reportTheme::AccentCyan;
	}


	std::string shortCategoryTag(std::string_view categoryName)
	{
		if (categoryName == "Astronomy") { return "AST"; }
		if (categoryName == "Computer Science & Engineering") { return "CS"; }
		if (categoryName == "Health and Wellness") { return "HLT"; }
		if (categoryName == "Material Science") { return "MAT"; }
		if (categoryName == "Physics") { return "PHY"; }
		if (categoryName == "Planetary Science") { return "PLN"; }
		return "REQ";
	}


	int topicAtlasIndex(int techId)
	{
		for (size_t i = 0; i < CanonicalTechIds.size(); ++i)
		{
			if (CanonicalTechIds[i] == techId)
			{
				return static_cast<int>(i);
			}
		}
		return 0;
	}


	int statusSortRank(ResearchTopicListItem::Status status)
	{
		switch (status)
		{
		case ResearchTopicListItem::Status::Active:
			return 0;
		case ResearchTopicListItem::Status::Available:
			return 1;
		case ResearchTopicListItem::Status::Locked:
			return 2;
		case ResearchTopicListItem::Status::Completed:
			return 3;
		}
		return 4;
	}


	NAS2D::Color statusColor(ResearchTopicListItem::Status status)
	{
		switch (status)
		{
		case ResearchTopicListItem::Status::Active:
			return StatusActiveColor;
		case ResearchTopicListItem::Status::Available:
			return StatusAvailableColor;
		case ResearchTopicListItem::Status::Locked:
			return StatusLockedColor;
		case ResearchTopicListItem::Status::Completed:
			return StatusCompletedColor;
		}
		return StatusAvailableColor;
	}


	bool isActiveResearch(const ResearchTracker& tracker, const Technology& technology)
	{
		return tracker.activeResearch(technology.labType) == technology.id;
	}


	int topicProgress(const ResearchTracker& tracker, int techId)
	{
		return tracker.isInProgress(techId) ? tracker.researchProgress(techId).progress : 0;
	}


	ResearchTopicListItem::Status topicStatus(const ResearchTracker& tracker, const Technology& technology)
	{
		if (tracker.isCompleted(technology.id))
		{
			return ResearchTopicListItem::Status::Completed;
		}
		if (isActiveResearch(tracker, technology))
		{
			return ResearchTopicListItem::Status::Active;
		}
		if (tracker.prerequisitesMet(technology))
		{
			return ResearchTopicListItem::Status::Available;
		}
		return ResearchTopicListItem::Status::Locked;
	}


	std::string labsOperationalText(int labCount)
	{
		return std::to_string(labCount) + (labCount == 1 ? " lab operational" : " labs operational");
	}


	LabType labType(const Structure& structure)
	{
		return structure.structureId() == StructureID::HotLaboratory ? LabType::Hot : LabType::Standard;
	}


	NAS2D::Angle topicInProgressIconRotation()
	{
		const auto elapsed = NAS2D::Timer::tick() % TopicInProgressIconSpinPeriod;
		return NAS2D::Angle::degrees(360.0f * static_cast<float>(elapsed) / static_cast<float>(TopicInProgressIconSpinPeriod));
	}


	void drawDetailsHeaderSeparator(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& area)
	{
		const NAS2D::Point<int> lineStartPoint{area.crossYPoint() + NAS2D::Vector<int>{0, SectionPadding.y}};
		const NAS2D::Point<int> lineEndPoint{area.endPoint() + NAS2D::Vector<int>{0, SectionPadding.y}};
		renderer.drawLine(lineStartPoint, lineEndPoint, reportTheme::DividerColor);
	}


	NAS2D::Rectangle<int> getCategorySlice(const int /*imageWidth*/, const std::string_view categoryName)
	{
		const int idx = categoryAtlasIndex(categoryName);
		return {{idx * CategoryIconSize.x, 0}, CategoryIconSize};
	}


	NAS2D::Point<int> getIconTextureCoords(const Technology& tech)
	{
		const int idx = topicAtlasIndex(tech.id);
		return {
			(idx % TopicAtlasColumns) * TopicIconSize.x,
			(idx / TopicAtlasColumns) * TopicIconSize.y};
	}


	NAS2D::Rectangle<int> getMiniIconSlice(const int techId)
	{
		const int idx = topicAtlasIndex(techId);
		return {
			{(idx % TopicAtlasColumns) * MiniTopicIconSize.x,
			 (idx / TopicAtlasColumns) * MiniTopicIconSize.y},
			MiniTopicIconSize};
	}


	std::string truncateText(const NAS2D::Font& font, std::string text, int maxWidth)
	{
		if (font.width(text) <= maxWidth)
		{
			return text;
		}
		const std::string ellipsis = "...";
		const int ellW = font.width(ellipsis);
		while (!text.empty() && font.width(text) + ellW > maxWidth)
		{
			text.pop_back();
		}
		return text + ellipsis;
	}


	std::pair<std::string, std::string> wrapTwoLines(const NAS2D::Font& font, const std::string& text, int maxWidth)
	{
		if (font.width(text) <= maxWidth)
		{
			return {text, ""};
		}

		// Split near the last space that fits line 1
		size_t splitPos = std::string::npos;
		for (size_t i = 0; i < text.size(); ++i)
		{
			if (text[i] == ' ')
			{
				if (font.width(text.substr(0, i)) <= maxWidth)
				{
					splitPos = i;
				}
				else
				{
					break;
				}
			}
		}

		if (splitPos == std::string::npos)
		{
			return {truncateText(font, text, maxWidth), ""};
		}

		std::string line1 = text.substr(0, splitPos);
		std::string rest = text.substr(splitPos + 1);
		return {line1, truncateText(font, rest, maxWidth)};
	}


	bool hasRemainingTechsForLab(const TechnologyCatalog& catalog, const ResearchTracker& tracker, LabType type)
	{
		for (const auto& category : catalog.categories())
		{
			for (const auto& tech : category.technologies)
			{
				if (tech.labType == type && !tracker.isCompleted(tech.id))
				{
					return true;
				}
			}
		}
		return false;
	}


	std::string formatActiveLabSummary(const std::string& label, int labCount, int pointsPerTurn, LabType type, const TechnologyCatalog& catalog, const ResearchTracker& tracker)
	{
		std::string line = label + " (" + std::to_string(labCount) + ", +" + std::to_string(pointsPerTurn) + "/t): ";
		const auto activeId = tracker.activeResearch(type);
		if (!activeId)
		{
			if (!hasRemainingTechsForLab(catalog, tracker, type))
			{
				return line + "Basic Science - Cycle #" + std::to_string(tracker.basicScienceCycles(type) + 1) +
					" (" + std::to_string(tracker.basicScienceProgress(type)) + "/" +
					std::to_string(tracker.basicScienceCycleCost(type)) + ")";
			}
			return line + "Idle";
		}

		const auto& tech = catalog.technologyFromId(*activeId);
		const int progress = topicProgress(tracker, tech.id);
		const auto& queued = tracker.queuedResearch(type);
		const std::string queueSuffix = queued.empty() ? "" : (" [+" + std::to_string(queued.size()) + " queued]");
		return line + reportTheme::cleanTechDisplayName(tech.name) + " (" + std::to_string(progress) + "/" + std::to_string(tech.cost) + ")" + queueSuffix;
	}


	bool hSegmentHitsRect(int x0, int x1, int y, const NAS2D::Rectangle<int>& r)
	{
		const int lx = std::min(x0, x1);
		const int rx = std::max(x0, x1);
		return rx > r.position.x && lx < r.endPoint().x && y >= r.position.y && y <= r.endPoint().y;
	}


	void drawSteppedEdge(
		NAS2D::Renderer& renderer,
		NAS2D::Point<int> p1,
		NAS2D::Point<int> p2,
		int stagger,
		NAS2D::Color color,
		bool highlight,
		const std::vector<NAS2D::Rectangle<int>>& obstacles,
		int fromIdx,
		int toIdx)
	{
		auto drawOrtho3 = [&](int xA, int yA, int midX, int xB, int yB) {
			renderer.drawLine(NAS2D::Point<int>{xA, yA}, NAS2D::Point<int>{midX, yA}, color);
			renderer.drawLine(NAS2D::Point<int>{midX, yA}, NAS2D::Point<int>{midX, yB}, color);
			renderer.drawLine(NAS2D::Point<int>{midX, yB}, NAS2D::Point<int>{xB, yB}, color);
			if (highlight)
			{
				renderer.drawLine(NAS2D::Point<int>{xA, yA + 1}, NAS2D::Point<int>{midX, yA + 1}, color);
				renderer.drawLine(NAS2D::Point<int>{midX + 1, yA}, NAS2D::Point<int>{midX + 1, yB}, color);
				renderer.drawLine(NAS2D::Point<int>{midX, yB + 1}, NAS2D::Point<int>{xB, yB + 1}, color);
			}
		};

		if (p1.x < p2.x - 10)
		{
			const int span = p2.x - p1.x;
			const int midX = std::clamp(p1.x + span / 2 + stagger, p1.x + 6, p2.x - 6);

			// Check if horizontal segments cross an intermediate node card
			int gutterY = 0;
			bool blocked = false;
			if (span > ColGap + 12)
			{
				for (size_t i = 0; i < obstacles.size(); ++i)
				{
					if (static_cast<int>(i) == fromIdx || static_cast<int>(i) == toIdx)
					{
						continue;
					}
					const auto box = obstacles[i].inset(-3);
					if (hSegmentHitsRect(p1.x + 2, midX, p1.y, box) || hSegmentHitsRect(midX, p2.x - 2, p2.y, box))
					{
						const int above = box.position.y - 6;
						const int below = box.endPoint().y + 6;
						const int midY = (p1.y + p2.y) / 2;
						gutterY = (std::abs(above - midY) <= std::abs(below - midY)) ? above : below;
						blocked = true;
						break;
					}
				}
			}

			if (!blocked)
			{
				drawOrtho3(p1.x, p1.y, midX, p2.x, p2.y);
			}
			else
			{
				const int exitX = p1.x + 8 + std::clamp(stagger, -3, 3);
				const int enterX = p2.x - 8 + std::clamp(stagger, -3, 3);
				renderer.drawLine(p1, NAS2D::Point<int>{exitX, p1.y}, color);
				renderer.drawLine(NAS2D::Point<int>{exitX, p1.y}, NAS2D::Point<int>{exitX, gutterY}, color);
				renderer.drawLine(NAS2D::Point<int>{exitX, gutterY}, NAS2D::Point<int>{enterX, gutterY}, color);
				renderer.drawLine(NAS2D::Point<int>{enterX, gutterY}, NAS2D::Point<int>{enterX, p2.y}, color);
				renderer.drawLine(NAS2D::Point<int>{enterX, p2.y}, p2, color);
				if (highlight)
				{
					renderer.drawLine(NAS2D::Point<int>{exitX, gutterY + 1}, NAS2D::Point<int>{enterX, gutterY + 1}, color);
				}
			}
		}
		else
		{
			const int jogOut = 10;
			const int midY = (p1.y + p2.y) / 2;
			renderer.drawLine(p1, NAS2D::Point<int>{p1.x + jogOut, p1.y}, color);
			renderer.drawLine(NAS2D::Point<int>{p1.x + jogOut, p1.y}, NAS2D::Point<int>{p1.x + jogOut, midY}, color);
			renderer.drawLine(NAS2D::Point<int>{p1.x + jogOut, midY}, NAS2D::Point<int>{p2.x - jogOut, midY}, color);
			renderer.drawLine(NAS2D::Point<int>{p2.x - jogOut, midY}, NAS2D::Point<int>{p2.x - jogOut, p2.y}, color);
			renderer.drawLine(NAS2D::Point<int>{p2.x - jogOut, p2.y}, p2, color);
		}

		// Terminal arrowhead pip at destination
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{p2.x - 4, p2.y - 2}, {4, 5}}, color);
	}
}


int ResearchTopicListItem::ListBoxTheme::itemHeight() const
{
	return font.height() + 8;
}


void ResearchTopicListItem::draw(NAS2D::Renderer& renderer, NAS2D::Rectangle<int> drawRect, const ListBoxTheme& theme, bool isSelected, bool isHighlighted) const
{
	if (isHighlighted || isSelected)
	{
		renderer.drawBox(drawRect, isSelected ? StatusActiveColor : theme.itemBorderColorMouseHover);
	}

	const auto color = statusColor(status);
	const int textY = drawRect.position.y + (drawRect.size.y - theme.font.height()) / 2;

	const bool isQueuedItem = (status == Status::Available && queuePosition > 0);
	const auto displayColor = isQueuedItem ? StatusQueuedColor : color;
	const NAS2D::Rectangle<int> dotRect{{drawRect.position.x + 8, drawRect.position.y + (drawRect.size.y - 6) / 2}, {6, 6}};
	renderer.drawBoxFilled(dotRect, displayColor);

	const NAS2D::Point<int> textPos{dotRect.endPoint().x + 8, textY};
	renderer.drawText(theme.font, text, textPos, displayColor);

	const std::string labTag = (labType == LabType::Hot) ? "[Hot] " : "[Std] ";
	std::string statusTag;
	switch (status)
	{
	case Status::Active:
		statusTag = "ACTIVE " + std::to_string(progress) + "/" + std::to_string(cost);
		break;
	case Status::Completed:
		statusTag = "Done";
		break;
	case Status::Locked:
		statusTag = "Locked";
		break;
	case Status::Available:
		if (queuePosition > 0)
		{
			statusTag = "Queue #" + std::to_string(queuePosition);
		}
		else
		{
			statusTag = (progress > 0)
				? (std::to_string(progress) + "/" + std::to_string(cost))
				: (std::to_string(cost) + " pts");
		}
		break;
	}

	const std::string badge = labTag + statusTag;
	const int badgeWidth = theme.font.width(badge);
	const NAS2D::Point<int> badgePos{drawRect.endPoint().x - badgeWidth - 8, textY};
	const auto badgeColor = (status == Status::Active)
		? StatusActiveColor
		: isQueuedItem
			? StatusQueuedColor
			: (status == Status::Completed)
				? StatusCompletedColor
				: (status == Status::Locked)
					? StatusLockedColor
					: reportTheme::TextSecondary;
	renderer.drawText(theme.font, badge, badgePos, badgeColor);
}


bool ResearchTopicListItem::operator<(const ResearchTopicListItem& other) const
{
	const int lhsRank = (status == Status::Available && queuePosition > 0) ? 1 : (status == Status::Available ? 2 : (statusSortRank(status) >= 2 ? statusSortRank(status) + 1 : statusSortRank(status)));
	const int rhsRank = (other.status == Status::Available && other.queuePosition > 0) ? 1 : (other.status == Status::Available ? 2 : (statusSortRank(other.status) >= 2 ? statusSortRank(other.status) + 1 : statusSortRank(other.status)));
	if (lhsRank != rhsRank)
	{
		return lhsRank < rhsRank;
	}
	if (lhsRank == 1 && queuePosition != other.queuePosition)
	{
		return queuePosition < other.queuePosition;
	}
	return text < other.text;
}


ResearchReport::ResearchReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler) :
	mStructureManager{structureManager},
	mTakeMeThereHandler{takeMeThereHandler},
	fontMedium{getFontMedium()},
	fontMediumBold{getFontMediumBold()},
	fontBigBold{getFontHugeBold()},
	imageLab{getImage("ui/interface/lab_ug.png")},
	imageUiIcons{getImage("ui/icons.png")},
	imageCategoryIcons{getImage("ui/tech_categories.png")},
	imageTopicIcons{getImage("ui/tech_topics.png")},
	imageTopicMiniIcons{getImage("ui/tech_topics_mini.png")},
	lstResearchTopics{{getFontMedium()}, {this, &ResearchReport::handleTopicChanged}},
	txtTopicDescription{getFontMedium(), reportTheme::TextPrimary},
	btnStartResearch{constants::ResearchReportStartResearch, StartResearchButtonSize, {this, &ResearchReport::onStartResearch}},
	btnQueueResearch{"Queue Next", StartResearchButtonSize, {this, &ResearchReport::onQueueResearch}},
	btnViewTree{"Tree", ViewTreeButtonSize, {this, &ResearchReport::onViewTree}},
	btnViewList{"List", ViewListButtonSize, {this, &ResearchReport::onViewList}},
	btnFullTree{"All Techs", FullTreeButtonSize, {this, &ResearchReport::onToggleFullTree}},
	btnFilterAll{"All", FilterAllButtonSize, {this, &ResearchReport::onFilterAll}},
	btnFilterAvailable{"Avail", FilterAvailButtonSize, {this, &ResearchReport::onFilterAvailable}},
	btnFilterCompleted{"Done", FilterDoneButtonSize, {this, &ResearchReport::onFilterCompleted}}
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseButtonDown().connect({this, &ResearchReport::onMouseDown});
	eventHandler.mouseButtonUp().connect({this, &ResearchReport::onMouseUp});
	eventHandler.mouseDoubleClick().connect({this, &ResearchReport::onMouseDoubleClick});
	eventHandler.mouseMotion().connect({this, &ResearchReport::onMouseMove});
	eventHandler.mouseWheel().connect({this, &ResearchReport::onMouseWheel});

	btnViewTree.type(Button::Type::Toggle);
	btnViewList.type(Button::Type::Toggle);
	btnFullTree.type(Button::Type::Toggle);
	btnViewTree.toggle(true);
	btnViewList.toggle(false);
	btnFullTree.toggle(false);

	btnFilterAll.type(Button::Type::Toggle);
	btnFilterAvailable.type(Button::Type::Toggle);
	btnFilterCompleted.type(Button::Type::Toggle);
	btnFilterAll.toggle(true);

	add(lstResearchTopics, {});
	lstResearchTopics.visible(false);
	add(txtTopicDescription, {});
	add(btnStartResearch, {});
	add(btnQueueResearch, {});
	btnQueueResearch.visible(false);

	add(btnViewTree, {});
	add(btnViewList, {});
	add(btnFullTree, {});
	add(btnFilterAll, {});
	add(btnFilterAvailable, {});
	add(btnFilterCompleted, {});

	mToolTip.add(mTooltipInProgress, constants::ToolTipActiveResearch);
}


ResearchReport::~ResearchReport()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseButtonDown().disconnect({this, &ResearchReport::onMouseDown});
	eventHandler.mouseButtonUp().disconnect({this, &ResearchReport::onMouseUp});
	eventHandler.mouseDoubleClick().disconnect({this, &ResearchReport::onMouseDoubleClick});
	eventHandler.mouseMotion().disconnect({this, &ResearchReport::onMouseMove});
	eventHandler.mouseWheel().disconnect({this, &ResearchReport::onMouseWheel});
}


bool ResearchReport::canView(const Structure& structure)
{
	return dynamic_cast<const ResearchFacility*>(&structure);
}


void ResearchReport::selectStructure(Structure& structure)
{
	const auto activeTechId = mResearchTracker->activeResearch(labType(structure));
	if (!activeTechId)
	{
		return;
	}

	const auto& categoryName = mTechCatalog->categoryName(*activeTechId);
	const auto category = std::ranges::find(mCategoryPanels, categoryName, &CategoryPanel::name);
	if (category == mCategoryPanels.end())
	{
		return;
	}

	if (mTopicFilter == TopicFilter::Completed)
	{
		mTopicFilter = TopicFilter::All;
		btnFilterAll.toggle(true);
		btnFilterAvailable.toggle(false);
		btnFilterCompleted.toggle(false);
	}

	selectCategory(*category);
	selectTechnology(*activeTechId, true);
}


void ResearchReport::clearSelected()
{
	mSelectedTechId = -1;
	resetCategorySelection();
	resetResearchDetails();
	fillResearchTopicsList();
	rebuildTreeLayout();
}


void ResearchReport::fillLists()
{
	mSelectedTechId = -1;
	resetCategorySelection();
	resetResearchDetails();
	fillResearchTopicsList();
	rebuildTreeLayout();
}


void ResearchReport::refresh()
{
	if (mCategoryPanels.empty()) { return; }

	checkForLabAvailability();

	const int prevSelected = mSelectedTechId;
	resetResearchDetails();
	fillResearchTopicsList();
	rebuildTreeLayout();
	updateLayout();

	if (prevSelected >= 0)
	{
		selectTechnology(prevSelected, false);
	}
}


void ResearchReport::updateLayout()
{
	adjustCategoryIconSpacing();

	setSectionRects();
	setIconPositions();

	mTooltipLabType.area({mLabIconPosition, LabTypeIconSize});

	mCategoryHeaderTextPosition = {area().position.x + MarginSize * 3 + CategoryIconSize.x, area().position.y + SectionPadding.y};
	const int stripY = mCategoryHeaderTextPosition.y + fontBigBold.height() + 6;
	const int stripH = fontMedium.height() * 2 + 16;
	mActiveLabsStripPosition = {mCategoryHeaderTextPosition.x + 12, stripY + 7};

	const int filterRowY = stripY + stripH + 10;
	int bx = mCategoryHeaderTextPosition.x;
	btnViewTree.position({bx, filterRowY});
	bx = btnViewTree.area().endPoint().x + 4;
	btnViewList.position({bx, filterRowY});
	bx = btnViewList.area().endPoint().x + 12;

	btnFullTree.visible(visible() && mViewMode == ViewMode::Tree);
	btnFullTree.position({bx, filterRowY});
	if (mViewMode == ViewMode::Tree)
	{
		bx = btnFullTree.area().endPoint().x + 14;
	}

	btnFilterAll.position({bx, filterRowY});
	btnFilterAvailable.position({btnFilterAll.area().endPoint().x + 4, filterRowY});
	btnFilterCompleted.position({btnFilterAvailable.area().endPoint().x + 4, filterRowY});

	lstResearchTopics.area(mResearchTopicArea);
	lstResearchTopics.visible(visible() && mViewMode == ViewMode::List);
	txtTopicDescription.area(mTopicDetailsArea);
	txtTopicDescription.visible(visible() && hasSelectedTech());

	btnStartResearch.position(mTopicDetailsIconPosition + NAS2D::Vector<int>{TopicIconSize.x + SectionPadding.x, 0});
	btnQueueResearch.position(btnStartResearch.position() + NAS2D::Vector<int>{StartResearchButtonSize.x + 8, 0});
	mTopicProgressTextPosition = btnStartResearch.position() + NAS2D::Vector<int>{0, StartResearchButtonSize.y + SectionPadding.y};
	mTopicInProgressIconPosition = mTopicProgressTextPosition + NAS2D::Vector<int>{0, fontMedium.height() / 2 - TopicInProgressIconRect.size.y / 2};

	const auto progressBarPosition = mTopicProgressTextPosition + NAS2D::Vector<int>{0, fontMedium.height() + SectionPadding.y / 2};
	mTopicProgressBarArea = {progressBarPosition, {mTopicDetailsHeaderArea.endPoint().x - progressBarPosition.x, TopicProgressBarHeight}};

	clampTreeScroll();

	if (hasSelectedTech())
	{
		updateInProgressToolTip(selectedTechnology());
	}
}


void ResearchReport::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);
	ControlContainer::update();

	if (hasSelectedTech())
	{
		mToolTip.update();
	}
}


void ResearchReport::injectTechReferences(TechnologyCatalog& catalog, ResearchTracker& tracker)
{
	mTechCatalog = &catalog;
	mResearchTracker = &tracker;

	processCategories();
}


void ResearchReport::onResize()
{
	if (mCategoryPanels.empty())
	{
		return;
	}

	updateLayout();
}


void ResearchReport::onVisibilityChange(bool visible)
{
	Report::onVisibilityChange(visible);

	lstResearchTopics.visible(visible && mViewMode == ViewMode::List);
	btnFullTree.visible(visible && mViewMode == ViewMode::Tree);
	btnStartResearch.visible(visible && hasSelectedTech());
	txtTopicDescription.visible(visible && hasSelectedTech());

	if (!visible || !hasSelectedTech())
	{
		btnQueueResearch.visible(false);
		mDraggingTree = false;
	}
	else
	{
		updateSelectedTechDetails();
	}
}


void ResearchReport::onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> /*relative*/)
{
	mLastMousePos = position;

	if (!visible())
	{
		return;
	}

	if (mDraggingTree)
	{
		const auto delta = position - mDragStartMouse;
		if (!mDragMoved && (std::abs(delta.x) + std::abs(delta.y)) > 5)
		{
			mDragMoved = true;
		}
		if (mDragMoved)
		{
			mTreeScrollOffset = mDragStartScroll + delta;
			clampTreeScroll();
		}
		return;
	}

	mMouseHighlightPanel = nullptr;
	for (const auto& panel : mCategoryPanels)
	{
		if (panel.rect.contains(position))
		{
			mMouseHighlightPanel = &panel;
			break;
		}
	}

	if (mViewMode == ViewMode::Tree && mResearchTopicArea.contains(position))
	{
		mHoveredNodeIndex = hitTestTreeNode(position);
	}
	else
	{
		mHoveredNodeIndex = -1;
	}
}


void ResearchReport::onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!visible() ||
		!area().contains(position) ||
		button != NAS2D::MouseButton::Left)
	{
		return;
	}

	if (mCategoryIconArea.contains(position))
	{
		handleMouseDownInCategories(position);
		return;
	}

	if (mViewMode == ViewMode::Tree && mResearchTopicArea.contains(position))
	{
		mDraggingTree = true;
		mDragMoved = false;
		mDragStartMouse = position;
		mDragStartScroll = mTreeScrollOffset;
	}
}


void ResearchReport::onMouseUp(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (button != NAS2D::MouseButton::Left || !mDraggingTree)
	{
		return;
	}

	const bool wasClick = !mDragMoved;
	mDraggingTree = false;
	mDragMoved = false;

	if (!visible() || !wasClick || mViewMode != ViewMode::Tree || !mResearchTopicArea.contains(position))
	{
		return;
	}

	const int hitIdx = hitTestTreeNode(position);
	if (hitIdx < 0)
	{
		return;
	}

	const auto& node = mTreeNodes[static_cast<size_t>(hitIdx)];
	playSoundEffect(SoundEffect::Click);

	if (node.isExternalPortal && mTreeScope == TreeScope::Category)
	{
		const auto catIt = std::ranges::find(mCategoryPanels, node.categoryName, &CategoryPanel::name);
		if (catIt != mCategoryPanels.end())
		{
			selectCategory(*catIt);
			selectTechnology(node.techId, true);
			return;
		}
	}

	selectTechnology(node.techId, false);
}


void ResearchReport::onMouseDoubleClick(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!visible() || button != NAS2D::MouseButton::Left)
	{
		return;
	}

	if (mViewMode == ViewMode::List)
	{
		if (lstResearchTopics.area().contains(position) && hasSelectedTech() && btnStartResearch.enabled())
		{
			const auto& technology = selectedTechnology();
			if (mResearchTracker->activeResearch(technology.labType) &&
				mResearchTracker->activeResearch(technology.labType) != technology.id)
			{
				onQueueResearch();
			}
			else
			{
				onStartResearch();
			}
		}
		return;
	}

	if (mResearchTopicArea.contains(position))
	{
		const int hitIdx = hitTestTreeNode(position);
		if (hitIdx < 0) { return; }
		const auto& node = mTreeNodes[static_cast<size_t>(hitIdx)];
		if (node.isExternalPortal) { return; }

		selectTechnology(node.techId, false);
		const auto& technology = selectedTechnology();
		if (topicStatus(*mResearchTracker, technology) == ResearchTopicListItem::Status::Available)
		{
			if (mResearchTracker->activeResearch(technology.labType) &&
				mResearchTracker->activeResearch(technology.labType) != technology.id)
			{
				onQueueResearch();
			}
			else
			{
				onStartResearch();
			}
		}
	}
}


void ResearchReport::onMouseWheel(NAS2D::Vector<int> scrollAmount)
{
	if (!visible() || mViewMode != ViewMode::Tree || !mResearchTopicArea.contains(mLastMousePos))
	{
		return;
	}

	const int maxOverflowX = std::max(0, mTreeContentSize.x - mResearchTopicArea.size.x);
	const int maxOverflowY = std::max(0, mTreeContentSize.y - mResearchTopicArea.size.y);

	if (scrollAmount.x != 0)
	{
		mTreeScrollOffset.x += scrollAmount.x * 48;
	}

	if (scrollAmount.y != 0)
	{
		if (maxOverflowY > 0)
		{
			mTreeScrollOffset.y += scrollAmount.y * 42;
		}
		else if (maxOverflowX > 0)
		{
			mTreeScrollOffset.x += scrollAmount.y * 48;
		}
	}

	clampTreeScroll();
}


void ResearchReport::handleMouseDownInCategories(NAS2D::Point<int>& position)
{
	for (auto& panel : mCategoryPanels)
	{
		if (panel.rect.contains(position))
		{
			selectCategory(panel);
			return;
		}
	}
}


void ResearchReport::selectCategory(CategoryPanel& category)
{
	for (auto& panel : mCategoryPanels)
	{
		panel.selected = false;
	}

	category.selected = true;
	mSelectedCategory = &category;

	if (mViewMode == ViewMode::Tree && mTreeScope == TreeScope::FullTree)
	{
		scrollToSwimlane(category.name);
		return;
	}

	const int prevSelected = mSelectedTechId;
	resetResearchDetails();
	fillResearchTopicsList();
	rebuildTreeLayout();
	mTreeScrollOffset = {0, 0};
	clampTreeScroll();

	if (prevSelected >= 0 && mTechCatalog && mTechCatalog->categoryName(prevSelected) == category.name)
	{
		selectTechnology(prevSelected, false);
	}
	else
	{
		mSelectedTechId = -1;
	}
}


void ResearchReport::setTopicFilter(TopicFilter filter)
{
	mTopicFilter = filter;
	btnFilterAll.toggle(filter == TopicFilter::All);
	btnFilterAvailable.toggle(filter == TopicFilter::Available);
	btnFilterCompleted.toggle(filter == TopicFilter::Completed);

	const int prevSelected = mSelectedTechId;
	resetResearchDetails();
	fillResearchTopicsList();
	rebuildTreeLayout();

	if (prevSelected >= 0)
	{
		selectTechnology(prevSelected, false);
	}
}


void ResearchReport::onFilterAll()
{
	setTopicFilter(TopicFilter::All);
}


void ResearchReport::onFilterAvailable()
{
	setTopicFilter(TopicFilter::Available);
}


void ResearchReport::onFilterCompleted()
{
	setTopicFilter(TopicFilter::Completed);
}


void ResearchReport::setViewMode(ViewMode mode)
{
	mViewMode = mode;
	btnViewTree.toggle(mode == ViewMode::Tree);
	btnViewList.toggle(mode == ViewMode::List);
	btnFullTree.visible(visible() && mode == ViewMode::Tree);
	lstResearchTopics.visible(visible() && mode == ViewMode::List);
	mHoveredNodeIndex = -1;
	mDraggingTree = false;

	updateLayout();

	if (mode == ViewMode::List && hasSelectedTech())
	{
		mSyncingListSelection = true;
		lstResearchTopics.selectIf([id = mSelectedTechId](const auto& item) { return item.userData == id; });
		mSyncingListSelection = false;
	}
}


void ResearchReport::onViewTree()
{
	setViewMode(ViewMode::Tree);
}


void ResearchReport::onViewList()
{
	setViewMode(ViewMode::List);
}


void ResearchReport::onToggleFullTree()
{
	mTreeScope = btnFullTree.isPressed() ? TreeScope::FullTree : TreeScope::Category;
	mHoveredNodeIndex = -1;
	rebuildTreeLayout();
	mTreeScrollOffset = {0, 0};
	clampTreeScroll();

	if (mTreeScope == TreeScope::FullTree && mSelectedCategory)
	{
		scrollToSwimlane(mSelectedCategory->name);
	}
	else if (hasSelectedTech())
	{
		centerTreeOnTech(mSelectedTechId);
	}
}


void ResearchReport::setIconPositions()
{
	const auto startPoint{mTopicDetailsHeaderArea.startPoint()};

	mLabIconPosition = {startPoint + NAS2D::Vector<int>{0, fontBigBold.height() + SectionPadding.y}};
	mLabTextPosition = {mLabIconPosition + NAS2D::Vector<int>{LabTypeIconSize.x + SectionPadding.x, LabTypeIconSize.y / 2 - fontMedium.height() / 2}};
}


void ResearchReport::setSectionRects()
{
	mCategoryIconArea =
	{
		mCategoryPanels.begin()->rect.startPoint(),
		{
			CategoryIconSize.x,
			mCategoryPanels.rbegin()->rect.endPoint().y - mCategoryPanels.begin()->rect.startPoint().y
		}
	};

	const int stripY = area().position.y + SectionPadding.y + fontBigBold.height() + 6;
	const int stripH = fontMedium.height() * 2 + 16;
	const int filterRowY = stripY + stripH + 10;
	const int listTopY = filterRowY + ViewTreeButtonSize.y + 8;

	mResearchTopicArea =
	{
		{
			area().position.x + MarginSize * 3 + CategoryIconSize.x,
			listTopY
		},
		{
			((area().size.x / 3) * 2) - (MarginSize * 4) - CategoryIconSize.x,
			area().endPoint().y - listTopY - MarginSize
		}
	};

	const int detailCardX = area().position.x + (area().size.x / 3) * 2 + 12;
	const int detailCardW = area().endPoint().x - detailCardX - 12;
	mTopicDetailsHeaderArea =
	{
		{detailCardX + 12, area().position.y + SectionPadding.y},
		{
			std::max(120, detailCardW - 24),
			100
		}
	};

	mTopicDetailsIconPosition =
	{
		mTopicDetailsHeaderArea.position.x,
		mTopicDetailsHeaderArea.crossYPoint().y + SectionPadding.y * 2
	};

	const NAS2D::Point<int> topicDetailStart{mTopicDetailsIconPosition + NAS2D::Vector<int>{0, TopicIconSize.y + SectionPadding.y}};
	mTopicDetailsArea =
	{
		topicDetailStart,
		{
			mTopicDetailsHeaderArea.size.x,
			std::max(40, area().endPoint().y - topicDetailStart.y - SectionPadding.y - 6)
		}
	};
}


void ResearchReport::adjustCategoryIconSpacing()
{
	const int minimumHeight = CategoryIconSize.y * static_cast<int>(mCategoryPanels.size());
	const int maxFitPadding = (mCategoryPanels.size() > 1)
		? std::max(4, ((area().size.y - 20) - minimumHeight) / static_cast<int>(mCategoryPanels.size() - 1))
		: 0;
	const int padding = std::min(12, maxFitPadding);

	for (size_t i = 0; i < mCategoryPanels.size(); ++i)
	{
		const NAS2D::Point<int> point
		{
			area().position.x + MarginSize,
			area().position.y + MarginSize + static_cast<int>(i) * CategoryIconSize.y + static_cast<int>(i) * padding
		};

		mCategoryPanels[i].rect = {point, CategoryIconSize};
	}
}


void ResearchReport::checkForLabAvailability()
{
	mLabsAvailable = {mStructureManager.operationalCount(StructureID::Laboratory), mStructureManager.operationalCount(StructureID::HotLaboratory)};
}


void ResearchReport::processCategories()
{
	for (const auto& category : mTechCatalog->categories())
	{
		const NAS2D::Rectangle<int> sliceRect{getCategorySlice(imageCategoryIcons.size().x, category.name)};
		mCategoryPanels.emplace_back(CategoryPanel{{}, sliceRect, category.name, false});
	}

	std::sort(mCategoryPanels.begin(), mCategoryPanels.end());
}


void ResearchReport::resetCategorySelection()
{
	for (auto& panel : mCategoryPanels)
	{
		panel.selected = false;
	}

	mCategoryPanels.front().selected = true;
	mSelectedCategory = &mCategoryPanels.front();
}


void ResearchReport::fillResearchTopicsList()
{
	if (!mSelectedCategory || !mTechCatalog || !mResearchTracker)
	{
		return;
	}

	std::vector<ResearchTopicListItem> itemsToAdd;
	for (const auto& topic : mTechCatalog->technologiesInCategory(mSelectedCategory->name))
	{
		const auto status = topicStatus(*mResearchTracker, topic);
		if (mTopicFilter == TopicFilter::Available &&
			status != ResearchTopicListItem::Status::Available &&
			status != ResearchTopicListItem::Status::Active)
		{
			continue;
		}
		if (mTopicFilter == TopicFilter::Completed &&
			status != ResearchTopicListItem::Status::Completed)
		{
			continue;
		}

		itemsToAdd.push_back(ResearchTopicListItem{
			reportTheme::cleanTechDisplayName(topic.name),
			topic.id,
			status,
			topic.labType,
			topicProgress(*mResearchTracker, topic.id),
			topic.cost,
			mResearchTracker->queuePosition(topic.id),
		});
	}

	std::sort(itemsToAdd.begin(), itemsToAdd.end());

	for (auto& item : itemsToAdd)
	{
		lstResearchTopics.add(item);
	}
}


void ResearchReport::rebuildTreeLayout()
{
	mTreeNodes.clear();
	mTreeEdges.clear();
	mSwimlanes.clear();
	mTreeContentSize = {0, 0};
	mHoveredNodeIndex = -1;

	if (!mTechCatalog || !mResearchTracker)
	{
		return;
	}

	if (mTreeScope == TreeScope::Category)
	{
		if (!mSelectedCategory)
		{
			return;
		}

		const auto& techs = mTechCatalog->technologiesInCategory(mSelectedCategory->name);
		std::unordered_set<int> inCatIds;
		for (const auto& t : techs)
		{
			inCatIds.insert(t.id);
		}

		// Compute in-category topological tier (cycle-guarded)
		std::unordered_map<int, int> tierMap;
		auto computeTier = [&](int techId) {
			std::unordered_map<int, int> state;
			auto dfs = [&](auto& self, int id) -> int {
				if (const auto it = tierMap.find(id); it != tierMap.end())
				{
					return it->second;
				}
				if (state[id] == 1) { return 0; }
				state[id] = 1;
				int maxParentTier = -1;
				const auto& tech = mTechCatalog->technologyFromId(id);
				for (const int reqId : tech.requiredTechnologies)
				{
					if (inCatIds.contains(reqId))
					{
						maxParentTier = std::max(maxParentTier, self(self, reqId));
					}
				}
				state[id] = 2;
				const int t = maxParentTier + 1;
				tierMap[id] = t;
				return t;
			};
			return dfs(dfs, techId);
		};

		int maxTier = 0;
		std::map<int, std::vector<int>> tierBuckets;
		std::unordered_map<int, std::vector<int>> externalReqsByTech;

		for (const auto& t : techs)
		{
			const int tier = computeTier(t.id);
			maxTier = std::max(maxTier, tier);
			tierBuckets[tier].push_back(t.id);
			std::vector<int> extReqs;
			for (const int reqId : t.requiredTechnologies)
			{
				if (!inCatIds.contains(reqId))
				{
					extReqs.push_back(reqId);
				}
			}
			if (!extReqs.empty())
			{
				externalReqsByTech[t.id] = std::move(extReqs);
			}
		}

		for (auto& [tier, ids] : tierBuckets)
		{
			std::sort(ids.begin(), ids.end());
		}

		// Compute each column's exact stacked height (including docked prereq chips)
		std::map<int, int> colHeights;
		int maxColHeight = NodeSize.y;
		for (const auto& [tier, ids] : tierBuckets)
		{
			int h = 0;
			for (size_t i = 0; i < ids.size(); ++i)
			{
				const int id = ids[i];
				if (const auto it = externalReqsByTech.find(id); it != externalReqsByTech.end())
				{
					h += static_cast<int>(it->second.size()) * (ChipHeight + ChipGap);
				}
				h += NodeSize.y;
				if (i + 1 < ids.size())
				{
					h += RowGap;
				}
			}
			colHeights[tier] = h;
			maxColHeight = std::max(maxColHeight, h);
		}

		// Place in-category nodes and their docked external prerequisite chips directly above each card
		std::unordered_map<int, int> nodeIndexByTech;
		for (const auto& [tier, ids] : tierBuckets)
		{
			const int x = TreePadding.x + tier * (NodeSize.x + ColGap);
			int curY = TreePadding.y + (maxColHeight - colHeights[tier]) / 2;

			for (const int id : ids)
			{
				if (const auto it = externalReqsByTech.find(id); it != externalReqsByTech.end())
				{
					for (const int extId : it->second)
					{
						mTreeNodes.push_back(TreeNode{
							extId,
							{{x, curY}, {NodeSize.x, ChipHeight}},
							tier,
							0,
							true,
							id,
							mTechCatalog->categoryName(extId),
						});
						curY += ChipHeight + ChipGap;
					}
				}

				const int idx = static_cast<int>(mTreeNodes.size());
				mTreeNodes.push_back(TreeNode{
					id,
					{{x, curY}, NodeSize},
					tier,
					0,
					false,
					-1,
					mSelectedCategory->name,
				});
				nodeIndexByTech[id] = idx;
				curY += NodeSize.y + RowGap;
			}
		}

		// Build in-category edges only (external prereqs are docked right onto their owner card!)
		for (const auto& t : techs)
		{
			const int toIdx = nodeIndexByTech[t.id];
			for (const int reqId : t.requiredTechnologies)
			{
				if (!inCatIds.contains(reqId))
				{
					continue;
				}
				const auto it = nodeIndexByTech.find(reqId);
				if (it != nodeIndexByTech.end())
				{
					mTreeEdges.push_back(TreeEdge{
						it->second,
						toIdx,
						reqId,
						t.id,
						false,
					});
				}
			}
		}

		mTreeContentSize = {
			TreePadding.x * 2 + (maxTier + 1) * NodeSize.x + maxTier * ColGap,
			TreePadding.y * 2 + maxColHeight + TreeLegendReserveH,
		};
		return;
	}

	// FullTree mode: 6 horizontal category swimlanes, global topological tiers
	std::unordered_map<int, int> tierMap;
	std::unordered_map<int, int> visitState;
	auto dfsTier = [&](auto& self, int id) -> int {
		if (const auto it = tierMap.find(id); it != tierMap.end())
		{
			return it->second;
		}
		if (visitState[id] == 1) { return 0; }
		visitState[id] = 1;
		int maxParentTier = -1;
		const auto& tech = mTechCatalog->technologyFromId(id);
		for (const int reqId : tech.requiredTechnologies)
		{
			maxParentTier = std::max(maxParentTier, self(self, reqId));
		}
		visitState[id] = 2;
		const int t = maxParentTier + 1;
		tierMap[id] = t;
		return t;
	};

	int globalMaxTier = 0;
	for (const auto& panel : mCategoryPanels)
	{
		for (const auto& t : mTechCatalog->technologiesInCategory(panel.name))
		{
			globalMaxTier = std::max(globalMaxTier, dfsTier(dfsTier, t.id));
		}
	}

	std::unordered_map<int, int> nodeIndexByTech;
	int curY = TreePadding.y;

	for (size_t laneIdx = 0; laneIdx < mCategoryPanels.size(); ++laneIdx)
	{
		const auto& catName = mCategoryPanels[laneIdx].name;
		std::map<int, std::vector<int>> laneBuckets;
		int maxSubRows = 1;

		for (const auto& t : mTechCatalog->technologiesInCategory(catName))
		{
			laneBuckets[tierMap[t.id]].push_back(t.id);
		}
		for (auto& [tier, ids] : laneBuckets)
		{
			std::sort(ids.begin(), ids.end());
			maxSubRows = std::max(maxSubRows, static_cast<int>(ids.size()));
		}

		const int laneContentH = maxSubRows * NodeSize.y + std::max(0, maxSubRows - 1) * RowGap;
		const int laneTotalH = LaneHeaderH + laneContentH + LaneBottomPad;
		mSwimlanes.push_back(SwimlaneHeader{catName, curY, laneTotalH});

		for (const auto& [tier, ids] : laneBuckets)
		{
			const int x = TreePadding.x + tier * (NodeSize.x + ColGap);
			for (size_t r = 0; r < ids.size(); ++r)
			{
				const int id = ids[r];
				const int y = curY + LaneHeaderH + static_cast<int>(r) * (NodeSize.y + RowGap);
				const int idx = static_cast<int>(mTreeNodes.size());
				mTreeNodes.push_back(TreeNode{
					id,
					{{x, y}, NodeSize},
					tier,
					static_cast<int>(laneIdx),
					false,
					-1,
					catName,
				});
				nodeIndexByTech[id] = idx;
			}
		}

		curY += laneTotalH + 8;
	}

	for (const auto& panel : mCategoryPanels)
	{
		for (const auto& t : mTechCatalog->technologiesInCategory(panel.name))
		{
			const int toIdx = nodeIndexByTech[t.id];
			for (const int reqId : t.requiredTechnologies)
			{
				const auto it = nodeIndexByTech.find(reqId);
				if (it != nodeIndexByTech.end())
				{
					mTreeEdges.push_back(TreeEdge{
						it->second,
						toIdx,
						reqId,
						t.id,
						mTechCatalog->categoryName(reqId) != panel.name,
					});
				}
			}
		}
	}

	mTreeContentSize = {
		TreePadding.x * 2 + (globalMaxTier + 1) * NodeSize.x + globalMaxTier * ColGap,
		curY + TreePadding.y + TreeLegendReserveH,
	};
}


void ResearchReport::clampTreeScroll()
{
	const int minX = std::min(0, mResearchTopicArea.size.x - mTreeContentSize.x);
	const int minY = std::min(0, mResearchTopicArea.size.y - mTreeContentSize.y);
	mTreeScrollOffset.x = std::clamp(mTreeScrollOffset.x, minX, 0);
	mTreeScrollOffset.y = std::clamp(mTreeScrollOffset.y, minY, 0);
}


void ResearchReport::centerTreeOnTech(int techId)
{
	for (const auto& node : mTreeNodes)
	{
		if (node.techId == techId && !node.isExternalPortal)
		{
			const int centerX = node.rect.position.x + node.rect.size.x / 2;
			const int centerY = node.rect.position.y + node.rect.size.y / 2;
			mTreeScrollOffset.x = mResearchTopicArea.size.x / 2 - centerX;
			mTreeScrollOffset.y = mResearchTopicArea.size.y / 2 - centerY;
			clampTreeScroll();
			return;
		}
	}
}


void ResearchReport::scrollToSwimlane(const std::string& categoryName)
{
	for (const auto& lane : mSwimlanes)
	{
		if (lane.categoryName == categoryName)
		{
			mTreeScrollOffset.y = -lane.y + 8;
			clampTreeScroll();
			return;
		}
	}
}


int ResearchReport::hitTestTreeNode(NAS2D::Point<int> screenPos) const
{
	const auto origin = mResearchTopicArea.position + mTreeScrollOffset;
	const auto local = screenPos - origin;
	for (size_t i = 0; i < mTreeNodes.size(); ++i)
	{
		if (mTreeNodes[i].rect.contains(NAS2D::Point<int>{local.x, local.y}))
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}


void ResearchReport::resetResearchDetails()
{
	lstResearchTopics.clear();
	txtTopicDescription.text("");
	txtTopicDescription.visible(false);
	btnStartResearch.visible(false);
	btnQueueResearch.visible(false);
}


bool ResearchReport::hasSelectedTech() const
{
	return mSelectedTechId >= 0 && mTechCatalog != nullptr;
}


const Technology& ResearchReport::selectedTechnology() const
{
	return mTechCatalog->technologyFromId(mSelectedTechId);
}


void ResearchReport::selectTechnology(int techId, bool centerInTree)
{
	mSelectedTechId = techId;
	if (mViewMode == ViewMode::List)
	{
		mSyncingListSelection = true;
		lstResearchTopics.selectIf([techId](const auto& item) { return item.userData == techId; });
		mSyncingListSelection = false;
	}
	updateSelectedTechDetails();
	if (centerInTree && mViewMode == ViewMode::Tree)
	{
		centerTreeOnTech(techId);
	}
}


void ResearchReport::updateSelectedTechDetails()
{
	txtTopicDescription.text("");
	const bool showDetails = visible() && hasSelectedTech();
	txtTopicDescription.visible(showDetails);
	btnStartResearch.visible(showDetails);

	if (!hasSelectedTech())
	{
		btnQueueResearch.visible(false);
		return;
	}

	const auto& technology = selectedTechnology();
	std::string description = technology.description;

	if (!technology.requiredTechnologies.empty())
	{
		if (!description.empty()) { description += "\n\n"; }
		description += "Prerequisites:";
		for (const int reqId : technology.requiredTechnologies)
		{
			const bool done = mResearchTracker->isCompleted(reqId);
			const auto& reqName = reportTheme::cleanTechDisplayName(mTechCatalog->technologyFromId(reqId).name);
			const auto& reqCategory = mTechCatalog->categoryName(reqId);
			description += "\n- " + reqName + " (" + reqCategory + ")" + (done ? " [Done]" : " [Needed]");
		}
	}

	const auto effectsSummary = ResearchEffects::describeTechnologyEffects(technology);
	if (!effectsSummary.empty())
	{
		if (!description.empty()) { description += "\n\n"; }
		description += effectsSummary;
	}
	txtTopicDescription.text(description);

	mTopicDetailsIconUV = getIconTextureCoords(technology);
	updateStartResearchButton(technology);
	updateInProgressToolTip(technology);
	mToolTip.add(mTooltipLabType, technology.labType == LabType::Hot ? constants::ToolTipHotLab : constants::ToolTipStandardLab);
}


void ResearchReport::handleTopicChanged()
{
	if (mSyncingListSelection)
	{
		return;
	}

	if (!lstResearchTopics.isItemSelected())
	{
		mSelectedTechId = -1;
		updateSelectedTechDetails();
		return;
	}

	mSelectedTechId = lstResearchTopics.selected().userData;
	updateSelectedTechDetails();
}


void ResearchReport::onStartResearch()
{
	if (!hasSelectedTech())
	{
		return;
	}

	const auto& technology = selectedTechnology();
	if (mResearchTracker->isCompleted(technology.id) || !mResearchTracker->prerequisitesMet(technology))
	{
		return;
	}

	mResearchTracker->setActiveResearch(technology);
	playSoundEffect(SoundEffect::Click);

	const int techId = technology.id;
	resetResearchDetails();
	fillResearchTopicsList();
	selectTechnology(techId, false);
}


void ResearchReport::onQueueResearch()
{
	if (!hasSelectedTech())
	{
		return;
	}

	const auto& technology = selectedTechnology();
	if (mResearchTracker->isCompleted(technology.id) || !mResearchTracker->prerequisitesMet(technology))
	{
		return;
	}

	if (mResearchTracker->isQueued(technology.id))
	{
		mResearchTracker->unqueueResearch(technology.id);
	}
	else
	{
		mResearchTracker->queueResearch(technology);
	}
	playSoundEffect(SoundEffect::Click);

	const int techId = technology.id;
	resetResearchDetails();
	fillResearchTopicsList();
	selectTechnology(techId, false);
}


void ResearchReport::updateStartResearchButton(const Technology& technology)
{
	const auto status = topicStatus(*mResearchTracker, technology);
	switch (status)
	{
	case ResearchTopicListItem::Status::Completed:
		btnStartResearch.text("Completed");
		btnStartResearch.enabled(false);
		btnQueueResearch.visible(false);
		break;
	case ResearchTopicListItem::Status::Active:
		btnStartResearch.text("Researching");
		btnStartResearch.enabled(false);
		btnQueueResearch.visible(false);
		break;
	case ResearchTopicListItem::Status::Locked:
		btnStartResearch.text("Locked");
		btnStartResearch.enabled(false);
		btnQueueResearch.visible(false);
		break;
	case ResearchTopicListItem::Status::Available:
		if (mResearchTracker->activeResearch(technology.labType))
		{
			btnStartResearch.text("Switch Now");
			btnStartResearch.enabled(true);
			const int qPos = mResearchTracker->queuePosition(technology.id);
			btnQueueResearch.text(qPos > 0 ? ("Unqueue #" + std::to_string(qPos)) : "Queue Next");
			btnQueueResearch.enabled(true);
			btnQueueResearch.visible(visible());
		}
		else
		{
			btnStartResearch.text(constants::ResearchReportStartResearch);
			btnStartResearch.enabled(true);
			btnQueueResearch.visible(false);
		}
		break;
	}
}


void ResearchReport::updateInProgressToolTip(const Technology& technology)
{
	const auto isActive = isActiveResearch(*mResearchTracker, technology);
	mTooltipInProgress.area(isActive ? NAS2D::Rectangle<int>{mTopicInProgressIconPosition, TopicInProgressIconRect.size} : NAS2D::Rectangle<int>{});
}


void ResearchReport::drawCategories(NAS2D::Renderer& renderer) const
{
	const auto& badgeFont = Control::getDefaultFont();
	const auto activeStd = mResearchTracker ? mResearchTracker->activeResearch(LabType::Standard) : std::nullopt;
	const auto activeHot = mResearchTracker ? mResearchTracker->activeResearch(LabType::Hot) : std::nullopt;

	for (const auto& panel : mCategoryPanels)
	{
		const auto panelRect = NAS2D::Rectangle<int>::Create(
			panel.rect.position - CategorySelectorPadding,
			panel.rect.endPoint() + CategorySelectorPadding);

		if (panel.selected)
		{
			renderer.drawBoxFilled(panelRect, reportTheme::TabActiveBg);
			renderer.drawBox(panelRect, reportTheme::AccentCyan);
		}
		else if (&panel == mMouseHighlightPanel)
		{
			renderer.drawBoxFilled(panelRect, reportTheme::TabHoverBg);
			renderer.drawBox(panelRect, reportTheme::CardBorder);
		}

		renderer.drawSubImage(imageCategoryIcons, panel.rect.position, panel.imageSlice);

		if (mTechCatalog && mResearchTracker)
		{
			int completedCount = 0;
			int totalCount = 0;
			bool hasActive = false;
			for (const auto& topic : mTechCatalog->technologiesInCategory(panel.name))
			{
				++totalCount;
				if (mResearchTracker->isCompleted(topic.id))
				{
					++completedCount;
				}
				if ((activeStd && *activeStd == topic.id) || (activeHot && *activeHot == topic.id))
				{
					hasActive = true;
				}
			}

			if (totalCount > 0)
			{
				const std::string badgeText = std::to_string(completedCount) + "/" + std::to_string(totalCount);
				const NAS2D::Vector<int> badgeSize{badgeFont.width(badgeText) + 6, badgeFont.height() + 2};
				const NAS2D::Rectangle<int> badgeRect{
					{panel.rect.endPoint().x - badgeSize.x, panel.rect.endPoint().y - badgeSize.y},
					badgeSize
				};
				renderer.drawBoxFilled(badgeRect, NAS2D::Color{16, 22, 32, 235});
				renderer.drawBox(badgeRect, panel.selected ? reportTheme::AccentCyan : NAS2D::Color{64, 140, 170});
				renderer.drawText(badgeFont, badgeText, badgeRect.position + NAS2D::Vector<int>{3, 1}, reportTheme::TextPrimary);
			}

			if (hasActive)
			{
				const NAS2D::Rectangle<int> activeDot{{panel.rect.endPoint().x - 10, panel.rect.position.y + 2}, {8, 8}};
				renderer.drawBoxFilled(activeDot, StatusActiveColor);
			}
		}
	}
}


void ResearchReport::drawCategoryHeader(NAS2D::Renderer& renderer) const
{
	const std::string header = (mViewMode == ViewMode::Tree && mTreeScope == TreeScope::FullTree)
		? "All Colony Technologies"
		: mSelectedCategory->name;
	renderer.drawText(fontBigBold, header, mCategoryHeaderTextPosition, reportTheme::TextPrimary);
}


void ResearchReport::drawActiveLabsStrip(NAS2D::Renderer& renderer) const
{
	if (!mTechCatalog || !mResearchTracker)
	{
		return;
	}

	const int cardW = std::max(240, mResearchTopicArea.size.x);
	const int cardH = fontMedium.height() * 2 + 16;
	const NAS2D::Rectangle<int> stripRect{{mResearchTopicArea.position.x, mActiveLabsStripPosition.y - 7}, {cardW, cardH}};
	reportTheme::drawPanelBox(renderer, stripRect);
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{stripRect.position, {3, stripRect.size.y}}, reportTheme::AccentCyan);

	int stdPts = 0;
	int hotPts = 0;
	for (const auto* lab : mStructureManager.getStructures<ResearchFacility>())
	{
		stdPts += lab->regularResearchProduced();
		hotPts += lab->hotResearchProduced();
	}
	const float speedBonus = computeResearchEffects(*mTechCatalog, *mResearchTracker).researchSpeedBonus;
	if (speedBonus > 0.0f)
	{
		if (stdPts > 0) { stdPts = std::max(stdPts + 1, static_cast<int>(std::lround(static_cast<float>(stdPts) * (1.0f + speedBonus)))); }
		if (hotPts > 0) { hotPts = std::max(hotPts + 1, static_cast<int>(std::lround(static_cast<float>(hotPts) * (1.0f + speedBonus)))); }
	}

	const auto stdLine = formatActiveLabSummary("Standard Labs", mLabsAvailable.standard, stdPts, LabType::Standard, *mTechCatalog, *mResearchTracker);
	const auto hotLine = formatActiveLabSummary("Hot Labs", mLabsAvailable.hot, hotPts, LabType::Hot, *mTechCatalog, *mResearchTracker);

	const auto stdColor = mResearchTracker->activeResearch(LabType::Standard)
		? StatusActiveColor
		: (!hasRemainingTechsForLab(*mTechCatalog, *mResearchTracker, LabType::Standard) ? NAS2D::Color{82, 224, 146} : reportTheme::TextSecondary);
	const auto hotColor = mResearchTracker->activeResearch(LabType::Hot)
		? StatusActiveColor
		: (!hasRemainingTechsForLab(*mTechCatalog, *mResearchTracker, LabType::Hot) ? NAS2D::Color{82, 224, 146} : reportTheme::TextSecondary);

	renderer.drawText(fontMedium, stdLine, mActiveLabsStripPosition, stdColor);
	renderer.drawText(fontMedium, hotLine, mActiveLabsStripPosition + NAS2D::Vector<int>{0, fontMedium.height() + 2}, hotColor);
}


void ResearchReport::drawVerticalSectionSpacer(NAS2D::Renderer& renderer, const int startX) const
{
	const NAS2D::Point<int> start{startX, area().position.y + SectionPadding.y};
	const NAS2D::Point<int> end{startX, area().position.y + area().size.y - SectionPadding.y};
	renderer.drawLine(start, end, reportTheme::DividerColor);
}


void ResearchReport::drawTechTree(NAS2D::Renderer& renderer) const
{
	if (!mTechCatalog || !mResearchTracker)
	{
		return;
	}

	// Canvas backdrop & frame
	renderer.drawBoxFilled(mResearchTopicArea, TreeBgColor);
	renderer.drawBox(mResearchTopicArea, reportTheme::CardBorder);

	const auto clip = mResearchTopicArea.inset(1);
	renderer.clipRect(clip.to<float>());

	// Subtle technical background grid
	const int gridStep = 40;
	const int offX = ((mTreeScrollOffset.x % gridStep) + gridStep) % gridStep;
	const int offY = ((mTreeScrollOffset.y % gridStep) + gridStep) % gridStep;
	for (int gy = clip.position.y + offY; gy < clip.endPoint().y; gy += gridStep)
	{
		for (int gx = clip.position.x + offX; gx < clip.endPoint().x; gx += gridStep)
		{
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{gx, gy}, {2, 2}}, TreeGridDotColor);
		}
	}

	const auto origin = mResearchTopicArea.position + mTreeScrollOffset;
	const auto& smallFont = Control::getDefaultFont();

	// Swimlane backgrounds in FullTree mode
	if (mTreeScope == TreeScope::FullTree)
	{
		const int laneWidth = std::max(mResearchTopicArea.size.x, mTreeContentSize.x) - 12;
		for (size_t i = 0; i < mSwimlanes.size(); ++i)
		{
			const auto& lane = mSwimlanes[i];
			const int sy = origin.y + lane.y;
			if (sy + lane.height < clip.position.y || sy > clip.endPoint().y)
			{
				continue;
			}
			const auto accent = categoryAccentColor(lane.categoryName);
			const NAS2D::Color bandBg = (i % 2 == 0) ? NAS2D::Color{15, 23, 35, 195} : NAS2D::Color{12, 18, 29, 175};
			const NAS2D::Rectangle<int> bandRect{{origin.x + 6, sy}, {laneWidth, lane.height}};
			renderer.drawBoxFilled(bandRect, bandBg);
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{bandRect.position, {3, bandRect.size.y}}, accent);
			renderer.drawLine(
				NAS2D::Point<int>{bandRect.position.x, bandRect.position.y + LaneHeaderH - 4},
				NAS2D::Point<int>{bandRect.endPoint().x, bandRect.position.y + LaneHeaderH - 4},
				NAS2D::Color{30, 44, 64});

			int doneCount = 0;
			int totalCount = 0;
			for (const auto& t : mTechCatalog->technologiesInCategory(lane.categoryName))
			{
				++totalCount;
				if (mResearchTracker->isCompleted(t.id)) { ++doneCount; }
			}
			const std::string laneLabel = lane.categoryName + "  (" + std::to_string(doneCount) + "/" + std::to_string(totalCount) + ")";
			renderer.drawText(fontMediumBold, laneLabel, NAS2D::Point<int>{mResearchTopicArea.position.x + 16, sy + 4}, accent);
		}
	}

	// Compute highlighted dependency chain for hovered or selected tech
	const int focusTechId = (mHoveredNodeIndex >= 0 && mHoveredNodeIndex < static_cast<int>(mTreeNodes.size()))
		? mTreeNodes[static_cast<size_t>(mHoveredNodeIndex)].techId
		: mSelectedTechId;

	std::unordered_set<int> ancestorIds;
	std::unordered_set<int> childIds;
	if (focusTechId >= 0)
	{
		std::vector<int> stack;
		stack.push_back(focusTechId);
		while (!stack.empty())
		{
			const int cur = stack.back();
			stack.pop_back();
			const auto& t = mTechCatalog->technologyFromId(cur);
			for (const int reqId : t.requiredTechnologies)
			{
				if (!ancestorIds.contains(reqId))
				{
					ancestorIds.insert(reqId);
					stack.push_back(reqId);
				}
			}
		}

		for (const auto& edge : mTreeEdges)
		{
			if (edge.fromTechId == focusTechId)
			{
				childIds.insert(edge.toTechId);
			}
		}
	}

	// Screen-space obstacle rects for clean multi-column edge routing
	std::vector<NAS2D::Rectangle<int>> obstacles;
	obstacles.reserve(mTreeNodes.size());
	for (const auto& n : mTreeNodes)
	{
		obstacles.push_back(NAS2D::Rectangle<int>{{origin.x + n.rect.position.x, origin.y + n.rect.position.y}, n.rect.size});
	}

	// Pass 1: non-highlighted edges
	for (size_t i = 0; i < mTreeEdges.size(); ++i)
	{
		const auto& edge = mTreeEdges[i];
		const bool isUpstream = (focusTechId >= 0) && (edge.toTechId == focusTechId || (ancestorIds.contains(edge.toTechId) && ancestorIds.contains(edge.fromTechId)));
		const bool isDownstream = (focusTechId >= 0) && (edge.fromTechId == focusTechId);
		if (isUpstream || isDownstream)
		{
			continue;
		}
		const auto& fromRect = mTreeNodes[static_cast<size_t>(edge.fromNodeIndex)].rect;
		const auto& toRect = mTreeNodes[static_cast<size_t>(edge.toNodeIndex)].rect;
		const NAS2D::Point<int> p1{origin.x + fromRect.endPoint().x, origin.y + fromRect.position.y + fromRect.size.y / 2};
		const NAS2D::Point<int> p2{origin.x + toRect.position.x, origin.y + toRect.position.y + toRect.size.y / 2};
		const bool done = mResearchTracker->isCompleted(edge.fromTechId);
		const int stagger = (static_cast<int>(i % 5) - 2) * 2;
		const auto col = (focusTechId >= 0) ? EdgeVeryDim : (done ? EdgeDimDone : EdgeDimLocked);
		drawSteppedEdge(renderer, p1, p2, stagger, col, false, obstacles, edge.fromNodeIndex, edge.toNodeIndex);
	}

	// Pass 2: highlighted edges on top
	if (focusTechId >= 0)
	{
		for (size_t i = 0; i < mTreeEdges.size(); ++i)
		{
			const auto& edge = mTreeEdges[i];
			const bool isUpstream = (edge.toTechId == focusTechId || (ancestorIds.contains(edge.toTechId) && ancestorIds.contains(edge.fromTechId)));
			const bool isDownstream = (edge.fromTechId == focusTechId);
			if (!isUpstream && !isDownstream)
			{
				continue;
			}
			const auto& fromRect = mTreeNodes[static_cast<size_t>(edge.fromNodeIndex)].rect;
			const auto& toRect = mTreeNodes[static_cast<size_t>(edge.toNodeIndex)].rect;
			const NAS2D::Point<int> p1{origin.x + fromRect.endPoint().x, origin.y + fromRect.position.y + fromRect.size.y / 2};
			const NAS2D::Point<int> p2{origin.x + toRect.position.x, origin.y + toRect.position.y + toRect.size.y / 2};
			const int stagger = (static_cast<int>(i % 5) - 2) * 2;
			NAS2D::Color col = StatusActiveColor;
			if (isUpstream)
			{
				col = mResearchTracker->isCompleted(edge.fromTechId) ? StatusCompletedColor : StatusQueuedColor;
			}
			drawSteppedEdge(renderer, p1, p2, stagger, col, true, obstacles, edge.fromNodeIndex, edge.toNodeIndex);
		}
	}

	// Draw nodes
	for (size_t i = 0; i < mTreeNodes.size(); ++i)
	{
		const auto& node = mTreeNodes[i];
		const NAS2D::Rectangle<int> rect{{origin.x + node.rect.position.x, origin.y + node.rect.position.y}, node.rect.size};
		if (rect.endPoint().x < clip.position.x || rect.position.x > clip.endPoint().x ||
			rect.endPoint().y < clip.position.y || rect.position.y > clip.endPoint().y)
		{
			continue;
		}

		const auto& tech = mTechCatalog->technologyFromId(node.techId);
		const auto status = topicStatus(*mResearchTracker, tech);
		const bool isHovered = (static_cast<int>(i) == mHoveredNodeIndex);
		const bool isSelected = (node.techId == mSelectedTechId);
		const bool isAncestor = ancestorIds.contains(node.techId);
		const bool isChild = childIds.contains(node.techId);

		if (node.isExternalPortal)
		{
			const bool done = (status == ResearchTopicListItem::Status::Completed);
			const bool ownerFocused = (focusTechId >= 0 && node.parentTechId == focusTechId);
			const auto catCol = categoryAccentColor(node.categoryName);
			const NAS2D::Color bg = done ? NAS2D::Color{18, 36, 30, 240} : NAS2D::Color{22, 28, 42, 240};
			const NAS2D::Color border = isHovered
				? NAS2D::Color::White
				: ownerFocused
					? (done ? StatusCompletedColor : StatusQueuedColor)
					: (done ? NAS2D::Color{56, 152, 102} : NAS2D::Color{60, 76, 102});

			renderer.drawBoxFilled(rect, bg);
			renderer.drawBox(rect, border);
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{rect.position, {3, rect.size.y}}, done ? StatusCompletedColor : catCol);

			const int chipY = rect.position.y + (rect.size.y - smallFont.height()) / 2;
			const std::string tag = "<" + shortCategoryTag(node.categoryName);
			renderer.drawText(smallFont, tag, NAS2D::Point<int>{rect.position.x + 6, chipY}, catCol);
			const int tagW = smallFont.width(tag);
			const std::string badge = done ? "OK" : "!";
			const int badgeW = smallFont.width(badge);
			renderer.drawText(smallFont, badge, NAS2D::Point<int>{rect.endPoint().x - badgeW - 5, chipY}, done ? StatusCompletedColor : StatusQueuedColor);

			const int nameX = rect.position.x + 6 + tagW + 5;
			const int nameMaxW = std::max(24, rect.endPoint().x - badgeW - 9 - nameX);
			const std::string clean = truncateText(smallFont, reportTheme::cleanTechDisplayName(tech.name), nameMaxW);
			renderer.drawText(smallFont, clean, NAS2D::Point<int>{nameX, chipY}, done ? reportTheme::TextPrimary : reportTheme::TextSecondary);

			// Short 2px connector tick joining chip directly into its owner card or next chip below
			const int tickX = rect.position.x + 18;
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{tickX, rect.endPoint().y}, {2, ChipGap}}, done ? StatusCompletedColor : catCol);
			continue;
		}

		// Filter dimming (keep tree intact, spotlight matches)
		bool dimmed = false;
		if (mTopicFilter == TopicFilter::Available &&
			status != ResearchTopicListItem::Status::Available &&
			status != ResearchTopicListItem::Status::Active)
		{
			dimmed = true;
		}
		if (mTopicFilter == TopicFilter::Completed && status != ResearchTopicListItem::Status::Completed)
		{
			dimmed = true;
		}

		const int qPos = mResearchTracker->queuePosition(tech.id);
		const bool isQueued = (status == ResearchTopicListItem::Status::Available && qPos > 0);
		const int prog = (status == ResearchTopicListItem::Status::Completed) ? tech.cost : topicProgress(*mResearchTracker, tech.id);

		NAS2D::Color bg{20, 28, 40, 245};
		NAS2D::Color border{56, 72, 94};
		if (status == ResearchTopicListItem::Status::Completed)
		{
			bg = NAS2D::Color{17, 36, 30, 245};
			border = NAS2D::Color{66, 178, 118};
		}
		else if (status == ResearchTopicListItem::Status::Active)
		{
			bg = NAS2D::Color{18, 42, 58, 250};
			border = StatusActiveColor;
		}
		else if (isQueued)
		{
			bg = NAS2D::Color{40, 34, 18, 245};
			border = StatusQueuedColor;
		}
		else if (status == ResearchTopicListItem::Status::Available)
		{
			bg = NAS2D::Color{24, 34, 49, 245};
			border = NAS2D::Color{132, 162, 192};
		}

		if (dimmed && !isSelected && !isHovered && !isAncestor && !isChild)
		{
			bg = NAS2D::Color{14, 19, 28, 210};
			border = NAS2D::Color{36, 46, 62};
		}
		else if (isAncestor && !isSelected)
		{
			border = (status == ResearchTopicListItem::Status::Completed) ? StatusCompletedColor : StatusQueuedColor;
		}
		else if (isChild && !isSelected)
		{
			border = StatusActiveColor;
		}

		if (isSelected)
		{
			renderer.drawBox(rect.inset(-1), StatusActiveColor);
			border = NAS2D::Color::White;
		}
		else if (isHovered)
		{
			border = NAS2D::Color{190, 232, 255};
		}

		renderer.drawBoxFilled(rect, bg);
		renderer.drawBox(rect, border);

		// Mini 36x36 sci-fi icon
		const NAS2D::Point<int> iconPos{rect.position.x + 6, rect.position.y + (rect.size.y - 4 - MiniTopicIconSize.y) / 2};
		renderer.drawSubImage(imageTopicMiniIcons, iconPos, getMiniIconSlice(tech.id));
		renderer.drawBox(NAS2D::Rectangle<int>{iconPos, MiniTopicIconSize}, NAS2D::Color{44, 64, 88});

		// Title (up to 2 crisp lines with generous gap above metadata footer)
		const int textX = iconPos.x + MiniTopicIconSize.x + 6;
		const int textW = rect.endPoint().x - textX - 5;
		const auto cleanName = reportTheme::cleanTechDisplayName(tech.name);
		const auto [line1, line2] = wrapTwoLines(smallFont, cleanName, textW);
		const NAS2D::Color titleColor = dimmed ? reportTheme::TextMuted : reportTheme::TextPrimary;
		const int lineStep = smallFont.height() - 2;
		renderer.drawText(smallFont, line1, NAS2D::Point<int>{textX, rect.position.y + 4}, titleColor);
		if (!line2.empty())
		{
			renderer.drawText(smallFont, line2, NAS2D::Point<int>{textX, rect.position.y + 4 + lineStep}, titleColor);
		}

		// Bottom metadata row
		const int metaY = rect.endPoint().y - smallFont.height() - 5;
		const bool isHot = (tech.labType == LabType::Hot);
		const std::string labTag = isHot ? "HOT" : "STD";
		const NAS2D::Color labCol = isHot ? StatusQueuedColor : StatusActiveColor;
		renderer.drawText(smallFont, labTag, NAS2D::Point<int>{textX, metaY}, dimmed ? reportTheme::TextMuted : labCol);

		std::string statStr;
		NAS2D::Color statCol = reportTheme::TextSecondary;
		if (status == ResearchTopicListItem::Status::Completed)
		{
			statStr = "DONE";
			statCol = StatusCompletedColor;
		}
		else if (status == ResearchTopicListItem::Status::Active)
		{
			statStr = std::to_string(prog) + "/" + std::to_string(tech.cost);
			statCol = StatusActiveColor;
		}
		else if (isQueued)
		{
			statStr = "Q#" + std::to_string(qPos);
			statCol = StatusQueuedColor;
		}
		else
		{
			statStr = (prog > 0) ? (std::to_string(prog) + "/" + std::to_string(tech.cost)) : (std::to_string(tech.cost) + "pt");
			statCol = (status == ResearchTopicListItem::Status::Available) ? reportTheme::TextSecondary : reportTheme::TextMuted;
		}
		renderer.drawText(smallFont, statStr, NAS2D::Point<int>{rect.endPoint().x - smallFont.width(statStr) - 6, metaY}, dimmed ? reportTheme::TextMuted : statCol);

		// Bottom 3px progress strip
		const NAS2D::Rectangle<int> trackRect{{rect.position.x + 1, rect.endPoint().y - 4}, {rect.size.x - 2, 3}};
		renderer.drawBoxFilled(trackRect, NAS2D::Color{12, 18, 26});
		if (tech.cost > 0 && prog > 0)
		{
			const float frac = std::clamp(static_cast<float>(prog) / static_cast<float>(tech.cost), 0.0f, 1.0f);
			const int fillW = std::max(2, static_cast<int>(std::lround(static_cast<float>(trackRect.size.x) * frac)));
			const NAS2D::Color fillCol = (status == ResearchTopicListItem::Status::Completed) ? StatusCompletedColor : StatusActiveColor;
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{trackRect.position, {fillW, trackRect.size.y}}, fillCol);
		}
	}

	renderer.clipRectClear();

	// Compact bottom legend bar
	const int legH = 22;
	const NAS2D::Rectangle<int> legRect{{mResearchTopicArea.position.x + 1, mResearchTopicArea.endPoint().y - legH - 1}, {mResearchTopicArea.size.x - 2, legH}};
	renderer.drawBoxFilled(legRect, NAS2D::Color{10, 15, 24, 225});
	renderer.drawLine(legRect.position, NAS2D::Point<int>{legRect.endPoint().x, legRect.position.y}, reportTheme::DividerColor);

	// Sleek visual scrollbars when tree overflows the viewport
	if (mTreeContentSize.x > mResearchTopicArea.size.x)
	{
		const int barH = 5;
		const int trackW = mResearchTopicArea.size.x - 10;
		const int trackX = mResearchTopicArea.position.x + 5;
		const int trackY = legRect.position.y - barH - 2;
		const int overflowX = mTreeContentSize.x - mResearchTopicArea.size.x;
		const int thumbW = std::max(28, trackW * mResearchTopicArea.size.x / mTreeContentSize.x);
		const int travelW = std::max(1, trackW - thumbW);
		const int thumbX = trackX + ((-mTreeScrollOffset.x) * travelW / std::max(1, overflowX));
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{trackX, trackY}, {trackW, barH}}, NAS2D::Color{16, 24, 36, 220});
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{thumbX, trackY}, {thumbW, barH}}, NAS2D::Color{64, 175, 210, 225});
	}
	if (mTreeContentSize.y > mResearchTopicArea.size.y)
	{
		const int barW = 5;
		const int trackH = mResearchTopicArea.size.y - legH - 12;
		const int trackX = mResearchTopicArea.endPoint().x - barW - 2;
		const int trackY = mResearchTopicArea.position.y + 4;
		const int overflowY = mTreeContentSize.y - mResearchTopicArea.size.y;
		const int thumbH = std::max(28, trackH * mResearchTopicArea.size.y / mTreeContentSize.y);
		const int travelH = std::max(1, trackH - thumbH);
		const int thumbY = trackY + ((-mTreeScrollOffset.y) * travelH / std::max(1, overflowY));
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{trackX, trackY}, {barW, trackH}}, NAS2D::Color{16, 24, 36, 220});
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{trackX, thumbY}, {barW, thumbH}}, NAS2D::Color{64, 175, 210, 225});
	}

	int lx = legRect.position.x + 10;
	const int ly = legRect.position.y + (legH - smallFont.height()) / 2;
	auto drawLegItem = [&](const char* label, NAS2D::Color col) {
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{lx, ly + smallFont.height() / 2 - 3}, {6, 6}}, col);
		lx += 10;
		renderer.drawText(smallFont, label, NAS2D::Point<int>{lx, ly}, reportTheme::TextSecondary);
		lx += smallFont.width(label) + 14;
	};
	drawLegItem("Done", StatusCompletedColor);
	drawLegItem("Active", StatusActiveColor);
	drawLegItem("Ready", StatusAvailableColor);
	drawLegItem("Queued", StatusQueuedColor);
	drawLegItem("Locked", StatusLockedColor);

	const std::string hint = "Drag to pan | Double-click ready tech";
	if (lx + smallFont.width(hint) + 12 < legRect.endPoint().x)
	{
		renderer.drawText(smallFont, hint, NAS2D::Point<int>{legRect.endPoint().x - smallFont.width(hint) - 10, ly}, reportTheme::TextMuted);
	}
}


void ResearchReport::drawTopicLabRequirements(NAS2D::Renderer& renderer) const
{
	const auto isHotLab = selectedTechnology().labType == LabType::Hot;
	const auto& labIconRect = isHotLab ? HotLabIconRect : StandardLabIconRect;
	const auto labCount = isHotLab ? mLabsAvailable.hot : mLabsAvailable.standard;

	renderer.drawSubImage(imageUiIcons, mLabIconPosition, labIconRect);
	renderer.drawText(fontMedium, labsOperationalText(labCount), mLabTextPosition, reportTheme::TextSecondary);
}


void ResearchReport::drawTopicHeaderPanel(NAS2D::Renderer& renderer) const
{
	if (!hasSelectedTech()) { return; }

	const std::string cleanTitle = reportTheme::cleanTechDisplayName(selectedTechnology().name);
	if (fontBigBold.width(cleanTitle) <= mTopicDetailsHeaderArea.size.x)
	{
		renderer.drawText(fontBigBold, cleanTitle, mTopicDetailsHeaderArea.startPoint(), reportTheme::TextPrimary);
	}
	else
	{
		const std::string fitted = truncateText(fontMediumBold, cleanTitle, mTopicDetailsHeaderArea.size.x);
		const int yOff = (fontBigBold.height() - fontMediumBold.height()) / 2;
		renderer.drawText(fontMediumBold, fitted, mTopicDetailsHeaderArea.startPoint() + NAS2D::Vector<int>{0, yOff}, reportTheme::TextPrimary);
	}

	drawTopicLabRequirements(renderer);
	drawDetailsHeaderSeparator(renderer, mTopicDetailsHeaderArea);
}


void ResearchReport::drawTopicDetailsPanel(NAS2D::Renderer& renderer) const
{
	if (!hasSelectedTech())
	{
		if (!mTechCatalog || !mResearchTracker)
		{
			return;
		}

		const int cardX = area().position.x + (area().size.x / 3) * 2 + 12;
		const int cardW = area().endPoint().x - cardX - 12;
		const int cardY = area().position.y + 16;
		const int cardH = std::max(280, area().size.y - 32);
		const NAS2D::Rectangle<int> overviewRect{{cardX, cardY}, {cardW, cardH}};
		reportTheme::drawCard(renderer, overviewRect, reportTheme::AccentCyan);

		int totalTechs = 0;
		int completedTechs = 0;
		for (const auto& category : mTechCatalog->categories())
		{
			for (const auto& tech : mTechCatalog->technologiesInCategory(category.name))
			{
				++totalTechs;
				if (mResearchTracker->isCompleted(tech.id)) { ++completedTechs; }
			}
		}

		renderer.drawText(fontBigBold, "Colony Research Overview", NAS2D::Point<int>{cardX + 18, cardY + 18}, reportTheme::TextPrimary);
		renderer.drawText(
			fontMedium,
			"Completed: " + std::to_string(completedTechs) + " / " + std::to_string(totalTechs) + " technologies",
			NAS2D::Point<int>{cardX + 18, cardY + 60},
			reportTheme::TextSecondary
		);
		drawProgressBar(completedTechs, std::max(1, totalTechs), NAS2D::Rectangle<int>{{cardX + 18, cardY + 86}, {cardW - 36, 18}});

		renderer.drawLine(NAS2D::Point<int>{cardX + 18, cardY + 122}, NAS2D::Point<int>{cardX + cardW - 18, cardY + 122}, reportTheme::DividerColor);
		renderer.drawText(fontMediumBold, "Active Colony Bonuses", NAS2D::Point<int>{cardX + 18, cardY + 136}, reportTheme::AccentCyan);

		const auto bonuses = computeResearchEffects(*mTechCatalog, *mResearchTracker).activeBonusSummaries();
		int bonusY = cardY + 164;
		if (bonuses.empty())
		{
			renderer.drawText(fontMedium, "No research bonuses active yet.", NAS2D::Point<int>{cardX + 18, bonusY}, reportTheme::TextMuted);
		}
		else
		{
			const std::size_t maxLines = std::min<std::size_t>(bonuses.size(), 10);
			for (std::size_t i = 0; i < maxLines; ++i)
			{
				renderer.drawText(fontMedium, "- " + bonuses[i], NAS2D::Point<int>{cardX + 18, bonusY}, reportTheme::StatusGood);
				bonusY += fontMedium.height() + 4;
			}
		}

		renderer.drawLine(NAS2D::Point<int>{cardX + 18, cardY + cardH - 64}, NAS2D::Point<int>{cardX + cardW - 18, cardY + cardH - 64}, reportTheme::DividerColor);
		renderer.drawText(fontMedium, "Click any node in the tech tree to inspect", NAS2D::Point<int>{cardX + 18, cardY + cardH - 50}, reportTheme::TextMuted);
		renderer.drawText(fontMedium, "prerequisites, effects, and start research.", NAS2D::Point<int>{cardX + 18, cardY + cardH - 30}, reportTheme::TextMuted);
		return;
	}

	const int detailCardX = area().position.x + (area().size.x / 3) * 2 + 12;
	const int detailCardW = area().endPoint().x - detailCardX - 12;
	const NAS2D::Rectangle<int> detailCardRect{{detailCardX, mTopicDetailsIconPosition.y - 10}, {detailCardW, area().endPoint().y - mTopicDetailsIconPosition.y - 6}};
	reportTheme::drawPanelBox(renderer, detailCardRect);

	renderer.drawSubImage(imageTopicIcons, mTopicDetailsIconPosition, {mTopicDetailsIconUV, TopicIconSize});

	const auto& technology = selectedTechnology();
	const bool completed = mResearchTracker->isCompleted(technology.id);
	const int progress = completed ? technology.cost : topicProgress(*mResearchTracker, technology.id);
	const auto progressText = "Progress: " + std::to_string(progress) + " / " + std::to_string(technology.cost) + (completed ? " (Complete)" : "");

	auto progressTextPosition = mTopicProgressTextPosition;
	if (completed)
	{
		renderer.drawSubImage(imageUiIcons, mTopicInProgressIconPosition, TopicCompleteIconRect);
		progressTextPosition.x += TopicCompleteIconRect.size.x + SectionPadding.x / 2;
	}
	else if (isActiveResearch(*mResearchTracker, technology))
	{
		renderer.drawSubImageRotated(imageUiIcons, mTopicInProgressIconPosition.to<float>(), TopicInProgressIconRect.to<float>(), topicInProgressIconRotation());
		progressTextPosition.x += TopicInProgressIconRect.size.x + SectionPadding.x / 2;
	}

	renderer.drawText(fontMedium, progressText, progressTextPosition, reportTheme::TextPrimary);
	drawProgressBar(progress, technology.cost, mTopicProgressBarArea);

	const auto activeId = mResearchTracker->activeResearch(technology.labType);
	if (topicStatus(*mResearchTracker, technology) == ResearchTopicListItem::Status::Available && activeId)
	{
		const auto& activeName = reportTheme::cleanTechDisplayName(mTechCatalog->technologyFromId(*activeId).name);
		const int warnY = mTopicProgressBarArea.endPoint().y + 8;
		const int warnH = fontMedium.height() + 10;
		const int warnW = std::max(120, mTopicProgressBarArea.size.x);
		const NAS2D::Rectangle<int> warnRect{{mTopicProgressBarArea.position.x, warnY}, {warnW, warnH}};
		renderer.drawBoxFilled(warnRect, NAS2D::Color{44, 34, 16, 235});
		renderer.drawBox(warnRect, StatusQueuedColor);
		std::string warnText = "Switch pauses: " + activeName + " (kept)";
		while (warnText.size() > 20 && fontMedium.width(warnText) > warnW - 14)
		{
			warnText.erase(warnText.size() - 10, 1);
		}
		renderer.drawText(fontMedium, warnText, NAS2D::Point<int>{warnRect.position.x + 7, warnRect.position.y + 5}, StatusQueuedColor);
	}
}


void ResearchReport::draw(NAS2D::Renderer& renderer) const
{
	drawCategories(renderer);
	drawVerticalSectionSpacer(renderer, mCategoryPanels.front().rect.endPoint().x + SectionPadding.x);
	drawCategoryHeader(renderer);
	drawActiveLabsStrip(renderer);
	if (mViewMode == ViewMode::Tree)
	{
		drawTechTree(renderer);
	}
	drawVerticalSectionSpacer(renderer, (area().size.x / 3) * 2);
	drawTopicHeaderPanel(renderer);
	drawTopicDetailsPanel(renderer);
}
