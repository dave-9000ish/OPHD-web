#pragma once

#include "Wrapper.h"

#include <NAS2D/Signal/Delegate.h>
#include <NAS2D/Math/Rectangle.h>

#include <cstdint>


class StructureManager;
class Structure;
class ColonyHistory;
class OreHaulRoutes;
class TechnologyCatalog;
class ResearchTracker;
class PopulationModel;
class RebelColony;
enum class SatelliteType;
struct SpaceProgram;
struct StorableResources;
struct Terraforming;

namespace NAS2D
{
	enum class KeyModifier : uint16_t;
	enum class KeyCode : uint32_t;
	enum class MouseButton;

	class Font;

	template <typename BaseType> struct Point;
	template <typename BaseType> struct Vector;
}


class ReportsState : public Wrapper
{
public:
	using TakeMeThereDelegate = NAS2D::Delegate<void(const Structure*)>;
	using ShowReportsDelegate = NAS2D::Delegate<void()>;
	using HideReportsDelegate = NAS2D::Delegate<void()>;
	using NextTurnDelegate = NAS2D::Delegate<void()>;
	using LaunchSatelliteDelegate = NAS2D::Delegate<void(SatelliteType)>;
	using LaunchPayloadDelegate = NAS2D::Delegate<void()>;
	using LaunchMissionDelegate = NAS2D::Delegate<void()>;
	using RebelActionDelegate = NAS2D::Delegate<void(int)>;

public:
	ReportsState(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler, ShowReportsDelegate showReportsHandler, HideReportsDelegate hideReportsHandler);

	~ReportsState() override;

	void showReport();
	void showReport(Structure& structure);
	void showResearchReport();
	void showPlanetaryDiplomacyTab();

	void injectOreHaulRoutes(const OreHaulRoutes& oreHaulRoutes);
	void injectColonyHistory(const ColonyHistory& history);
	void injectTechnology(TechnologyCatalog&, ResearchTracker&);
	void injectNextTurn(NextTurnDelegate handler, const int* turnCountPtr);
	void refreshActiveReports();
	void injectSpaceProgram(
		const SpaceProgram& spaceProgram,
		const StorableResources& resources,
		const ResearchTracker& researchTracker,
		const PopulationModel& populationModel,
		LaunchSatelliteDelegate launchSatelliteHandler,
		LaunchPayloadDelegate launchPayloadHandler
	);
	void injectPlanetary(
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

	void clearLists();

	void initialize() override;
	State* update() override;

protected:
	void onActivate() override;
	void onDeactivate() override;

	void onWindowResized(NAS2D::Vector<int> newSize);
	void onTakeMeThere(const Structure* structure);
	void onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier mod, bool repeat);
	void onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position);
	void onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> relative);
	void onExit();

	void deselectAllPanels();

private:
	const NAS2D::Font& fontMain;
	const StructureManager& mStructureManager;
	TakeMeThereDelegate mTakeMeThereHandler;
	ShowReportsDelegate mShowReportsHandler;
	HideReportsDelegate mHideReportsHandler;
	NextTurnDelegate mNextTurnHandler;
	const int* mTurnCountPtr{nullptr};
	NAS2D::Rectangle<int> mNextTurnRect{};
	bool mNextTurnHovered{false};
};
