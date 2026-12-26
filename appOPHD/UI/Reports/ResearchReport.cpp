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
#include <string>
#include <vector>


namespace
{
	constexpr NAS2D::Vector<int> LabTypeIconSize{32, 32};
	constexpr NAS2D::Vector<int> CategoryIconSize{64, 64};
	constexpr NAS2D::Vector<int> TopicIconSize{128, 128};
	constexpr NAS2D::Vector<int> StartResearchButtonSize{122, 30};
	constexpr NAS2D::Vector<int> FilterButtonSize{92, 22};
	constexpr auto TopicProgressBarHeight = 20;
	constexpr auto MarginSize = 10;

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


	NAS2D::Rectangle<int> getCategorySlice(const int imageWidth, const int iconIndex)
	{
		const int columns = imageWidth / CategoryIconSize.x;
		const NAS2D::Point<int> sliceStartPosition
		{
			(iconIndex % columns) * CategoryIconSize.x,
			(iconIndex / columns) * CategoryIconSize.y
		};

		return {sliceStartPosition, CategoryIconSize};
	}


	NAS2D::Point<int> getIconTextureCoords(const Technology& tech, const int textureWidth)
	{
		const auto columns = textureWidth / TopicIconSize.x;

		return {
			(tech.iconIndex % columns) * TopicIconSize.x,
			(tech.iconIndex / columns) * TopicIconSize.y};
	}


	std::string formatActiveLabSummary(const std::string& label, int labCount, int pointsPerTurn, LabType type, const TechnologyCatalog& catalog, const ResearchTracker& tracker)
	{
		std::string line = label + " (" + std::to_string(labCount) + ", +" + std::to_string(pointsPerTurn) + "/t): ";
		const auto activeId = tracker.activeResearch(type);
		if (!activeId)
		{
			return line + "Idle";
		}

		const auto& tech = catalog.technologyFromId(*activeId);
		const int progress = topicProgress(tracker, tech.id);
		const auto& queued = tracker.queuedResearch(type);
		const std::string queueSuffix = queued.empty() ? "" : (" [+" + std::to_string(queued.size()) + " queued]");
		return line + reportTheme::cleanTechDisplayName(tech.name) + " (" + std::to_string(progress) + "/" + std::to_string(tech.cost) + ")" + queueSuffix;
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

	// Left status dot
	const bool isQueuedItem = (status == Status::Available && queuePosition > 0);
	const auto displayColor = isQueuedItem ? StatusQueuedColor : color;
	const NAS2D::Rectangle<int> dotRect{{drawRect.position.x + 8, drawRect.position.y + (drawRect.size.y - 6) / 2}, {6, 6}};
	renderer.drawBoxFilled(dotRect, displayColor);

	// Left topic title
	const NAS2D::Point<int> textPos{dotRect.endPoint().x + 8, textY};
	renderer.drawText(theme.font, text, textPos, displayColor);

	// Right-aligned badge: lab tag + progress/status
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
	imageCategoryIcons{getImage("categoryicons.png")},
	imageTopicIcons{getImage("topicicons.png")},
	lstResearchTopics{{getFontMedium()}, {this, &ResearchReport::handleTopicChanged}},
	txtTopicDescription{getFontMedium(), reportTheme::TextPrimary},
	btnStartResearch{constants::ResearchReportStartResearch, StartResearchButtonSize, {this, &ResearchReport::onStartResearch}},
	btnQueueResearch{"Queue Next", StartResearchButtonSize, {this, &ResearchReport::onQueueResearch}},
	btnFilterAll{"All", FilterButtonSize, {this, &ResearchReport::onFilterAll}},
	btnFilterAvailable{"Available", FilterButtonSize, {this, &ResearchReport::onFilterAvailable}},
	btnFilterCompleted{"Completed", FilterButtonSize, {this, &ResearchReport::onFilterCompleted}}
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseButtonDown().connect({this, &ResearchReport::onMouseDown});
	eventHandler.mouseDoubleClick().connect({this, &ResearchReport::onMouseDoubleClick});
	eventHandler.mouseMotion().connect({this, &ResearchReport::onMouseMove});

	btnFilterAll.type(Button::Type::Toggle);
	btnFilterAvailable.type(Button::Type::Toggle);
	btnFilterCompleted.type(Button::Type::Toggle);
	btnFilterAll.toggle(true);

	add(lstResearchTopics, {});
	add(txtTopicDescription, {});
	add(btnStartResearch, {});
	add(btnQueueResearch, {});
	btnQueueResearch.visible(false);
	add(btnFilterAll, {});
	add(btnFilterAvailable, {});
	add(btnFilterCompleted, {});

	mToolTip.add(mTooltipInProgress, constants::ToolTipActiveResearch);
}


ResearchReport::~ResearchReport()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseButtonDown().disconnect({this, &ResearchReport::onMouseDown});
	eventHandler.mouseDoubleClick().disconnect({this, &ResearchReport::onMouseDoubleClick});
	eventHandler.mouseMotion().disconnect({this, &ResearchReport::onMouseMove});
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
	lstResearchTopics.selectIf([techId = *activeTechId](const auto& item) { return item.userData == techId; });
}


void ResearchReport::clearSelected()
{
	resetCategorySelection();
	resetResearchDetails();
	fillResearchTopicsList();
}


void ResearchReport::fillLists()
{
	resetCategorySelection();
	resetResearchDetails();
	fillResearchTopicsList();
}


void ResearchReport::refresh()
{
	if (mCategoryPanels.empty()) { return; }

	checkForLabAvailability();

	const auto selectedTechId = lstResearchTopics.isItemSelected() ? lstResearchTopics.selected().userData : -1;
	resetResearchDetails();
	fillResearchTopicsList();

	if (selectedTechId >= 0)
	{
		lstResearchTopics.selectIf([selectedTechId](const auto& item) { return item.userData == selectedTechId; });
	}

	updateLayout();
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
	btnFilterAll.position({mCategoryHeaderTextPosition.x, filterRowY});
	btnFilterAvailable.position({btnFilterAll.area().endPoint().x + 6, filterRowY});
	btnFilterCompleted.position({btnFilterAvailable.area().endPoint().x + 6, filterRowY});

	lstResearchTopics.area(mResearchTopicArea);
	txtTopicDescription.area(mTopicDetailsArea);

	btnStartResearch.position(mTopicDetailsIconPosition + NAS2D::Vector<int>{TopicIconSize.x + SectionPadding.x, 0});
	btnQueueResearch.position(btnStartResearch.position() + NAS2D::Vector<int>{StartResearchButtonSize.x + 8, 0});
	mTopicProgressTextPosition = btnStartResearch.position() + NAS2D::Vector<int>{0, StartResearchButtonSize.y + SectionPadding.y};
	mTopicInProgressIconPosition = mTopicProgressTextPosition + NAS2D::Vector<int>{0, fontMedium.height() / 2 - TopicInProgressIconRect.size.y / 2};

	const auto progressBarPosition = mTopicProgressTextPosition + NAS2D::Vector<int>{0, fontMedium.height() + SectionPadding.y / 2};
	mTopicProgressBarArea = {progressBarPosition, {mTopicDetailsHeaderArea.endPoint().x - progressBarPosition.x, TopicProgressBarHeight}};

	if (lstResearchTopics.isItemSelected())
	{
		updateInProgressToolTip(selectedTechnology());
	}
}


void ResearchReport::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);
	ControlContainer::update();

	if (lstResearchTopics.isItemSelected())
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

	btnStartResearch.visible(visible && lstResearchTopics.isItemSelected());
	if (!visible || !lstResearchTopics.isItemSelected())
	{
		btnQueueResearch.visible(false);
	}
	else
	{
		updateStartResearchButton(selectedTechnology());
	}
}


void ResearchReport::onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> /*relative*/)
{
	for (const auto& panel : mCategoryPanels)
	{
		if (panel.rect.contains(position))
		{
			mMouseHighlightPanel = &panel;
			return;
		}
	}
	mMouseHighlightPanel = nullptr;
}


void ResearchReport::onMouseDoubleClick(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!visible() || button != NAS2D::MouseButton::Left)
	{
		return;
	}

	if (lstResearchTopics.area().contains(position) && lstResearchTopics.isItemSelected() && btnStartResearch.enabled())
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
	}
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

	resetResearchDetails();
	fillResearchTopicsList();
}


void ResearchReport::setTopicFilter(TopicFilter filter)
{
	mTopicFilter = filter;
	btnFilterAll.toggle(filter == TopicFilter::All);
	btnFilterAvailable.toggle(filter == TopicFilter::Available);
	btnFilterCompleted.toggle(filter == TopicFilter::Completed);

	const auto selectedTechId = lstResearchTopics.isItemSelected() ? lstResearchTopics.selected().userData : -1;
	resetResearchDetails();
	fillResearchTopicsList();

	if (selectedTechId >= 0)
	{
		lstResearchTopics.selectIf([selectedTechId](const auto& item) { return item.userData == selectedTechId; });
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
	const int listTopY = filterRowY + FilterButtonSize.y + 8;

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
		const NAS2D::Rectangle<int> sliceRect{getCategorySlice(imageCategoryIcons.size().x, category.icon_index)};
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


void ResearchReport::resetResearchDetails()
{
	lstResearchTopics.clear();
	txtTopicDescription.text("");
	btnStartResearch.visible(false);
	btnQueueResearch.visible(false);
}


const Technology& ResearchReport::selectedTechnology() const
{
	return mTechCatalog->technologyFromId(lstResearchTopics.selected().userData);
}


void ResearchReport::handleTopicChanged()
{
	txtTopicDescription.text("");
	btnStartResearch.visible(lstResearchTopics.isItemSelected());

	if (!lstResearchTopics.isItemSelected())
	{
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

	mTopicDetailsIconUV = getIconTextureCoords(technology, imageTopicIcons.size().x);
	updateStartResearchButton(technology);
	updateInProgressToolTip(technology);
	mToolTip.add(mTooltipLabType, technology.labType == LabType::Hot ? constants::ToolTipHotLab : constants::ToolTipStandardLab);
}


void ResearchReport::onStartResearch()
{
	if (!lstResearchTopics.isItemSelected())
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
	lstResearchTopics.selectIf([techId](const auto& item) { return item.userData == techId; });
}


void ResearchReport::onQueueResearch()
{
	if (!lstResearchTopics.isItemSelected())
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
	lstResearchTopics.selectIf([techId](const auto& item) { return item.userData == techId; });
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
			btnQueueResearch.visible(true);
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
	renderer.drawText(fontBigBold, mSelectedCategory->name, mCategoryHeaderTextPosition, reportTheme::TextPrimary);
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

	const auto stdColor = mResearchTracker->activeResearch(LabType::Standard) ? StatusActiveColor : reportTheme::TextSecondary;
	const auto hotColor = mResearchTracker->activeResearch(LabType::Hot) ? StatusActiveColor : reportTheme::TextSecondary;

	renderer.drawText(fontMedium, stdLine, mActiveLabsStripPosition, stdColor);
	renderer.drawText(fontMedium, hotLine, mActiveLabsStripPosition + NAS2D::Vector<int>{0, fontMedium.height() + 2}, hotColor);
}


void ResearchReport::drawVerticalSectionSpacer(NAS2D::Renderer& renderer, const int startX) const
{
	const NAS2D::Point<int> start{startX, area().position.y + SectionPadding.y};
	const NAS2D::Point<int> end{startX, area().position.y + area().size.y - SectionPadding.y};
	renderer.drawLine(start, end, reportTheme::DividerColor);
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
	if (!lstResearchTopics.isItemSelected()) { return; }

	renderer.drawText(fontBigBold, constants::ResearchReportTopicDetails, mTopicDetailsHeaderArea.startPoint(), reportTheme::TextPrimary);

	drawTopicLabRequirements(renderer);
	drawDetailsHeaderSeparator(renderer, mTopicDetailsHeaderArea);
}


void ResearchReport::drawTopicDetailsPanel(NAS2D::Renderer& renderer) const
{
	if (!lstResearchTopics.isItemSelected())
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
		renderer.drawText(fontMedium, "Select any topic on the left to inspect", NAS2D::Point<int>{cardX + 18, cardY + cardH - 50}, reportTheme::TextMuted);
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
	drawVerticalSectionSpacer(renderer, (area().size.x / 3) * 2);
	drawTopicHeaderPanel(renderer);
	drawTopicDetailsPanel(renderer);
}
