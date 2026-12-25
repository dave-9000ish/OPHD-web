#include "Window.h"

#include "LoadRectangleSkin.h"

#include <NAS2D/EnumMouseButton.h>
#include <NAS2D/Utility.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Renderer/Renderer.h>


Window::Window(std::string newTitle, const NAS2D::Font& titleFont) :
	mTitleFont{titleFont},
	mTitleBarLeft{getImage("ui/skin/window_title_left.png")},
	mTitleBarCenter{getImage("ui/skin/window_title_middle.png")},
	mTitleBarRight{getImage("ui/skin/window_title_right.png")},
	mBody{loadRectangleSkin("ui/skin/window")}
{
	title(newTitle);

	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseButtonDown().connect({this, &Window::onMouseDown});
	eventHandler.mouseButtonUp().connect({this, &Window::onMouseUp});
	eventHandler.mouseMotion().connect({this, &Window::onMouseMove});
}


Window::~Window()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseButtonDown().disconnect({this, &Window::onMouseDown});
	eventHandler.mouseButtonUp().disconnect({this, &Window::onMouseUp});
	eventHandler.mouseMotion().disconnect({this, &Window::onMouseMove});
}


void Window::onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!enabled() || !visible()) { return; }

	const auto titleBarBounds = NAS2D::Rectangle{mRect.position, {mRect.size.x, sWindowTitleBarHeight}};
	mMouseDrag = (button == NAS2D::MouseButton::Left && titleBarBounds.contains(position));
}


void Window::onMouseUp(NAS2D::MouseButton /*button*/, NAS2D::Point<int> /*position*/)
{
	mMouseDrag = false;
}


void Window::onMouseMove(NAS2D::Point<int> /*position*/, NAS2D::Vector<int> relative)
{
	if (!enabled() || !visible()) { return; }

	if (mMouseDrag && !mAnchored)
	{
		position(position() + relative);
	}
}

void Window::anchored(bool isAnchored)
{
	mAnchored = isAnchored;
}


void Window::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);

	ControlContainer::update();
}


void Window::draw(NAS2D::Renderer& renderer) const
{
	if (!visible()) { return; }

	drawTitleBar(renderer);
	drawClientArea(renderer);
}


void Window::drawTitleBar(NAS2D::Renderer& renderer) const
{
	const NAS2D::Rectangle<int> titleRect{mRect.position, {mRect.size.x, sWindowTitleBarHeight}};
	const NAS2D::Rectangle<int> bodyRect{{mRect.position.x, mRect.position.y + sWindowTitleBarHeight}, {mRect.size.x, mRect.size.y - sWindowTitleBarHeight}};

	renderer.drawBoxFilled(bodyRect, NAS2D::Color{20, 26, 36, 248});
	renderer.drawBoxFilled(titleRect, NAS2D::Color{12, 16, 23, 252});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{titleRect.position, {titleRect.size.x, 2}}, NAS2D::Color{64, 204, 236});
	renderer.drawBox(mRect, NAS2D::Color{50, 64, 84});
	renderer.drawLine(
		NAS2D::Point<int>{mRect.position.x + 1, mRect.position.y + sWindowTitleBarHeight},
		NAS2D::Point<int>{mRect.endPoint().x - 1, mRect.position.y + sWindowTitleBarHeight},
		NAS2D::Color{40, 52, 68}
	);

	renderer.drawText(mTitleFont, title(), NAS2D::Point<int>{mRect.position.x + 8, mRect.position.y + 4}, NAS2D::Color{235, 242, 250});
}


void Window::drawClientArea(NAS2D::Renderer& /*renderer*/) const
{
}


void Window::title(const std::string& title)
{
	mTitle = title;
}
