#include "WarehouseInspector.h"

#include "ProgressBar.h"
#include "TextRender.h"

#include "../Constants/Strings.h"
#include "../Constants/UiConstants.h"

#include "../MapObjects/Structures/Warehouse.h"

#include <libOPHD/ProductCatalog.h>

#include <NAS2D/Renderer/Renderer.h>


WarehouseInspector::WarehouseInspector() :
	Window{constants::WindowWarehouseInspector},
	btnClose{"Close", {this, &WarehouseInspector::onClose}}
{
	size({284, 356});

	btnClose.size({72, 24});
	add(btnClose, {200, 322});
}


void WarehouseInspector::warehouse(const Warehouse* warehouse)
{
	mWarehouse = warehouse;
}


void WarehouseInspector::onClose()
{
	hide();
}


void WarehouseInspector::hide()
{
	Control::hide();
	mWarehouse = nullptr;
}


void WarehouseInspector::drawClientArea(NAS2D::Renderer& renderer) const
{
	if (!mWarehouse) { return; }

	const auto& pool = mWarehouse->products();
	const int capacity = pool.capacity();
	const int freeSpace = pool.availableStorage();
	const int used = capacity - freeSpace;

	const int labelWidth = 155;
	auto position = mRect.position + NAS2D::Vector{constants::Margin, 25};
	drawLabelAndValueLeftJustify(position, labelWidth, "Used:", std::to_string(used) + " / " + std::to_string(capacity));

	position.y += 18;
	drawProgressBar(used, capacity, NAS2D::Rectangle<int>{position, {mRect.size.x - constants::Margin * 2, 16}});

	position.y += 22;
	drawLabelAndValueLeftJustify(position, labelWidth, "Free:", std::to_string(freeSpace));

	position.y += 22;
	bool anyStored = false;
	for (size_t i = 0; i < ProductType::PRODUCT_COUNT; ++i)
	{
		const auto productType = static_cast<ProductType>(i);
		if (pool.count(productType) == 0) { continue; }
		if (storageRequiredPerUnit(productType) == 0) { continue; }

		anyStored = true;
		drawLabelAndValueLeftJustify(position, labelWidth, ProductCatalog::get(productType).name + ":", std::to_string(pool.count(productType)));
		position.y += 16;
	}

	if (!anyStored)
	{
		renderer.drawText(Control::getDefaultFont(), "Warehouse is currently empty.", position, NAS2D::Color{155, 170, 190});
	}
}
