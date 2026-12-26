#include "RobotDeploymentSummary.h"

#include "../RobotPool.h"
#include "../CacheImage.h"
#include "../MapObjects/RobotTypeIndex.h"

#include <NAS2D/Renderer/Renderer.h>

#include <tuple>


RobotDeploymentSummary::RobotDeploymentSummary(const RobotPool& robotPool) :
	mRobotPool{robotPool},
	mUiIcons{getImage("ui/icons.png")}
{}


void RobotDeploymentSummary::draw(NAS2D::Renderer& renderer) const
{
	if (mRobotPool.currentControlCount() == 0 && mRobotPool.robotControlMax() == 0) { return; }

	const NAS2D::Rectangle<int> card{mRect.position, {96, 112}};
	renderer.drawBoxFilled(card, NAS2D::Color{16, 22, 32, 220});
	renderer.drawBox(card, NAS2D::Color{44, 58, 76});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{card.position, {card.size.x, 2}}, NAS2D::Color{64, 204, 236});

	auto position = mRect.position + NAS2D::Vector{6, 6};
	constexpr auto textOffset = NAS2D::Vector{30, 7};

	const auto robotCommandImageRect = NAS2D::Rectangle<int>{{231, 43}, {25, 25}};
	const auto diggerImageRect = NAS2D::Rectangle<int>{{181, 18}, {25, 25}};
	const auto dozerImageRect = NAS2D::Rectangle<int>{{206, 18}, {25, 25}};
	const auto minerImageRect = NAS2D::Rectangle<int>{{231, 18}, {25, 25}};

	const auto icons = {
		std::tuple{robotCommandImageRect, mRobotPool.currentControlCount(), mRobotPool.robotControlMax()},
		std::tuple{diggerImageRect, mRobotPool.getAvailableCount(RobotTypeIndex::Digger), mRobotPool.diggers().size()},
		std::tuple{dozerImageRect, mRobotPool.getAvailableCount(RobotTypeIndex::Dozer), mRobotPool.dozers().size()},
		std::tuple{minerImageRect, mRobotPool.getAvailableCount(RobotTypeIndex::Miner), mRobotPool.miners().size()},
	};

	for (const auto& [imageRect, parts, total] : icons)
	{
		renderer.drawSubImage(mUiIcons, position, imageRect);
		const auto text = std::to_string(parts) + " / " + std::to_string(total);
		renderer.drawText(Control::getDefaultFont(), text, position + textOffset, NAS2D::Color::White);
		position.y += 25;
	}
}
