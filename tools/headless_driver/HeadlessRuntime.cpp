#include "HeadlessRuntime.h"

#include "appOPHD/CacheFont.h"
#include "appOPHD/CacheImage.h"
#include "appOPHD/Constants/Strings.h"
#include "appOPHD/StructureCatalog.h"

#include <libControls/Control.h>

#include <NAS2D/Configuration.h>
#include <NAS2D/Filesystem.h>
#include <NAS2D/Mixer/MixerNull.h>
#include <NAS2D/Renderer/RendererNull.h>
#include <NAS2D/Utility.h>

#include <map>
#include <string>


NAS2D::Filesystem& initializeHeadlessRuntime()
{
	auto& fs = NAS2D::Utility<NAS2D::Filesystem>::init<NAS2D::Filesystem>("OutpostHD", "LairWorks");
	fs.mountReadWrite(fs.prefPath());
	fs.mountSoftFail(NAS2D::RealPath{"assets"});
	fs.mountSoftFail(NAS2D::RealPath{"audio"});
	fs.mount(NAS2D::RealPath{"data"});
	fs.makeDirectory(NAS2D::VirtualPath{constants::SaveGamePath});

	NAS2D::Utility<NAS2D::Configuration>::init(
		std::map<std::string, NAS2D::Dictionary>{
			{"graphics", NAS2D::Dictionary{{{"screenwidth", 1280}, {"screenheight", 800}, {"bitdepth", 32}, {"fullscreen", false}, {"vsync", false}}}},
			{"audio", NAS2D::Dictionary{{{"mixer", "Null"}, {"musicvolume", 0}, {"sfxvolume", 0}, {"channels", 2}, {"mixrate", 44100}, {"bufferlength", 1024}}}},
			{"options", NAS2D::Dictionary{{{"skip-splash", true}, {"maximized", false}, {"autosave", false}}}}
		}
	);
	NAS2D::Utility<NAS2D::Renderer>::init<NAS2D::RendererNull>();
	NAS2D::Utility<NAS2D::Mixer>::init<NAS2D::MixerNull>();
	Control::setDefaultFont(getFont());
	Control::setDefaultFontBold(getFontBold());
	Control::setImageCache(getImageCache());
	StructureCatalog::init("StructureTypes.xml");
	return fs;
}
