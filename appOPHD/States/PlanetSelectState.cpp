#include "PlanetSelectState.h"

#include "GameState.h"
#include "MainMenuState.h"

#include "../Constants/Strings.h"
#include "../Constants/UiConstants.h"
#include "../CacheFont.h"
#include "../UI/PlanetImage.h"

#include <libOPHD/EnumDifficulty.h>
#include <libOPHD/PlanetAttributes.h>
#include <libOPHD/XmlSerializer.h>

#include <NAS2D/EnumMouseButton.h>
#include <NAS2D/Utility.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Mixer/Mixer.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Math/Angle.h>
#include <NAS2D/Math/Point.h>

#include <cstddef>
#include <exception>
#include <iostream>
#include <limits>
#include <ranges>
#include <string_view>


namespace
{
	constexpr std::size_t NoSelection{std::numeric_limits<std::size_t>::max()};


	std::unique_ptr<NAS2D::Music> tryLoadMusic(std::string_view filePath)
	{
		try
		{
			return std::make_unique<NAS2D::Music>(filePath);
		}
		catch (const std::exception& e)
		{
			std::cerr << "Warning: failed to load music '" << filePath << "': " << e.what() << std::endl;
			return nullptr;
		}
	}


	std::unique_ptr<NAS2D::Sound> tryLoadSound(std::string_view filePath)
	{
		try
		{
			return std::make_unique<NAS2D::Sound>(filePath);
		}
		catch (const std::exception& e)
		{
			std::cerr << "Warning: failed to load sound '" << filePath << "': " << e.what() << std::endl;
			return nullptr;
		}
	}


	auto attributesToPlanetImages(const std::vector<PlanetAttributes>& attributes)
	{
		const auto& imagePaths = std::ranges::views::transform(attributes, &PlanetAttributes::imagePath);
		return std::vector<PlanetImage>{imagePaths.begin(), imagePaths.end()};
	}
}


PlanetSelectState::PlanetSelectState() :
	mFontBold{getFontMediumBold()},
	mFontTiny{Control::getDefaultFont()},
	mBackground{"sys/bg1.png"},
	mCloud1{"sys/cloud_1.png"},
	mCloud2{"sys/cloud_2.png"},
	mBackgroundMusic{tryLoadMusic("music/menu.ogg")},
	mSelect{tryLoadSound("sfx/click.ogg")},
	mHover{tryLoadSound("sfx/menu4.ogg")},
	mReturnState{this},
	mQuit{"Main Menu", {116, 28}, {this, &PlanetSelectState::onQuit}},
	mBtnBeginner{"Beginner", {118, 28}, {this, &PlanetSelectState::onSelectBeginner}},
	mBtnEasy{"Easy", {118, 28}, {this, &PlanetSelectState::onSelectEasy}},
	mBtnMedium{"Medium", {118, 28}, {this, &PlanetSelectState::onSelectMedium}},
	mBtnHard{"Hard", {118, 28}, {this, &PlanetSelectState::onSelectHard}},
	mPlanetDescription{getFontMedium()},
	mDifficulty{Difficulty::Medium},
	mPlanetSelection{NoSelection},
	mPlanetAttributes{parsePlanetAttributes("planets/PlanetAttributes.xml")},
	mPlanetImages{attributesToPlanetImages(mPlanetAttributes)}
{
	for (auto& planetImage : mPlanetImages)
	{
		planetImage.mouseEnterHandler({this, &PlanetSelectState::onMousePlanetEnter});
		planetImage.mouseExitHandler({this, &PlanetSelectState::onMousePlanetExit});
	}

	mBtnBeginner.type(Button::Type::Toggle);
	mBtnEasy.type(Button::Type::Toggle);
	mBtnMedium.type(Button::Type::Toggle);
	mBtnHard.type(Button::Type::Toggle);
	mBtnBeginner.toggle(false);
	mBtnEasy.toggle(false);
	mBtnMedium.toggle(true);
	mBtnHard.toggle(false);

	mPlanetDescription.size({550, 170});
}


PlanetSelectState::~PlanetSelectState()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseButtonDown().disconnect({this, &PlanetSelectState::onMouseDown});
	eventHandler.windowResized().disconnect({this, &PlanetSelectState::onWindowResized});

	NAS2D::Utility<NAS2D::Mixer>::get().stopAllAudio();
}


void PlanetSelectState::initialize()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseButtonDown().connect({this, &PlanetSelectState::onMouseDown});
	eventHandler.windowResized().connect({this, &PlanetSelectState::onWindowResized});

	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	const auto viewportSize = renderer.size().to<int>();
	onWindowResized(viewportSize);

	mPlanetDescription.text("");

	renderer.showSystemPointer(true);
	mFade.fadeIn(constants::FadeSpeed);

	if (mBackgroundMusic)
	{
		NAS2D::Utility<NAS2D::Mixer>::get().playMusic(*mBackgroundMusic);
	}
}


NAS2D::State* PlanetSelectState::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();

	const auto size = renderer.size();
	renderer.drawImageStretched(mBackground, NAS2D::Rectangle{{0, 0}, size});

	auto rotation = NAS2D::Angle::degrees(static_cast<float>(mTimer.tick()) / 1200.0f);
	renderer.drawImageRotated(mCloud1, {-256, -256}, rotation, NAS2D::Color{100, 255, 0, 135});
	renderer.drawImageRotated(mCloud1, NAS2D::Point{size.x - 800, -256}, -rotation, NAS2D::Color{180, 0, 255, 150});

	const auto& headerFont = getFontHugeBold();
	const std::string header = "Select Target Colony World";
	renderer.drawText(
		headerFont,
		header,
		NAS2D::Point<int>{(size.x - headerFont.width(header)) / 2, 36},
		NAS2D::Color{235, 242, 250}
	);

	for (std::size_t i = 0; i < mPlanetImages.size(); ++i)
	{
		auto& planetImage = mPlanetImages[i];
		const bool hovered = planetImage.isMouseOver();
		if (hovered)
		{
			const NAS2D::Rectangle<int> frame{planetImage.position() - NAS2D::Vector{10, 10}, {148, 148}};
			renderer.drawBoxFilled(frame, NAS2D::Color{24, 42, 62, 130});
			renderer.drawBox(frame, NAS2D::Color{64, 204, 236});
		}
		planetImage.update();
		const auto& planetName = mPlanetAttributes[i].name;
		renderer.drawText(
			mFontBold,
			planetName,
			planetImage.position() + NAS2D::Vector{64 - (mFontBold.width(planetName) / 2), -mFontBold.height() - 14},
			hovered ? NAS2D::Color{64, 204, 236} : NAS2D::Color{235, 242, 250}
		);
	}

	mQuit.update();

	const NAS2D::Rectangle<int> diffCard{{(size.x / 2) - 291, size.y - 294}, {582, 68}};
	renderer.drawBoxFilled(diffCard, NAS2D::Color{16, 22, 32, 220});
	renderer.drawBox(diffCard, NAS2D::Color{50, 66, 88});
	mBtnBeginner.update();
	mBtnEasy.update();
	mBtnMedium.update();
	mBtnHard.update();

	std::string diffCaption = "Medium: Standard colony challenge (default)";
	if (mDifficulty == Difficulty::Beginner) { diffCaption = "Beginner: 30t grace, lower crime & hostility, richer ore veins"; }
	else if (mDifficulty == Difficulty::Easy) { diffCaption = "Easy: 25t grace, relaxed crime & hostility, generous ore veins"; }
	else if (mDifficulty == Difficulty::Hard) { diffCaption = "Hard: 15t grace, harsher crime & hostility, leaner rare veins"; }
	renderer.drawText(
		mFontTiny,
		diffCaption,
		NAS2D::Point<int>{(size.x - mFontTiny.width(diffCaption)) / 2, size.y - 294 + 46},
		NAS2D::Color{155, 170, 190}
	);

	const NAS2D::Rectangle<int> descCard{
		mPlanetDescription.position() - NAS2D::Vector{16, 16},
		mPlanetDescription.size() + NAS2D::Vector{32, 32}
	};
	renderer.drawBoxFilled(descCard, NAS2D::Color{16, 22, 32, 230});
	renderer.drawBox(descCard, NAS2D::Color{50, 66, 88});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{descCard.position, {descCard.size.x, 3}}, NAS2D::Color{64, 204, 236});
	if (mPlanetDescription.text().empty())
	{
		const auto& hintFont = getFontMedium();
		const std::string line1 = "Hover a planet to inspect its profile and mission briefing.";
		const std::string line2 = "Click a planet to launch your colony mission.";
		renderer.drawText(
			hintFont,
			line1,
			mPlanetDescription.position() + NAS2D::Vector{0, 8},
			NAS2D::Color{155, 170, 190}
		);
		renderer.drawText(
			hintFont,
			line2,
			mPlanetDescription.position() + NAS2D::Vector{0, 8 + hintFont.height() + 8},
			NAS2D::Color{120, 136, 158}
		);
	}
	else
	{
		mPlanetDescription.update();
	}

	renderer.drawText(mFontTiny, constants::Version, NAS2D::Point{-5, -5} + size - mFontTiny.size(constants::Version), NAS2D::Color{155, 170, 190});

	mFade.update();
	mFade.draw(renderer);

	if (mFade.isFading())
	{
		return this;
	}
	else if (mPlanetSelection != NoSelection)
	{
		return new GameState(mPlanetAttributes[mPlanetSelection], mDifficulty);
	}

	return mReturnState;
}


void PlanetSelectState::onMouseDown(NAS2D::MouseButton /*button*/, NAS2D::Point<int> /*position*/)
{
	for (std::size_t i = 0; i < mPlanetImages.size(); ++i)
	{
		if (mPlanetImages[i].isMouseOver())
		{
			if (mSelect) { NAS2D::Utility<NAS2D::Mixer>::get().playSound(*mSelect); }
			mPlanetSelection = i;
			mFade.fadeOut(constants::FadeSpeed);
			NAS2D::Utility<NAS2D::Mixer>::get().fadeOutMusic(constants::FadeSpeed);
			return;
		}
	}
}


void PlanetSelectState::onMousePlanetEnter()
{
	if (mHover) { NAS2D::Utility<NAS2D::Mixer>::get().playSound(*mHover); }

	for (std::size_t i = 0; i < mPlanetImages.size(); ++i)
	{
		auto& planetImage = mPlanetImages[i];
		if (planetImage.isMouseOver())
		{
			mPlanetDescription.text(mPlanetAttributes[i].description);
			break;
		}
	}
}


void PlanetSelectState::onMousePlanetExit()
{
	mPlanetDescription.text("");
}


void PlanetSelectState::onWindowResized(NAS2D::Vector<int> newSize)
{
	const int descY = newSize.y - 196;
	const int diffCardTop = newSize.y - 294;
	const auto offset = NAS2D::Vector{newSize.x / 4, 0};
	const int planetY = std::max(88, std::min((newSize.y - 128) / 2 - 64, diffCardTop - 154));
	auto planetPosition = NAS2D::Point{((newSize.x - 128) / 2) - offset.x, planetY};
	for (auto& planetImage : mPlanetImages)
	{
		planetImage.position(planetPosition);
		planetPosition += offset;
	}

	const int diffStartX = (newSize.x - 496) / 2;
	const int diffBtnY = diffCardTop + 10;
	mBtnBeginner.position(NAS2D::Point{diffStartX, diffBtnY});
	mBtnEasy.position(NAS2D::Point{diffStartX + 126, diffBtnY});
	mBtnMedium.position(NAS2D::Point{diffStartX + 252, diffBtnY});
	mBtnHard.position(NAS2D::Point{diffStartX + 378, diffBtnY});

	mQuit.position(NAS2D::Point{newSize.x - 132, 24});
	mPlanetDescription.position(NAS2D::Point{(newSize.x / 2) - 275, descY});
}


void PlanetSelectState::selectDifficulty(Difficulty difficulty)
{
	mDifficulty = difficulty;
	mBtnBeginner.toggle(difficulty == Difficulty::Beginner);
	mBtnEasy.toggle(difficulty == Difficulty::Easy);
	mBtnMedium.toggle(difficulty == Difficulty::Medium);
	mBtnHard.toggle(difficulty == Difficulty::Hard);
	if (mSelect) { NAS2D::Utility<NAS2D::Mixer>::get().playSound(*mSelect); }
}


void PlanetSelectState::onSelectBeginner() { selectDifficulty(Difficulty::Beginner); }
void PlanetSelectState::onSelectEasy() { selectDifficulty(Difficulty::Easy); }
void PlanetSelectState::onSelectMedium() { selectDifficulty(Difficulty::Medium); }
void PlanetSelectState::onSelectHard() { selectDifficulty(Difficulty::Hard); }


void PlanetSelectState::onQuit()
{
	mFade.fadeOut(constants::FadeSpeed);
	mReturnState = new MainMenuState();
}
