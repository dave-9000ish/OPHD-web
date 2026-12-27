#pragma once

#include <libOPHD/StorableResources.h>

#include <libControls/Control.h>

#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Renderer/RectangleSkin.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Resource/Image.h>

#include <string>


class ColonyHistory;


class ResourceBreakdownPanel : public Control
{
public:
	ResourceBreakdownPanel();

	void playerResources(const StorableResources* resources) { mPlayerResources = resources; }
	void previousResources(const StorableResources& resources) { mPreviousResources = resources; }
	StorableResources& previousResources() { return mPreviousResources; }
	void economyStatus(std::string text, NAS2D::Color color);
	void operationalUpkeep(const StorableResources& upkeep) { mOperationalUpkeep = upkeep; }
	void colonyHistory(const ColonyHistory* history) { mColonyHistory = history; }
	void draw(NAS2D::Renderer& renderer) const override;

private:
	const NAS2D::Font& mFont;
	const NAS2D::Image& mIcons;
	NAS2D::RectangleSkin mSkin;

	StorableResources mPreviousResources;
	StorableResources mOperationalUpkeep;
	const StorableResources* mPlayerResources = nullptr;
	const ColonyHistory* mColonyHistory{nullptr};
	std::string mEconomyStatus;
	NAS2D::Color mEconomyStatusColor{155, 170, 190};
};
