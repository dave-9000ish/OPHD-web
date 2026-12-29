#pragma once

#include <libControls/Button.h>
#include <libControls/Window.h>

#include <cstdint>


namespace NAS2D
{
	enum class KeyCode : uint32_t;
	enum class KeyModifier : uint16_t;
}


struct ObjectiveSnapshot
{
	bool hasCommandCenter = false;
	bool hasActiveMineRoute = false;
	bool hasLifeSupportAndFood = false;
	bool hasColonistsAndHousing = false;
	bool hasStorageAndWarehouse = false;
	bool hasOrbitalMechanics = false;
	bool hasOperationalMassDriver = false;
	bool hasOperationalFusionReactor = false;
	bool hasSatelliteInOrbit = false;
	bool hasOrbitalArchitecture = false;
	bool hasVictoryPopulation = false;
	bool hasVictory = false;
	bool hasTerraformingTech = false;
	int terraformingPercent = 0;
	bool hasTerraformingVictory = false;
	int rebelStatus = 0; // 0=Dormant, 1=Active, 2=Reunified
	int rebelAttitude = 0;
};


class ObjectivesDialog : public Window
{
public:
	ObjectivesDialog();
	~ObjectivesDialog() override;

	void updateSnapshot(const ObjectiveSnapshot& snapshot);

	void drawClientArea(NAS2D::Renderer& renderer) const override;

private:
	void onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier mod, bool repeat);
	void onClose();

	ObjectiveSnapshot mSnapshot{};
	Button btnClose;
};
