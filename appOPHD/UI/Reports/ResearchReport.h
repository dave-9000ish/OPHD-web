#pragma once

#include "Report.h"

#include <libOPHD/EnumLabType.h>

#include <libControls/Button.h>
#include <libControls/ListBox.h>
#include <libControls/TextArea.h>
#include <libControls/ToolTip.h>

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
	class Image;
}

class Structure;
class StructureManager;
class TechnologyCatalog;
class ResearchTracker;
struct Technology;


struct ResearchTopicListItem
{
	enum class Status
	{
		Active,
		Available,
		Locked,
		Completed,
	};

	std::string text;
	int userData = 0;
	Status status = Status::Available;
	LabType labType = LabType::Standard;
	int progress = 0;
	int cost = 0;
	int queuePosition = 0;

	struct ListBoxTheme
	{
		const NAS2D::Font& font;

		NAS2D::Color borderColorNormal = NAS2D::Color{48, 60, 78};
		NAS2D::Color borderColorActive = NAS2D::Color{64, 204, 236};

		NAS2D::Color itemBorderColorMouseHover = NAS2D::Color{64, 160, 195};

		NAS2D::Color backgroundColorNormal = NAS2D::Color{20, 26, 35, 245};
		NAS2D::Color backgroundColorSelected = NAS2D::Color{30, 54, 76, 245};

		int itemHeight() const;
	};

	void draw(NAS2D::Renderer& renderer, NAS2D::Rectangle<int> itemDrawRect, const ListBoxTheme& theme, bool isSelected, bool isHighlighted) const;

	bool operator<(const ResearchTopicListItem& other) const;
};


class ResearchReport : public Report
{
public:
	using TakeMeThereDelegate = NAS2D::Delegate<void(const Structure*)>;

	ResearchReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler);
	~ResearchReport() override;

	bool canView(const Structure& structure) override;
	void selectStructure(Structure&) override;
	void clearSelected() override;
	void fillLists() override;
	void refresh() override;

	void update() override;

	void injectTechReferences(TechnologyCatalog&, ResearchTracker&);

private:
	enum class TopicFilter
	{
		All,
		Available,
		Completed,
	};

	enum class ViewMode
	{
		Tree,
		List,
	};

	enum class TreeScope
	{
		Category,
		FullTree,
	};

	struct CategoryPanel
	{
		NAS2D::Rectangle<int> rect{};
		NAS2D::Rectangle<int> imageSlice{};
		std::string name{};
		bool selected{false};

		bool operator<(const CategoryPanel& other) const
		{
			return name < other.name;
		}
	};

	struct TreeNode
	{
		int techId{-1};
		NAS2D::Rectangle<int> rect{};
		int tier{0};
		int lane{0};
		bool isExternalPortal{false};
		int parentTechId{-1};
		std::string categoryName{};
	};

	struct TreeEdge
	{
		int fromNodeIndex{-1};
		int toNodeIndex{-1};
		int fromTechId{-1};
		int toTechId{-1};
		bool isExternal{false};
	};

	struct SwimlaneHeader
	{
		std::string categoryName{};
		int y{0};
		int height{0};
	};

	struct LabsAvailable
	{
		int standard{};
		int hot{};
	};

private:
	void onResize() override;
	void onVisibilityChange(bool visible) override;
	void onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> relative);
	void onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position);
	void onMouseUp(NAS2D::MouseButton button, NAS2D::Point<int> position);
	void onMouseDoubleClick(NAS2D::MouseButton button, NAS2D::Point<int> position);
	void onMouseWheel(NAS2D::Vector<int> scrollAmount);
	void handleMouseDownInCategories(NAS2D::Point<int>& position);
	void selectCategory(CategoryPanel& category);
	void setTopicFilter(TopicFilter filter);
	void onFilterAll();
	void onFilterAvailable();
	void onFilterCompleted();
	void setViewMode(ViewMode mode);
	void onViewTree();
	void onViewList();
	void onToggleFullTree();

	void updateLayout();
	void setIconPositions();
	void setSectionRects();
	void adjustCategoryIconSpacing();

	void checkForLabAvailability();

	void processCategories();
	void resetCategorySelection();

	void fillResearchTopicsList();
	void rebuildTreeLayout();
	void clampTreeScroll();
	void centerTreeOnTech(int techId);
	void scrollToSwimlane(const std::string& categoryName);
	int hitTestTreeNode(NAS2D::Point<int> screenPos) const;

	void resetResearchDetails();
	bool hasSelectedTech() const;
	const Technology& selectedTechnology() const;
	void selectTechnology(int techId, bool centerInTree = false);
	void updateSelectedTechDetails();
	void handleTopicChanged();
	void onStartResearch();
	void onQueueResearch();
	void updateStartResearchButton(const Technology& technology);
	void updateInProgressToolTip(const Technology& technology);

	void drawCategories(NAS2D::Renderer& renderer) const;
	void drawCategoryHeader(NAS2D::Renderer& renderer) const;
	void drawActiveLabsStrip(NAS2D::Renderer& renderer) const;
	void drawVerticalSectionSpacer(NAS2D::Renderer& renderer, const int column) const;
	void drawTechTree(NAS2D::Renderer& renderer) const;
	void drawTopicLabRequirements(NAS2D::Renderer& renderer) const;
	void drawTopicHeaderPanel(NAS2D::Renderer& renderer) const;
	void drawTopicDetailsPanel(NAS2D::Renderer& renderer) const;
	void draw(NAS2D::Renderer& renderer) const override;

private:
	const StructureManager& mStructureManager;

	TakeMeThereDelegate mTakeMeThereHandler;
	const NAS2D::Font& fontMedium;
	const NAS2D::Font& fontMediumBold;
	const NAS2D::Font& fontBigBold;

	const NAS2D::Image& imageLab;
	const NAS2D::Image& imageUiIcons;
	const NAS2D::Image& imageCategoryIcons;
	const NAS2D::Image& imageTopicIcons;
	const NAS2D::Image& imageTopicMiniIcons;

	ListBox<ResearchTopicListItem> lstResearchTopics;

	TextArea txtTopicDescription;

	Button btnStartResearch;
	Button btnQueueResearch;
	Button btnViewTree;
	Button btnViewList;
	Button btnFullTree;
	Button btnFilterAll;
	Button btnFilterAvailable;
	Button btnFilterCompleted;

	TopicFilter mTopicFilter{TopicFilter::All};
	ViewMode mViewMode{ViewMode::Tree};
	TreeScope mTreeScope{TreeScope::Category};

	int mSelectedTechId{-1};
	bool mSyncingListSelection{false};

	// Tree interaction & layout state
	std::vector<TreeNode> mTreeNodes;
	std::vector<TreeEdge> mTreeEdges;
	std::vector<SwimlaneHeader> mSwimlanes;
	NAS2D::Vector<int> mTreeScrollOffset{};
	NAS2D::Vector<int> mTreeContentSize{};
	NAS2D::Point<int> mLastMousePos{};
	int mHoveredNodeIndex{-1};
	bool mDraggingTree{false};
	bool mDragMoved{false};
	NAS2D::Point<int> mDragStartMouse{};
	NAS2D::Vector<int> mDragStartScroll{};

	// Bare Control used for ToolTips
	Control mTooltipLabType;
	Control mTooltipInProgress;

	ToolTip mToolTip;

	TechnologyCatalog* mTechCatalog{nullptr};
	ResearchTracker* mResearchTracker{nullptr};

	const CategoryPanel* mMouseHighlightPanel{nullptr};
	CategoryPanel* mSelectedCategory{nullptr};
	std::vector<CategoryPanel> mCategoryPanels;

	NAS2D::Point<int> mCategoryHeaderTextPosition{};
	NAS2D::Point<int> mActiveLabsStripPosition{};
	NAS2D::Point<int> mLabIconPosition{};
	NAS2D::Point<int> mLabTextPosition{};

	NAS2D::Point<int> mTopicDetailsIconUV{};
	NAS2D::Point<int> mTopicDetailsIconPosition{};
	NAS2D::Point<int> mTopicProgressTextPosition{};
	NAS2D::Point<int> mTopicInProgressIconPosition{};

	NAS2D::Rectangle<int> mCategoryIconArea{};
	NAS2D::Rectangle<int> mResearchTopicArea{};
	NAS2D::Rectangle<int> mTopicDetailsHeaderArea{};
	NAS2D::Rectangle<int> mTopicDetailsArea{};
	NAS2D::Rectangle<int> mTopicProgressBarArea{};

	LabsAvailable mLabsAvailable{};
};
