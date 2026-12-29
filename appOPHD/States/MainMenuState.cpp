#include "GameState.h"
#include "MainMenuState.h"
#include "PlanetSelectState.h"

#include "../CacheFont.h"
#include "../CacheMusic.h"
#include "../Constants/Strings.h"
#include "../Constants/UiConstants.h"
#include "../ShellOpenPath.h"

#include "../UI/MessageBox.h"

#include <libOPHD/EnumDifficulty.h>

#include <NAS2D/Utility.h>
#include <NAS2D/EnumKeyCode.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Mixer/Mixer.h>
#include <NAS2D/Renderer/Renderer.h>

#include <algorithm>
#include <stdexcept>


MainMenuState::MainMenuState() :
	mBgImage{"sys/mainmenu.png"},
	buttons{{
		{constants::MainMenuNewGame, {this, &MainMenuState::onNewGame}},
		{constants::MainMenuTutorial, {this, &MainMenuState::onTutorial}},
		{constants::MainMenuContinue, {this, &MainMenuState::onContinueGame}},
		{constants::MainMenuHelp, {this, &MainMenuState::onHelp}},
		{constants::MainMenuAbout, {this, &MainMenuState::onAbout}},
#ifndef __EMSCRIPTEN__
		{constants::MainMenuQuit, {this, &MainMenuState::onQuit}}
#endif
	}},
	lblVersion{constants::Version},
	mReturnState{this},
	mFade{{this, &MainMenuState::onFadeComplete}},
	mFileIoDialog{{this, &MainMenuState::onLoadGame}}
{
}


MainMenuState::~MainMenuState()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.windowResized().disconnect({this, &MainMenuState::onWindowResized});
	eventHandler.keyDown().disconnect({this, &MainMenuState::onKeyDown});

	NAS2D::Utility<NAS2D::Mixer>::get().stopAllAudio();
}


/**
 * Initialize function, called once when instantiated.
 */
void MainMenuState::initialize()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.windowResized().connect({this, &MainMenuState::onWindowResized});
	eventHandler.keyDown().connect({this, &MainMenuState::onKeyDown});

	for (auto& button : buttons)
	{
		button.font(getFontMedium());
		button.size({200, 30});
	}

	mFileIoDialog.anchored(false);
	mFileIoDialog.hide();
	mHelpDialog.hide();

	lblVersion.font(&Control::getDefaultFont());
	lblVersion.color(NAS2D::Color{155, 170, 190});

	positionButtons();
	disableButtons();

	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	renderer.showSystemPointer(true);
	mFade.fadeIn(constants::FadeSpeed);

	NAS2D::Mixer& mixer = NAS2D::Utility<NAS2D::Mixer>::get();
	if (trackMars && !mixer.musicPlaying()) { mixer.playMusic(*trackMars); }
}


/**
 * Repositions buttons based on window size.
 */
void MainMenuState::positionButtons()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	const auto center = renderer.center().to<int>();

	auto buttonPosition = center - NAS2D::Vector{100, static_cast<int>(35 * buttons.size()) / 2};

	for (auto& button : buttons)
	{
		button.position(buttonPosition);
		buttonPosition.y += 35;
	}

	mFileIoDialog.position(center - mFileIoDialog.size() / 2);
	mHelpDialog.position(center - mHelpDialog.size() / 2);

	lblVersion.position(NAS2D::Point{0, 0} + renderer.size() - lblVersion.size() - NAS2D::Vector{8, 6});
}


/**
 * Disables all buttons in the UI.
 */
void MainMenuState::disableButtons()
{
	for (auto& button : buttons)
	{
		button.enabled(false);
	}
}


/**
 * Enables all buttons in the UI.
 */
void MainMenuState::enableButtons()
{
	for (auto& button : buttons)
	{
		button.enabled(true);
	}
}


/**
 * Event handler for file I/O operations via the FileIO Window.
 */
void MainMenuState::onLoadGame(const std::string& filePath)
{
	if (filePath.empty())
	{
		return;
	}

	std::string filename = constants::SaveGamePath + filePath + ".xml";

	try
	{
		mReturnState = new GameState(filename);

		mFade.fadeOut(constants::FadeSpeed);
		NAS2D::Utility<NAS2D::Mixer>::get().fadeOutMusic(constants::FadeSpeed);
	}
	catch (const std::exception& e)
	{
		mReturnState = this;
		doNonFatalErrorMessage("Load Failed", e.what());
	}
}


/**
 * Key down event handler.
 */
void MainMenuState::onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier /*mod*/, bool /*repeat*/)
{
	if (key == NAS2D::KeyCode::H && !mFileIoDialog.visible() && !mHelpDialog.visible() && !mHelpWasVisible && !mFade.isFading())
	{
		mHelpDialog.showTopic(0);
	}
}


/**
 * Window resize event handler.
 */
void MainMenuState::onWindowResized(NAS2D::Vector<int> /*newSize*/)
{
	positionButtons();
}


/**
 * Event handler for fading.
 */
void MainMenuState::onFadeComplete()
{
	if (mFade.isFaded()) { return; }
	enableButtons();
}


/**
 * Click handler for New Game button.
 */
void MainMenuState::onNewGame()
{
	if (mFileIoDialog.visible() || mHelpDialog.visible()) { return; }

	disableButtons();

	mReturnState = new PlanetSelectState();

	mFade.fadeOut(constants::FadeSpeed);
	NAS2D::Utility<NAS2D::Mixer>::get().fadeOutMusic(constants::FadeSpeed);
}


void MainMenuState::onTutorial()
{
	if (mFileIoDialog.visible() || mHelpDialog.visible()) { return; }

	try
	{
		const auto planets = parsePlanetAttributes("planets/PlanetAttributes.xml");
		const auto mars = std::ranges::find(planets, PlanetType::Mars, &PlanetAttributes::type);
		if (mars == planets.end()) { throw std::runtime_error("Mars terrain is missing from the planet catalog."); }

		mReturnState = new GameState(*mars, Difficulty::Beginner, GameMode::Tutorial);
		disableButtons();
		mFade.fadeOut(constants::FadeSpeed);
		NAS2D::Utility<NAS2D::Mixer>::get().fadeOutMusic(constants::FadeSpeed);
	}
	catch (const std::exception& error)
	{
		doNonFatalErrorMessage("Tutorial unavailable", error.what());
	}
}


/**
 * Click handler for Continue button.
 */
void MainMenuState::onContinueGame()
{
	if (mFileIoDialog.visible() || mHelpDialog.visible()) { return; }
	mFileIoDialog.showOpen(constants::SaveGamePath);
}


/**
 * Click handler for Options button.
 */
void MainMenuState::onOptions()
{
	if (mFileIoDialog.visible() || mHelpDialog.visible()) { return; }
}


/**
 * Click handler for the Help button.
 */
void MainMenuState::onHelp()
{
	if (mFileIoDialog.visible() || mHelpDialog.visible()) { return; }
	mHelpDialog.showTopic(0);
}


/**
 * Click handler for the About button.
 */
void MainMenuState::onAbout()
{
	if (mFileIoDialog.visible() || mHelpDialog.visible()) { return; }
	mHelpDialog.showAbout();
}


/**
 * Click handler for Quit button.
 */
void MainMenuState::onQuit()
{
	if (mFileIoDialog.visible() || mHelpDialog.visible()) { return; }

	disableButtons();
	NAS2D::postQuitEvent();
}


/**
 * Update function -- called each frame.
 */
NAS2D::State* MainMenuState::update()
{
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();

	renderer.clearScreen();

	renderer.drawImage(mBgImage, renderer.center() - mBgImage.size() / 2);

	if (!mFileIoDialog.visible() && !mHelpDialog.visible())
	{
		const auto padding = NAS2D::Vector{16, 14};
		const auto menuRect = NAS2D::Rectangle<int>::Create(
			buttons.front().area().position - NAS2D::Vector{padding.x, padding.y + 32},
			buttons.back().area().endPoint() + padding
		);
		renderer.drawBoxFilled(menuRect, NAS2D::Color{16, 22, 32, 232});
		renderer.drawBox(menuRect, NAS2D::Color{50, 66, 88});
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{menuRect.position, {menuRect.size.x, 3}}, NAS2D::Color{64, 204, 236});

		const auto& titleFont = getFontMediumBold();
		const std::string header = "OUTPOST HD";
		const int headerX = menuRect.position.x + (menuRect.size.x - titleFont.width(header)) / 2;
		renderer.drawText(titleFont, header, NAS2D::Point<int>{headerX, menuRect.position.y + 12}, NAS2D::Color{235, 242, 250});
		const int headerDividerY = menuRect.position.y + 12 + titleFont.height() + 8;
		renderer.drawLine(
			NAS2D::Point<int>{menuRect.position.x + padding.x, headerDividerY},
			NAS2D::Point<int>{menuRect.endPoint().x - padding.x, headerDividerY},
			NAS2D::Color{44, 58, 76}
		);

		for (auto& button : buttons)
		{
			button.update();
		}
	}

	if (mFileIoDialog.visible())
	{
		mFileIoDialog.update();
	}

	if (mHelpDialog.visible())
	{
		mHelpDialog.update();
	}
	mHelpWasVisible = mHelpDialog.visible();

	lblVersion.update();
	drawAlertToast(renderer);

	mFade.update();
	mFade.draw(renderer);

	if (mFade.isFading())
	{
		return this;
	}

	return mReturnState;
}
