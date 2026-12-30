#pragma once

#include <libControls/Button.h>
#include <libControls/TextArea.h>

#include <NAS2D/State.h>
#include <NAS2D/Timer.h>
#include <NAS2D/Resource/Image.h>
#include <NAS2D/Resource/Music.h>
#include <NAS2D/Resource/Sound.h>
#include <NAS2D/Renderer/Fade.h>

#include <memory>
#include <vector>


namespace NAS2D
{
	enum class MouseButton;

	template <typename BaseType> struct Point;
}

enum class Difficulty;
struct PlanetAttributes;
class PlanetImage;


class PlanetSelectState : public NAS2D::State
{
public:
	PlanetSelectState();
	~PlanetSelectState() override;

protected:
	void initialize() override;
	State* update() override;

	void onMouseDown(NAS2D::MouseButton, NAS2D::Point<int> position);

	void onMousePlanetEnter();
	void onMousePlanetExit();

	void onWindowResized(NAS2D::Vector<int> newSize);

	void onQuit();
	void selectDifficulty(Difficulty difficulty);
	void onSelectBeginner();
	void onSelectEasy();
	void onSelectMedium();
	void onSelectHard();

private:
	const NAS2D::Font& mFontBold;
	const NAS2D::Font& mFontTiny;

	const NAS2D::Image mBackground;
	const NAS2D::Image mCloud1;
	const NAS2D::Image mCloud2;

	const std::unique_ptr<NAS2D::Music> mBackgroundMusic;

	const std::unique_ptr<NAS2D::Sound> mSelect;
	const std::unique_ptr<NAS2D::Sound> mHover;

	NAS2D::Timer mTimer;
	NAS2D::Fade mFade;

	NAS2D::State* mReturnState = this;

	Button mQuit;
	Button mBtnBeginner;
	Button mBtnEasy;
	Button mBtnMedium;
	Button mBtnHard;
	TextArea mPlanetDescription;

	Difficulty mDifficulty;
	std::size_t mPlanetSelection;
	std::vector<PlanetAttributes> mPlanetAttributes;
	std::vector<PlanetImage> mPlanetImages;
};
