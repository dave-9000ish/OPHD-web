#pragma once

#include <libControls/ControlContainer.h>
#include <libControls/ToolTip.h>

#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Resource/Image.h>

#include <array>


namespace NAS2D
{
	template <typename BaseType> struct Point;
	template <typename BaseType> struct Vector;
}

struct StorableResources;
class StructureManager;
class PopulationModel;
class Morale;
class RobotPool;


class ResourceInfoBar : public ControlContainer
{
public:
	ResourceInfoBar(const StorableResources& resources, const StructureManager& structureManager, const PopulationModel& population, const Morale& morale, const RobotPool& robotPool, const int& food);

	bool isResourcePanelVisible() const { return mResourcePanel.visible(); }
	bool isPopulationPanelVisible() const { return mPopulationPanel.visible(); }
	bool onClick(NAS2D::Point<int> position);
	void updateHover(NAS2D::Point<int> position);

	void ignoreGlow(const bool ignore);

	NAS2D::Rectangle<int> materialsArea() const { return mTooltipResourceBreakdown.area(); }
	NAS2D::Rectangle<int> populationArea() const { return mTooltipPopulation.area(); }
	NAS2D::Rectangle<int> foodAndPowerArea() const;

	void update() override;
	void draw(NAS2D::Renderer& renderer) const override;

private:
	struct PanelToggle
	{
		enum class State { Hidden, Preview, Pinned, Dismissed };
		State state = State::Hidden;

		bool pinned() const { return state == State::Pinned; }
		bool visible() const { return pinned() || state == State::Preview; }
		void toggle() { state = pinned() ? State::Dismissed : State::Pinned; }
		void hover(bool inside);
	};

	const StorableResources& mResourcesCount;
	const StructureManager& mStructureManager;
	const PopulationModel& mPopulationModel;
	const Morale& mMorale;
	const RobotPool& mRobotPool;
	const int& mFood;

	const NAS2D::Image& mUiIcons;

	static constexpr int PinSize = 16;
	std::array<NAS2D::Color, 2 * PinSize * PinSize> mPinPixels{};
	const NAS2D::Image mPinIcons{mPinPixels.data(), sizeof(NAS2D::Color), {2 * PinSize, PinSize}};

	// Bare Control's use for ToolTips
	Control mTooltipRobots;
	Control mTooltipPopulation;
	Control mTooltipEnergy;
	Control mTooltipFoodStorage;
	Control mTooltipResourceStorage;
	Control mTooltipResourceBreakdown;

	ToolTip mToolTip;

	PanelToggle mResourcePanel;
	PanelToggle mPopulationPanel;
	bool mIgnoreGlow = false;
};
