#pragma once

#include <libControls/Window.h>
#include <libControls/Button.h>

#include <NAS2D/Renderer/Color.h>

#include <string>
#include <vector>


class WindowStack;
struct ColonyShipLanders;


class MajorEventAnnouncement : public Window
{
public:
	enum class AnnouncementType
	{
		ColonyShipCrash,
		ColonyShipCrashWithColonists,
		ColonyShipCrashWithCargo,
		ColonyShipCrashWithColonistsAndCargo,
	};

	MajorEventAnnouncement();

	void announcement(AnnouncementType announcementType);

	void onColonyShipCrash(WindowStack& windowStack, const ColonyShipLanders& colonyShipLanders);

	void drawClientArea(NAS2D::Renderer& renderer) const override;

protected:
	void onClose();

	AnnouncementType colonyShipCrashAnnouncement(const ColonyShipLanders& colonyShipLanders);

private:
	const NAS2D::Image& mHeader;
	std::string mStatusBadge;
	NAS2D::Color mStatusColor{NAS2D::Color::White};
	std::vector<std::string> mDetailLines;
	Button btnClose;
};
