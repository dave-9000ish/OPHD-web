#include "MineOperationsWindow.h"

#include "TextRender.h"

#include "../CacheImage.h"
#include "../OreDepositYieldString.h"
#include "../Resources.h"
#include "../Constants/Strings.h"
#include "../Constants/UiConstants.h"
#include "../TruckAvailability.h"
#include "../MapObjects/Structures/MineFacility.h"

#include <libOPHD/EnumIdleReason.h>
#include <libOPHD/MapObjects/OreDeposit.h>

#include <libControls/LoadRectangleSkin.h>

#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>


namespace
{
	const auto truckAvailabilityOffset = NAS2D::Vector{148, 88};
	const auto truckButtonOffset = truckAvailabilityOffset + NAS2D::Vector{0, 38};
	const auto truckButtonSize = NAS2D::Vector{136, 26};
}


MineOperationsWindow::MineOperationsWindow() :
	Window{constants::WindowMineOperations},
	mFont{Control::getDefaultFont()},
	mFontBold{Control::getDefaultFontBold()},
	mUiIcon{getImage("ui/interface/mine.png")},
	mIcons{getImage("ui/icons.png")},
	mPanel{loadRectangleSkin("ui/skin/textbox_normal")},
	btnIdle{"Idle", {this, &MineOperationsWindow::onIdle}},
	btnExtendShaft{"Dig New Level", {this, &MineOperationsWindow::onExtendShaft}},
	btnOkay{"Close", {this, &MineOperationsWindow::onOkay}},
	btnAssignTruck{"Add Truck", {this, &MineOperationsWindow::onAssignTruck}},
	btnUnassignTruck{"Remove Truck", {this, &MineOperationsWindow::onUnassignTruck}}
{
	size({444, 316});

	// Set up GUI Layout
	btnIdle.type(Button::Type::Toggle);
	btnIdle.size({72, 28});
	btnExtendShaft.size({128, 28});
	btnOkay.size({72, 28});

	const auto buttonBottomRowY = mRect.size.y - btnIdle.size().y - 12;
	add(btnIdle, {12, buttonBottomRowY});
	add(btnExtendShaft, {92, buttonBottomRowY});
	add(btnOkay, {mRect.size.x - 84, buttonBottomRowY});

	btnAssignTruck.size(truckButtonSize);
	btnUnassignTruck.size(truckButtonSize);

	add(btnAssignTruck, truckButtonOffset);
	add(btnUnassignTruck, {truckButtonOffset.x + truckButtonSize.x + constants::Margin, truckButtonOffset.y});
}


void MineOperationsWindow::hide()
{
	Window::hide();
	mFacility = nullptr;
}


void MineOperationsWindow::mineFacility(MineFacility* facility)
{
	mFacility = facility;
	if (!mFacility) { return; }

	btnIdle.toggle(mFacility->forceIdle());
	btnExtendShaft.text(mFacility->nextExtendIsDeepCore() ? "Drill Deep Core" : "Dig New Level");
	btnExtendShaft.enabled(mFacility->canExtend());

	updateTruckAvailability();
}


void MineOperationsWindow::onOkay()
{
	hide();
}


void MineOperationsWindow::onExtendShaft()
{
	mFacility->extend();
	btnExtendShaft.enabled(false);
}


void MineOperationsWindow::onIdle()
{
	mFacility->forceIdle(btnIdle.isPressed());
}



void MineOperationsWindow::onAssignTruck()
{
	if (mFacility->assignedTrucks() == mFacility->maxTruckCount()) { return; }

	if (pullTruckFromInventory())
	{
		mFacility->addTruck();
		updateTruckAvailability();
	}
}


void MineOperationsWindow::onUnassignTruck()
{
	if (mFacility->assignedTrucks() == 1) { return; }

	if (pushTruckIntoInventory())
	{
		mFacility->removeTruck();
		updateTruckAvailability();
	}
}


void MineOperationsWindow::updateTruckAvailability()
{
	mAvailableTrucks = getTruckAvailability();
}


void MineOperationsWindow::drawClientArea(NAS2D::Renderer& renderer) const
{
	const auto origin = mRect.position;
	renderer.drawImage(mUiIcon, origin + NAS2D::Vector{10, 30});

	const auto& mineYield = oreDepositYieldEnumToString(mFacility->oreDeposit().yield());
	drawLabelAndValue(origin + NAS2D::Vector{148, 30}, "Mine Yield: ", mineYield);

	std::string statusString =
		mFacility->extending() ? (mFacility->nextExtendIsDeepCore() ? "Drilling Deep Core" : "Digging New Level") :
		(mFacility->isDeepCore() && !mFacility->isIdle()) ? "Deep Core Active" :
		(mFacility->oreDeposit().isExhausted() && !mFacility->isDeepCore()) ? "Exhausted" :
		mFacility->stateDescription();

	if (!mFacility->extending() && !mFacility->oreDeposit().isExhausted() && mFacility->isIdle())
	{
		switch (mFacility->idleReason())
		{
		case IdleReason::InternalStorageFull:
			statusString = "Idle (Storage Full)";
			break;
		case IdleReason::MineExhausted:
			statusString = "Idle (Exhausted)";
			break;
		case IdleReason::PlayerSet:
			statusString = "Idle (Paused)";
			break;
		default:
			break;
		}
	}

	const auto statusColor = mFacility->isIdle()
		? NAS2D::Color{242, 188, 78}
		: mFacility->disabled() || mFacility->destroyed()
			? NAS2D::Color{238, 92, 92}
			: NAS2D::Color{82, 224, 146};
	renderer.drawText(mFontBold, "Status: ", origin + NAS2D::Vector{148, 48}, NAS2D::Color{185, 200, 220});
	renderer.drawText(mFontBold, statusString, origin + NAS2D::Vector{148 + mFontBold.width("Status: "), 48}, statusColor);

	if (mFacility->extending())
	{
		const auto extensionTimeRemaining = std::to_string(mFacility->digTimeRemaining());
		drawLabelAndValue(origin + NAS2D::Vector{148, 66}, "Turns Remaining: ", extensionTimeRemaining);
	}
	else if (mFacility->isIdle() && mFacility->idleReason() == IdleReason::InternalStorageFull)
	{
		renderer.drawText(mFont, "No smelter route or smelter full", origin + NAS2D::Vector{148, 66}, NAS2D::Color{255, 200, 0});
	}

	const auto mineDepth = mFacility->isDeepCore()
		? (std::to_string(mFacility->oreDeposit().digDepth()) + " (Deep Core)")
		: std::to_string(mFacility->oreDeposit().digDepth());
	drawLabelAndValue(origin + NAS2D::Vector{320, 30}, "Depth: ", mineDepth);

	// TRUCK ASSIGNMENT
	const auto truckAssignmentOrigin = origin + truckAvailabilityOffset;
	renderer.drawText(mFontBold, "Trucks", truckAssignmentOrigin, NAS2D::Color::White);
	drawLabelAndValue(truckAssignmentOrigin + NAS2D::Vector{0, 18}, "Assigned: ", std::to_string(mFacility->assignedTrucks()));
	drawLabelAndValue(truckAssignmentOrigin + NAS2D::Vector{144, 18}, "Available: ", std::to_string(mAvailableTrucks));

	// REMAINING ORE PANEL
	const auto tableSize = NAS2D::Vector{mRect.size.x - 24, 46};
	const auto cellSize = NAS2D::Vector{tableSize.x / 4, tableSize.y / 2};
	const auto tableOrigin = btnIdle.position() - NAS2D::Vector{0, tableSize.y + 10};
	const auto tableTitleOrigin = tableOrigin - NAS2D::Vector{0, mFontBold.height() + constants::MarginTight};

	renderer.drawText(mFontBold, "Remaining Resources", tableTitleOrigin, NAS2D::Color::White);

	const NAS2D::Rectangle<int> tableRect{tableOrigin, tableSize};
	renderer.drawBoxFilled(tableRect, NAS2D::Color{16, 22, 30});
	renderer.drawBox(tableRect, NAS2D::Color{48, 62, 82});

	const auto dividerLineColor = NAS2D::Color{42, 54, 72};

	const auto rowOrigin = tableOrigin + NAS2D::Vector{1, cellSize.y};
	renderer.drawLine(rowOrigin, rowOrigin + NAS2D::Vector{tableSize.x - 2, 0}, dividerLineColor);

	for (int i = 1; i < 4; ++i)
	{
		const auto columnOrigin = tableOrigin + NAS2D::Vector{cellSize.x * i, 1};
		renderer.drawLine(columnOrigin, columnOrigin + NAS2D::Vector{0, tableSize.y - 2}, dividerLineColor);
	}

	const auto availableResources = mFacility->oreDeposit().availableResources();
	const std::array resources
	{
		std::tuple{ResourceImageRectsOre[0], availableResources.resources[0]},
		std::tuple{ResourceImageRectsOre[1], availableResources.resources[1]},
		std::tuple{ResourceImageRectsOre[2], availableResources.resources[2]},
		std::tuple{ResourceImageRectsOre[3], availableResources.resources[3]}
	};

	auto columnOrigin = tableOrigin + NAS2D::Vector{0, 1};
	for (const auto& [iconRect, resourceCount] : resources)
	{
		const bool showInfinite = mFacility->isDeepCore() && (resourceCount == 0);
		const auto resourceCountString = showInfinite ? std::string{"INF"} : std::to_string(resourceCount);
		renderer.drawSubImage(mIcons, columnOrigin + (cellSize - iconRect.size) / 2, iconRect);
		const auto textPosition = columnOrigin + NAS2D::Vector{0, cellSize.y} + (cellSize - mFont.size(resourceCountString)) / 2;
		renderer.drawText(mFont, resourceCountString, textPosition, showInfinite ? NAS2D::Color{64, 204, 236} : NAS2D::Color::White);
		columnOrigin.x += cellSize.x;
	}
}
