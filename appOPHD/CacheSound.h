#pragma once


enum class SoundEffect
{
	Click,
	PlaceStructure,
	PlaceTube,
	DeployRobot,
	Bulldoze,
	TurnAdvance,
	ResearchComplete,
	AlertWarning,
	AlertCritical,
	LanderDeploy,
	InvalidAction,
	DepthChange,
	MassDriverLaunch,
};


void playSoundEffect(SoundEffect effect);
void clearSoundCache();
