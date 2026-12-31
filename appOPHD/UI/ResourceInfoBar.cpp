#include "ResourceInfoBar.h"

#include "../CacheImage.h"
#include "../Resources.h"
#include "../Constants/Strings.h"
#include "../Constants/UiConstants.h"
#include "../States/MapViewStateHelper.h"

#include "../StructureManager.h"
#include "../RobotPool.h"

#include <libOPHD/StorableResources.h>
#include <libOPHD/Population/PopulationModel.h>
#include <libOPHD/Population/Morale.h>

#include <NAS2D/Duration.h>
#include <NAS2D/Timer.h>
#include <NAS2D/Utility.h>
#include <NAS2D/Math/Point.h>
#include <NAS2D/Math/Vector.h>
#include <NAS2D/Math/Rectangle.h>
#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Resource/Image.h>

#include <cstdint>
#include <algorithm>


namespace
{
	constexpr auto iconSize = NAS2D::Vector{constants::ResourceIconSize, constants::ResourceIconSize};
	constexpr auto oreIconRect = NAS2D::Rectangle{{96, 32}, iconSize};
	constexpr auto foodIconRect = NAS2D::Rectangle{{64, 32}, iconSize};
	constexpr auto powerIconRect = NAS2D::Rectangle{{80, 32}, iconSize};


	uint8_t calcGlowIntensity()
	{
		static NAS2D::Timer glowTimer;
		static int glowStepDelta = 20;
		static int glowStep = 0;

		if (glowTimer.elapsedTicks() >= NAS2D::Duration{10})
		{
			glowTimer.reset();

			glowStep += glowStepDelta;
			if (glowStep >= 255)
			{
				glowStep = 255;
				glowStepDelta = -glowStepDelta;
			}
			else if (glowStep <= 0)
			{
				glowStep = 0;
				glowStepDelta = -glowStepDelta;
			}
		}
		return static_cast<uint8_t>(glowStep);
	}
}


ResourceInfoBar::ResourceInfoBar(const StorableResources& resources, const StructureManager& structureManager, const PopulationModel& population, const Morale& morale, const RobotPool& robotPool, const int& food) :
	ControlContainer{{&mToolTip}},
	mResourcesCount{resources},
	mStructureManager{structureManager},
	mPopulationModel{population},
	mMorale{morale},
	mRobotPool{robotPool},
	mFood{food},
	mUiIcons{getImage("ui/icons.png")}
{
	const auto fontHeight = Control::getDefaultFont().height();
	const auto contentHeight = std::max(fontHeight, constants::ResourceIconSize);
	height(contentHeight + constants::MarginTight * 2);

	mTooltipResourceBreakdown.size({270, mRect.size.y});

	mTooltipResourceStorage.position({275, 0});
	mTooltipResourceStorage.size({85, mRect.size.y});

	mTooltipFoodStorage.position({420, 0});
	mTooltipFoodStorage.size({75, mRect.size.y});

	mTooltipEnergy.position({560, 0});
	mTooltipEnergy.size({55, mRect.size.y});

	mTooltipPopulation.position({670, 0});
	mTooltipPopulation.size({90, mRect.size.y});

	mTooltipRobots.position({766, 0});
	mTooltipRobots.size({76, mRect.size.y});

	// Tool Tips
	mToolTip.add(mTooltipResourceBreakdown, constants::ToolTipRefinedResources);
	mToolTip.add(mTooltipResourceStorage, constants::ToolTipResourceStorage);
	mToolTip.add(mTooltipFoodStorage, constants::ToolTipFoodStorage);
	mToolTip.add(mTooltipEnergy, constants::ToolTipEnergy);
	mToolTip.add(mTooltipPopulation, constants::ToolTipPopulation);
	mToolTip.add(mTooltipRobots, "Robots: Active / Command Capacity (bottom tray shows idle counts).");
}


void ResourceInfoBar::PanelToggle::hover(bool inside)
{
	if (pinned()) { return; }
	// After dismissal, wait for the pointer to leave before previewing again.
	if (!inside) { state = State::Hidden; }
	else if (state == State::Hidden) { state = State::Preview; }
}


void ResourceInfoBar::ignoreGlow(const bool ignore)
{
	mIgnoreGlow = ignore;
}


NAS2D::Rectangle<int> ResourceInfoBar::foodAndPowerArea() const
{
	const auto left = mTooltipFoodStorage.position().x - constants::Margin;
	return NAS2D::Rectangle<int>::Create({left, 0}, {mTooltipPopulation.position().x - constants::Margin, size().y});
}


void ResourceInfoBar::update()
{
	ControlContainer::update();
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);
}


/**
 * Draws the resource information bar.
 */
void ResourceInfoBar::draw(NAS2D::Renderer& renderer) const
{
	renderer.drawBoxFilled(mRect.inset(1), NAS2D::Color{18, 22, 30});
	renderer.drawBox(mRect, NAS2D::Color{42, 54, 72});
	renderer.drawLine(NAS2D::Point{1, 0}, NAS2D::Point{renderer.size().x - 1, 0}, NAS2D::Color{54, 68, 88});

	// Resources
	int x = constants::MarginTight + 12;
	int offsetX = constants::ResourceIconSize + 40;
	auto position = NAS2D::Point{x, constants::MarginTight};
	constexpr auto textOffset = NAS2D::Vector{constants::ResourceIconSize + constants::Margin, 3 - constants::MarginTight};

	const auto drawIcon = [&renderer, &icons = mUiIcons, height = mRect.size.y](NAS2D::Point<int> iconPosition, NAS2D::Rectangle<int> imageRect)
	{
		const auto imageOffset = NAS2D::Vector{0, (height - imageRect.size.y - 1) / 2};
		renderer.drawSubImage(icons, iconPosition + imageOffset, imageRect);
	};

	const auto unpinnedImageRect = NAS2D::Rectangle<int>{{0, 72}, {8, 8}};
	const auto pinnedImageRect = NAS2D::Rectangle<int>{{8, 72}, {8, 8}};

	drawIcon(NAS2D::Point{2, 2}, mResourcePanel.pinned() ? unpinnedImageRect : pinnedImageRect);
	drawIcon(NAS2D::Point{675, 2}, mPopulationPanel.pinned() ? unpinnedImageRect : pinnedImageRect);

	const auto glowIntensity = calcGlowIntensity();
	const auto glowColor = NAS2D::Color{255, glowIntensity, glowIntensity};

	const std::array resources
	{
		std::tuple{ResourceImageRectsRefined[0], mResourcesCount.resources[0], offsetX},
		std::tuple{ResourceImageRectsRefined[1], mResourcesCount.resources[1], x + offsetX},
		std::tuple{ResourceImageRectsRefined[2], mResourcesCount.resources[2], x + offsetX},
		std::tuple{ResourceImageRectsRefined[3], mResourcesCount.resources[3], 0},
	};

	const auto& font = Control::getDefaultFont();

	for (const auto& [imageRect, amount, spacing] : resources)
	{
		drawIcon(position, imageRect);
		const auto color = (amount <= 10 && !mIgnoreGlow) ? glowColor : NAS2D::Color::White;
		renderer.drawText(font, std::to_string(amount), position + textOffset, color);
		position.x += spacing;
	}

	// Capacity (Storage, Food, Energy)
	const auto maxOreComponent = std::ranges::max(mResourcesCount.resources);
	const auto refinedOreCapacity = mStructureManager.totalRefinedOreStorageCapacity();
	const auto energyAvailable = mStructureManager.totalEnergyAvailable();
	const std::array storageCapacities
	{
		std::tuple{oreIconRect, maxOreComponent, refinedOreCapacity, false},
		std::tuple{foodIconRect, mFood, mStructureManager.totalFoodStorageCapacity(), mFood <= 10},
		std::tuple{powerIconRect, energyAvailable, mStructureManager.totalEnergyProduction(), energyAvailable <= 5}
	};

	position.x += x + offsetX;
	for (const auto& [imageRect, parts, total, isHighlighted] : storageCapacities)
	{
		drawIcon(position, imageRect);
		const auto color = (isHighlighted  && !mIgnoreGlow) ? glowColor : NAS2D::Color::White;
		const auto text = std::to_string(parts) + " / " + std::to_string(total);
		renderer.drawText(font, text, position + textOffset, color);
		position.x += (x + offsetX) * 2;
	}

	// Population / Morale
	position.x -= 13;
	int popMoraleDeltaImageOffsetX = mMorale.currentMorale() < mMorale.previousMorale() ? 0 : (mMorale.currentMorale() > mMorale.previousMorale() ? 8 : 16);
	const auto popMoraleDirectionImageRect = NAS2D::Rectangle<int>{{popMoraleDeltaImageOffsetX, 64}, {8, 8}};
	drawIcon(position, popMoraleDirectionImageRect);

	position.x += 13;
	const auto moraleLevel = (std::clamp(mMorale.currentMorale(), 1, 999) / 200);
	const auto popMoraleImageRect = NAS2D::Rectangle<int>{{176 + moraleLevel * constants::ResourceIconSize, 0}, {constants::ResourceIconSize, constants::ResourceIconSize}};
	drawIcon(position, popMoraleImageRect);
	renderer.drawText(font, std::to_string(mPopulationModel.getPopulations().size()), position + textOffset, NAS2D::Color::White);

	// Robot Active / Command Capacity
	const auto activeRobots = mRobotPool.currentControlCount();
	const auto maxRobots = mRobotPool.robotControlMax();
	const auto robotPos = NAS2D::Point<int>{770, constants::MarginTight};
	const auto robotIconRect = NAS2D::Rectangle<int>{{231, 43}, {25, 25}};
	renderer.drawSubImage(mUiIcons, robotPos + NAS2D::Vector<int>{0, -2}, robotIconRect);
	const auto robotColor = (maxRobots > 0 && activeRobots >= maxRobots) ? NAS2D::Color{242, 188, 78} : NAS2D::Color::White;
	renderer.drawText(font, std::to_string(activeRobots) + "/" + std::to_string(maxRobots), robotPos + NAS2D::Vector<int>{24, 3 - constants::MarginTight}, robotColor);
}


bool ResourceInfoBar::onClick(NAS2D::Point<int> position)
{
	if (materialsArea().contains(position)) { mResourcePanel.toggle(); }
	else if (populationArea().contains(position)) { mPopulationPanel.toggle(); }
	else { return false; }
	return true;
}


void ResourceInfoBar::updateHover(NAS2D::Point<int> position)
{
	mResourcePanel.hover(materialsArea().contains(position));
	mPopulationPanel.hover(populationArea().contains(position));
}
