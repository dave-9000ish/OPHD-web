#pragma once

#include <libControls/Window.h>
#include <libControls/Button.h>

#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Math/Point.h>
#include <NAS2D/Signal/Delegate.h>


class Structure;
class StructureManager;
class StringTable;


class StructureInspector : public Window
{
public:
	using OpenReportDelegate = NAS2D::Delegate<void(Structure&)>;

	StructureInspector(const StructureManager& structureManager, OpenReportDelegate openReportHandler = {});

	void showStructure(Structure& structure);
	void hideStructure(const Structure& structure);

	void drawClientArea(NAS2D::Renderer& renderer) const override;

protected:
	void onVisibilityChange(bool visible) override;
	void onClose();
	void onOpenReport();
	void onAddCrew();
	void onRemoveCrew();
	void updateCrewButtons();
	void onTogglePriority();
	void updatePriorityButton();

	StringTable buildGenericStringTable() const;
	StringTable buildSpecificStringTable(NAS2D::Point<int> position) const;

private:
	const StructureManager& mStructureManager;
	OpenReportDelegate mOpenReportHandler;
	Button btnOpenReport;
	Button btnRemoveCrew;
	Button btnAddCrew;
	Button btnPriority;
	Button btnClose;
	const NAS2D::Image& mIcons;
	const Structure* mStructure = nullptr;
	Structure* mEditableStructure = nullptr;
};
