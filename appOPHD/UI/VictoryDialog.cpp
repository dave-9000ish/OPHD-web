#include "VictoryDialog.h"

#include "../CacheFont.h"
#include "../CacheImage.h"
#include "../Constants/UiConstants.h"

#include <NAS2D/Renderer/Renderer.h>


VictoryDialog::VictoryDialog(ClickDelegate continueHandler, ClickDelegate mainMenuHandler) :
	Window{"Mass Driver Launch Successful — Colony Victory!"},
	mBanner{getImage("ui/interface/victory_banner.png")},
	mSummaryText{getFontMedium(), NAS2D::Color::White},
	mBtnContinue{"Continue Playing", {180, 28}, continueHandler},
	mBtnMainMenu{"Return to Main Menu", {180, 28}, mainMenuHandler}
{
	size({536, 410});

	mSummaryText.size({512, 120});
	add(mSummaryText, {12, 246});

	add(mBtnContinue, {72, 372});
	add(mBtnMainMenu, {284, 372});

	anchored(true);
}


void VictoryDialog::setSummary(const std::string& summary)
{
	mSummaryText.text(summary);
}


void VictoryDialog::drawClientArea(NAS2D::Renderer& renderer) const
{
	renderer.drawImage(mBanner, position() + NAS2D::Vector{12, sWindowTitleBarHeight + 6});
	renderer.drawLine(
		position() + NAS2D::Vector{12, 240},
		position() + NAS2D::Vector{524, 240},
		constants::PrimaryColorVariant
	);
}
