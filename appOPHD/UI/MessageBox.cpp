#include "MessageBox.h"

#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif


/**
 * Shows a message dialog box.
 */
void doNonFatalErrorMessage(const std::string& title, const std::string& message)
{
#ifdef __EMSCRIPTEN__
	const auto full = title + "\n\n" + message;
	EM_ASM({ window.alert(UTF8ToString($0)); }, full.c_str());
#else
	NAS2D::Utility<NAS2D::Renderer>::get().doModalError(title, message);
#endif
}


/**
 * Shows a message dialog box with no icon.
 */
void doAlertMessage(const std::string& title, const std::string& message)
{
#ifdef __EMSCRIPTEN__
	const auto full = title + "\n\n" + message;
	EM_ASM({ window.alert(UTF8ToString($0)); }, full.c_str());
#else
	NAS2D::Utility<NAS2D::Renderer>::get().doModalAlert(title, message);
#endif
}


/**
 * Shows a message dialog box with Yes and No buttons.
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
