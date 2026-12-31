#include "TutorialHighlight.h"

#include <NAS2D/Configuration.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Timer.h>
#include <NAS2D/Utility.h>

#include <algorithm>
#include <cmath>


void TutorialHighlight::restart()
{
	const auto animate = NAS2D::Utility<NAS2D::Configuration>::get()["options"].get<bool>("ambient-effects", true);
	mStart = animate ? NAS2D::Timer::tick() : 0;
}


TutorialHighlight::Frame TutorialHighlight::frame() const
{
	constexpr uint64_t durationMs = 350;
	const auto elapsed = NAS2D::Timer::tick() - mStart;
	if (!mStart || elapsed >= durationMs) { return {0, Gold}; }

	const float remaining = 1.0f - static_cast<float>(elapsed) / durationMs;
	const float scale = remaining * remaining;
	return {
		static_cast<int>(std::lround(22.0f * scale)),
		Gold.alphaFade(static_cast<uint8_t>(255.0f * (1.0f - scale)))
	};
}


void TutorialHighlight::drawBox(NAS2D::Renderer& renderer, NAS2D::Rectangle<int> target)
{
	if (target != mTarget)
	{
		mTarget = target;
		if (!target.empty()) { restart(); }
	}
	if (target.empty()) { return; }

	const auto [expansion, color] = frame();
	// Keep the top and left edges visible on the resource bar.
	const auto start = target.position;
	const auto box = target.inset({-std::min(start.x, expansion), -std::min(start.y, expansion)}, {-expansion, -expansion});
	renderer.drawBox(box, color);
	renderer.drawBox(box.inset(1), color);
}
