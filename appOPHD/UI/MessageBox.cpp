#include "MessageBox.h"

#include "../CacheFont.h"

#include <libControls/Control.h>

#include <NAS2D/Duration.h>
#include <NAS2D/Timer.h>
#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Color.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif


namespace
{
	struct AlertToastState
	{
		bool active = false;
		bool isError = false;
		std::string title;
		std::string message;
		NAS2D::Timer timer;
	};

	AlertToastState gAlertToast;


	void showAlertToast(const std::string& title, const std::string& message, bool isError)
	{
		gAlertToast.active = true;
		gAlertToast.isError = isError;
		gAlertToast.title = title;
		gAlertToast.message = message;
		gAlertToast.timer.reset();
	}


	std::vector<std::string> wrapToastMessage(const NAS2D::Font& font, const std::string& text, int maxWidth)
	{
		std::vector<std::string> lines;
		if (text.empty())
		{
			return lines;
		}
		std::istringstream stream{text};
		std::string word;
		std::string current;
		while (stream >> word)
		{
			const std::string candidate = current.empty() ? word : (current + " " + word);
			if (!current.empty() && font.width(candidate) > maxWidth)
			{
				lines.push_back(std::move(current));
				current = std::move(word);
			}
			else
			{
				current = candidate;
			}
		}
		if (!current.empty())
		{
			lines.push_back(std::move(current));
		}
		return lines;
	}
}


/**
 * Shows a non-blocking in-game error toast (never cuts music or pauses the game).
 */
void doNonFatalErrorMessage(const std::string& title, const std::string& message)
{
	std::cerr << title << ": " << message << std::endl;
	showAlertToast(title, message, true);
}


/**
 * Shows a non-blocking in-game alert toast (never cuts music or pauses the game).
 */
void doAlertMessage(const std::string& title, const std::string& message)
{
	showAlertToast(title, message, false);
}


/**
 * Shows a confirmation dialog box with Yes and No buttons.
 */
bool doYesNoMessage(const std::string& title, const std::string& message)
{
#ifdef __EMSCRIPTEN__
	const auto full = title + "\n\n" + message;
	return EM_ASM_INT({ return window.confirm(UTF8ToString($0)) ? 1 : 0; }, full.c_str()) != 0;
#else
	return NAS2D::Utility<NAS2D::Renderer>::get().doModalYesNo(title, message);
#endif
}


void clearAlertToast()
{
	gAlertToast.active = false;
	gAlertToast.title.clear();
	gAlertToast.message.clear();
}


void drawAlertToast(NAS2D::Renderer& renderer)
{
	if (!gAlertToast.active)
	{
		return;
	}

	const auto elapsedMs = gAlertToast.timer.elapsedTicks().milliseconds;
	constexpr uint64_t displayMs = 4200;
	constexpr uint64_t fadeMs = 700;
	if (elapsedMs >= displayMs)
	{
		gAlertToast.active = false;
		return;
	}

	float alphaFactor = 1.0f;
	if (elapsedMs > displayMs - fadeMs)
	{
		alphaFactor = static_cast<float>(displayMs - elapsedMs) / static_cast<float>(fadeMs);
	}

	const auto& titleFont = getFontBold();
	const auto& bodyFont = Control::getDefaultFont();
	const int maxTextW = std::min(520, std::max(220, renderer.size().x - 64));
	const auto lines = wrapToastMessage(bodyFont, gAlertToast.message, maxTextW);

	int widestLine = titleFont.width(gAlertToast.title);
	for (const auto& line : lines)
	{
		widestLine = std::max(widestLine, bodyFont.width(line));
	}

	const int padLeft = 18;
	const int padRight = 16;
	const int padTop = 9;
	const int padBottom = 11;
	const int lineH = bodyFont.height() + 3;
	const int boxW = widestLine + padLeft + padRight;
	const int boxH = padTop + titleFont.height() + 4 + static_cast<int>(lines.size()) * lineH + padBottom;
	const int boxX = (renderer.size().x - boxW) / 2;
	const int boxY = 66;

	const auto bgAlpha = static_cast<uint8_t>(alphaFactor * 238.0f);
	const auto borderAlpha = static_cast<uint8_t>(alphaFactor * 245.0f);
	const auto textAlpha = static_cast<uint8_t>(alphaFactor * 255.0f);

	const NAS2D::Color accent = gAlertToast.isError
		? NAS2D::Color{238, 92, 92, textAlpha}
		: NAS2D::Color{242, 188, 78, textAlpha};

	const NAS2D::Rectangle<int> rect{{boxX, boxY}, {boxW, boxH}};
	renderer.drawBoxFilled(rect, NAS2D::Color{18, 24, 34, bgAlpha});
	renderer.drawBox(rect, NAS2D::Color{52, 66, 86, borderAlpha});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{rect.position, {4, rect.size.y}}, accent);
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{rect.position, {rect.size.x, 2}}, accent);

	// Countdown bar along the bottom edge
	const float remaining = std::clamp(1.0f - static_cast<float>(elapsedMs) / static_cast<float>(displayMs), 0.0f, 1.0f);
	const int barW = static_cast<int>(static_cast<float>(rect.size.x - 4) * remaining);
	if (barW > 0)
	{
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{rect.position.x + 4, rect.endPoint().y - 2}, {barW, 2}}, accent);
	}

	renderer.drawText(titleFont, gAlertToast.title, NAS2D::Point<int>{boxX + padLeft, boxY + padTop}, accent);
	int textY = boxY + padTop + titleFont.height() + 4;
	for (const auto& line : lines)
	{
		renderer.drawText(bodyFont, line, NAS2D::Point<int>{boxX + padLeft, textY}, NAS2D::Color{232, 240, 248, textAlpha});
		textY += lineH;
	}
}
