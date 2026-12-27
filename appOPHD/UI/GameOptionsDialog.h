#pragma once

#include <libControls/Window.h>
#include <libControls/Button.h>

#include <cstdint>


namespace NAS2D
{
	enum class KeyCode : uint32_t;
	enum class KeyModifier : uint16_t;
}


class GameOptionsDialog : public Window
{
public:
	using ClickHandler = NAS2D::Delegate<void()>;
	using ToggleHandler = NAS2D::Delegate<void(bool)>;

	GameOptionsDialog(
		ClickHandler saveClickHandler,
		ClickHandler loadClickHandler,
		ClickHandler helpClickHandler,
		ClickHandler exitClickHandler,
		ClickHandler continueClickHandler
	);
	~GameOptionsDialog() override;

	void ambientEffectsChangedHandler(ToggleHandler handler) { mAmbientChangedHandler = handler; }
	void syncAmbientEffectsLabel();

	void drawClientArea(NAS2D::Renderer& renderer) const override;

protected:
	void onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier mod, bool repeat);
	void onHelp();
	void onMusicDown();
	void onMusicUp();
	void onSfxDown();
	void onSfxUp();
	void onToggleAmbient();

	void onEnableChange() override;

private:
	void adjustMusicVolume(int delta);
	void adjustSfxVolume(int delta);

	ClickHandler mContinueClickHandler;
	ClickHandler mHelpClickHandler;
	ToggleHandler mAmbientChangedHandler;
	Button btnSave;
	Button btnLoad;
	Button btnHelp;
	Button btnMusicDown;
	Button btnMusicUp;
	Button btnSfxDown;
	Button btnSfxUp;
	Button btnAmbientEffects;
	Button btnExit;
	Button btnContinue;
};
