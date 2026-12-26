#include "FactoryReport.h"

#include "ReportTheme.h"
#include "../ProgressBar.h"

#include "../TextRender.h"
#include "../../CacheImage.h"
#include "../../CacheFont.h"
#include "../../Resources.h"
#include "../../Constants/Strings.h"
#include "../../Constants/UiConstants.h"
#include "../../StructureManager.h"
#include "../../MapObjects/StructureState.h"
#include "../../MapObjects/Structures/SurfaceFactory.h"
#include "../../MapObjects/Structures/SeedFactory.h"
#include "../../MapObjects/Structures/UndergroundFactory.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/ProductCatalog.h>
#include <libOPHD/ProductionCost.h>

#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <map>
#include <array>


namespace
{
	constexpr auto viewFilterButtonSize = NAS2D::Vector{100, 26};
	constexpr auto viewFilterSpacing = NAS2D::Vector{viewFilterButtonSize.x + constants::MarginTight, 0};
	constexpr auto viewFilterOriginRow1 = NAS2D::Vector{10, 10};
	constexpr auto viewFilterOriginRow2 = NAS2D::Vector{10, viewFilterOriginRow1.y + viewFilterButtonSize.y + constants::MarginTight};
	constexpr auto mainButtonSize = NAS2D::Vector{140, 30};

	bool productTypeInRange(ProductType productType)
	{
		return ProductType::PRODUCT_NONE < productType && productType < ProductType::PRODUCT_COUNT;
	}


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


	const NAS2D::Image& productImage(ProductType productType)
	{
		static const std::map<ProductType, const NAS2D::Image*> productImages{
			{ProductType::PRODUCT_DIGGER, &getImage("ui/interface/product_robodigger.png")},
			{ProductType::PRODUCT_DOZER, &getImage("ui/interface/product_robodozer.png")},
			{ProductType::PRODUCT_MINER, &getImage("ui/interface/product_robominer.png")},
			{ProductType::PRODUCT_EXPLORER, &getImage("ui/interface/product_roboexplorer.png")},
			{ProductType::PRODUCT_TRUCK, &getImage("ui/interface/product_truck.png")},
			{ProductType::PRODUCT_MAINTENANCE_PARTS, &getImage("ui/interface/product_maintenance_parts.png")},
			{ProductType::PRODUCT_CLOTHING, &getImage("ui/interface/product_clothing.png")},
			{ProductType::PRODUCT_MEDICINE, &getImage("ui/interface/product_medicine.png")},
			{ProductType::PRODUCT_TOYS, &getImage("ui/interface/product_toys.png")},
			{ProductType::PRODUCT_ELECTRONICS, &getImage("ui/interface/product_electronics.png")},
			{ProductType::PRODUCT_SPORTING_GOODS, &getImage("ui/interface/product_sporting_goods.png")}
		};
		return *productImages.at(productType);
	}
}


FactoryReport::FactoryReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler) :
	mStructureManager{structureManager},
	mTakeMeThereHandler{takeMeThereHandler},
	font{Control::getDefaultFont()},
	fontMedium{getFontMedium()},
	fontMediumBold{getFontMediumBold()},
	fontBigBold{getFontHugeBold()},
	factorySeed{getImage("ui/interface/factory_seed.png")},
	factoryAboveGround{getImage("ui/interface/factory_ag.png")},
	factoryUnderGround{getImage("ui/interface/factory_ug.png")},
	btnShowAll{"All", viewFilterButtonSize, {this, &FactoryReport::onShowAll}},
	btnShowSurface{"Surface", viewFilterButtonSize, {this, &FactoryReport::onShowSurface}},
	btnShowUnderground{"Underground", viewFilterButtonSize, {this, &FactoryReport::onShowUnderground}},
	btnShowActive{"Active", viewFilterButtonSize, {this, &FactoryReport::onShowActive}},
	btnShowIdle{"Idle", viewFilterButtonSize, {this, &FactoryReport::onShowIdle}},
	btnShowDisabled{"Disabled", viewFilterButtonSize, {this, &FactoryReport::onShowDisabled}},
	btnIdle{"Idle", mainButtonSize, {this, &FactoryReport::onIdle}},
	btnClearProduction{"Clear Production", mainButtonSize, {this, &FactoryReport::onClearProduction}},
	btnTakeMeThere{constants::TakeMeThere, mainButtonSize, {this, &FactoryReport::onTakeMeThere}},
	btnApply{"Apply", mainButtonSize, {this, &FactoryReport::onApply}},
	chkContinuous{"Always On", {this, &FactoryReport::onCheckBoxContinuousChange}},
	btnQtyMinus{"-", {24, 22}, {this, &FactoryReport::onQtyMinus}},
	btnQtyPlus{"+", {24, 22}, {this, &FactoryReport::onQtyPlus}},
	cboFilterByProduct{{this, &FactoryReport::onProductFilterSelectionChange}},
	lstFactoryList{{this, &FactoryReport::onListSelectionChange}},
	lstProducts{{this, &FactoryReport::onProductSelectionChange}},
	mTxtProductDescription{reportTheme::TextPrimary},
	selectedProductType{ProductType::PRODUCT_NONE}
{
	add(lstFactoryList, {16, 152});

	add(btnShowAll, viewFilterOriginRow1);
	btnShowAll.type(Button::Type::Toggle);
	btnShowAll.toggle(true);

	add(btnShowSurface, viewFilterOriginRow1 + viewFilterSpacing);
	btnShowSurface.type(Button::Type::Toggle);

	add(btnShowUnderground, viewFilterOriginRow1 + viewFilterSpacing * 2);
	btnShowUnderground.type(Button::Type::Toggle);

	add(btnShowActive, viewFilterOriginRow2);
	btnShowActive.type(Button::Type::Toggle);

	add(btnShowIdle, viewFilterOriginRow2 + viewFilterSpacing);
	btnShowIdle.type(Button::Type::Toggle);

	add(btnShowDisabled, viewFilterOriginRow2 + viewFilterSpacing * 2);
	btnShowDisabled.type(Button::Type::Toggle);

	const auto positionX = NAS2D::Utility<NAS2D::Renderer>::get().size().x - 110;
	add(btnIdle, {positionX, 35});
	btnIdle.type(Button::Type::Toggle);

	add(btnClearProduction, {positionX, 75});

	add(btnTakeMeThere, {positionX, 115});

	add(btnApply, {0, 0});
	chkContinuous.size({86, 22});
	add(chkContinuous, {0, 0});
	add(btnQtyMinus, {0, 0});
	add(btnQtyPlus, {0, 0});

	add(cboFilterByProduct, {330, viewFilterOriginRow2.y});
	cboFilterByProduct.size({120, viewFilterButtonSize.y});

	cboFilterByProduct.maxDisplayItems(12);
	cboFilterByProduct.addItem(constants::None, ProductType::PRODUCT_NONE);
	cboFilterByProduct.addItem(constants::Clothing, ProductType::PRODUCT_CLOTHING);
	cboFilterByProduct.addItem(constants::Electronics, ProductType::PRODUCT_ELECTRONICS);
	cboFilterByProduct.addItem(constants::Maintenance, ProductType::PRODUCT_MAINTENANCE_PARTS);
	cboFilterByProduct.addItem(constants::Medicine, ProductType::PRODUCT_MEDICINE);
	cboFilterByProduct.addItem(constants::Robodigger, ProductType::PRODUCT_DIGGER);
	cboFilterByProduct.addItem(constants::Robodozer, ProductType::PRODUCT_DOZER);
	cboFilterByProduct.addItem(constants::Roboexplorer, ProductType::PRODUCT_EXPLORER);
	cboFilterByProduct.addItem(constants::Robominer, ProductType::PRODUCT_MINER);
	cboFilterByProduct.addItem(constants::SportingGoods, ProductType::PRODUCT_SPORTING_GOODS);
	cboFilterByProduct.addItem(constants::Toys, ProductType::PRODUCT_TOYS);
	cboFilterByProduct.addItem(constants::Truck, ProductType::PRODUCT_TRUCK);

	add(lstProducts, {cboFilterByProduct.area().position.x + cboFilterByProduct.area().size.x + 20, mRect.position.y + 230});

	mTxtProductDescription.height(260);

	fillLists();
}


bool FactoryReport::canView(const Structure& structure)
{
	return dynamic_cast<const Factory*>(&structure);
}


/**
 * Override of the interface provided by Report class.
 *
 * \note	Pointer
 */
void FactoryReport::selectStructure(Structure& structure)
{
	lstFactoryList.setSelected(dynamic_cast<Factory*>(&structure));
}


void FactoryReport::clearSelected()
{
	lstFactoryList.clearSelected();
	selectedFactory = nullptr;
}


/**
 * Fills the factory list with all available factories.
 */
void FactoryReport::fillLists()
{
	selectedFactory = nullptr;
	lstFactoryList.clear();
	for (auto* factory : mStructureManager.getStructures<Factory>())
	{
		lstFactoryList.addItem(factory);
	}
	checkFactoryActionControls();
}


/**
 * Pass-through function to simulate clicking on the Show All button.
 */
void FactoryReport::refresh()
{
	onShowAll();
}


/**
 * Fills the factory list based on product type.
 */
void FactoryReport::fillFactoryList(ProductType type)
{
	selectedFactory = nullptr;
	lstFactoryList.clear();
	for (auto* factory : mStructureManager.getStructures<Factory>())
	{
		if (factory->productType() == type)
		{
			lstFactoryList.addItem(factory);
		}
	}

	checkFactoryActionControls();
}


/**
 * Fills the factory list based on surface/subterranean
 */
void FactoryReport::fillFactoryList(bool surface)
{
	selectedFactory = nullptr;
	lstFactoryList.clear();
	for (auto* factory : mStructureManager.getStructures<Factory>())
	{
		if (surface && (factory->structureId() == StructureID::SurfaceFactory || factory->structureId() == StructureID::SeedFactory))
		{
			lstFactoryList.addItem(factory);
		}
		else if (!surface && factory->structureId() == StructureID::UndergroundFactory)
		{
			lstFactoryList.addItem(factory);
		}
	}

	checkFactoryActionControls();
}


/**
 * Fills the factory list based on structure state.
 */
void FactoryReport::fillFactoryList(StructureState state)
{
	selectedFactory = nullptr;
	lstFactoryList.clear();
	for (auto* factory : mStructureManager.getStructures<Factory>())
	{
		if (factory->state() == state)
		{
			lstFactoryList.addItem(factory);
		}
	}

	if (!lstFactoryList.isEmpty()) { lstFactoryList.selectedIndex(0); }
	checkFactoryActionControls();
}


/**
 * Sets visibility for factory action controls.
 */
void FactoryReport::checkFactoryActionControls()
{
	bool actionControlVisible = !lstFactoryList.isEmpty();

	btnIdle.visible(actionControlVisible);
	btnClearProduction.visible(actionControlVisible);
	btnTakeMeThere.visible(actionControlVisible);
	btnApply.visible(actionControlVisible);
	const bool modeVisible = actionControlVisible && selectedFactory != nullptr && selectedFactory->isOperable();
	chkContinuous.visible(modeVisible);
	btnQtyMinus.visible(modeVisible);
	btnQtyPlus.visible(modeVisible);
	lstProducts.visible(actionControlVisible);

	if (actionControlVisible) { lstFactoryList.selectedIndex(0); }
}


void FactoryReport::onResize()
{
	Control::onResize();

	const auto origin = area().startPoint();
	const int leftWidth = 446;
	const auto dividerX = origin.x + 474;

	btnShowAll.position({origin.x + 16, origin.y + 14});
	btnShowSurface.position({origin.x + 16 + viewFilterSpacing.x, origin.y + 14});
	btnShowUnderground.position({origin.x + 16 + viewFilterSpacing.x * 2, origin.y + 14});

	btnShowActive.position({origin.x + 16, origin.y + 14 + viewFilterButtonSize.y + constants::MarginTight});
	btnShowIdle.position({origin.x + 16 + viewFilterSpacing.x, origin.y + 14 + viewFilterButtonSize.y + constants::MarginTight});
	btnShowDisabled.position({origin.x + 16 + viewFilterSpacing.x * 2, origin.y + 14 + viewFilterButtonSize.y + constants::MarginTight});

	cboFilterByProduct.position({origin.x + 334, origin.y + 14 + viewFilterButtonSize.y + constants::MarginTight});
	cboFilterByProduct.size({128, viewFilterButtonSize.y});

	lstFactoryList.position({origin.x + 16, origin.y + 144});
	lstFactoryList.size({leftWidth, area().size.y - 160});

	detailPanelRect = {
		{dividerX + 16, origin.y + 14},
		{area().endPoint().x - dividerX - 32, area().size.y - 28}
	};

	const int actionX = detailPanelRect.endPoint().x - mainButtonSize.x - 16;
	btnIdle.position({actionX, detailPanelRect.position.y + 44});
	btnClearProduction.position({actionX, detailPanelRect.position.y + 82});
	btnTakeMeThere.position({actionX, detailPanelRect.position.y + 120});

	const int prodCardY = detailPanelRect.position.y + 204;
	const int prodCardH = std::max(240, detailPanelRect.endPoint().y - prodCardY);
	const int prodListW = std::max(180, (detailPanelRect.size.x - 48) / 3);
	lstProducts.position({detailPanelRect.position.x + 16, prodCardY + 46});
	lstProducts.size({prodListW, std::max(160, prodCardH - 64)});

	const int descX = lstProducts.area().endPoint().x + 16 + 140;
	const int progY = prodCardY + prodCardH - 118;
	mTxtProductDescription.position({descX, prodCardY + 48});
	mTxtProductDescription.width(std::max(120, detailPanelRect.endPoint().x - descX - 18));
	mTxtProductDescription.height(std::max(60, prodCardH - 214));

	const int rightX = lstProducts.area().endPoint().x + 16;
	chkContinuous.position({rightX, progY - 30});
	btnQtyMinus.position({rightX + chkContinuous.size().x + 8, progY - 30});
	btnQtyPlus.position({btnQtyMinus.area().endPoint().x + 48, progY - 30});

	btnApply.position({detailPanelRect.endPoint().x - mainButtonSize.x - 16, prodCardY + 10});
}


/**
 * This has been overridden to handle some UI elements that need
 * special handling.
 */
void FactoryReport::onVisibilityChange(bool visible)
{
	Report::onVisibilityChange(visible);

	checkFactoryActionControls();

	const bool canEdit = visible && selectedFactory != nullptr && selectedFactory->isOperable();
	btnApply.visible(canEdit);
	chkContinuous.visible(canEdit);
	btnQtyMinus.visible(canEdit);
	btnQtyPlus.visible(canEdit);
}


void FactoryReport::filterButtonClicked(bool clearCbo)
{
	btnShowAll.toggle(false);
	btnShowSurface.toggle(false);
	btnShowUnderground.toggle(false);
	btnShowActive.toggle(false);
	btnShowIdle.toggle(false);
	btnShowDisabled.toggle(false);

	if (clearCbo) { cboFilterByProduct.clearSelected(); }
}


void FactoryReport::onShowAll()
{
	filterButtonClicked(true);
	btnShowAll.toggle(true);

	fillLists();
}


void FactoryReport::onShowSurface()
{
	filterButtonClicked(true);
	btnShowSurface.toggle(true);
	fillFactoryList(true);
}


void FactoryReport::onShowUnderground()
{
	filterButtonClicked(true);
	btnShowUnderground.toggle(true);
	fillFactoryList(false);
}


void FactoryReport::onShowActive()
{
	filterButtonClicked(true);
	btnShowActive.toggle(true);
	fillFactoryList(StructureState::Operational);
}


void FactoryReport::onShowIdle()
{
	filterButtonClicked(true);
	btnShowIdle.toggle(true);
	fillFactoryList(StructureState::Idle);
}


void FactoryReport::onShowDisabled()
{
	filterButtonClicked(true);
	btnShowDisabled.toggle(true);
	fillFactoryList(StructureState::Disabled);
}


void FactoryReport::onIdle()
{
	selectedFactory->forceIdle(btnIdle.isPressed());
}


void FactoryReport::onClearProduction()
{
	selectedFactory->productType(ProductType::PRODUCT_NONE);
	lstProducts.clearSelected();
	onProductFilterSelectionChange();
}


void FactoryReport::onTakeMeThere()
{
	if (selectedFactory)
	{
		if (mTakeMeThereHandler) { mTakeMeThereHandler(selectedFactory); }
	}
}


void FactoryReport::onApply()
{
	selectedFactory->productType(selectedProductType);
	if (selectedProductType != ProductType::PRODUCT_NONE)
	{
		selectedFactory->productionRemaining(mContinuous ? 0 : mQueueCount);
	}
	onProductFilterSelectionChange();
}


void FactoryReport::onCheckBoxContinuousChange()
{
	mContinuous = chkContinuous.checked();
	if (!mContinuous && mQueueCount < 1)
	{
		mQueueCount = 1;
	}
}


void FactoryReport::onQtyMinus()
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


void FactoryReport::onQtyPlus()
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


void FactoryReport::onListSelectionChange()
{
	selectedFactory = lstFactoryList.selectedFactory();

	if (!selectedFactory)
	{
		checkFactoryActionControls();
		return;
	}

	if (selectedFactory->structureId() == StructureID::SeedFactory) { factoryImage = &factorySeed; }
	else if (selectedFactory->structureId() == StructureID::SurfaceFactory) { factoryImage = &factoryAboveGround; }
	else if (selectedFactory->structureId() == StructureID::UndergroundFactory) { factoryImage = &factoryUnderGround; }

	btnIdle.toggle(selectedFactory->state() == StructureState::Idle);
	btnIdle.enabled(selectedFactory->isOperable());

	btnClearProduction.enabled(selectedFactory->isOperable());

	lstProducts.clear();
	if (selectedFactory->state() != StructureState::Destroyed)
	{
		for (auto item : selectedFactory->productList())
		{
			lstProducts.add(ProductCatalog::get(item).name, static_cast<int>(item));
		}
	}
	lstProducts.selectIf([productType = selectedFactory->productType()](const auto& item){ return item.userData == productType; });

	const bool operable = selectedFactory->isOperable();
	btnApply.visible(operable);
	chkContinuous.visible(operable);
	btnQtyMinus.visible(operable);
	btnQtyPlus.visible(operable);
	mContinuous = selectedFactory->isContinuousProduction();
	mQueueCount = mContinuous ? 1 : selectedFactory->productionRemaining();
	chkContinuous.checked(mContinuous);
}


void FactoryReport::onProductSelectionChange()
{
	selectedProductType = lstProducts.isItemSelected() ? static_cast<ProductType>(lstProducts.selected().userData) : ProductType::PRODUCT_NONE;
	mTxtProductDescription.text(productTypeInRange(selectedProductType) ? ProductCatalog::get(selectedProductType).description : "");
	if (selectedFactory && selectedProductType != ProductType::PRODUCT_NONE)
	{
		if (selectedProductType == selectedFactory->productType())
		{
			mContinuous = selectedFactory->isContinuousProduction();
			mQueueCount = mContinuous ? 1 : selectedFactory->productionRemaining();
		}
		else
		{
			mContinuous = defaultContinuousFor(selectedProductType);
			mQueueCount = 1;
		}
		chkContinuous.checked(mContinuous);
	}
}


void FactoryReport::onProductFilterSelectionChange()
{
	if (!cboFilterByProduct.isItemSelected()) { return; }
	filterButtonClicked(false);
	fillFactoryList(static_cast<ProductType>(cboFilterByProduct.selectionUserData()));
}


void FactoryReport::drawDetailPane(NAS2D::Renderer& renderer) const
{
	const NAS2D::Rectangle<int> headerCard{detailPanelRect.position, {detailPanelRect.size.x, 188}};
	const auto stateColor = selectedFactory->destroyed() || selectedFactory->disabled()
		? reportTheme::StatusDanger
		: (selectedFactory->isIdle() || selectedFactory->underConstruction())
			? reportTheme::StatusWarn
			: reportTheme::StatusGood;
	reportTheme::drawCard(renderer, headerCard, stateColor);

	const auto startPoint = headerCard.position;
	renderer.drawImage(*factoryImage, NAS2D::Point<int>{startPoint.x + 16, startPoint.y + 42});
	renderer.drawText(fontBigBold, selectedFactory->name(), NAS2D::Point<int>{startPoint.x + 16, startPoint.y + 8}, reportTheme::TextPrimary);

	const auto infoX = startPoint.x + 164;
	renderer.drawText(fontMediumBold, "Status:", NAS2D::Point<int>{infoX, startPoint.y + 44}, reportTheme::TextSecondary);
	renderer.drawText(fontMediumBold, selectedFactory->stateDescription(), NAS2D::Point<int>{infoX + fontMediumBold.width("Status:") + 10, startPoint.y + 44}, stateColor);

	renderer.drawText(fontMediumBold, "Resources Required", NAS2D::Point<int>{infoX, startPoint.y + 76}, reportTheme::AccentCyan);

	const auto labelWidth = fontMediumBold.width("Resources Required") + 16;

	// MINERAL RESOURCES
	const ProductionCost& productionCost = productCost(selectedFactory->productType());
	const std::array requiredResources{
		std::pair{ResourceNamesRefined[0], productionCost.resourceCost.resources[0]},
		std::pair{ResourceNamesRefined[1], productionCost.resourceCost.resources[1]},
		std::pair{ResourceNamesRefined[2], productionCost.resourceCost.resources[2]},
		std::pair{ResourceNamesRefined[3], productionCost.resourceCost.resources[3]},
	};
	auto pos = NAS2D::Point<int>{infoX, startPoint.y + 100};
	for (auto [title, value] : requiredResources)
	{
		drawLabelAndValueLeftJustify(pos, labelWidth, title, std::to_string(value), reportTheme::TextSecondary);
		pos.y += 16;
	}

	// POPULATION
	const auto workersAvailable = selectedFactory->populationAvailable().workers;
	const auto workersRequired = selectedFactory->populationRequirements().workers;
	bool isPopulationRequirementHighlighted = workersAvailable != workersRequired;
	auto text = std::to_string(workersAvailable) + " / " + std::to_string(workersRequired);
	drawLabelAndValueLeftJustify(pos, labelWidth, "Workers", text, (isPopulationRequirementHighlighted ? reportTheme::StatusDanger : reportTheme::StatusGood));
}


void FactoryReport::drawProductPane(NAS2D::Renderer& renderer) const
{
	const int prodCardY = detailPanelRect.position.y + 204;
	const int prodCardH = std::max(240, detailPanelRect.endPoint().y - prodCardY);
	const NAS2D::Rectangle<int> prodCard{{detailPanelRect.position.x, prodCardY}, {detailPanelRect.size.x, prodCardH}};
	reportTheme::drawCard(renderer, prodCard, reportTheme::AccentCyan);

	renderer.drawText(fontMediumBold, "Available Products", NAS2D::Point<int>{prodCard.position.x + 16, prodCard.position.y + 16}, reportTheme::TextPrimary);

	const int rightX = lstProducts.area().endPoint().x + 16;
	const int rightW = prodCard.endPoint().x - rightX - 18;

	if (selectedProductType != ProductType::PRODUCT_NONE)
	{
		renderer.drawText(fontBigBold, ProductCatalog::get(selectedProductType).name, NAS2D::Point<int>{rightX, prodCard.position.y + 10}, reportTheme::TextPrimary);
		renderer.drawImage(productImage(selectedProductType), NAS2D::Point<int>{rightX, prodCard.position.y + 48});
	}

	if (selectedFactory->isOperable())
	{
		const std::string qtyText = mContinuous ? "Loop" : ("x" + std::to_string(mQueueCount));
		const int slotLeft = btnQtyMinus.area().endPoint().x;
		const int slotWidth = btnQtyPlus.position().x - slotLeft;
		const int qtyX = slotLeft + (slotWidth - font.width(qtyText)) / 2;
		const int qtyY = btnQtyMinus.position().y + (btnQtyMinus.size().y - font.height()) / 2;
		renderer.drawText(font, qtyText, NAS2D::Point<int>{qtyX, qtyY}, mContinuous ? reportTheme::TextSecondary : reportTheme::AccentCyan);
	}

	if (selectedFactory->productType() == ProductType::PRODUCT_NONE)
	{
		return;
	}

	const int progY = prodCard.endPoint().y - 118;
	const NAS2D::Rectangle<int> progBox{{rightX, progY}, {std::max(180, rightW), 102}};
	reportTheme::drawPanelBox(renderer, progBox);

	const auto buildingName = "Building: " + ProductCatalog::get(selectedFactory->productType()).name;
	renderer.drawText(fontMediumBold, "Production Progress", NAS2D::Point<int>{progBox.position.x + 12, progBox.position.y + 8}, reportTheme::AccentCyan);
	renderer.drawText(fontMedium, buildingName, NAS2D::Point<int>{progBox.position.x + 12, progBox.position.y + 30}, reportTheme::TextPrimary);

	const auto progressBarSize = NAS2D::Vector<int>{std::max(120, progBox.size.x - 24), 22};
	const NAS2D::Rectangle<int> progressBarArea{{progBox.position.x + 12, progBox.position.y + 52}, progressBarSize};
	drawProgressBar(
		selectedFactory->productionTurnsCompleted(),
		selectedFactory->productionTurnsToComplete(),
		progressBarArea
	);

	const auto modeSuffix = selectedFactory->isContinuousProduction()
		? "   |   Mode: Always On"
		: ("   |   Queue: " + std::to_string(selectedFactory->productionRemaining()) + " left");
	const auto text = "Turns: " + std::to_string(selectedFactory->productionTurnsCompleted()) + " / " + std::to_string(selectedFactory->productionTurnsToComplete()) + modeSuffix;
	renderer.drawText(font, text, NAS2D::Point<int>{progBox.position.x + 12, progBox.position.y + 80}, reportTheme::TextSecondary);
}


void FactoryReport::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);
	ControlContainer::update();

	if (selectedFactory && selectedProductType != ProductType::PRODUCT_NONE)
	{
		mTxtProductDescription.draw(renderer);
	}
}


void FactoryReport::draw(NAS2D::Renderer& renderer) const
{
	if (!visible()) { return; }

	const auto origin = area().startPoint();
	const int dividerX = origin.x + 474;

	renderer.drawLine(
		NAS2D::Point<int>{dividerX, origin.y + 12},
		NAS2D::Point<int>{dividerX, area().endPoint().y - 12},
		reportTheme::DividerColor
	);
	renderer.drawText(font, "Filter by Product", NAS2D::Point<int>{cboFilterByProduct.position().x, cboFilterByProduct.position().y - font.height() - constants::MarginTight}, reportTheme::TextSecondary);

	// Left-column 3-tile KPI strip
	const auto allFactories = mStructureManager.getStructures<Factory>();
	int activeCount = 0;
	int idleOrOffCount = 0;
	for (const auto* f : allFactories)
	{
		if (f->operational() && !f->isIdle()) { ++activeCount; }
		else { ++idleOrOffCount; }
	}
	const int tileY = origin.y + 80;
	const int tileW = (446 - 16) / 3;
	const int tileH = 52;
	reportTheme::drawKpiTile(renderer, {{origin.x + 16, tileY}, {tileW, tileH}}, font, fontMediumBold, "TOTAL FACTORIES", std::to_string(allFactories.size()), reportTheme::TextPrimary);
	reportTheme::drawKpiTile(renderer, {{origin.x + 24 + tileW, tileY}, {tileW, tileH}}, font, fontMediumBold, "ACTIVE", std::to_string(activeCount), reportTheme::StatusGood);
	reportTheme::drawKpiTile(renderer, {{origin.x + 32 + tileW * 2, tileY}, {tileW, tileH}}, font, fontMediumBold, "IDLE / OFF", std::to_string(idleOrOffCount), idleOrOffCount > 0 ? reportTheme::StatusWarn : reportTheme::TextSecondary);

	if (selectedFactory)
	{
		drawDetailPane(renderer);
		drawProductPane(renderer);
	}
	else
	{
		reportTheme::drawEmptyStateCard(
			renderer,
			detailPanelRect,
			fontBigBold,
			fontMedium,
			"No Factory Selected",
			{
				lstFactoryList.isEmpty()
					? "No factories match the current filter."
					: "Select a factory on the left to inspect production.",
				"- Factories manufacture Robots, Trucks, Clothing, Medicine, and Parts.",
				"- Finished non-robot products require an operational Warehouse with space.",
				"- Overflow robots are stored in Warehouses until Robot Command slots open.",
				"- Select a factory on the left or change filters to inspect production.",
			},
			reportTheme::AccentCyan
		);
	}
}
