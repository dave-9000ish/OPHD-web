#pragma once

#include <libControls/Control.h>

#include <NAS2D/Renderer/RectangleSkin.h>

#include <string>
#include <vector>


class ColonyHistory;
class PopulationModel;
class PopulationPool;
class Morale;

namespace NAS2D
{
	class Font;
}


class PopulationPanel : public Control
{
public:
	PopulationPanel(const PopulationModel& pop, const PopulationPool& popPool, const Morale& morale);
	~PopulationPanel() override;

	void residentialCapacity(int val) { mResidentialCapacity = val; }
	void chapCapacity(int val) { mChapCapacity = val; }
	void openAirWorld(bool val) { mOpenAirWorld = val; }

	void refreshMorale();
	void crimeRate(int val) { mCrimeRate = val; }
	int crimeRate() const { return mCrimeRate; }
	void colonyHistory(const ColonyHistory* history) { mColonyHistory = history; }
	void draw(NAS2D::Renderer& renderer) const override;

private:
	const NAS2D::Font& mFont;
	const NAS2D::Font& mFontBold;
	const NAS2D::Image& mIcons;
	NAS2D::RectangleSkin mSkin;

	struct MoraleRow
	{
		std::vector<std::string> lines;
		int value;
	};
	std::vector<MoraleRow> mMoraleRows;

	const PopulationModel& mPopulationModel;
	const PopulationPool& mPopulationPool;
	const Morale& mMorale;
	const ColonyHistory* mColonyHistory{nullptr};

	int mResidentialCapacity{0};
	int mChapCapacity{0};
	bool mOpenAirWorld{false};
	int mCrimeRate{0};
	int mPopulationPanelWidth{0};
	int mMinimumHeight{0};
};
