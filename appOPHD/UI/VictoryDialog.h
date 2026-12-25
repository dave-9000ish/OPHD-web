#pragma once

#include <libControls/Button.h>
#include <libControls/TextArea.h>
#include <libControls/Window.h>

#include <NAS2D/Signal/Delegate.h>

#include <string>


namespace NAS2D
{
	class Image;
}


class VictoryDialog : public Window
{
public:
	using ClickDelegate = NAS2D::Delegate<void()>;

	VictoryDialog(ClickDelegate continueHandler, ClickDelegate mainMenuHandler);

	void setSummary(const std::string& summary);

	void drawClientArea(NAS2D::Renderer& renderer) const override;

private:
	const NAS2D::Image& mBanner;
	TextArea mSummaryText;
	Button mBtnContinue;
	Button mBtnMainMenu;
};
