#include "ReportsState.h"

#include "../CacheImage.h"
#include "../CacheFont.h"
#include "../Constants/UiConstants.h"
#include "../StructureManager.h"

#include "../UI/Reports/Report.h"
#include "../UI/Reports/ReportTheme.h"

#include "../UI/Reports/FactoryReport.h"
#include "../UI/Reports/MineReport.h"
#include "../UI/Reports/PlanetaryReport.h"
#include "../UI/Reports/ResearchReport.h"
#include "../UI/Reports/SatellitesReport.h"
#include "../UI/Reports/SpaceportsReport.h"
#include "../UI/Reports/TelemetryReport.h"
#include "../UI/Reports/WarehouseReport.h"

#include <NAS2D/EnumKeyCode.h>
#include <NAS2D/EnumMouseButton.h>
#include <NAS2D/Utility.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Math/Point.h>
#include <NAS2D/Math/Vector.h>

#include <array>


namespace
{
	enum class NavigationPanel
	{
		Research,
		Telemetry,
		Production,
		Warehouse,
		Mines,
		Satellites,
		Spaceports,
		Planetary,
		Exit
	};

	constexpr auto ResearchPanelIndex = static_cast<size_t>(NavigationPanel::Research);
	constexpr auto TelemetryPanelIndex = static_cast<size_t>(NavigationPanel::Telemetry);
	constexpr auto MinePanelIndex = static_cast<size_t>(NavigationPanel::Mines);
	constexpr auto SatellitesPanelIndex = static_cast<size_t>(NavigationPanel::Satellites);
	constexpr auto SpaceportsPanelIndex = static_cast<size_t>(NavigationPanel::Spaceports);
	constexpr auto PlanetaryPanelIndex = static_cast<size_t>(NavigationPanel::Planetary);
	constexpr auto ExitPanelIndex = static_cast<size_t>(NavigationPanel::Exit);


	class Panel
	{
	public:
		Panel() = default;
		Panel(Report* newReport, std::string newName, const NAS2D::Image* newIcon) :
			report{newReport},
			name{newName},
			icon{newIcon}
		{}

		void select(Structure& structure)
		{
			selected(true);
			report->visible(true);
			report->refresh();
			report->selectStructure(structure);
		}

		void selected(bool isSelected)
		{
			mIsSelected = isSelected;
			if (report)
			{
				report->enabled(isSelected);
			}
		}

		bool selected() const
		{
			return mIsSelected;
		}

		void highlighted(bool isHighlighted)
		{
			mIsHighlighted = isHighlighted;
		}

		bool highlighted() const
		{
			return mIsHighlighted;
		}

	public:
		Report* report = nullptr;
		std::string name;
		const NAS2D::Image* icon = nullptr;

		NAS2D::Rectangle<int> tabArea;
		NAS2D::Point<int> textPosition;
		NAS2D::Point<int> iconPosition;

	private:
		bool mIsSelected = false;
		bool mIsHighlighted = false;
	};


	static std::array<Panel, 9> panels;


	void initializePanels(const StructureManager& structureManager, ReportsState::TakeMeThereDelegate takeMeThereHandler)
	{
		/* NOTE: Matches the order in enum NavigationPanel */
		panels = std::array<Panel, 9>{
			Panel{new ResearchReport(structureManager, takeMeThereHandler), "Research", &getImage("ui/icons/research.png")},
			Panel{new TelemetryReport(structureManager, takeMeThereHandler), "Telemetry", &getImage("ui/icons/telemetry.png")},
			Panel{new FactoryReport(structureManager, takeMeThereHandler), "Factories", &getImage("ui/icons/production.png")},
			Panel{new WarehouseReport(structureManager, takeMeThereHandler), "Warehouses", &getImage("ui/icons/warehouse.png")},
			Panel{new MineReport(structureManager, takeMeThereHandler), "Mines", &getImage("ui/icons/mine.png")},
			Panel{new SatellitesReport(structureManager, takeMeThereHandler), "Satellites", &getImage("ui/icons/satellite.png")},
			Panel{new SpaceportsReport(structureManager, takeMeThereHandler), "Spaceports", &getImage("ui/icons/spaceport.png")},
			Panel{new PlanetaryReport(structureManager, takeMeThereHandler), "Planetary", &getImage("ui/icons/planetary.png")},
			Panel{nullptr, "", &getImage("ui/icons/exit.png")}
		};

		for (auto& panel : panels)
		{
			auto* report = panel.report;
			if (report)
			{
				report->hide();
			}
		}
	}


	void onResizeTabBar(int width, const NAS2D::Font& font, NAS2D::Rectangle<int>& nextTurnRect)
	{
		auto& exitPanel = panels[ExitPanelIndex];
		exitPanel.tabArea = {{width - 48, 0}, {48, 48}};
		exitPanel.iconPosition = {width - 40, 8};

		constexpr int nextTurnW = 144;
		nextTurnRect = {{exitPanel.tabArea.position.x - nextTurnW, 0}, {nextTurnW, 48}};

		int remaining_width = nextTurnRect.position.x;
		const auto panelSize = NAS2D::Vector{remaining_width / static_cast<int>(panels.size() - 1), 48};

		auto panelPosition = NAS2D::Point{0, 0};
		for (std::size_t i = 0; i < panels.size() - 1; ++i)
		{
			auto& panel = panels[i];
			const auto thisWidth = (i == panels.size() - 2)
				? (nextTurnRect.position.x - panelPosition.x)
				: panelSize.x;
			const auto thisSize = NAS2D::Vector{thisWidth, 48};
			panel.tabArea = NAS2D::Rectangle{panelPosition, thisSize};
			constexpr int iconDrawSize = 24;
			constexpr int iconGap = 6;
			const int totalContentW = iconDrawSize + iconGap + font.width(panel.name);
			const int startX = panelPosition.x + (thisSize.x - totalContentW) / 2;
			panel.iconPosition = {startX, (48 - iconDrawSize) / 2};
			panel.textPosition = {startX + iconDrawSize + iconGap, (48 - font.height()) / 2};
			panelPosition.x += thisWidth;
		}
	}


	void drawPanel(NAS2D::Renderer& renderer, Panel& panel, const NAS2D::Font& font, bool isExitPanel)
	{
		if (isExitPanel)
		{
			if (panel.highlighted())
			{
				renderer.drawBoxFilled(panel.tabArea, NAS2D::Color{80, 28, 34});
			}
			const auto exitColor = panel.highlighted() ? NAS2D::Color{255, 145, 145} : reportTheme::TextSecondary;
			renderer.drawImage(*panel.icon, panel.iconPosition, 1.0f, exitColor);
			return;
		}

		auto drawColor = reportTheme::TextSecondary;
		if (panel.selected())
		{
			renderer.drawBoxFilled(panel.tabArea, reportTheme::TabActiveBg);
			renderer.drawBoxFilled(
				NAS2D::Rectangle<int>{{panel.tabArea.position.x, panel.tabArea.endPoint().y - 3}, {panel.tabArea.size.x, 3}},
				reportTheme::AccentCyan
			);
			drawColor = reportTheme::TextPrimary;

			if (panel.report)
			{
				panel.report->update();
			}
		}
		else if (panel.highlighted())
		{
			renderer.drawBoxFilled(panel.tabArea, reportTheme::TabHoverBg);
			drawColor = NAS2D::Color{210, 224, 240};
		}

		renderer.drawText(font, panel.name, panel.textPosition, drawColor);
		renderer.drawImage(*panel.icon, panel.iconPosition.to<float>(), 0.75f, drawColor);
	}
}


ReportsState::ReportsState(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler, ShowReportsDelegate showReportsHandler, HideReportsDelegate hideReportsHandler) :
	fontMain{getFontBold(14)},
	mStructureManager{structureManager},
	mTakeMeThereHandler{takeMeThereHandler},
	mShowReportsHandler{showReportsHandler},
	mHideReportsHandler{hideReportsHandler}
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.windowResized().connect({this, &ReportsState::onWindowResized});
	eventHandler.keyDown().connect({this, &ReportsState::onKeyDown});
	eventHandler.mouseButtonDown().connect({this, &ReportsState::onMouseDown});
	eventHandler.mouseMotion().connect({this, &ReportsState::onMouseMove});
}


ReportsState::~ReportsState()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.windowResized().disconnect({this, &ReportsState::onWindowResized});
	eventHandler.keyDown().disconnect({this, &ReportsState::onKeyDown});
	eventHandler.mouseButtonDown().disconnect({this, &ReportsState::onMouseDown});
	eventHandler.mouseMotion().disconnect({this, &ReportsState::onMouseMove});

	for (Panel& panel : panels)
	{
		delete panel.report;
	}
}


void ReportsState::initialize()
{
	initializePanels(mStructureManager, {this, &ReportsState::onTakeMeThere});
	const auto size = NAS2D::Utility<NAS2D::Renderer>::get().size().to<int>();
	onWindowResized(size);
}


void ReportsState::onActivate()
{
	bool anySelected = false;
	for (auto& panel : panels)
	{
		if (panel.selected()) { anySelected = true; }
		if (panel.report)
		{
			panel.report->fillLists();
			panel.report->refresh();
			panel.report->visible(panel.selected());
		}
	}
	if (!anySelected && panels[ResearchPanelIndex].report)
	{
		panels[ResearchPanelIndex].selected(true);
		panels[ResearchPanelIndex].report->visible(true);
	}
}


void ReportsState::onDeactivate()
{
	for (auto& panel : panels)
	{
		if (panel.report)
		{
			panel.report->hide();
			panel.report->clearSelected();
		}

		panel.selected(false);
	}
}


void ReportsState::onWindowResized(NAS2D::Vector<int> newSize)
{
	onResizeTabBar(newSize.x, fontMain, mNextTurnRect);
	for (Panel& panel : panels)
	{
		if (panel.report)
		{
			panel.report->area({{0, 48}, NAS2D::Vector{newSize.x, newSize.y - 48}});
		}
	}
}


void ReportsState::onTakeMeThere(const Structure* structure)
{
	// Ignore events that come from an inactive tab
	// This is a bit of a hack to fix a bug where non-visible reports respond to events
	// It would be cleaner to have non-visible reports not process user input
	// A better fix relies up reworking event dispatch
	for (auto& panel : panels)
	{
		if (panel.report)
		{
			if (panel.report->canView(*structure) && !panel.selected())
			{
				return;
			}
		}
	}

	if (mTakeMeThereHandler) { mTakeMeThereHandler(structure); }
}


void ReportsState::onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier /*mod*/, bool /*repeat*/)
{
	if (!active())
	{
		return;
	}

	if (key == NAS2D::KeyCode::Escape)
	{
		onExit();
	}
}


void ReportsState::onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!active())
	{
		return;
	}

	// ignore clicks in the UI area.
	if (!NAS2D::Rectangle<int>{{0, 0}, {NAS2D::Utility<NAS2D::Renderer>::get().size().x, 48}}.contains(position))
	{
		return;
	}

	if (button == NAS2D::MouseButton::Left)
	{
		if (mNextTurnHandler && mNextTurnRect.contains(position))
		{
			mNextTurnHandler();
			return;
		}

		bool matchedAny = false;
		for (const Panel& panel : panels)
		{
			if (panel.tabArea.contains(position))
			{
				matchedAny = true;
				break;
			}
		}
		if (!matchedAny)
		{
			return;
		}

		for (Panel& panel : panels)
		{
			bool selected = panel.tabArea.contains(position);
			panel.selected(selected);

			if (panel.report)
			{
				panel.report->visible(selected);
			}
		}
	}

	if (panels[ExitPanelIndex].selected())
	{
		onExit();
	}
}


void ReportsState::onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> /*relative*/)
{
	mNextTurnHovered = mNextTurnRect.contains(position);
	for (auto& panel : panels)
	{
		panel.highlighted(panel.tabArea.contains(position));
	}
}


void ReportsState::onExit()
{
	deselectAllPanels();

	for (auto& panel : panels)
	{
		if (panel.report)
		{
			panel.report->clearSelected();
		}
	}

	if (mHideReportsHandler) { mHideReportsHandler(); }
}


void ReportsState::deselectAllPanels()
{
	for (auto& panel : panels)
	{
		panel.selected(false);
		if (panel.report)
		{
			panel.report->visible(false);
		}
	}
}


void ReportsState::showReport()
{
	if (mShowReportsHandler)
	{
		mShowReportsHandler();
	}
}


void ReportsState::showReport(Structure& structure)
{
	for (auto& panel : panels)
	{
		if (panel.report && panel.report->canView(structure))
		{
			deselectAllPanels();
			panel.selected(true);
			showReport();
			panel.select(structure);
			return;
		}
	}
}


void ReportsState::showResearchReport()
{
	deselectAllPanels();

	auto& researchPanel = panels[ResearchPanelIndex];
	researchPanel.selected(true);
	researchPanel.report->visible(true);
	
	showReport();
}


void ReportsState::showPlanetaryDiplomacyTab()
{
	deselectAllPanels();

	auto& planetaryPanel = panels[PlanetaryPanelIndex];
	planetaryPanel.selected(true);
	planetaryPanel.report->visible(true);
	dynamic_cast<PlanetaryReport&>(*planetaryPanel.report).showDiplomacyTab();

	showReport();
}


void ReportsState::injectOreHaulRoutes(const OreHaulRoutes& oreHaulRoutes)
{
	auto* minePanel = panels[MinePanelIndex].report;
	dynamic_cast<MineReport&>(*minePanel).injectOreHaulRoutes(oreHaulRoutes);
}


void ReportsState::injectColonyHistory(const ColonyHistory& history)
{
	auto* telemetryPanel = panels[TelemetryPanelIndex].report;
	dynamic_cast<TelemetryReport&>(*telemetryPanel).injectColonyHistory(history);
}


void ReportsState::injectTechnology(TechnologyCatalog& catalog, ResearchTracker& tracker)
{
	auto* researchPanel = panels[ResearchPanelIndex].report;
	dynamic_cast<ResearchReport&>(*researchPanel).injectTechReferences(catalog, tracker);
}


void ReportsState::injectNextTurn(NextTurnDelegate handler, const int* turnCountPtr)
{
	mNextTurnHandler = handler;
	mTurnCountPtr = turnCountPtr;
}


void ReportsState::refreshActiveReports()
{
	for (auto& panel : panels)
	{
		if (panel.report)
		{
			panel.report->fillLists();
			panel.report->refresh();
		}
	}
}


void ReportsState::injectSpaceProgram(
	const SpaceProgram& spaceProgram,
	const StorableResources& resources,
	const ResearchTracker& researchTracker,
	const PopulationModel& populationModel,
	LaunchSatelliteDelegate launchSatelliteHandler,
	LaunchPayloadDelegate launchPayloadHandler
)
{
	auto* satellitesPanel = panels[SatellitesPanelIndex].report;
	dynamic_cast<SatellitesReport&>(*satellitesPanel).injectSpaceProgram(spaceProgram, researchTracker, populationModel);

	auto* spaceportsPanel = panels[SpaceportsPanelIndex].report;
	dynamic_cast<SpaceportsReport&>(*spaceportsPanel).injectSpaceProgram(
		spaceProgram,
		resources,
		researchTracker,
		populationModel,
		launchSatelliteHandler,
		launchPayloadHandler,
		{this, &ReportsState::onExit}
	);
}


void ReportsState::injectPlanetary(
	const Terraforming& terraforming,
	const RebelColony& rebels,
	const SpaceProgram& spaceProgram,
	const StorableResources& resources,
	const ResearchTracker& researchTracker,
	const PopulationModel& populationModel,
	LaunchMissionDelegate launchMirrorHandler,
	LaunchMissionDelegate launchCometHandler,
	RebelActionDelegate rebelActionHandler
)
{
	auto* planetaryPanel = panels[PlanetaryPanelIndex].report;
	dynamic_cast<PlanetaryReport&>(*planetaryPanel).injectState(
		terraforming,
		rebels,
		spaceProgram,
		resources,
		researchTracker,
		populationModel,
		launchMirrorHandler,
		launchCometHandler,
		rebelActionHandler
	);
}


void ReportsState::clearLists()
{
	for (auto& panel : panels)
	{
		if (panel.report)
		{
			panel.report->fillLists();
		}
	}
}


NAS2D::State* ReportsState::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();

	renderer.clearScreen(reportTheme::CanvasBg);
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{{0, 0}, {renderer.size().x, 48}}, reportTheme::TopBarBg);
	renderer.drawLine(NAS2D::Point<int>{0, 47}, NAS2D::Point<int>{renderer.size().x, 47}, reportTheme::DividerColor);

	for (std::size_t i = 0; i < panels.size(); ++i)
	{
		drawPanel(renderer, panels[i], fontMain, i == ExitPanelIndex);
	}

	if (mNextTurnRect.size.x > 0)
	{
		const auto btnRect = mNextTurnRect.inset(6);
		const NAS2D::Color bg = mNextTurnHovered ? NAS2D::Color{28, 72, 62} : NAS2D::Color{20, 44, 42};
		const NAS2D::Color border = mNextTurnHovered ? NAS2D::Color{96, 240, 162} : NAS2D::Color{64, 196, 132};
		const NAS2D::Color textCol = mNextTurnHovered ? NAS2D::Color::White : NAS2D::Color{176, 242, 206};
		renderer.drawBoxFilled(btnRect, bg);
		renderer.drawBox(btnRect, border);

		const std::string label = mTurnCountPtr ? ("Next (" + std::to_string(*mTurnCountPtr) + ")") : "Next Turn";
		const auto& turnFont = getFontBold();
		const int iconSize = 18;
		const int contentW = iconSize + 8 + turnFont.width(label);
		const int startX = btnRect.position.x + (btnRect.size.x - contentW) / 2;
		const int iconY = btnRect.position.y + (btnRect.size.y - iconSize) / 2;
		const int textY = btnRect.position.y + (btnRect.size.y - turnFont.height()) / 2;
		renderer.drawImage(getImage("ui/icons/turns.png"), NAS2D::Point<int>{startX, iconY}.to<float>(), 0.75f, textCol);
		renderer.drawText(turnFont, label, NAS2D::Point<int>{startX + iconSize + 8, textY}, textCol);
	}

	return this;
}
