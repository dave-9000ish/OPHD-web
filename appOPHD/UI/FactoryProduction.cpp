#include "FactoryProduction.h"

#include "MessageBox.h"
#include "ProgressBar.h"
#include "StringTable.h"

#include "../Constants/UiConstants.h"
#include "../Resources.h"
#include "../Constants/Strings.h"
#include "../MapObjects/Structures/Factory.h"

#include <libOPHD/EnumIdleReason.h>
#include <libOPHD/ProductCatalog.h>

#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <algorithm>
#include <stdexcept>


namespace
{
	constexpr auto progressBarHeight = 16;

	bool defaultContinuousFor(ProductType type)
	{
		switch (type)
		{
		case ProductType::PRODUCT_CLOTHING:
		case ProductType::PRODUCT_MEDICINE:
		case ProductType::PRODUCT_TOYS:
		case ProductType::PRODUCT_ELECTRONICS:
		case ProductType::PRODUCT_SPORTING_GOODS:
		case ProductType::PRODUCT_MAINTENANCE_PARTS:
			return true;
		default:
			return false;
		}
	}

	std::string formatOrderSummary(ProductType type, bool continuous, int queueCount)
	{
		if (type == ProductType::PRODUCT_NONE)
		{
			return "None";
		}
		return ProductCatalog::get(type).name + (continuous ? " (Always On)" : (" (x" + std::to_string(queueCount) + ")"));
	}


	std::string factoryIdleStatusText(const Factory& factory)
	{
		if (!factory.isIdle() || factory.forceIdle())
		{
			return {};
		}

		switch (factory.idleReason())
		{
		case IdleReason::FactoryInsufficientResources:
			return "Insufficient resources";
		case IdleReason::FactoryInsufficientWarehouseSpace:
			return "Warehouse full";
		case IdleReason::FactoryInsufficientRobotCommandCapacity:
			return "Robot command full";
		case IdleReason::FactoryProductionComplete:
			return "Awaiting pickup";
		default:
			return {};
		}
	}


	StringTable factoryProductionStringTable(const ProductionCost& productionCost, int turnsCompleted)
	{
		const auto totalCost = productionCost.resourceCost * productionCost.turnsToBuild;

		StringTable stringTable(2, 5);
		stringTable.setColumnJustification(1, StringTable::Justification::Right);

		stringTable.setColumnText(
			0,
			{
				"Turns Completed:",
				ResourceNamesRefined[0] + ":",
				ResourceNamesRefined[1] + ":",
				ResourceNamesRefined[2] + ":",
				ResourceNamesRefined[3] + ":",
			}
		);

		stringTable.setColumnText(
			1,
			{
				std::to_string(turnsCompleted) + " of " + std::to_string(productionCost.turnsToBuild),
				std::to_string(totalCost.resources[0]),
				std::to_string(totalCost.resources[1]),
				std::to_string(totalCost.resources[2]),
				std::to_string(totalCost.resources[3]),
			}
		);

		return stringTable;
	}
}

FactoryProduction::FactoryProduction() :
	Window{constants::WindowFactoryProduction},
	mFactory{nullptr},
	mProduct{ProductType::PRODUCT_NONE},
	mProductGrid{{this, &FactoryProduction::onProductSelectionChange}, "ui/factory.png", 32, constants::MarginTight, true},
	chkContinuous{"Always On", {this, &FactoryProduction::onCheckBoxContinuousChange}},
	btnQtyMinus{"-", {22, 20}, {this, &FactoryProduction::onQtyMinus}},
	btnQtyPlus{"+", {22, 20}, {this, &FactoryProduction::onQtyPlus}},
	chkIdle{"Idle", {this, &FactoryProduction::onCheckBoxIdleChange}},
	btnClearSelection{"Clear Selection", {this, &FactoryProduction::onClearSelection}},
	btnApply{"Apply", {this, &FactoryProduction::onApply}},
	btnOkay{"Okay", {this, &FactoryProduction::onOkay}},
	btnCancel{"Cancel", {this, &FactoryProduction::onCancel}}
{
	mProductGrid.size({140, 110});
	mProductGrid.hide();
	add(mProductGrid, {constants::Margin, sWindowTitleBarHeight + constants::Margin});

	// Create dummy object for sizing purposes
	auto stringTable = factoryProductionStringTable({99, {}}, 99);
	stringTable.position(mProductGrid.area().crossXPoint() + NAS2D::Vector{constants::Margin, 0});
	stringTable.computeRelativeCellPositions();

	const auto modeRowPos = (stringTable.area().crossYPoint() - NAS2D::Point{0, 0}) + NAS2D::Vector{0, progressBarHeight + constants::Margin * 2};
	chkContinuous.size({84, 20});
	add(chkContinuous, modeRowPos);
	add(btnQtyMinus, modeRowPos + NAS2D::Vector{chkContinuous.size().x + 6, 0});
	add(btnQtyPlus, modeRowPos + NAS2D::Vector{chkContinuous.size().x + 6 + 22 + 46, 0});

	chkIdle.size({50, 20});
	add(chkIdle, modeRowPos + NAS2D::Vector{0, 26});

	mProductGrid.height(chkIdle.area().endPoint().y - mProductGrid.area().position.y);

	const auto rowRightWidth = chkContinuous.size().x + 6 + 22 + 46 + 22;
	const auto rightColWidth = std::max({184, stringTable.area().size.x, rowRightWidth});
	const int feedbackRowOffset = 22;
	const auto buttonArea = NAS2D::Rectangle{mProductGrid.area().endPoint() + NAS2D::Vector{constants::Margin, constants::MarginTight + feedbackRowOffset}, {rightColWidth, 22}};
	const auto buttonSize = NAS2D::Vector{(buttonArea.size.x - (constants::MarginTight * 2)) / 3, buttonArea.size.y};
	const auto buttonSpacing = buttonSize.x + constants::MarginTight;

	btnClearSelection.size({mProductGrid.size().x, buttonSize.y});
	add(btnClearSelection, {constants::Margin, buttonArea.position.y});

	btnApply.size(buttonSize);
	add(btnApply, {buttonArea.position.x, buttonArea.position.y});

	btnOkay.size(buttonSize);
	add(btnOkay, {buttonArea.position.x + buttonSpacing, buttonArea.position.y});

	btnCancel.size(buttonSize);
	add(btnCancel, {buttonArea.position.x + buttonSpacing * 2, buttonArea.position.y});

	size(buttonArea.endPoint() - NAS2D::Point{0, 0} + NAS2D::Vector{constants::Margin, constants::Margin});
}


void FactoryProduction::hide()
{
	Control::hide();
	mFactory = nullptr;
	clearProduct();
}


void FactoryProduction::onProductSelectionChange(const IconGridItem* item)
{
	if (!mFactory) { return; }

	if (!item)
	{
		mProductCost = {};
		return;
	}

	mProduct = static_cast<ProductType>(item->meta);
	mProductCost = productCost(mProduct);
	if (mProduct == mFactory->productType())
	{
		mContinuous = mFactory->isContinuousProduction();
		mQueueCount = mContinuous ? 1 : mFactory->productionRemaining();
	}
	else
	{
		mContinuous = defaultContinuousFor(mProduct);
		mQueueCount = 1;
	}
	chkContinuous.checked(mContinuous);
}


void FactoryProduction::onClearSelection()
{
	clearProduct();
	onApply();
}


void FactoryProduction::onApply()
{
	if (!mFactory) { return; }
	mFactory->productType(mProduct);
	if (mProduct != ProductType::PRODUCT_NONE)
	{
		mFactory->productionRemaining(mContinuous ? 0 : mQueueCount);
		mFeedbackText = "Saved: " + formatOrderSummary(mProduct, mContinuous, mQueueCount);
	}
	else
	{
		mFeedbackText = "Cleared production order";
	}
	mFeedbackTimer.reset();
	mFeedbackActive = true;
}


void FactoryProduction::onOkay()
{
	if (!mFactory)
	{
		hide();
		return;
	}
	const std::string factoryName = mFactory->name();
	const auto orderText = formatOrderSummary(mProduct, mContinuous, mQueueCount);
	onApply();
	doAlertMessage("Factory Order Updated", factoryName + ": " + orderText);
	hide();
}


void FactoryProduction::onCancel()
{
	hide();
}


void FactoryProduction::onCheckBoxIdleChange()
{
	if (!mFactory) { return; }

	mFactory->forceIdle(chkIdle.checked());
}


void FactoryProduction::onCheckBoxContinuousChange()
{
	mContinuous = chkContinuous.checked();
	if (!mContinuous && mQueueCount < 1)
	{
		mQueueCount = 1;
	}
}


void FactoryProduction::onQtyMinus()
{
	if (mContinuous)
	{
		mContinuous = false;
		chkContinuous.checked(false);
		mQueueCount = 1;
	}
	else
	{
		mQueueCount = std::max(1, mQueueCount - 1);
	}
}


void FactoryProduction::onQtyPlus()
{
	if (mContinuous)
	{
		mContinuous = false;
		chkContinuous.checked(false);
		mQueueCount = 2;
	}
	else
	{
		mQueueCount = std::min(99, mQueueCount + 1);
	}
}


void FactoryProduction::clearProduct()
{
	mProduct = ProductType::PRODUCT_NONE;
	mProductCost = {};
	mProductGrid.clearSelection();
}


void FactoryProduction::factory(Factory* newFactory)
{
	mFactory = newFactory;

	if (!mFactory) { return; }

	mProductGrid.clear();
	clearProduct();

	// destroyed factories can't produce anything at all ever.
	if (mFactory->destroyed())
	{
		chkIdle.enabled(false);
		chkIdle.checked(false);
		return;
	}

	chkIdle.checked(mFactory->isIdle());

	const Factory::ProductionTypeList& ptlist = mFactory->productList();

	// The production type list from the factory should never, ever be empty. If it is there is
	// a clear logic error somewhere so fail very loudly and conspicuously here.
	if (ptlist.empty())
	{
		throw std::runtime_error("FactoryProduction::factory(): Factory provided with an empty production type list.");
	}

	for (std::size_t i = 0; i < ptlist.size(); ++i)
	{
		mProductGrid.addItem({ProductCatalog::get(ptlist[i]).name, ptlist[i], ptlist[i]});
	}

	if (mFactory->productType() == ProductType::PRODUCT_NONE) { mProductGrid.clearSelection(); }
	else { mProductGrid.setSelectionByMeta(static_cast<int>(mFactory->productType())); }

	mProduct = mFactory->productType();
	mProductCost = productCost(mFactory->productType());
	mContinuous = mFactory->isContinuousProduction();
	mQueueCount = mContinuous ? 1 : mFactory->productionRemaining();
	chkContinuous.checked(mContinuous);
	chkIdle.enabled(true);
	chkContinuous.enabled(true);
	btnQtyMinus.enabled(true);
	btnQtyPlus.enabled(true);
	mFeedbackActive = false;
	mFeedbackText.clear();
}


void FactoryProduction::drawClientArea(NAS2D::Renderer& renderer) const
{
	auto stringTable = factoryProductionStringTable(mProductCost, mFactory->productionTurnsCompleted());
	stringTable.position(mProductGrid.area().crossXPoint() + NAS2D::Vector{constants::Margin, 0});
	stringTable.computeRelativeCellPositions();
	stringTable.draw(renderer);

	const auto barWidth = std::max(162, stringTable.area().size.x);
	const auto barRect = NAS2D::Rectangle<int>{
		stringTable.area().crossYPoint() + NAS2D::Vector{0, constants::Margin},
		{barWidth, progressBarHeight}
	};

	const int progressTurns = (mFactory && mProduct != ProductType::PRODUCT_NONE && mFactory->productType() == mProduct) ? mFactory->productionTurnsCompleted() : 0;
	drawProgressBar(progressTurns, mProductCost.turnsToBuild, barRect, 2);

	const auto& font = Control::getDefaultFont();
	const std::string qtyText = mContinuous ? "Loop" : ("x" + std::to_string(mQueueCount));
	const int slotLeft = btnQtyMinus.area().endPoint().x;
	const int slotWidth = btnQtyPlus.position().x - slotLeft;
	const int qtyX = slotLeft + (slotWidth - font.width(qtyText)) / 2;
	const int qtyY = btnQtyMinus.position().y + (btnQtyMinus.size().y - font.height()) / 2;
	renderer.drawText(font, qtyText, NAS2D::Point<int>{qtyX, qtyY}, mContinuous ? NAS2D::Color{155, 170, 190} : NAS2D::Color{64, 204, 236});

	if (mFactory)
	{
		const auto statusText = factoryIdleStatusText(*mFactory);
		if (!statusText.empty())
		{
			const auto textPos = NAS2D::Point{chkIdle.area().crossXPoint().x + constants::Margin, chkIdle.position().y + (chkIdle.size().y - font.height()) / 2};
			renderer.drawText(font, statusText, textPos, NAS2D::Color{255, 200, 0});
		}

		// Dedicated feedback / pending-change strip above bottom buttons
		const int stripY = btnClearSelection.position().y - font.height() - 6;
		const int stripX = mProductGrid.position().x;
		const bool liveContinuous = mFactory->isContinuousProduction();
		const int liveQty = liveContinuous ? 1 : mFactory->productionRemaining();
		const bool pending = (mProduct != mFactory->productType()) ||
			(mProduct != ProductType::PRODUCT_NONE && (mContinuous != liveContinuous || (!mContinuous && mQueueCount != liveQty)));

		if (mFeedbackActive && mFeedbackTimer.elapsedTicks().milliseconds < 3000)
		{
			renderer.drawText(font, mFeedbackText, NAS2D::Point<int>{stripX, stripY}, NAS2D::Color{82, 224, 146});
		}
		else if (mFeedbackActive)
		{
			mFeedbackActive = false;
		}
		else if (pending)
		{
			renderer.drawText(font, "Pending: " + formatOrderSummary(mProduct, mContinuous, mQueueCount) + " (click Apply)", NAS2D::Point<int>{stripX, stripY}, NAS2D::Color{242, 188, 78});
		}
		else
		{
			renderer.drawText(font, "Active: " + formatOrderSummary(mFactory->productType(), liveContinuous, liveQty), NAS2D::Point<int>{stripX, stripY}, NAS2D::Color{155, 175, 198});
		}
	}
}
