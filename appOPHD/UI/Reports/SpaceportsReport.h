#pragma once

#include "Report.h"

#include "../StructureListBox.h"

#include <libOPHD/SpaceProgram.h>

#include <libControls/Button.h>

#include <NAS2D/Signal/Delegate.h>


namespace NAS2D
{
	class Font;
}

class StructureManager;
class ResearchTracker;
class PopulationModel;
struct StorableResources;


class SpaceportsReport : public Report
{
public:
	using TakeMeThereDelegate = NAS2D::Delegate<void(const Structure*)>;
	using LaunchSatelliteDelegate = NAS2D::Delegate<void(SatelliteType)>;
	using LaunchPayloadDelegate = NAS2D::Delegate<void()>;
	using CloseReportsDelegate = NAS2D::Delegate<void()>;

	SpaceportsReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler);
	~SpaceportsReport() override;

	void injectSpaceProgram(
		const SpaceProgram& spaceProgram,
		const StorableResources& resources,
		const ResearchTracker& researchTracker,
		const PopulationModel& populationModel,
		LaunchSatelliteDelegate launchSatelliteHandler,
		LaunchPayloadDelegate launchPayloadHandler,
		CloseReportsDelegate closeReportsHandler
	);

	bool canView(const Structure& structure) override;
	void selectStructure(Structure& structure) override;
	void clearSelected() override;
	void fillLists() override;
	void refresh() override;

	void update() override;

private:
	void onResize() override;
	void onVisibilityChange(bool visible) override;
	void onSelectionChange();
	void onTakeMeThere();
	void onLaunchCommsat();
	void onLaunchSolarPowerSat();
	void onLaunchSurveySat();
	void onLaunchOrbitalPayload();
	void updateButtonStates();

	void draw(NAS2D::Renderer& renderer) const override;

	const StructureManager& mStructureManager;
	const SpaceProgram* mSpaceProgram = nullptr;
	const StorableResources* mResources = nullptr;
	const ResearchTracker* mResearchTracker = nullptr;
	const PopulationModel* mPopulationModel = nullptr;

	TakeMeThereDelegate mTakeMeThereHandler;
	LaunchSatelliteDelegate mLaunchSatelliteHandler;
	LaunchPayloadDelegate mLaunchPayloadHandler;
	CloseReportsDelegate mCloseReportsHandler;

	const NAS2D::Font& font;
	const NAS2D::Font& fontBold;
	const NAS2D::Font& fontMedium;
	const NAS2D::Font& fontMediumBold;
	const NAS2D::Font& fontBigBold;

	StructureListBox lstSpaceports;
	Structure* mSelectedStructure = nullptr;

	Button btnTakeMeThere;
	Button btnLaunchCommsat;
	Button btnLaunchSolarSat;
	Button btnLaunchSurveySat;
	Button btnLaunchPayload;
};
