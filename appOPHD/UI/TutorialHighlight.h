#pragma once

#include <NAS2D/Math/Rectangle.h>
#include <NAS2D/Renderer/Color.h>

#include <cstdint>


namespace NAS2D
{
	class Renderer;
}


class TutorialHighlight
{
public:
	static constexpr NAS2D::Color Gold{255, 220, 92};

	struct Frame
	{
		int expansion;
		NAS2D::Color color;
	};

	void restart();
	Frame frame() const;
	void clear() { mTarget = {}; }
	void drawBox(NAS2D::Renderer& renderer, NAS2D::Rectangle<int> target);

private:
	NAS2D::Rectangle<int> mTarget{};
	uint64_t mStart = 0;
};
