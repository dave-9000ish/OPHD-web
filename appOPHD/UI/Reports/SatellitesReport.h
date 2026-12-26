#pragma once

#include "Report.h"

#include <NAS2D/Signal/Delegate.h>


namespace NAS2D
{
	class Font;
}

class StructureManager;
class ResearchTracker;
class PopulationModel;
struct SpaceProgram;


class SatellitesReport : public Report
{
public:
	using TakeMeThereDelegate = NAS2D::Delegate<void(const Structure*)>;

	SatellitesReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler);
	~SatellitesReport() override;

	void injectSpaceProgram(const SpaceProgram& spaceProgram, const ResearchTracker& researchTracker, const PopulationModel& populationModel);

	bool canView(const Structure& structure) override;
	void selectStructure(Structure&) override;
	void clearSelected() override;
	void fillLists() override;
	void refresh() override;

	void update() override;

private:
	void onResize() override;
	void draw(NAS2D::Renderer& renderer) const override;

	const StructureManager& mStructureManager;
	const SpaceProgram* mSpaceProgram = nullptr;
	const ResearchTracker* mResearchTracker = nullptr;
	const PopulationModel* mPopulationModel = nullptr;
	TakeMeThereDelegate mTakeMeThereHandler;

	const NAS2D::Font& font;
	const NAS2D::Font& fontBold;
	const NAS2D::Font& fontMedium;
	const NAS2D::Font& fontMediumBold;
	const NAS2D::Font& fontBigBold;
};
