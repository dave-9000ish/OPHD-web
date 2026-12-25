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
	ColonyEvent,
	Discovery,
	VictoryFanfare,
};


void playSoundEffect(SoundEffect effect);
void clearSoundCache();
