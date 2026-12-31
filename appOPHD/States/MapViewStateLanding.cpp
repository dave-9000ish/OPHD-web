#include "MapViewState.h"

#include "../CacheFont.h"
#include "../CacheImage.h"
#include "../CacheSound.h"
#include "../Map/LandingSurvey.h"
#include "../Map/MapView.h"
#include "../Map/TileMap.h"
#include "../MapObjects/Structures/MineFacility.h"
#include "../UI/DetailMap.h"
#include "../UI/MiniMap.h"

#include <libOPHD/EnumDifficulty.h>
#include <libOPHD/MapObjects/OreDeposit.h>

#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/StringFrom.h>

#include <algorithm>
#include <array>


extern NAS2D::Point<int> MOUSE_COORDS;


namespace
{
	using Mode = LandingSurvey::Mode;
	using Rating = LandingSite::Rating;
	using Point = NAS2D::Point<int>;
	using Rect = NAS2D::Rectangle<int>;
	using Color = NAS2D::Color;
	constexpr Color Cyan{97, 218, 241};
	constexpr Color Gold{255, 216, 96};
	constexpr Color Muted{170, 191, 211};

	struct Panel
	{
		Rect survey;
		Rect manual;
		Rect details;
		Rect land;
		std::array<Rect, 3> tabs;
	};

	Panel layout(Rect area)
	{
		const int x = area.position.x + 16;
		const int y = area.position.y + 101;
		const int right = area.endPoint().x - 16;
		return {
			{{x, y}, {154, 34}},
			{{x + 164, y}, {166, 34}},
			{{right - 234, y}, {96, 34}},
			{{right - 128, y}, {128, 34}},
			{Rect{{x, y}, {44, 34}}, Rect{{x + 54, y}, {44, 34}}, Rect{{x + 108, y}, {44, 34}}}
		};
	}


	void button(NAS2D::Renderer& renderer, Rect area, const std::string& label, bool emphasized = false, bool enabled = true)
	{
		const bool hover = enabled && area.contains(MOUSE_COORDS);
		const auto& font = getFontBold();
		const auto color = !enabled ? Color{115, 134, 154} : emphasized ? Gold : Color::White;
		renderer.drawBoxFilled(area, hover ? Color{43, 67, 86} : emphasized && enabled ? Color{50, 45, 34} : Color{26, 38, 53});
		renderer.drawBox(area, hover ? Cyan : emphasized && enabled ? Gold : Color{69, 89, 111});
		renderer.drawText(font, label, area.position + (area.size - font.size(label)) / 2, color);
	}


	std::array<Rect, 3> markers(Rect map, const LandingSurvey& survey, const TileMap& terrain)
	{
		std::array<Rect, 3> result{};
		const auto origin = map.position - Point{};
		for (std::size_t i = 0; i < survey.suggestions.size(); ++i)
		{
			const auto center = survey.suggestions[i].center + origin;
			const Rect badge{center - NAS2D::Vector{9, 9}, {18, 19}};
			result[i] = badge;
			for (const auto direction : DirectionClockwise8)
			{
				const auto candidate = badge.translate(direction * 27);
				if (!map.contains(candidate)) { continue; }
				if (std::ranges::any_of(result, [&](Rect other) { return candidate.overlaps(other); })) { continue; }
				if (std::ranges::any_of(survey.suggestions, [&](const auto& site) {
					return candidate.inset(-9).contains(site.center + origin);
				})) { continue; }
				result[i] = candidate;
				if (std::ranges::none_of(terrain.oreDeposits(), [&](const auto* deposit) {
					return candidate.inset(-4).contains(deposit->location() + origin);
				})) { break; }
			}
		}
		return result;
	}


	void drawSurveyMap(NAS2D::Renderer& renderer, Rect map, const LandingSurvey& survey, const TileMap& terrain)
	{
		renderer.clipRect(map.to<float>());
		if (survey.site && !survey.site->obstruction)
		{
			const auto& site = *survey.site;
			const auto origin = map.position - Point{};
			renderer.drawCircle((site.center + seed::CommandOffset + origin).to<float>(), static_cast<float>(survey.range), Cyan, 48);
			for (const auto& mine : site.mines)
			{
				renderer.drawBox(Rect{mine.deposit->location() + origin - NAS2D::Vector{4, 4}, {9, 9}}, Gold);
			}
		}
		if (survey.mode == Mode::Suggested)
		{
			const auto& font = getFontBold();
			const auto badges = markers(map, survey, terrain);
			for (std::size_t i = 0; i < survey.suggestions.size(); ++i)
			{
				const auto center = survey.suggestions[i].center;
				const auto rect = badges[i];
				const auto label = std::to_string(i + 1);
				const bool active = survey.site->center == center;
				const auto spot = center + (map.position - Point{});
				renderer.drawLine(spot, rect.center(), active ? Gold : Muted);
				renderer.drawBox(Rect{spot - NAS2D::Vector{2, 2}, {5, 5}}, active ? Gold : Muted);
				renderer.drawBoxFilled(rect, active ? Gold : Color{15, 31, 45});
				renderer.drawBox(rect, Gold);
				renderer.drawText(font, label, rect.position + (rect.size - font.size(label)) / 2, active ? Color::Black : Gold);
			}
		}
		renderer.clipRectClear();
	}


	std::string summary(const LandingSite& site)
	{
		if (site.obstruction) { return site.obstruction; }
		if (site.exits == 0) { return "No space to extend tubes"; }
		if (site.inRange == 0) { return "No ore in robot range"; }
		if (site.mines.empty()) { return "No clear route to the smelter"; }
		if (site.easyMines() == 0) { return "Long haul to the nearest mine"; }
		if (site.exits == 1) { return "Only one way to extend tubes from the landing area."; }
		if (site.mines.size() == 1) { return "One nearby deposit. Plan to expand your mining range."; }
		if (site.easyMines() == 1) { return "One short route to ore. The second will need extra trucks."; }
		if (site.limitedCommonOre())
		{
			const auto ore = site.starterReserves().resources;
			const auto scarce = ore[0] < ore[1] ? "common metals" : ore[1] < ore[0] ? "common minerals" : "common ore";
			return std::string{"Two short routes, but limited "} + scarce + " on the first level.";
		}
		return site.openTerrain() ? "Two short routes to ore and plenty of room to build." : "Two short routes to ore. Expect more clearing.";
	}


	void drawMineDetails(NAS2D::Renderer& renderer, Point origin, const LandingSite& site)
	{
		const auto& font = getFont();
		constexpr std::array headings{"Trucks", "Metals", "Minerals", "Rare metals", "Rare minerals"};
		constexpr std::array rightEdges{173, 257, 350, 464, 590};
		const auto drawValue = [&](std::size_t column, int y, const std::string& text, Color color) {
			renderer.drawText(font, text, origin + NAS2D::Vector{rightEdges[column] - font.width(text), y}, color);
		};

		renderer.drawText(font, "Level 1 ore", origin, Muted);
		for (std::size_t i = 0; i < headings.size(); ++i) { drawValue(i, 0, headings[i], Muted); }
		int y = 20;
		for (const auto& mine : site.starterMines())
		{
			renderer.drawText(font, NAS2D::stringFrom(mine.deposit->location()), origin + NAS2D::Vector{0, y}, Color::White);
			drawValue(0, y, mine.trucks > MineFacility::MaxTruckCount ? "Roads needed" : std::to_string(mine.trucks), Color::White);
			const auto& ore = mine.firstLevel.resources;
			for (std::size_t i = 0; i < ore.size(); ++i) { drawValue(i + 1, y, std::to_string(ore[i]), Color::White); }
			y += 20;
		}
	}


	void drawAssessment(NAS2D::Renderer& renderer, Point origin, const LandingSurvey& survey)
	{
		const auto& site = *survey.site;
		const auto& title = getFontMediumBold();
		const auto& font = getFont();
		const auto rating = site.rating();
		constexpr std::array labels{"Unsuitable", "Poor", "Challenging", "Good", "Excellent"};
		const auto color = rating >= Rating::Good ? Color{99, 231, 160} : rating == Rating::Challenging ? Gold : Color{255, 133, 108};
		const auto name = survey.mode == Mode::Suggested ? "Site " + std::to_string(survey.selected + 1) : "Manual";
		const auto heading = name + "    " + NAS2D::stringFrom(site.center);
		renderer.drawText(title, heading, origin, Color::White);
		renderer.drawText(title, labels[static_cast<std::size_t>(rating)], origin + NAS2D::Vector{title.width(heading) + 20, 0}, color);
		const auto row = origin + NAS2D::Vector{0, 32};
		if (!site.hasDetails())
		{
			renderer.drawText(font, summary(site), row, Muted);
			return;
		}

		const auto ground = site.openTerrain() ? "Open terrain" : "More clearing needed";
		if (survey.details)
		{
			const auto terrain = std::to_string(site.inRange) + " in range     " + ground;
			renderer.drawText(font, terrain, origin + NAS2D::Vector{590 - font.width(terrain), 3}, Muted);
			drawMineDetails(renderer, origin + NAS2D::Vector{0, 24}, site);
		}
		else if (survey.mode == Mode::Manual)
		{
			renderer.drawText(font, "Reachable deposits  " + std::to_string(site.mines.size()) + "     Short routes  " + std::to_string(site.easyMines()) + "     " + ground, row, Muted);
		}
		else
		{
			renderer.drawText(font, summary(site), row, Muted);
		}
	}
}


void MapViewState::startLandingSurvey()
{
	mLandingSurvey = std::make_unique<LandingSurvey>(*mTileMap);
	mMapObjectPicker.hide();
	mMapView->currentDepth(0);
	mDetailMap->landingSurvey(mLandingSurvey.get());
	if (mDifficulty == Difficulty::Beginner || mDifficulty == Difficulty::Easy)
	{
		mLandingSurvey->suggest();
		if (mLandingSurvey->site) { mMapView->centerOn(mLandingSurvey->site->center); }
	}
}


void MapViewState::showSuggestedSite(std::size_t index)
{
	mLandingSurvey->select(index);
	mMapView->centerOn(mLandingSurvey->site->center);
}


bool MapViewState::onLandingClick(Point position)
{
	auto& survey = *mLandingSurvey;
	const auto area = mMapObjectPicker.area();
	const auto controls = layout(area);
	if (survey.mode == Mode::Suggested)
	{
		const auto badges = markers(mMiniMap->area(), survey, *mTileMap);
		for (std::size_t i = 0; i < survey.suggestions.size(); ++i)
		{
			if (controls.tabs[i].contains(position) || badges[i].contains(position))
			{
				showSuggestedSite(i);
				return true;
			}
		}
	}
	if (!area.contains(position)) { return false; }

	if (survey.mode != Mode::Suggested && controls.survey.contains(position))
	{
		survey.suggest();
		if (survey.site) { mMapView->centerOn(survey.site->center); }
	}
	else if (survey.mode != Mode::Manual && controls.manual.contains(position))
	{
		survey.manual();
	}
	else if (controls.details.contains(position) && survey.site && survey.site->hasDetails())
	{
		survey.details = !survey.details;
	}
	else if (controls.land.contains(position) && survey.pinned)
	{
		const auto center = survey.site->center;
		if (!mMapView->viewTileRect().contains(center)) { mMapView->centerOn(center); }
		else if (insertSeedLander(center)) { playSoundEffect(SoundEffect::LanderDeploy); }
	}
	return true;
}


void MapViewState::drawLandingSurvey(NAS2D::Renderer& renderer) const
{
	const auto& survey = *mLandingSurvey;
	const auto area = mMapObjectPicker.area();
	const auto controls = layout(area);
	const auto origin = area.position + NAS2D::Vector{16, 10};
	renderer.drawBoxFilled(area, Color{19, 28, 40});
	renderer.drawBox(area, Color{61, 83, 106});
	renderer.drawBoxFilled(Rect{area.position, {area.size.x, 2}}, Cyan);
	if (survey.mode == Mode::Start)
	{
		renderer.drawText(getFontMediumBold(), "Choose a landing site", origin, Color::White);
		renderer.drawText(getFont(), "Look for nearby ore and room to expand.", origin + NAS2D::Vector{0, 34}, Muted);
		renderer.drawImage(getImage("structures/seed_0.png"), area.position + NAS2D::Vector{area.size.x - 152, 4});
		button(renderer, controls.survey, "Survey sites", true);
		button(renderer, controls.manual, "Choose manually");
		return;
	}

	drawSurveyMap(renderer, mMiniMap->area(), survey, *mTileMap);
	if (survey.site) { drawAssessment(renderer, origin, survey); }
	else
	{
		const auto prompt = survey.surveyed && survey.suggestions.empty() ? "No suitable sites found. Select a tile." : "Select a landing tile";
		renderer.drawText(getFontMediumBold(), prompt, origin, Color::White);
	}

	if (survey.mode == Mode::Suggested)
	{
		for (std::size_t i = 0; i < survey.suggestions.size(); ++i)
		{
			button(renderer, controls.tabs[i], std::to_string(i + 1), survey.suggestions[i].center == survey.site->center);
		}
		button(renderer, controls.manual, "Choose manually");
	}
	else
	{
		button(renderer, controls.survey, "Survey sites");
		if (survey.site && !survey.pinned && !survey.site->obstruction)
		{
			renderer.drawText(getFont(), "Click to select", controls.manual.position + NAS2D::Vector{6, 7}, Muted);
		}
	}
	if (survey.site && survey.site->hasDetails())
	{
		button(renderer, controls.details, survey.details ? "Summary" : "Details");
	}
	const bool offScreen = survey.pinned && !mMapView->viewTileRect().contains(survey.site->center);
	button(renderer, controls.land, offScreen ? "Show site" : "Land here", true, survey.pinned);
}
