#include "CacheSound.h"

#include <NAS2D/Utility.h>
#include <NAS2D/Mixer/Mixer.h>
#include <NAS2D/Resource/Sound.h>

#include <exception>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <string_view>


namespace
{
	std::string_view soundEffectPath(SoundEffect effect)
	{
		switch (effect)
		{
		case SoundEffect::Click:
			return "sfx/click.ogg";
		case SoundEffect::PlaceStructure:
			return "sfx/place_structure.ogg";
		case SoundEffect::PlaceTube:
			return "sfx/place_tube.ogg";
		case SoundEffect::DeployRobot:
			return "sfx/deploy_robot.ogg";
		case SoundEffect::Bulldoze:
			return "sfx/bulldoze.ogg";
		case SoundEffect::TurnAdvance:
			return "sfx/turn_advance.ogg";
		case SoundEffect::ResearchComplete:
			return "sfx/research_complete.ogg";
		case SoundEffect::AlertWarning:
			return "sfx/alert_warning.ogg";
		case SoundEffect::AlertCritical:
			return "sfx/alert_critical.ogg";
		case SoundEffect::LanderDeploy:
			return "sfx/lander_deploy.ogg";
		case SoundEffect::InvalidAction:
			return "sfx/invalid_action.ogg";
		case SoundEffect::DepthChange:
			return "sfx/depth_change.ogg";
		case SoundEffect::MassDriverLaunch:
			return "sfx/mass_driver_launch.ogg";
		case SoundEffect::ColonyEvent:
			return "sfx/colony_event.ogg";
		case SoundEffect::Discovery:
			return "sfx/discovery.ogg";
		case SoundEffect::VictoryFanfare:
			return "sfx/victory_fanfare.ogg";
		}

		return {};
	}


	std::map<SoundEffect, std::unique_ptr<NAS2D::Sound>> soundCache;
	std::set<SoundEffect> failedLoads;
}


void playSoundEffect(SoundEffect effect)
{
	if (failedLoads.contains(effect))
	{
		return;
	}

	auto it = soundCache.find(effect);
	if (it == soundCache.end())
	{
		const auto path = soundEffectPath(effect);
		if (path.empty())
		{
			failedLoads.insert(effect);
			return;
		}

		try
		{
			auto sound = std::make_unique<NAS2D::Sound>(path);
			it = soundCache.emplace(effect, std::move(sound)).first;
		}
		catch (const std::exception& e)
		{
			std::cerr << "Warning: failed to load sound '" << path << "': " << e.what() << std::endl;
			failedLoads.insert(effect);
			return;
		}
	}

	NAS2D::Utility<NAS2D::Mixer>::get().playSound(*it->second);
}


void clearSoundCache()
{
	soundCache.clear();
	failedLoads.clear();
}
