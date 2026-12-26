#include "NotificationWindow.h"

#include "../CacheImage.h"

#include <NAS2D/StringFrom.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>


NotificationWindow::NotificationWindow(TakeMeThereDelegate takeMeThereHandler):
	mIcons{getImage("ui/icons.png")},
	mTakeMeThereHandler{takeMeThereHandler}
{
	size({360, 250});

	add(btnOkay, {280, 216});
	btnOkay.size({68, 24});

	add(btnTakeMeThere, {12, 216});
	btnTakeMeThere.size({120, 24});
	btnTakeMeThere.hide();

	add(btnAction, {138, 216});
	btnAction.size({136, 24});
	btnAction.hide();

	add(mMessageArea, {12, 66});
	mMessageArea.size({336, 120});
}


void NotificationWindow::notification(const NotificationArea::Notification& notification)
{
	mNotification = notification;
	title(mNotification.brief);
	mMessageArea.text(mNotification.message);
	btnTakeMeThere.visible(mNotification.hasMapCoordinate());
	btnAction.text(mNotification.actionText);
	btnAction.position({position().x + (mNotification.hasMapCoordinate() ? 138 : 12), position().y + 216});
	btnAction.visible(mNotification.hasAction());
}


void NotificationWindow::onVisibilityChange(bool isVisible)
{
	Window::onVisibilityChange(isVisible);

	if (!enabled() || !visible()) { return; }
	btnTakeMeThere.visible(mNotification.hasMapCoordinate());
	btnAction.position({position().x + (mNotification.hasMapCoordinate() ? 138 : 12), position().y + 216});
	btnAction.visible(mNotification.hasAction());
}


void NotificationWindow::onOkayClicked()
{
	hide();
}


void NotificationWindow::onTakeMeThereClicked()
{
	if (mTakeMeThereHandler) { mTakeMeThereHandler(mNotification.position); }
	hide();
}


void NotificationWindow::onActionClicked()
{
	if (mNotification.hasAction())
	{
		mNotification.action();
	}
	hide();
}


void NotificationWindow::drawClientArea(NAS2D::Renderer& renderer) const
{
	const auto iconLocation = position() + NAS2D::Vector{10, 30};
	drawNotificationIcon(renderer, iconLocation, mNotification.type, mIcons);

	renderer.drawLine(
		NAS2D::Point<int>{position().x + 8, position().y + 58},
		NAS2D::Point<int>{area().endPoint().x - 8, position().y + 58},
		NAS2D::Color{44, 58, 76}
	);

	if (mNotification.hasMapCoordinate())
	{
		const auto& font = getDefaultFont();
		const auto textPosition = position() + NAS2D::Vector{12, 194};
		const auto text = "At location: " + NAS2D::stringFrom(mNotification.position.xy);
		renderer.drawText(font, text, textPosition, NAS2D::Color{155, 170, 190});
	}
}
