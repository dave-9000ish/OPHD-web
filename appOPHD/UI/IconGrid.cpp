#include "IconGrid.h"

#include "../CacheFont.h"
#include "../CacheImage.h"

#include <libControls/LoadRectangleSkin.h>

#include <NAS2D/EventHandler.h>
#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Resource/Image.h>
#include <NAS2D/Math/Rectangle.h>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <limits>


const IconGrid::Index IconGrid::NoSelection{std::numeric_limits<Index>::max()};


IconGrid::IconGrid(Delegate selectionChangedHandler, const std::string& filePath, int iconEdgeSize, int margin, bool showTooltip) :
	mSkin{loadRectangleSkin("ui/skin/textbox_normal")},
	mFont{Control::getDefaultFont()},
	mIconSheet{getImage(filePath)},
	mShowTooltip{showTooltip},
	mIconSize{iconEdgeSize},
	mIconMargin{margin},
	mSelectionChangedDelegate{selectionChangedHandler}
{
	if (iconEdgeSize <= 0)
	{
		throw std::runtime_error("IconGrid::iconSize must be positive: " + std::to_string(iconEdgeSize));
	}
	if (margin < 0)
	{
		throw std::runtime_error("IconGrid::iconMargin must be non-negative: " + std::to_string(margin));
	}

	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseButtonDown().connect({this, &IconGrid::onMouseDown});
	eventHandler.mouseMotion().connect({this, &IconGrid::onMouseMove});
}


IconGrid::~IconGrid()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseButtonDown().disconnect({this, &IconGrid::onMouseDown});
	eventHandler.mouseMotion().disconnect({this, &IconGrid::onMouseMove});
}


void IconGrid::addItem(const IconGridItem& item)
{
	auto& newItem = mIconItemList.emplace_back(item);

	const auto divisor = mIconSheet.size().x / mIconSize;
	newItem.pos = {(item.sheetId % divisor) * mIconSize, (item.sheetId / divisor) * mIconSize};
}


void IconGrid::sort()
{
	const auto iconItemCompare = [](const auto& left, const auto& right){ return left.name < right.name; };
	std::sort(mIconItemList.begin(), mIconItemList.end(), iconItemCompare);
}


void IconGrid::clear()
{
	mIconItemList.clear();
	clearSelection();
}


bool IconGrid::itemExists(const std::string& itemName) const
{
	for (const auto& iconItem : mIconItemList)
	{
		if (iconItem.name == itemName)
		{
			return true;
		}
	}
	return false;
}


void IconGrid::removeItem(const std::string& itemName)
{
	const auto iter = std::find_if(
		mIconItemList.begin(),
		mIconItemList.end(),
		[&itemName](const auto& iconItem) {
			return iconItem.name == itemName;
		}
	);
	if (iter != mIconItemList.end())
	{
		mIconItemList.erase(iter);
		clearSelection();
	}
}


bool IconGrid::itemAvailable(const std::string& itemName) const
{
	for (const auto& iconItem : mIconItemList)
	{
		if (iconItem.name == itemName)
		{
			return iconItem.available;
		}
	}
	return false;
}


void IconGrid::itemAvailable(const std::string& itemName, bool isItemAvailable)
{
	for (auto& iconItem : mIconItemList)
	{
		if (iconItem.name == itemName)
		{
			iconItem.available = isItemAvailable;
			return;
		}
	}
}


void IconGrid::clearSelection()
{
	mHighlightIndex = NoSelection;
	setSelectionInternal(NoSelection);
}


void IconGrid::setSelection(Index newSelection)
{
	if (newSelection >= mIconItemList.size())
	{
		throw std::runtime_error("IconGrid selection is out of bounds: " + std::to_string(newSelection));
	}
	setSelectionInternal(newSelection);
}


/**
 * Sets the current selection index to the first item with
 * a matching meta value.
 *
 * \note	If no items in the list contain a matching meta value,
 *			the current selection index will remain unchanged.
 *
 * \remark	IconGridItem::meta is initialized to 0 so passing a value
 *			of 0 for IconGridItem's that don't use a meta value will
 *			effectively set the index to 0.
 */
void IconGrid::setSelectionByMeta(int selectionMetaValue)
{
	for (Index i = 0; i < mIconItemList.size(); ++i)
	{
		if (mIconItemList[i].meta == selectionMetaValue)
		{
			setSelectionInternal(i);
			return;
		}
	}
}


NAS2D::Rectangle<int> IconGrid::itemArea(int meta) const
{
	for (Index i = 0; i < mIconItemList.size(); ++i)
	{
		if (mIconItemList[i].meta == meta) { return indexToArea(i); }
	}
	return {};
}


void IconGrid::headerTitle(std::string title)
{
	mHeaderTitle = std::move(title);
	onResize();
}


const IconGridItem* IconGrid::highlightedItem() const
{
	return (mHighlightIndex < mIconItemList.size()) ? &mIconItemList[mHighlightIndex] : nullptr;
}


const IconGridItem* IconGrid::selectedItem() const
{
	return (mSelectedIndex < mIconItemList.size()) ? &mIconItemList[mSelectedIndex] : nullptr;
}


int IconGrid::headerHeight() const
{
	return mHeaderTitle.empty() ? 0 : 18;
}


int IconGrid::slotSize() const
{
	return mIconSize + 6;
}


void IconGrid::hide()
{
	Control::hide();
	clearSelection();
}


void IconGrid::draw(NAS2D::Renderer& renderer) const
{
	// Obsidian-slate tray frame
	renderer.drawBoxFilled(mRect, NAS2D::Color{14, 19, 28});
	renderer.drawBox(mRect, NAS2D::Color{42, 56, 76});

	const int hdrH = headerHeight();
	if (hdrH > 0)
	{
		const NAS2D::Rectangle<int> headerRect{{mRect.position.x + 1, mRect.position.y + 1}, {mRect.size.x - 2, hdrH - 1}};
		renderer.drawBoxFilled(headerRect, NAS2D::Color{19, 26, 38});
		renderer.drawLine(
			NAS2D::Point<int>{mRect.position.x + 1, mRect.position.y + hdrH},
			NAS2D::Point<int>{mRect.endPoint().x - 1, mRect.position.y + hdrH},
			NAS2D::Color{38, 52, 70}
		);
		const auto& hdrFont = getFontBold();
		const int tx = mRect.position.x + 6;
		const int ty = mRect.position.y + (hdrH - hdrFont.height()) / 2;
		renderer.drawText(hdrFont, mHeaderTitle, NAS2D::Point<int>{tx, ty}, NAS2D::Color{136, 162, 190});
	}

	if (mGridSizeInIcons.x == 0) { return; }

	for (Index i = 0; i < mIconItemList.size(); ++i)
	{
		const auto slotArea = indexToArea(i);
		const bool isSelected = (i == mSelectedIndex);
		const bool isHovered = (i == mHighlightIndex);
		const bool isAvailable = mIconItemList[i].available;

		const auto slotFill = isSelected
			? NAS2D::Color{22, 48, 66}
			: isHovered
				? NAS2D::Color{28, 42, 58}
				: NAS2D::Color{21, 28, 40};
		const auto slotBorder = isSelected
			? NAS2D::Color{64, 204, 236}
			: isHovered
				? NAS2D::Color{64, 204, 236}
				: isAvailable
					? NAS2D::Color{40, 54, 74}
					: NAS2D::Color{125, 58, 62};

		renderer.drawBoxFilled(slotArea, slotFill);
		renderer.drawBox(slotArea, slotBorder);
		if (isSelected)
		{
			renderer.drawBox(slotArea.inset(1), NAS2D::Color{82, 224, 146});
		}

		const auto iconPos = slotArea.position + NAS2D::Vector<int>{3, 3};
		const auto tint = isAvailable ? NAS2D::Color::White : NAS2D::Color{185, 112, 112, 210};
		renderer.drawSubImage(mIconSheet, iconPos, NAS2D::Rectangle{mIconItemList[i].pos, {mIconSize, mIconSize}}, tint);

		if (!isAvailable)
		{
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{slotArea.endPoint().x - 8, slotArea.position.y + 3}, {5, 5}}, NAS2D::Color{238, 92, 92});
		}

		if (mIconItemList[i].badgeCount > 0)
		{
			const std::string badgeText = std::to_string(mIconItemList[i].badgeCount);
			const int badgeW = std::max(16, mFont.width(badgeText) + 8);
			const int badgeH = mFont.height() + 2;
			const NAS2D::Rectangle<int> badgeRect{
				{slotArea.endPoint().x - badgeW - 2, slotArea.endPoint().y - badgeH - 2},
				{badgeW, badgeH}
			};
			renderer.drawBoxFilled(badgeRect, NAS2D::Color{14, 20, 30, 238});
			renderer.drawBox(badgeRect, NAS2D::Color{64, 204, 236});
			const int bx = badgeRect.position.x + (badgeRect.size.x - mFont.width(badgeText)) / 2;
			const int by = badgeRect.position.y + (badgeRect.size.y - mFont.height()) / 2;
			renderer.drawText(mFont, badgeText, NAS2D::Point<int>{bx, by}, NAS2D::Color::White);
		}
	}

	// Name Tooltip (obsidian-slate card)
	if (mHighlightIndex != NoSelection && mShowTooltip)
	{
		const auto slotArea = indexToArea(mHighlightIndex);
		const auto& highlightedName = mIconItemList[mHighlightIndex].name;
		const auto textMargin = NAS2D::Vector{6, 3};
		const auto textBoxSize = mFont.size(highlightedName) + textMargin * 2;
		const auto textBoxOffset = NAS2D::Vector{0, -textBoxSize.y - 3};
		const auto tooltipRect = NAS2D::Rectangle{slotArea.position + textBoxOffset, textBoxSize};
		renderer.drawBoxFilled(tooltipRect, NAS2D::Color{16, 22, 32, 242});
		renderer.drawBox(tooltipRect, NAS2D::Color{64, 204, 236});
		renderer.drawText(mFont, highlightedName, tooltipRect.position + textMargin, NAS2D::Color{238, 244, 252});
	}
}


void IconGrid::onResize()
{
	Control::onResize();

	const int step = slotSize() + mIconMargin;
	const int usableW = std::max(0, mRect.size.x - mIconMargin * 2);
	const int usableH = std::max(0, mRect.size.y - headerHeight() - mIconMargin * 2);
	mGridSizeInIcons = {usableW / step, usableH / step};
}


void IconGrid::onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!enabled() || !visible() || !mRect.contains(position)) { return; }
	if (button != NAS2D::MouseButton::Left) { return; }

	setSelectionInternal(positionToIndex(position));
}


void IconGrid::onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> /*relative*/)
{
	if (!enabled() || !visible()) { return; }

	mHighlightIndex = positionToIndex(position);
}


bool IconGrid::isInGridArea(NAS2D::Point<int> position) const
{
	const auto gridOrigin = NAS2D::Point<int>{mRect.position.x + mIconMargin, mRect.position.y + headerHeight() + mIconMargin};
	const int step = slotSize() + mIconMargin;
	return !mIconItemList.empty() && NAS2D::Rectangle{gridOrigin, mGridSizeInIcons * step}.contains(position);
}


IconGrid::Index IconGrid::positionToIndex(NAS2D::Point<int> position) const
{
	if (!isInGridArea(position)) { return NoSelection; }
	const auto gridOrigin = NAS2D::Point<int>{mRect.position.x + mIconMargin, mRect.position.y + headerHeight() + mIconMargin};
	const auto relativeOffset = position - gridOrigin;
	const int step = slotSize() + mIconMargin;
	const auto gridOffset = (relativeOffset / step).to<Index>();
	const auto index = gridOffset.x + (static_cast<Index>(mGridSizeInIcons.x) * gridOffset.y);
	return (index >= mIconItemList.size()) ? NoSelection : index;
}


NAS2D::Point<int> IconGrid::indexToPosition(Index index) const
{
	// Assume a width of at least one grid icon, so we avoid division by 0
	const auto divisor = std::max(mGridSizeInIcons.x, 1);
	const auto linearOffset = static_cast<int>(index);
	const auto offset = NAS2D::Vector{linearOffset % divisor, linearOffset / divisor};
	const int step = slotSize() + mIconMargin;
	return mRect.position + NAS2D::Vector{mIconMargin, headerHeight() + mIconMargin} + offset * step;
}


NAS2D::Rectangle<int> IconGrid::indexToArea(Index index) const
{
	const int slot = slotSize();
	return NAS2D::Rectangle{indexToPosition(index), {slot, slot}};
}


void IconGrid::setSelectionInternal(Index newSelection)
{
	if (mSelectedIndex != newSelection)
	{
		mSelectedIndex = newSelection;
		const auto* item = (mSelectedIndex == NoSelection) ? nullptr : &mIconItemList[mSelectedIndex];
		mSelectionChangedDelegate(item);
	}
}
