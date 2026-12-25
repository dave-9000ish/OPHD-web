#pragma once

#include <libControls/Button.h>
#include <libControls/ListBox.h>
#include <libControls/TextArea.h>
#include <libControls/Window.h>

#include <cstdint>


namespace NAS2D
{
	enum class KeyCode : uint32_t;
	enum class KeyModifier : uint16_t;
}


class HelpDialog : public Window
{
public:
	HelpDialog();
	~HelpDialog() override;

private:
	void onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier mod, bool repeat);
	void onTopicSelected();
	void onClose();

	ListBox<> lstTopics;
	TextArea txtContent;
	Button btnClose;
};
