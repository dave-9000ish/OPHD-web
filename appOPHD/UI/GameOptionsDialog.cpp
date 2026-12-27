#include "GameOptionsDialog.h"

#include "ProgressBar.h"
#include "../CacheSound.h"
#include "../Constants/Strings.h"
#include "../ShellOpenPath.h"

#include <NAS2D/Configuration.h>
#include <NAS2D/EnumKeyCode.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Mixer/Mixer.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Utility.h>

#include <algorithm>
#include <array>
#include <string>


namespace
{
	constexpr auto buttonSize = NAS2D::Vector{240, 26};
	constexpr auto smallButtonSize = NAS2D::Vector{28, 22};
	constexpr int volumeStep = 16;
	constexpr int maxVolume = 128;
}


GameOptionsDialog::GameOptionsDialog(
	ClickHandler saveClickHandler,
	ClickHandler loadClickHandler,
	ClickHandler helpClickHandler,
	ClickHandler exitClickHandler,
	ClickHandler continueClickHandler
) :
	Window{constants::WindowSystemTitle},
	mContinueClickHandler{continueClickHandler},
	mHelpClickHandler{helpClickHandler},
	btnSave{"Save Game", saveClickHandler},
	btnLoad{"Load Game", loadClickHandler},
	btnHelp{"Help & Guide", {this, &GameOptionsDialog::onHelp}},
	btnMusicDown{"-", smallButtonSize, {this, &GameOptionsDialog::onMusicDown}},
	btnMusicUp{"+", smallButtonSize, {this, &GameOptionsDialog::onMusicUp}},
	btnSfxDown{"-", smallButtonSize, {this, &GameOptionsDialog::onSfxDown}},
	btnSfxUp{"+", smallButtonSize, {this, &GameOptionsDialog::onSfxUp}},
	btnAmbientEffects{"Ambient Effects: ON", buttonSize, {this, &GameOptionsDialog::onToggleAmbient}},
	btnExit{"Exit to Main Menu", exitClickHandler},
	btnContinue{"Continue Playing", continueClickHandler}
{
	position({0, 0});

	int y = sWindowTitleBarHeight + 10;
	for (auto* button : std::array{&btnSave, &btnLoad, &btnHelp})
	{
		button->size(buttonSize);
		add(*button, {12, y});
		y += buttonSize.y + 6;
	}

	// Audio section
	y += 28;
	add(btnMusicDown, {12, y});
	add(btnMusicUp, {12 + buttonSize.x - smallButtonSize.x, y});
	y += 46;
	add(btnSfxDown, {12, y});
	add(btnSfxUp, {12 + buttonSize.x - smallButtonSize.x, y});
	y += 32;
	btnAmbientEffects.size(buttonSize);
	add(btnAmbientEffects, {12, y});
	y += buttonSize.y + 12;

	for (auto* button : std::array{&btnExit, &btnContinue})
	{
		button->size(buttonSize);
		add(*button, {12, y});
		y += buttonSize.y + 6;
	}

	size({buttonSize.x + 24, y + 6});
	anchored(true);
	syncAmbientEffectsLabel();

	NAS2D::Utility<NAS2D::EventHandler>::get().keyDown().connect({this, &GameOptionsDialog::onKeyDown});
}


GameOptionsDialog::~GameOptionsDialog()
{
	NAS2D::Utility<NAS2D::EventHandler>::get().keyDown().disconnect({this, &GameOptionsDialog::onKeyDown});
}


void GameOptionsDialog::onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier /*mod*/, bool /*repeat*/)
{
	if (visible() && key == NAS2D::KeyCode::Escape) { mContinueClickHandler(); }
}


void GameOptionsDialog::onEnableChange()
{
	const bool en = enabled();
	btnSave.enabled(en);
	btnLoad.enabled(en);
	btnHelp.enabled(en);
	btnMusicDown.enabled(en);
	btnMusicUp.enabled(en);
	btnSfxDown.enabled(en);
	btnSfxUp.enabled(en);
	btnAmbientEffects.enabled(en);
	btnExit.enabled(en);
	btnContinue.enabled(en);
}


void GameOptionsDialog::onHelp()
{
	if (mHelpClickHandler)
	{
		mHelpClickHandler();
		return;
	}
	shellOpenPath("https://wiki.outpost2.net/doku.php?id=outposthd:how_to_play");
}


void GameOptionsDialog::adjustMusicVolume(int delta)
{
	auto& mixer = NAS2D::Utility<NAS2D::Mixer>::get();
	const int newVol = std::clamp(mixer.musicVolume() + delta, 0, maxVolume);
	mixer.musicVolume(newVol);
	auto& config = NAS2D::Utility<NAS2D::Configuration>::get();
	config["audio"].set("musicvolume", newVol);
}


void GameOptionsDialog::adjustSfxVolume(int delta)
{
	auto& mixer = NAS2D::Utility<NAS2D::Mixer>::get();
	const int newVol = std::clamp(mixer.soundVolume() + delta, 0, maxVolume);
	mixer.soundVolume(newVol);
	auto& config = NAS2D::Utility<NAS2D::Configuration>::get();
	config["audio"].set("sfxvolume", newVol);
	playSoundEffect(SoundEffect::Click);
}


void GameOptionsDialog::onMusicDown() { adjustMusicVolume(-volumeStep); }
void GameOptionsDialog::onMusicUp() { adjustMusicVolume(volumeStep); }
void GameOptionsDialog::onSfxDown() { adjustSfxVolume(-volumeStep); }
void GameOptionsDialog::onSfxUp() { adjustSfxVolume(volumeStep); }


void GameOptionsDialog::syncAmbientEffectsLabel()
{
	auto& config = NAS2D::Utility<NAS2D::Configuration>::get();
	const bool enabled = config["options"].get<bool>("ambient-effects", true);
	btnAmbientEffects.text(enabled ? "Ambient Effects: ON" : "Ambient Effects: OFF");
}


void GameOptionsDialog::onToggleAmbient()
{
	auto& config = NAS2D::Utility<NAS2D::Configuration>::get();
	const bool next = !config["options"].get<bool>("ambient-effects", true);
	config["options"].set("ambient-effects", next);
	syncAmbientEffectsLabel();
	playSoundEffect(SoundEffect::Click);
	if (mAmbientChangedHandler)
	{
		mAmbientChangedHandler(next);
	}
}


void GameOptionsDialog::drawClientArea(NAS2D::Renderer& renderer) const
{
	const auto& mixer = NAS2D::Utility<NAS2D::Mixer>::get();
	const auto& font = Control::getDefaultFont();
	const auto& fontBold = Control::getDefaultFontBold();

	const int musicVol = mixer.musicVolume();
	const int sfxVol = mixer.soundVolume();
	const int musicPct = musicVol * 100 / maxVolume;
	const int sfxPct = sfxVol * 100 / maxVolume;

	const auto drawVolRow = [&](const Button& leftBtn, const std::string& label, int value, int pct)
	{
		const int barX = leftBtn.area().endPoint().x + 6;
		const int barW = buttonSize.x - (smallButtonSize.x * 2) - 12;
		const int barY = leftBtn.position().y + 3;
		renderer.drawText(fontBold, label + ": " + std::to_string(pct) + "%", NAS2D::Point<int>{position().x + 12, leftBtn.position().y - font.height() - 2}, NAS2D::Color{185, 200, 220});
		drawProgressBar(value, maxVolume, NAS2D::Rectangle<int>{{barX, barY}, {barW, 16}});
	};

	drawVolRow(btnMusicDown, "Music Volume", musicVol, musicPct);
	drawVolRow(btnSfxDown, "SFX Volume", sfxVol, sfxPct);

	const auto dividerColor = NAS2D::Color{42, 54, 72};
	const int topDividerY = btnHelp.area().endPoint().y + 6;
	const int bottomDividerY = btnExit.position().y - 8;
	renderer.drawLine(
		NAS2D::Point<int>{position().x + 12, topDividerY},
		NAS2D::Point<int>{position().x + mRect.size.x - 12, topDividerY},
		dividerColor
	);
	renderer.drawLine(
		NAS2D::Point<int>{position().x + 12, bottomDividerY},
		NAS2D::Point<int>{position().x + mRect.size.x - 12, bottomDividerY},
		dividerColor
	);
}
