#pragma once

#include "IconGrid.h"

#include <libOPHD/EnumProductType.h>
#include <libOPHD/ProductionCost.h>

#include <libControls/Window.h>
#include <libControls/Button.h>
#include <libControls/CheckBox.h>

#include <NAS2D/Timer.h>

#include <string>


class Factory;


/**
 * Implements a Factory Production dialog interface.
 */
class FactoryProduction : public Window
{
public:
	FactoryProduction();

	void factory(Factory* newFactory);
	Factory* factory() { return mFactory; }

	void hide() override;

	void drawClientArea(NAS2D::Renderer& renderer) const override;

protected:
	void onProductSelectionChange(const IconGridItem* item);
	void onClearSelection();
	void onApply();
	void onOkay();
	void onCancel();
	void onCheckBoxIdleChange();
	void onCheckBoxContinuousChange();
	void onQtyMinus();
	void onQtyPlus();

	void clearProduct();

private:
	Factory* mFactory;

	ProductType mProduct;
	ProductionCost mProductCost;
	bool mContinuous = true;
	int mQueueCount = 1;

	IconGrid mProductGrid;

	CheckBox chkContinuous;
	Button btnQtyMinus;
	Button btnQtyPlus;
	CheckBox chkIdle;

	Button btnClearSelection;
	Button btnApply;
	Button btnOkay;
	Button btnCancel;

	mutable NAS2D::Timer mFeedbackTimer;
	std::string mFeedbackText;
	mutable bool mFeedbackActive{false};
};
