#include "ProgressBar.h"

#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Math/Rectangle.h>

#include <algorithm>


void drawProgressBar(int value, int max, NAS2D::Rectangle<int> rect, int padding)
{
	const auto clippedValue = std::clamp(value, 0, max);
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	renderer.drawBoxFilled(rect, NAS2D::Color{16, 22, 30});
	renderer.drawBox(rect, NAS2D::Color{52, 68, 88});

	if (max > 0)
	{
		auto innerRect = rect.inset(padding);
		innerRect.size.x = innerRect.size.x * clippedValue / max;
		if (innerRect.size.x > 0 && innerRect.size.y > 0)
		{
			renderer.drawBoxFilled(innerRect, NAS2D::Color{42, 178, 152});
			if (innerRect.size.y >= 6)
			{
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{innerRect.position, {innerRect.size.x, 2}}, NAS2D::Color{88, 225, 198});
			}
		}
	}
}
