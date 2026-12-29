#pragma once

#include "Report.h"

#include <libControls/Button.h>

#include <NAS2D/Math/Rectangle.h>
#include <NAS2D/Signal/Delegate.h>

#include <cstdint>


namespace NAS2D
{
	enum class MouseButton;
	template <typename BaseType> struct Point;
}

class StructureManager;
class ResearchTracker;
struct Terraforming;
struct SpaceProgram;
class RebelColony;
struct StorableResources;
class PopulationModel;


class PlanetaryReport : public Report
{
public:
	using TakeMeThereDelegate = NAS2D::Delegate<void(const Structure*)>;
	using LaunchMissionDelegate = NAS2D::Delegate<void()>;
	using RebelActionDelegate = NAS2D::Delegate<void(int)>; // 0=accept, 1=decline, 2=send food aid, 3=trade CM->RM, 4=trade CN->RN

	PlanetaryReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler);
	~PlanetaryReport() override;

	void injectState(
		const Terraforming& terraforming,
		const RebelColony& rebels,
		const SpaceProgram& spaceProgram,
		const StorableResources& resources,
		const ResearchTracker& researchTracker,
		const PopulationModel& populationModel,
		LaunchMissionDelegate launchMirrorHandler,
		LaunchMissionDelegate launchCometHandler,
		RebelActionDelegate rebelActionHandler
	);

	void showDiplomacyTab();

	bool canView(const Structure&) override { return false; }
	void selectStructure(Structure&) override {}
	void clearSelected() override {}
	void fillLists() override;
	void refresh() override;

	void update() override;
	void draw(NAS2D::Renderer& renderer) const override;

protected:
	void onResize() override;
	void onVisibilityChange(bool visible) override;

private:
	void onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position);
	void onLaunchMirror();
	void onLaunchComet();
	void onAcceptOffer();
	void onDeclineOffer();
	void onSendFoodAid();
	void onTradeCmRm();
	void onTradeCnRn();
	void updateButtonState();
	void updateButtonPositions();
	void drawTerraformingTab(NAS2D::Renderer& renderer) const;
	void drawDiplomacyTab(NAS2D::Renderer& renderer) const;

	const StructureManager& mStructureManager;
	TakeMeThereDelegate mTakeMeThereHandler;

	const Terraforming* mTerraforming{nullptr};
	const RebelColony* mRebels{nullptr};
	const SpaceProgram* mSpaceProgram{nullptr};
	const StorableResources* mResources{nullptr};
	const ResearchTracker* mResearchTracker{nullptr};
	const PopulationModel* mPopulationModel{nullptr};

	LaunchMissionDelegate mLaunchMirrorHandler;
	LaunchMissionDelegate mLaunchCometHandler;
	RebelActionDelegate mRebelActionHandler;

	int mActiveSubTab = 0; // 0=Terraforming, 1=Diplomacy & Rebels
	NAS2D::Rectangle<int> mSubTabTerraformRect{};
	NAS2D::Rectangle<int> mSubTabDiplomacyRect{};

	Button btnLaunchMirror;
	Button btnLaunchComet;
	Button btnAcceptOffer;
	Button btnDeclineOffer;
	Button btnSendFoodAid;
	Button btnTradeCmRm;
	Button btnTradeCnRn;
};
