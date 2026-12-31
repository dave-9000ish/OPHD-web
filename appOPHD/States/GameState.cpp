#include "GameState.h"

#include "MainMenuState.h"
#include "Wrapper.h"
#include "../CacheFont.h"
#include "../StructureManager.h"
#include "../WebSync.h"
#include "../UI/MessageBox.h"
#include "../Constants/Strings.h"
#include "../Constants/UiConstants.h"

#include <libControls/ControlContainer.h>

#include <NAS2D/Filesystem.h>
#include <NAS2D/Utility.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/EnumKeyCode.h>
#include <NAS2D/EnumKeyModifier.h>
#include <NAS2D/Duration.h>
#include <NAS2D/Mixer/Mixer.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Resource/Music.h>
#include <NAS2D/Xml/XmlDocument.h>
#include <NAS2D/Xml/XmlMemoryBuffer.h>

#include <algorithm>
#include <cctype>
#include <exception>
#include <iostream>
#include <random>
#include <set>
#include <stdexcept>


NAS2D::Point<int> MOUSE_COORDS; /**< Mouse Coordinates. Used by other states/wrappers. */


GameState::GameState(const std::string& savedGameFilename) :
	mStructureManager{NAS2D::Utility<StructureManager>::get()},
	mSaveGameFile{savedGameFilename},
	mReportsState{mStructureManager, {this, &GameState::onTakeMeThere}, {this, &GameState::onShowReports}, {this, &GameState::onHideReports}},
	mMapViewState{*this, mSaveGameFile, {this, &GameState::onQuit}},
	mColonyShip{mSaveGameFile.colonyShip()},
	mFileIoDialog{{this, &GameState::onLoadGame}, {this, &GameState::onSaveGame}}
{}


GameState::GameState(const PlanetAttributes& planetAttributes, Difficulty selectedDifficulty, GameMode mode) :
	mStructureManager{NAS2D::Utility<StructureManager>::get()},
	mReportsState{mStructureManager, {this, &GameState::onTakeMeThere}, {this, &GameState::onShowReports}, {this, &GameState::onHideReports}},
	mMapViewState{*this, planetAttributes, selectedDifficulty, mode, {this, &GameState::onQuit}},
	mColonyShip{},
	mFileIoDialog{{this, &GameState::onLoadGame}, {this, &GameState::onSaveGame}}
{}


GameState::~GameState()
{
	mStructureManager.removeAllStructures();

	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseMotion().disconnect({this, &GameState::onMouseMove});
	eventHandler.keyDown().disconnect({this, &GameState::onKeyDown});

	NAS2D::Utility<NAS2D::Mixer>::get().removeMusicCompleteHandler({this, &GameState::onMusicComplete});
	NAS2D::Utility<NAS2D::Mixer>::get().stopAllAudio();
	mCurrentMusic.reset();
}


void GameState::initializeGameState()
{
	mReportsState.initialize();
	mReportsState.injectNextTurn({this, &GameState::onReportsNextTurn}, &mMapViewState.turnCountRef());

	mMapViewState.initialize();
	initializeMapViewState();

	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.mouseMotion().connect({this, &GameState::onMouseMove});
	eventHandler.keyDown().connect({this, &GameState::onKeyDown});

	NAS2D::Utility<NAS2D::Mixer>::get().addMusicCompleteHandler({this, &GameState::onMusicComplete});
	loadMusicPlaylist();
	playNextMusicTrack();
}


void GameState::initializeMapViewState()
{
	mActiveState = &mMapViewState;
	mMapViewState.activate();

	mMapViewState.mapChangedHandler({this, &GameState::onMapChange});
}


void GameState::initialize()
{
	mFade.fadeIn(constants::FadeSpeed);
	initializeGameState();
}


void GameState::onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> /*relative*/)
{
	MOUSE_COORDS = position;
}


void GameState::onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier mod, bool /*repeat*/)
{
	if (key == NAS2D::KeyCode::F12)
	{
		auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
		if (eventHandler.control(mod) && eventHandler.shift(mod))
		{
			static bool debugDrawBorders = false;
			debugDrawBorders = !debugDrawBorders;
			ControlContainer::setDebugDrawBorders(debugDrawBorders);
		}
		return;
	}

	if (mFileIoDialog.visible())
	{
		return;
	}

	if (key == NAS2D::KeyCode::H && mActiveState == &mReportsState)
	{
		onHideReports();
		mMapViewState.openHelpDialog();
		return;
	}

	if (key == NAS2D::KeyCode::N)
	{
		if (mMusicMuted)
		{
			mMusicMuted = false;
			NAS2D::Utility<NAS2D::Mixer>::get().resumeMusic();
		}
		playNextMusicTrack();
	}
	else if (key == NAS2D::KeyCode::M)
	{
		mMusicMuted = !mMusicMuted;
		auto& mixer = NAS2D::Utility<NAS2D::Mixer>::get();
		if (mMusicMuted)
		{
			mixer.pauseMusic();
			showTrackToast("Music Muted  [M: Unmute]");
		}
		else
		{
			mixer.resumeMusic();
			showTrackToast("Music Resumed  [N: Next | M: Mute]");
		}
	}
}


/**
 * Music Complete event handler.
 *
 * Called by NAS2D::Mixer upon completion of a music track. This function
 * changes the background music track to a different track in the lineup.
 */
void GameState::onMusicComplete()
{
	// Invoked from SDL_mixer callback context; defer track loading to the main loop.
	mMusicFinished.store(true);
}


void GameState::loadMusicPlaylist()
{
	mMusicTracks.clear();
	mCurrentTrackIndex = 0;

	const auto toLower = [](std::string text) {
		std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
			return static_cast<char>(std::tolower(c));
		});
		return text;
	};

	const auto isAudioFile = [](const std::string& lowerName) {
		return lowerName.ends_with(".ogg") ||
			lowerName.ends_with(".wav") ||
			lowerName.ends_with(".flac") ||
			lowerName.ends_with(".mp3");
	};

	std::set<std::string> uniqueTracks;
	const auto entries = NAS2D::Utility<NAS2D::Filesystem>::get().directoryList(NAS2D::VirtualPath{"music"});
	for (const auto& entry : entries)
	{
		const auto filename = entry.string();
		const auto lower = toLower(filename);
		if (lower.starts_with("game_") && isAudioFile(lower))
		{
			uniqueTracks.insert("music/" + filename);
		}
	}

	mMusicTracks.assign(uniqueTracks.begin(), uniqueTracks.end());
	if (mMusicTracks.empty())
	{
		mMusicTracks.push_back("music/mars.ogg");
	}
	else if (mMusicTracks.size() > 1)
	{
		std::random_device rd;
		std::mt19937 rng{rd()};
		std::shuffle(mMusicTracks.begin(), mMusicTracks.end(), rng);
	}
}


namespace
{
	std::string friendlyTrackName(const std::string& trackPath)
	{
		if (trackPath == "music/game_frontier.ogg") { return "Frontier Dawn"; }
		if (trackPath == "music/game_subterranean.ogg") { return "Subterranean Drift"; }
		if (trackPath == "music/game_horizon.ogg") { return "Solar Horizon"; }
		if (trackPath == "music/game_deep_orbit.ogg") { return "Deep Orbit"; }
		if (trackPath == "music/game_starlight_forge.ogg") { return "Starlight Forge"; }
		if (trackPath == "music/mars.ogg") { return "Mars Colony"; }

		auto slash = trackPath.find_last_of('/');
		auto name = (slash == std::string::npos) ? trackPath : trackPath.substr(slash + 1);
		auto dot = name.find_last_of('.');
		if (dot != std::string::npos)
		{
			name = name.substr(0, dot);
		}
		return name;
	}
}


void GameState::playNextMusicTrack()
{
	if (mMusicTracks.empty())
	{
		return;
	}

	const auto attempts = mMusicTracks.size();
	for (std::size_t i = 0; i < attempts; ++i)
	{
		const auto& trackPath = mMusicTracks[mCurrentTrackIndex];
		mCurrentTrackIndex = (mCurrentTrackIndex + 1) % mMusicTracks.size();

		try
		{
			auto nextMusic = std::make_unique<NAS2D::Music>(trackPath);
			mCurrentMusic = std::move(nextMusic);
			auto& mixer = NAS2D::Utility<NAS2D::Mixer>::get();
			mixer.fadeInMusic(*mCurrentMusic, NAS2D::Duration{1500});
			if (mMusicMuted)
			{
				mixer.pauseMusic();
			}
			else
			{
				showTrackToast("Now Playing: " + friendlyTrackName(trackPath) + "  [N: Next | M: Mute]");
			}
			return;
		}
		catch (const std::exception& e)
		{
			std::cerr << "Warning: failed to play music '" << trackPath << "': " << e.what() << std::endl;
		}
	}
}


void GameState::showTrackToast(const std::string& text)
{
	mTrackToastText = text;
	mTrackToastTimer.reset();
	mShowTrackToast = true;
}


void GameState::drawTrackToast(NAS2D::Renderer& renderer) const
{
	if (!mShowTrackToast || mTrackToastText.empty())
	{
		return;
	}

	const auto elapsedMs = mTrackToastTimer.elapsedTicks().milliseconds;
	constexpr uint64_t displayMs = 4500;
	constexpr uint64_t fadeMs = 1000;
	if (elapsedMs >= displayMs)
	{
		return;
	}

	float alphaFactor = 1.0f;
	if (elapsedMs > displayMs - fadeMs)
	{
		alphaFactor = static_cast<float>(displayMs - elapsedMs) / static_cast<float>(fadeMs);
	}

	const auto& font = getFont();
	const int textW = font.width(mTrackToastText);
	const int padX = 14;
	const int padY = 6;
	const int boxW = textW + padX * 2;
	const int boxH = font.height() + padY * 2;
	const int boxX = (renderer.size().x - boxW) / 2;
	const int boxY = (mActiveState == &mReportsState) ? (renderer.size().y - boxH - 12) : (renderer.size().y - 172 - boxH);
	const auto alpha = static_cast<uint8_t>(alphaFactor * 225.0f);
	const auto textAlpha = static_cast<uint8_t>(alphaFactor * 255.0f);

	const NAS2D::Rectangle<int> rect{{boxX, boxY}, {boxW, boxH}};
	renderer.drawBoxFilled(rect, NAS2D::Color{16, 22, 32, alpha});
	renderer.drawBox(rect, NAS2D::Color{64, 204, 236, alpha});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{rect.position, {rect.size.x, 2}}, NAS2D::Color{64, 204, 236, textAlpha});
	renderer.drawText(font, mTrackToastText, NAS2D::Point<int>{boxX + padX, boxY + padY}, NAS2D::Color{235, 242, 250, textAlpha});
}


/**
 * Event handler that responds to a quit event raised by the MapViewState.
 *
 * This event is raised on game overs and when the user chooses the "Return
 * to Main Menu" from the system options window.
 */
void GameState::onQuit()
{
	mMapViewState.deactivate();
	mReportsState.deactivate();
}


/**
 * Event handler that responds to a show reports event raised by the MapViewState.
 *
 * This event is raised whenever a user double-clicks on a factory in the MapViewState.
 */
void GameState::onShowReports()
{
	mActiveState->deactivate();
	mActiveState = &mReportsState;
	mActiveState->activate();
}


/**
 * Event handler that responds to a hide report event raised by the ReportsState.
 *
 * This event is raised by the ReportsState whenever the user clicks the Exit
 * UI panel or if the Escape key is pressed.
 */
void GameState::onHideReports()
{
	mActiveState->deactivate();
	mActiveState = &mMapViewState;
	mActiveState->activate();
}


void GameState::showMapView()
{
	if (mActiveState != nullptr && mActiveState != &mMapViewState)
	{
		onHideReports();
	}
}


void GameState::onMapChange()
{
	mReportsState.clearLists();
}


bool GameState::quickLoad()
{
	auto& filesystem = NAS2D::Utility<NAS2D::Filesystem>::get();
	const auto saveGamePath = constants::SaveGamePath + "quicksave.xml";
	if (!filesystem.exists(NAS2D::VirtualPath{saveGamePath}))
	{
		return false;
	}
	mReturnState = new GameState{saveGamePath};
	return true;
}


void GameState::onLoadGame(const std::string& saveGameName)
{
	auto& filesystem = NAS2D::Utility<NAS2D::Filesystem>::get();
	auto saveGamePath = constants::SaveGamePath + saveGameName + ".xml";
	try
	{
		if (!filesystem.exists(NAS2D::VirtualPath{saveGamePath})) { throw std::runtime_error("Save game file does not exist: " + saveGamePath); }
	}
	catch (const std::exception& e)
	{
		doNonFatalErrorMessage("Load Failed", e.what());
		return;
	}

	mReturnState = new GameState{saveGamePath};
}


void GameState::onSaveGame(const std::string& saveGameName)
{
	mFileIoDialog.hide();
	try
	{
		const auto saveGamePath = constants::SaveGamePath + saveGameName + ".xml";
		SavedGameFile savedGameFile;
		mMapViewState.save(savedGameFile);

		NAS2D::Xml::XmlMemoryBuffer buff;
		savedGameFile.savedGameDocument().accept(&buff);
		NAS2D::Utility<NAS2D::Filesystem>::get().writeFile(NAS2D::VirtualPath{saveGamePath}, buff.buffer());
		syncWebPersistence();
		mMapViewState.onGameSaved();
	}
	catch (const std::exception& error)
	{
		doNonFatalErrorMessage("Save failed", error.what());
	}
}


/**
 * Event handler that responds to a 'take me there' event raised by the ReportsState.
 *
 * This event is raised by the ReportsState whenever a "Take Me There" button in any
 * of the report UI panels is clicked.
 */
void GameState::onTakeMeThere(const Structure* structure)
{
	onHideReports();
	mMapViewState.focusOnStructure(structure);
}


void GameState::onReportsNextTurn()
{
	if (!mMapViewState.canAdvanceTurn())
	{
		return;
	}
	mMapViewState.advanceTurnFromReports();
	if (mMapViewState.hasGameEnded() || mMapViewState.hasModalOverlayOpen())
	{
		onHideReports();
	}
	else
	{
		mReportsState.refreshActiveReports();
	}
}


NAS2D::State* GameState::update()
{
	if (mMusicFinished.exchange(false))
	{
		playNextMusicTrack();
	}

	if (mActiveState)
	{
		mActiveState->update();
	}

	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	drawTrackToast(renderer);
	drawAlertToast(renderer);

	mFade.update();
	mFade.draw(renderer);

	if (mMapViewState.hasGameEnded())
	{
		mReturnState = new MainMenuState();
	}

	return mReturnState;
}
