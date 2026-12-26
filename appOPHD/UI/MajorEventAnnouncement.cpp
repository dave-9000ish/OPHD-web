#include "MajorEventAnnouncement.h"

#include "../CacheFont.h"
#include "../CacheImage.h"
#include "../Constants/UiConstants.h"
#include "../States/ColonyShip.h"

#include <libControls/WindowStack.h>

#include <NAS2D/Renderer/Renderer.h>


MajorEventAnnouncement::MajorEventAnnouncement() :
	Window{"Colony Ship Deorbit"},
	mHeader{getImage("ui/interface/colony_ship_crash.png")},
	btnClose{"Okay", {this, &MajorEventAnnouncement::onClose}}
{
	position({0, 0});
	size({522, 376});

	add(btnClose, {5, 344});
	btnClose.size({512, 26});

	anchored(true);
}


void MajorEventAnnouncement::onClose()
{
	hide();
}


MajorEventAnnouncement::AnnouncementType MajorEventAnnouncement::colonyShipCrashAnnouncement(const ColonyShipLanders& colonyShipLanders)
{
	if (colonyShipLanders.colonist && colonyShipLanders.cargo)
		return MajorEventAnnouncement::AnnouncementType::ColonyShipCrashWithColonistsAndCargo;

	if (colonyShipLanders.colonist)
		return MajorEventAnnouncement::AnnouncementType::ColonyShipCrashWithColonists;

	if (colonyShipLanders.cargo)
		return MajorEventAnnouncement::AnnouncementType::ColonyShipCrashWithCargo;

	return MajorEventAnnouncement::AnnouncementType::ColonyShipCrash;
}


void MajorEventAnnouncement::announcement(AnnouncementType announcementType)
{
	mDetailLines.clear();
	switch (announcementType)
	{
	case AnnouncementType::ColonyShipCrash:
		mStatusBadge = "EVACUATION COMPLETE";
		mStatusColor = NAS2D::Color{82, 224, 146};
		mDetailLines.emplace_back("All colonists and cargo landers evacuated safely before the colony ship");
		mDetailLines.emplace_back("deorbited and burned up in the atmosphere.");
		break;
	case AnnouncementType::ColonyShipCrashWithColonists:
		mStatusBadge = "COLONISTS LOST IN DEORBIT";
		mStatusColor = NAS2D::Color{238, 92, 92};
		mDetailLines.emplace_back("Colony ship deorbited and crashed with colonists still on board!");
		mDetailLines.emplace_back("All cargo landers evacuated safely. Colony morale has suffered a severe hit.");
		break;
	case AnnouncementType::ColonyShipCrashWithCargo:
		mStatusBadge = "ALL COLONISTS SAFE - CARGO LOST";
		mStatusColor = NAS2D::Color{242, 188, 78};
		mDetailLines.emplace_back("All colonists evacuated safely before deorbit!");
		mDetailLines.emplace_back("However, cargo landers remained aboard when the ship burned up.");
		break;
	case AnnouncementType::ColonyShipCrashWithColonistsAndCargo:
		mStatusBadge = "CATASTROPHIC DEORBIT LOSSES";
		mStatusColor = NAS2D::Color{238, 92, 92};
		mDetailLines.emplace_back("Colony ship deorbited with both colonists and cargo still on board!");
		mDetailLines.emplace_back("Colony morale has suffered a severe hit.");
		break;
	}
}


void MajorEventAnnouncement::onColonyShipCrash(WindowStack& windowStack, const ColonyShipLanders& colonyShipLanders)
{
	windowStack.bringToFront(*this);
	const int colonist = colonyShipLanders.colonist;
	const int cargo = colonyShipLanders.cargo;

	mDetailLines.clear();
	if (colonist == 0 && cargo == 0)
	{
		mStatusBadge = "EVACUATION COMPLETE";
		mStatusColor = NAS2D::Color{82, 224, 146};
		mDetailLines.emplace_back("All colonists and cargo landers evacuated safely before the colony ship");
		mDetailLines.emplace_back("deorbited and burned up in the atmosphere.");
	}
	else if (colonist > 0 && cargo == 0)
	{
		mStatusBadge = "COLONISTS LOST IN DEORBIT";
		mStatusColor = NAS2D::Color{238, 92, 92};
		mDetailLines.push_back(
			"Colony ship deorbited with " + std::to_string(colonist) +
			(colonist == 1 ? " Colonist Lander (~50 colonists)" : " Colonist Landers (~" + std::to_string(colonist * 50) + " colonists)") +
			" still aboard!"
		);
		mDetailLines.emplace_back("All cargo landers evacuated safely. Colony morale has suffered a severe hit.");
	}
	else if (colonist == 0 && cargo > 0)
	{
		mStatusBadge = "ALL COLONISTS SAFE - CARGO LOST";
		mStatusColor = NAS2D::Color{242, 188, 78};
		mDetailLines.emplace_back("All colonists evacuated safely before deorbit!");
		mDetailLines.push_back(
			"However, " + std::to_string(cargo) +
			(cargo == 1 ? " Cargo Lander was" : " Cargo Landers were") +
			" lost aboard the ship."
		);
	}
	else
	{
		mStatusBadge = "CATASTROPHIC DEORBIT LOSSES";
		mStatusColor = NAS2D::Color{238, 92, 92};
		mDetailLines.push_back(
			"Colony ship deorbited with " + std::to_string(colonist) +
			(colonist == 1 ? " Colonist Lander" : " Colonist Landers") +
			" (~" + std::to_string(colonist * 50) + " colonists)"
		);
		mDetailLines.push_back(
			"and " + std::to_string(cargo) +
			(cargo == 1 ? " Cargo Lander" : " Cargo Landers") +
			" still aboard! Severe morale loss."
		);
	}

	show();
}


void MajorEventAnnouncement::drawClientArea(NAS2D::Renderer& renderer) const
{
	renderer.drawImage(mHeader, position() + NAS2D::Vector{5, 25});

	const auto& fontBold = getFontBold();
	const auto& font = Control::getDefaultFont();
	renderer.drawText(fontBold, mStatusBadge, position() + NAS2D::Vector{12, 286}, mStatusColor);

	int y = 306;
	for (const auto& line : mDetailLines)
	{
		renderer.drawText(font, line, position() + NAS2D::Vector{12, y}, NAS2D::Color{225, 232, 240});
		y += 17;
	}
}
