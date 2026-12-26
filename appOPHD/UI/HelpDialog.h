#pragma once

#include <libControls/Button.h>
#include <libControls/ListBox.h>
#include <libControls/Window.h>

#include <NAS2D/Math/Point.h>
#include <NAS2D/Math/Rectangle.h>
#include <NAS2D/Math/Vector.h>

#include <cstddef>
#include <cstdint>


namespace NAS2D
{
	enum class KeyCode : uint32_t;
	enum class KeyModifier : uint16_t;
	class Renderer;
}


class HelpDialog : public Window
{
public:
	HelpDialog();
	~HelpDialog() override;

	void showTopic(std::size_t index);
	void showAbout();

protected:
	void drawClientArea(NAS2D::Renderer& renderer) const override;

private:
	enum class Mode
	{
		Guide,
		Structures
	};

	void onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier mod, bool repeat);
	void onMouseWheel(NAS2D::Vector<int> scrollAmount);
	void onMouseMove(NAS2D::Point<int> position, NAS2D::Vector<int> relative);
	void onGuideTab();
	void onStructuresTab();
	void onTopicSelected();
	void onStructureSelected();
	void onClose();
	void applyMode();

	void drawGuideCard(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& card) const;
	void drawStructureCard(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& card) const;

	NAS2D::Rectangle<int> contentCardRect() const;

	Mode mMode = Mode::Guide;
	Button btnGuideTab;
	Button btnStructuresTab;
	ListBox<> lstTopics;
	ListBox<> lstStructures;
	Button btnClose;
	int mScrollOffset = 0;
	mutable int mMaxScrollOffset = 0;
	int mHoveredStructureIndex = -1;
};
