#pragma once

#include <string>


namespace NAS2D
{
	class Renderer;
}


void doNonFatalErrorMessage(const std::string& title, const std::string& message);
void doAlertMessage(const std::string& title, const std::string& message);
bool doYesNoMessage(const std::string& title, const std::string& message);

void drawAlertToast(NAS2D::Renderer& renderer);
void clearAlertToast();
