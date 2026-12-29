#include "CacheImage.h"
#include "CacheFont.h"
#include "CacheMusic.h"
#include "CacheSound.h"
#include "StructureCatalog.h"
#include "WebSync.h"
#include "Constants/Strings.h"
#include "Constants/UiConstants.h"
#include "WindowEventWrapper.h"
#include "PointerType.h"

#include "States/GameState.h"
#include "States/SplashState.h"
#include "States/MainMenuState.h"

#include "UI/MessageBox.h"

#include <NAS2D/Utility.h>
#include <NAS2D/Filesystem.h>
#include <NAS2D/Configuration.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/StateManager.h>
#include <NAS2D/Resource/Image.h>
#include <NAS2D/Resource/Music.h>
#include <NAS2D/Resource/ResourceCache.h>
#include <NAS2D/Mixer/MixerSDL.h>
#include <NAS2D/Mixer/MixerNull.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include "../web/RendererWebGL.h"
using ActiveRenderer = NAS2D::RendererWebGL;
#else
#include <NAS2D/Renderer/RendererOpenGL.h>
using ActiveRenderer = NAS2D::RendererOpenGL;
#endif

#include <SDL2/SDL.h>

#include <string>
#include <iostream>
#include <fstream>


namespace {
	constexpr auto MinimumWindowSize{NAS2D::Vector{1000, 700}};

	#ifdef __EMSCRIPTEN__
	ActiveRenderer* gWebRenderer = nullptr;
	#endif


	void dumpGraphicsInfo(ActiveRenderer& renderer)
	{
		std::vector<std::string> info{
			"- OpenGL System Info -",
			"Vendor: " + renderer.getVendor(),
			"Renderer: " + renderer.getRenderer(),
			"Driver Version: " + renderer.getDriverVersion(),
			"GLSL Version: " + renderer.getShaderVersion(),
		};

		for (const auto& str : info)
		{
			std::cout << "\t" << str << std::endl;
		}
	}
}


#ifdef __EMSCRIPTEN__
extern "C" {
EMSCRIPTEN_KEEPALIVE void ophd_resize_canvas(int w, int h)
{
	if (!gWebRenderer) { return; }
	const int clampedW = std::max(MinimumWindowSize.x, w);
	const int clampedH = std::max(MinimumWindowSize.y, h);
	gWebRenderer->size({clampedW, clampedH});

	SDL_Event event{};
	event.type = SDL_WINDOWEVENT;
	event.window.event = SDL_WINDOWEVENT_RESIZED;
	event.window.data1 = clampedW;
	event.window.data2 = clampedH;
	SDL_PushEvent(&event);
}

EMSCRIPTEN_KEEPALIVE void ophd_right_click(int x, int y)
{
	SDL_Event motion{};
	motion.type = SDL_MOUSEMOTION;
	motion.motion.x = x;
	motion.motion.y = y;
	SDL_PushEvent(&motion);

	SDL_Event down{};
	down.type = SDL_MOUSEBUTTONDOWN;
	down.button.button = SDL_BUTTON_RIGHT;
	down.button.state = SDL_PRESSED;
	down.button.clicks = 1;
	down.button.x = x;
	down.button.y = y;
	SDL_PushEvent(&down);

	SDL_Event up = down;
	up.type = SDL_MOUSEBUTTONUP;
	up.button.state = SDL_RELEASED;
	SDL_PushEvent(&up);
}

EMSCRIPTEN_KEEPALIVE void ophd_press_escape()
{
	SDL_Event down{};
	down.type = SDL_KEYDOWN;
	down.key.state = SDL_PRESSED;
	down.key.keysym.sym = SDLK_ESCAPE;
	down.key.keysym.scancode = SDL_SCANCODE_ESCAPE;
	SDL_PushEvent(&down);

	SDL_Event up = down;
	up.type = SDL_KEYUP;
	up.key.state = SDL_RELEASED;
	SDL_PushEvent(&up);
}

EMSCRIPTEN_KEEPALIVE void ophd_toggle_guide()
{
	SDL_Event down{};
	down.type = SDL_KEYDOWN;
	down.key.state = SDL_PRESSED;
	down.key.keysym.sym = SDLK_h;
	down.key.keysym.scancode = SDL_SCANCODE_H;
	SDL_PushEvent(&down);

	SDL_Event up = down;
	up.type = SDL_KEYUP;
	up.key.state = SDL_RELEASED;
	SDL_PushEvent(&up);
}

EMSCRIPTEN_KEEPALIVE void ophd_zoom_step(int delta)
{
	SDL_Event down{};
	down.type = SDL_KEYDOWN;
	down.key.state = SDL_PRESSED;
	down.key.keysym.sym = (delta > 0) ? SDLK_EQUALS : SDLK_MINUS;
	down.key.keysym.scancode = (delta > 0) ? SDL_SCANCODE_EQUALS : SDL_SCANCODE_MINUS;
	SDL_PushEvent(&down);

	SDL_Event up = down;
	up.type = SDL_KEYUP;
	up.key.state = SDL_RELEASED;
	SDL_PushEvent(&up);
}
}
#endif


int main(int argc, char *argv[])
{
	// Crude way of redirecting stream buffer when building in release (no console)
	#if defined(NDEBUG) && !defined(__EMSCRIPTEN__)
	// Save for later
	std::streambuf* originalCoutBuffer = std::cout.rdbuf();
	// Redirect output to log file
	std::ofstream logFile("ophd.log");
	std::cout.rdbuf(logFile.rdbuf());
	#endif

	std::cout << "OutpostHD " << constants::Version << std::endl << std::endl;

	try
	{
		auto& filesystem = NAS2D::Utility<NAS2D::Filesystem>::init<NAS2D::Filesystem>("OutpostHD", "LairWorks");
		#ifdef __EMSCRIPTEN__
		filesystem.mountReadWrite(NAS2D::RealPath{"/saves"});
		filesystem.mountSoftFail(NAS2D::RealPath{"/assets"});
		filesystem.mountSoftFail(NAS2D::RealPath{"/audio"});
		filesystem.mount(NAS2D::RealPath{"/data"});
		#else
		filesystem.mountReadWrite(filesystem.prefPath());
		filesystem.mountSoftFail(NAS2D::RealPath{"assets"});
		try
		{
			filesystem.mountSoftFail(filesystem.findInParents(NAS2D::RealPath{"assets"}, filesystem.basePath()));
		}
		catch (...)
		{
		}
		filesystem.mountSoftFail(NAS2D::RealPath{"audio"});
		try
		{
			filesystem.mountSoftFail(filesystem.findInParents(NAS2D::RealPath{"audio"}, filesystem.basePath()));
		}
		catch (...)
		{
		}
		filesystem.mountSoftFail(NAS2D::RealPath{"data"});
		filesystem.mount(filesystem.findInParents(NAS2D::RealPath{"data"}, filesystem.basePath()));
		#endif

		filesystem.makeDirectory(NAS2D::VirtualPath{constants::SaveGamePath});

		NAS2D::Configuration& cf = NAS2D::Utility<NAS2D::Configuration>::init(
			std::map<std::string, NAS2D::Dictionary>{
				{
					"graphics",
					NAS2D::Dictionary{{
						{"screenwidth", MinimumWindowSize.x},
						{"screenheight", MinimumWindowSize.y},
						{"bitdepth", 32},
						{"fullscreen", false},
						{"vsync", true}
					}}
				},
				{
					"audio",
					NAS2D::Dictionary{{
						{"mixer", "SDL"},
						{"musicvolume", 100},
						{"sfxvolume", 128},
						{"channels", 2},
						{"mixrate", 44100},
						#ifdef __EMSCRIPTEN__
						{"bufferlength", 2048}
						#else
						{"bufferlength", 1024}
						#endif
					}}
				},
				{
					"options",
					NAS2D::Dictionary{{
						{"skip-splash", true},
						{"maximized", true},
						{"autosave", true},
						{"ambient-effects", true},
						{"classic-terrain", false}
					}}
				}
			}
		);
		std::cout << "Initializing Configuration... ";
		cf.load("config.xml");
		std::cout << "done." << std::endl;

		// Ensure minimum video resolution
		auto& graphics = cf["graphics"];
		if (graphics.get<int>("screenwidth") < MinimumWindowSize.x) { graphics.set("screenwidth", MinimumWindowSize.x); }
		if (graphics.get<int>("screenheight") < MinimumWindowSize.y) { graphics.set("screenheight", MinimumWindowSize.y); }

		WindowEventWrapper windowEventWrapper;

		std::cout << "Starting OpenGL Renderer:" << std::endl;
		auto rendererOptions = ActiveRenderer::ReadConfigurationOptions(cf);
		#ifdef __EMSCRIPTEN__
		const int viewW = EM_ASM_INT({ return window.ophdComputeLogicalSize ? window.ophdComputeLogicalSize().w : Math.max(1000, window.innerWidth); });
		const int viewH = EM_ASM_INT({ return window.ophdComputeLogicalSize ? window.ophdComputeLogicalSize().h : Math.max(700, window.innerHeight - 36); });
		rendererOptions.resolution = {viewW, viewH};
		rendererOptions.fullscreen = false;
		#endif
		auto& renderer = NAS2D::Utility<NAS2D::Renderer>::init<ActiveRenderer>("OutpostHD", rendererOptions);
		#ifdef __EMSCRIPTEN__
		gWebRenderer = &renderer;
		#endif

		dumpGraphicsInfo(renderer);

		renderer.minimumSize(MinimumWindowSize);
		renderer.resizeable(true);

		const auto& options = cf["options"];
		#ifndef __EMSCRIPTEN__
		if (options.get<bool>("maximized"))
		{
			renderer.maximize();
		}
		#endif

		addCursor(PointerType::Normal, "ui/pointers/normal.png", {0, 0});
		addCursor(PointerType::PlaceTile, "ui/pointers/place_tile.png", {16, 16});
		setCursor(PointerType::Normal);

		Control::setDefaultFont(getFont());
		Control::setDefaultFontBold(getFontBold());
		Control::setImageCache(getImageCache());

		StructureCatalog::init("StructureTypes.xml");

		bool audioAvailable = false;
		try
		{
			const auto mixerOptions = NAS2D::MixerSDL::ReadConfigurationOptions(cf);
			NAS2D::Utility<NAS2D::Mixer>::init<NAS2D::MixerSDL>(mixerOptions);
			audioAvailable = true;
		}
		catch (...)
		{
			NAS2D::Utility<NAS2D::Mixer>::init<NAS2D::MixerNull>();
		}

		if (audioAvailable)
		{
			try
			{
				trackMars = std::make_unique<NAS2D::Music>("music/mars.ogg");
				NAS2D::Utility<NAS2D::Mixer>::get().playMusic(*trackMars);
			}
			catch (const std::exception& e)
			{
				std::cerr << "Warning: failed to load background music: " << e.what() << std::endl;
				trackMars.reset();
			}
		}

		#ifdef __EMSCRIPTEN__
		auto* stateManagerPtr = new NAS2D::StateManager();
		auto& stateManager = *stateManagerPtr;
		#else
		NAS2D::StateManager stateManager;
		#endif

		std::cout << std::endl << "** GAME START **" << std::endl << std::endl;

		if (argc > 1)
		{
			std::string filename = constants::SaveGamePath + argv[1] + ".xml";
			if (!filesystem.exists(NAS2D::VirtualPath{filename}))
			{
				std::cout << "Savegame specified on command line: " << argv[1] << " could not be found." << std::endl;
				stateManager.setState(new MainMenuState());
			}
			else
			{
				NAS2D::Utility<NAS2D::Mixer>::get().stopMusic();
				stateManager.setState(new GameState(filename));
			}
		}
		else if (!options.get<bool>("skip-splash"))
		{
			stateManager.setState(new SplashState());
		}
		else
		{
			stateManager.setState(new MainMenuState());
		}

		#ifdef __EMSCRIPTEN__
		struct WebLoopContext
		{
			NAS2D::StateManager* stateManager;
			NAS2D::Renderer* renderer;
			NAS2D::Configuration* config;
		};
		auto* ctx = new WebLoopContext{stateManagerPtr, &renderer, &cf};
		emscripten_set_main_loop_arg([](void* arg) {
			auto* loop = static_cast<WebLoopContext*>(arg);
			if (loop->stateManager->update())
			{
				loop->renderer->update();
			}
			else
			{
				loop->config->save("config.xml");
				syncWebPersistence();
				emscripten_cancel_main_loop();
			}
		}, ctx, 0, 1);
		return 0;
		#else
		// Game Loop
		while (stateManager.update())
		{
			renderer.update();
		}

		cf.save("config.xml"); // force configuration to save any changes.
		#endif
	}
	catch(const std::exception& e)
	{
		#ifdef __EMSCRIPTEN__
		std::cerr << "Application Error: " << e.what() << std::endl;
		EM_ASM({
			const msg = UTF8ToString($0);
			const loader = document.getElementById('loader');
			if (loader) { loader.style.display = 'flex'; }
			if (typeof showError === 'function') { showError('Application Error: ' + msg); }
		}, e.what());
		#else
		doNonFatalErrorMessage("Application Error", e.what());
		#endif
	}

	getImageCache().clear();
	#ifdef __EMSCRIPTEN__
	gWebRenderer = nullptr;
	#endif
	NAS2D::Utility<NAS2D::Renderer>::clear();
	std::cout << "OpenGL Renderer Terminated." << std::endl;
	NAS2D::Utility<NAS2D::EventHandler>::clear();
	std::cout << "EventHandler Terminated." << std::endl;
	clearSoundCache();
	NAS2D::Utility<NAS2D::Mixer>::clear();
	NAS2D::Utility<NAS2D::Configuration>::clear();
	NAS2D::Utility<NAS2D::Filesystem>::clear();

	#if defined(NDEBUG) && !defined(__EMSCRIPTEN__)
	// Reset to stdout again (prevents crashes on exit)
	std::cout.rdbuf(originalCoutBuffer);
	#endif

	SDL_Quit();

	return 0;
}
