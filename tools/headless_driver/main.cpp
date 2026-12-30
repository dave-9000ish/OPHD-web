#include "appOPHD/CacheFont.h"
#include "appOPHD/CacheImage.h"
#include "appOPHD/CacheSound.h"
#include "appOPHD/Constants/Strings.h"
#include "appOPHD/Map/OreHaulRoutes.h"
#include "appOPHD/Map/Route.h"
#include "appOPHD/Map/Tile.h"
#include "appOPHD/Map/TileMap.h"
#include "appOPHD/MapObjects/Robots.h"
#include "appOPHD/MapObjects/RobotTypeIndex.h"
#include "appOPHD/MapObjects/Structures/CommandCenter.h"
#include "appOPHD/MapObjects/Structures/Factory.h"
#include "appOPHD/MapObjects/Structures/MaintenanceFacility.h"
#include "appOPHD/MapObjects/Structures/MineFacility.h"
#include "appOPHD/MapObjects/Structures/ResearchFacility.h"
#include "appOPHD/MapObjects/Structures/Residence.h"
#include "appOPHD/MapObjects/Structures/Warehouse.h"
#include "appOPHD/States/ColonyShip.h"

#include <libControls/Control.h>
#include <libOPHD/EnumDifficulty.h>
#include <libOPHD/EnumDirection.h>
#include <libOPHD/EnumDisabledReason.h>
#include <libOPHD/EnumProductType.h>
#include <libOPHD/EnumStructureID.h>
#include <libOPHD/EnumTerrainType.h>
#include <libOPHD/MapObjects/OreDeposit.h>
#include <libOPHD/PlanetAttributes.h>
#include <libOPHD/Population/PopulationModel.h>
#include <libOPHD/ProductCatalog.h>
#include <libOPHD/RandomNumberGenerator.h>
#include <libOPHD/SpaceProgram.h>
#include <libOPHD/Technology/ResearchEffects.h>
#include <libOPHD/Technology/ResearchTracker.h>
#include <libOPHD/Technology/TechnologyCatalog.h>

#include <NAS2D/Configuration.h>
#include <NAS2D/Filesystem.h>
#include <NAS2D/Mixer/MixerNull.h>
#include <NAS2D/Renderer/RendererNull.h>
#include <NAS2D/Utility.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#define private public
#define protected public
#include "appOPHD/States/GameState.h"
#include "appOPHD/States/MapViewState.h"
#include "appOPHD/States/StructureTracker.h"
#include "appOPHD/StructureCatalog.h"
#include "appOPHD/StructureManager.h"
#include <libOPHD/MapObjects/StructureType.h>
#undef private
#undef protected


namespace
{
	std::string envStr(const char* name, const char* fallback)
	{
		if (const char* v = std::getenv(name); v && *v) { return v; }
		return fallback;
	}

	std::optional<int> envIntOpt(const char* name)
	{
		if (const char* v = std::getenv(name); v && *v) { return std::atoi(v); }
		return std::nullopt;
	}

	struct DriverOptions
	{
		std::string profile{"default"};
		std::string difficulty{"medium"};
		std::string planet{"mars"};
		std::string style{"human_326"};
		std::string loadSavePath;
		std::string seedStr;
		std::optional<int> maxTurns;
		bool showHelp{false};
	};

	void printUsage(std::ostream& os, const char* argv0)
	{
		os << "Usage: " << argv0 << " [options]\n"
			<< "\n"
			<< "Deterministic rule-based headless playthrough driver for OutpostHD Web Edition.\n"
			<< "Prints a single machine-readable RESULT_JSON:{...} line on exit.\n"
			<< "\n"
			<< "Options:\n"
			<< "  --seed <uint>              Seed PRNG for deterministic runs (env: BENCH_SEED)\n"
			<< "  --turns <int>              Max turns to simulate (default: 500, or 100 with --load-save; env: BENCH_MAX_TURNS)\n"
			<< "  --difficulty <level>       easy | medium | hard (default: medium; env: BENCH_DIFFICULTY)\n"
			<< "  --planet <name>            mercury | mars | ganymede (default: mars; env: BENCH_PLANET)\n"
			<< "  --style <mode>             human_326 | casual_underpoliced (default: human_326; env: BENCH_STYLE)\n"
			<< "  --load-save <path.xml>     Load an existing XML save and continue simulating (env: BENCH_LOAD_SAVE)\n"
			<< "  --profile <label>          Tag echoed in RESULT_JSON (default: default; env: BENCH_PROFILE)\n"
			<< "  -h, --help                 Show this help text and exit\n"
			<< "\n"
			<< "Tip: run with SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy on headless hosts.\n";
	}

	DriverOptions parseArgs(int argc, char* argv[])
	{
		DriverOptions opts{};
		opts.profile = envStr("BENCH_PROFILE", "default");
		opts.difficulty = envStr("BENCH_DIFFICULTY", "medium");
		opts.planet = envStr("BENCH_PLANET", "mars");
		opts.style = envStr("BENCH_STYLE", "human_326");
		opts.loadSavePath = envStr("BENCH_LOAD_SAVE", "");
		opts.seedStr = envStr("BENCH_SEED", "");
		opts.maxTurns = envIntOpt("BENCH_MAX_TURNS");

		auto requireValue = [&](int& i, std::string_view flag) -> std::string
		{
			if (i + 1 >= argc)
			{
				throw std::runtime_error("Missing value for option " + std::string{flag});
			}
			return argv[++i];
		};

		for (int i = 1; i < argc; ++i)
		{
			const std::string_view arg{argv[i]};
			if (arg == "-h" || arg == "--help") { opts.showHelp = true; }
			else if (arg == "--seed") { opts.seedStr = requireValue(i, arg); }
			else if (arg == "--turns") { opts.maxTurns = std::stoi(requireValue(i, arg)); }
			else if (arg == "--difficulty") { opts.difficulty = requireValue(i, arg); }
			else if (arg == "--planet") { opts.planet = requireValue(i, arg); }
			else if (arg == "--style") { opts.style = requireValue(i, arg); }
			else if (arg == "--load-save") { opts.loadSavePath = requireValue(i, arg); }
			else if (arg == "--profile") { opts.profile = requireValue(i, arg); }
			else
			{
				throw std::runtime_error("Unknown option: " + std::string{arg});
			}
		}

		return opts;
	}

	std::size_t planetIndex(const std::string& planet)
	{
		if (planet == "mercury") { return 0; }
		if (planet == "mars") { return 1; }
		if (planet == "ganymede") { return 2; }
		throw std::runtime_error("Invalid --planet value: " + planet + " (expected mercury, mars, or ganymede)");
	}

	Difficulty parseDifficulty(const std::string& diffStr)
	{
		if (diffStr == "beginner") { return Difficulty::Beginner; }
		if (diffStr == "easy") { return Difficulty::Easy; }
		if (diffStr == "medium") { return Difficulty::Medium; }
		if (diffStr == "high" || diffStr == "hard") { return Difficulty::Hard; }
		throw std::runtime_error("Invalid --difficulty value: " + diffStr + " (expected beginner, easy, medium, or hard)");
	}

	std::string jsonEscape(std::string_view input)
	{
		std::string out;
		out.reserve(input.size());
		for (char c : input)
		{
			if (c == '"' || c == '\\') { out.push_back('\\'); }
			out.push_back(c);
		}
		return out;
	}
}


class HeadlessPlaythroughDriver
{
public:
	static constexpr std::array<ProductType, 5> LuxuryProducts{
		ProductType::PRODUCT_CLOTHING,
		ProductType::PRODUCT_MEDICINE,
		ProductType::PRODUCT_TOYS,
		ProductType::PRODUCT_ELECTRONICS,
		ProductType::PRODUCT_SPORTING_GOODS,
	};

	static bool isUnlocked(const MapViewState& mv, StructureID id, int depth)
	{
		const auto& list = (depth == 0)
			? mv.mStructureTracker.availableSurfaceStructures()
			: mv.mStructureTracker.availableUndergroundStructures();
		return std::find(list.begin(), list.end(), id) != list.end();
	}

	static int countExistingOrBuilding(MapViewState& mv, StructureID id)
	{
		int n = 0;
		for (const auto* s : mv.mStructureManager.structureList(id))
		{
			if (!s->destroyed()) { ++n; }
		}
		return n;
	}

	static int countHealthy(MapViewState& mv, StructureID id)
	{
		int n = 0;
		for (const auto* s : mv.mStructureManager.structureList(id))
		{
			if (!s->destroyed() && !(s->disabled() && s->disabledReason() == DisabledReason::StructuralIntegrity))
			{
				++n;
			}
		}
		return n;
	}

	static int countDisabled(const MapViewState& mv)
	{
		int n = 0;
		for (const auto* s : mv.mStructureManager.allStructures())
		{
			if (s->disabled()) { ++n; }
		}
		return n;
	}

	static int countActiveMines(const MapViewState& mv)
	{
		int n = 0;
		for (const auto* m : mv.mStructureManager.getStructures<MineFacility>())
		{
			if (m->operational() && !m->oreDeposit().isExhausted() && mv.mOreHaulRoutes->hasRoute(*m))
			{
				++n;
			}
		}
		return n;
	}

	static int totalWarehouseStock(const MapViewState& mv, ProductType pt)
	{
		int total = 0;
		for (const auto* wh : mv.mStructureManager.getStructures<Warehouse>())
		{
			if (wh->operational()) { total += wh->products().count(pt); }
		}
		return total;
	}

	static ProductType lowestStockLuxury(const MapViewState& mv)
	{
		ProductType best = LuxuryProducts[0];
		int bestCount = totalWarehouseStock(mv, best);
		for (ProductType pt : LuxuryProducts)
		{
			const int c = totalWarehouseStock(mv, pt);
			if (c < bestCount) { best = pt; bestCount = c; }
		}
		return best;
	}

	static NAS2D::Point<int> findBestSeedSite(MapViewState& mv)
	{
		auto& tm = *mv.mTileMap;
		NAS2D::Point<int> bestPt{150, 75};
		int bestScore = -1;
		for (int y = 20; y < 124; y += 2)
		{
			for (int x = 22; x < 274; x += 2)
			{
				auto& t = tm.getTile({{x, y}, 0});
				if (t.oreDeposit() || t.hasMapObject() || t.index() == TerrainType::Impassable || t.index() == TerrainType::Difficult) { continue; }
				int nearbyFlat = 0;
				for (int dy = -8; dy <= 8; ++dy)
				{
					for (int dx = -14; dx <= 8; ++dx)
					{
						auto& nt = tm.getTile({{x + dx, y + dy}, 0});
						if (!nt.oreDeposit() && !nt.hasMapObject() && nt.index() != TerrainType::Impassable) { ++nearbyFlat; }
					}
				}
				if (nearbyFlat < 340) { continue; }
				int nearbyOre = 0, closeOre = 0, closestOre = 999;
				for (int dy = -12; dy <= 12; ++dy)
				{
					for (int dx = -12; dx <= 12; ++dx)
					{
						const int nx = x + dx, ny = y + dy;
						if (nx < 5 || ny < 5 || nx >= 295 || ny >= 145) { continue; }
						auto& nt = tm.getTile({{nx, ny}, 0});
						if (nt.oreDeposit())
						{
							const int d2 = dx * dx + dy * dy;
							if (d2 <= 144) { ++nearbyOre; if (d2 <= 64) { ++closeOre; } if (d2 < closestOre) { closestOre = d2; } }
						}
					}
				}
				if (closestOre <= 12) { continue; }
				const int score = closeOre * 10 + nearbyOre * 3;
				if (score > bestScore) { bestScore = score; bestPt = {x, y}; }
			}
		}
		return bestPt;
	}

	static bool tryBuildTube(MapViewState& mv, const MapCoordinate& pos)
	{
		auto& t = mv.mTileMap->getTile(pos);
		if (t.hasStructure() && t.structure()->isTube()) { return true; }
		if (t.hasMapObject() || t.oreDeposit() || !t.excavated()) { return false; }
		if (!t.isBulldozed()) { t.bulldoze(); }
		mv.insertTube(t);
		mv.updateConnectedness();
		return true;
	}

	static bool tryBuildStructureOnSlot(MapViewState& mv, const std::vector<NAS2D::Point<int>>& slots, int depth, StructureID id, int minCMReserve)
	{
		if (!isUnlocked(mv, id, depth)) { return false; }
		const auto cost = mv.mResearchEffects.applyStructureCost(StructureCatalog::costToBuild(id));
		if (!(cost <= mv.mResourcesCount)) { return false; }
		if (mv.mResourcesCount.resources[0] - cost.resources[0] < minCMReserve) { return false; }
		for (const auto& pt : slots)
		{
			auto& t = mv.mTileMap->getTile({pt, depth});
			if (t.hasMapObject() || t.oreDeposit() || !t.excavated()) { continue; }
			if (!t.isBulldozed()) { t.bulldoze(); }
			const int before = mv.mStructureManager.count();
			mv.placeStructure(t, id);
			if (mv.mStructureManager.count() > before)
			{
				mv.updateConnectedness();
				return true;
			}
		}
		return false;
	}

	static bool hasOreInCommRange(MapViewState& mv, int maxDist)
	{
		const auto ccPos = mv.mStructureManager.firstCc().xyz().xy;
		for (int y = std::max(5, ccPos.y - maxDist); y <= std::min(145, ccPos.y + maxDist); ++y)
		{
			for (int x = std::max(5, ccPos.x - maxDist); x <= std::min(295, ccPos.x + maxDist); ++x)
			{
				auto& t = mv.mTileMap->getTile({{x, y}, 0});
				if (!t.oreDeposit() || t.hasMapObject()) { continue; }
				if (mv.mStructureManager.isInCommRange({x, y})) { return true; }
			}
		}
		return false;
	}

	static bool deployMinerNearCC(MapViewState& mv, int maxDist)
	{
		if (!mv.mRobotPool.robotAvailable(RobotTypeIndex::Miner) || !mv.mRobotPool.isControlCapacityAvailable()) { return false; }
		const auto ccPos = mv.mStructureManager.firstCc().xyz().xy;
		Tile* bestTile = nullptr;
		int bestDist2 = 999999;
		for (int y = std::max(5, ccPos.y - maxDist); y <= std::min(145, ccPos.y + maxDist); ++y)
		{
			for (int x = std::max(5, ccPos.x - maxDist); x <= std::min(295, ccPos.x + maxDist); ++x)
			{
				auto& t = mv.mTileMap->getTile({{x, y}, 0});
				if (!t.oreDeposit() || t.hasMapObject()) { continue; }
				if (!mv.mStructureManager.isInCommRange({x, y})) { continue; }
				const int dx = x - ccPos.x, dy = y - ccPos.y;
				const int d2 = dx * dx + dy * dy;
				if (d2 < bestDist2) { bestDist2 = d2; bestTile = &t; }
			}
		}
		if (!bestTile) { return false; }
		mv.placeRobominer(*bestTile);
		return true;
	}

	static bool tryBuildCommTowerTowardOre(MapViewState& mv, int maxDist)
	{
		if (!isUnlocked(mv, StructureID::CommTower, 0)) { return false; }
		if (countExistingOrBuilding(mv, StructureID::CommTower) >= 7) { return false; }
		const auto cost = mv.mResearchEffects.applyStructureCost(StructureCatalog::costToBuild(StructureID::CommTower));
		if (!(cost <= mv.mResourcesCount) || mv.mResourcesCount.resources[0] < 15) { return false; }
		const auto ccPos = mv.mStructureManager.firstCc().xyz().xy;
		Tile* targetOre = nullptr;
		int bestOreDist2 = 999999;
		for (int y = std::max(6, ccPos.y - maxDist); y <= std::min(144, ccPos.y + maxDist); ++y)
		{
			for (int x = std::max(6, ccPos.x - maxDist); x <= std::min(294, ccPos.x + maxDist); ++x)
			{
				auto& t = mv.mTileMap->getTile({{x, y}, 0});
				if (!t.oreDeposit() || t.hasMapObject()) { continue; }
				if (mv.mStructureManager.isInCommRange({x, y})) { continue; }
				const int dx = x - ccPos.x, dy = y - ccPos.y;
				const int d2 = dx * dx + dy * dy;
				if (d2 < bestOreDist2) { bestOreDist2 = d2; targetOre = &t; }
			}
		}
		if (!targetOre) { return false; }
		Tile* bestCommTile = nullptr;
		int bestCommCcDist2 = 999999;
		const auto orePos = targetOre->xy();
		for (int dy = -8; dy <= 8; ++dy)
		{
			for (int dx = -8; dx <= 8; ++dx)
			{
				const int d2Ore = dx * dx + dy * dy;
				if (d2Ore < 16 || d2Ore > 64) { continue; }
				const int nx = orePos.x + dx, ny = orePos.y + dy;
				if (nx < 5 || ny < 5 || nx >= 295 || ny >= 145) { continue; }
				auto& cand = mv.mTileMap->getTile({{nx, ny}, 0});
				if (cand.oreDeposit() || cand.hasMapObject() || cand.index() == TerrainType::Impassable) { continue; }
				const int cdx = nx - ccPos.x, cdy = ny - ccPos.y;
				const int cd2 = cdx * cdx + cdy * cdy;
				if (cd2 < bestCommCcDist2) { bestCommCcDist2 = cd2; bestCommTile = &cand; }
			}
		}
		if (!bestCommTile) { return false; }
		bestCommTile->bulldoze();
		const int before = mv.mStructureManager.count();
		mv.placeStructure(*bestCommTile, StructureID::CommTower);
		return mv.mStructureManager.count() > before;
	}

	static void excavateRect(MapViewState& mv, int x0, int y0, int x1, int y1, int depth)
	{
		for (int y = y0; y <= y1; ++y)
		{
			for (int x = x0; x <= x1; ++x)
			{
				auto& t = mv.mTileMap->getTile({{x, y}, depth});
				t.excavate();
				t.bulldoze();
			}
		}
	}

	static std::vector<int> buildPrereqClosure(const TechnologyCatalog& catalog, const std::vector<int>& targets)
	{
		std::vector<int> order;
		std::set<int> visited;
		std::function<void(int)> visit = [&](int id)
		{
			if (!visited.insert(id).second) { return; }
			const auto& tech = catalog.technologyFromId(id);
			for (int req : tech.requiredTechnologies) { visit(req); }
			order.push_back(id);
		};
		for (int t : targets) { visit(t); }
		return order;
	}

	static void run(const DriverOptions& opts)
	{
		const int maxTurns = opts.maxTurns.value_or(opts.loadSavePath.empty() ? 500 : 100);
		if (maxTurns <= 0) { throw std::runtime_error("--turns must be positive"); }
		const bool casualUnderpoliced = (opts.style == "casual_underpoliced");
		const Difficulty diff = parseDifficulty(opts.difficulty);
		const std::size_t pIdx = planetIndex(opts.planet);

		unsigned long usedSeed = 0;
		if (!opts.seedStr.empty())
		{
			usedSeed = std::stoul(opts.seedStr);
			randomNumber.seed(static_cast<std::mt19937::result_type>(usedSeed));
		}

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

		std::unique_ptr<GameState> gs;
		if (!opts.loadSavePath.empty())
		{
			std::ifstream in(opts.loadSavePath, std::ios::binary);
			if (!in)
			{
				throw std::runtime_error("Failed to open save file: " + opts.loadSavePath);
			}
			std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			const std::string vname = constants::SaveGamePath + "__headless_driver_load.xml";
			fs.writeFile(NAS2D::VirtualPath{vname}, data);
			gs = std::make_unique<GameState>(vname);
			gs->initialize();
		}
		else
		{
			const auto planets = parsePlanetAttributes("planets/PlanetAttributes.xml");
			PlanetAttributes selectedPlanet = planets.at(pIdx);
			gs = std::make_unique<GameState>(selectedPlanet, diff);
			gs->initialize();
		}
		auto& mv = gs->mMapViewState;

		const bool isContinuation = !opts.loadSavePath.empty();
		int popPeak = 0, moraleMin = 1000, crimeMeanPeak = 0, crimeMaxPeak = 0;
		long long moraleSum = 0;
		int moraleSamples = 0, foodMin = 999999, cmMin = 999999, disabledMax = 0;
		std::string outcome = isContinuation ? "CONTINUED_OK" : ("SURVIVED_" + std::to_string(maxTurns));
		std::vector<NAS2D::Point<int>> surfSlots, ugSlots, surfPoliceSlots, ugPoliceSlots;
		std::ostringstream milestones;
		milestones << "[";
		bool firstMilestone = true;

		if (!isContinuation)
		{
			const auto site = findBestSeedSite(mv);
			mv.mTileMap->getTile({site, 0}).bulldoze();
			if (!mv.insertSeedLander(site)) { throw std::runtime_error("Failed to insert SEED Lander"); }
			mv.nextTurn();
			const auto ccPos = mv.mStructureManager.firstCc().xyz().xy;
			for (int dx = -1; dx >= -12; --dx) { tryBuildTube(mv, {{ccPos.x + dx, ccPos.y}, 0}); }
			for (int dy = -6; dy <= 6; ++dy)
			{
				if (dy == 0) { continue; }
				for (int dx : {-2, -4, -6, -8, -10, -12}) { tryBuildTube(mv, {{ccPos.x + dx, ccPos.y + dy}, 0}); }
			}
			surfPoliceSlots = {{ccPos.x - 5, ccPos.y - 1}, {ccPos.x - 9, ccPos.y + 1}};
			ugPoliceSlots = {{ccPos.x - 5, ccPos.y + 2}, {ccPos.x - 9, ccPos.y - 2}};
			auto isReserved = [](const std::vector<NAS2D::Point<int>>& res, NAS2D::Point<int> pt) {
				return std::find(res.begin(), res.end(), pt) != res.end();
			};
			for (int dy : {-1, 1, -2, 2, -3, 3, -4, 4, -5, 5, -6, 6})
			{
				for (int dx : {-1, -3, -5, -7, -9, -11, -13})
				{
					const NAS2D::Point<int> pt{ccPos.x + dx, ccPos.y + dy};
					if (!isReserved(surfPoliceSlots, pt)) { surfSlots.push_back(pt); }
				}
			}
			auto& shaftTile = mv.mTileMap->getTile({{ccPos.x - 2, ccPos.y + 1}, 0});
			if (shaftTile.hasStructure() && shaftTile.structure()->isTube()) { mv.mStructureManager.removeStructure(*shaftTile.structure()); }
			shaftTile.bulldoze();
			mv.mStructureManager.create(StructureID::AirShaft, shaftTile);
			excavateRect(mv, ccPos.x - 14, ccPos.y - 8, ccPos.x + 2, ccPos.y + 8, 1);
			mv.mStructureManager.create(StructureID::AirShaft, mv.mTileMap->getTile({{ccPos.x - 2, ccPos.y + 1}, 1}));
			for (int dx = -12; dx <= 0; ++dx) { tryBuildTube(mv, {{ccPos.x + dx, ccPos.y + 1}, 1}); }
			for (int dy = -6; dy <= 6; ++dy)
			{
				for (int dx : {-2, -4, -6, -8, -10, -12}) { tryBuildTube(mv, {{ccPos.x + dx, ccPos.y + dy}, 1}); }
			}
			mv.updateConnectedness();
			for (int dy : {2, 3, -1, -2, 4, -3, -4, 5, -5, 6, -6})
			{
				for (int dx : {-1, -3, -5, -7, -9, -11, -13})
				{
					const NAS2D::Point<int> pt{ccPos.x + dx, ccPos.y + dy};
					if (!isReserved(ugPoliceSlots, pt)) { ugSlots.push_back(pt); }
				}
			}
		}

		const std::vector<int> goalTechs = {
			1100, 4010, 5001, 7040, 7050, 7030, 5004, 5003, 5005,
			7010, 7020, 6020, 5055, 3230, 3300, 1030, 6120, 5084,
			1130, 6130, 6140,
		};
		const auto techOrder = buildPrereqClosure(mv.mTechnologyReader, goalTechs);

		auto tryPlaceLander = [&](StructureID landerId, int dx, int dy) -> bool {
			const auto ccPos = mv.mStructureManager.firstCc().xyz().xy;
			auto& t = mv.mTileMap->getTile({{ccPos.x + dx, ccPos.y + dy}, 0});
			if (t.hasMapObject() || t.oreDeposit()) { return false; }
			t.bulldoze();
			mv.placeStructure(t, landerId);
			return t.hasStructure() && t.structure()->structureId() == landerId;
		};

		bool cargoDeployed = isContinuation, colonistsDeployed = isContinuation;
		bool minerSetCountDone = false, truckSetCountDone = false, extraDozerQueued = false;
		int minersDeployed = 0, lastMinerTurn = -100, lastCommTurn = -100;
		const int startTurn = mv.mTurnCount;
		const int startPop = static_cast<int>(mv.mPopulationModel.getPopulations().size());
		const int startMorale = mv.mMorale.currentMorale();
		const int startTechs = static_cast<int>(mv.mResearchTracker.completedResearch().size());

		if (!isContinuation && deployMinerNearCC(mv, 38)) { ++minersDeployed; lastMinerTurn = 1; }

		for (int step = 1; step <= maxTurns; ++step)
		{
			const int popTotal = static_cast<int>(mv.mPopulationModel.getPopulations().size());
			const int workers = mv.mPopulationModel.getPopulations().worker;
			const int scientists = mv.mPopulationModel.getPopulations().scientist;
			const int freeWorkers = mv.mPopulationPool.availableWorkers();
			const int freeScientists = mv.mPopulationPool.availableScientists();
			const int morale = mv.mMorale.currentMorale();
			const int meanCrime = mv.mCrimeRateUpdate.meanCrimeRate();
			int maxCrime = 0;
			for (const auto* s : mv.mStructureManager.allStructures()) { maxCrime = std::max(maxCrime, s->crimeRate()); }

			if (mv.mTurnCount >= 20 || isContinuation)
			{
				moraleMin = std::min(moraleMin, morale);
				moraleSum += morale;
				++moraleSamples;
				crimeMeanPeak = std::max(crimeMeanPeak, meanCrime);
				crimeMaxPeak = std::max(crimeMaxPeak, maxCrime);
				foodMin = std::min(foodMin, mv.mFood);
				cmMin = std::min(cmMin, mv.mResourcesCount.resources[0]);
				disabledMax = std::max(disabledMax, countDisabled(mv));
			}
			popPeak = std::max(popPeak, popTotal);

			if (!isContinuation)
			{
				const OrbitalPayloadRequirements reqs{
					mv.mStructureManager.operationalCount(StructureID::MassDriver) > 0,
					mv.mStructureManager.operationalCount(StructureID::FusionReactor) > 0,
					mv.mResearchTracker.isCompleted(SpaceProgram::TechIdOrbitalArchitecture),
					popTotal,
				};
				const bool savingForVictory = mv.mSpaceProgram.canLaunchOrbitalPayload(reqs);

				std::vector<Structure*> toDoze;
				for (auto* s : mv.mStructureManager.allStructures())
				{
					if (s->isCommand() || s->isAirShaft() || s->isTube()) { continue; }
					if (s->isMineFacility())
					{
						auto& t = s->tile();
						if (t.oreDeposit() && t.oreDeposit()->digDepth() == mv.mTileMap->maxDepth() && t.oreDeposit()->isExhausted()) { toDoze.push_back(s); }
						continue;
					}
					const bool brokenPermanent = s->disabled() && s->disabledReason() == DisabledReason::StructuralIntegrity && (!s->repairable() || s->integrity() == 0);
					const bool spentLander = s->isLander() && s->age() > s->turnsToBuild() + 2 && countExistingOrBuilding(mv, StructureID::StorageTanks) >= 1;
					if (s->destroyed() || brokenPermanent || spentLander) { toDoze.push_back(s); }
				}
				for (auto* s : toDoze)
				{
					if (!mv.mRobotPool.robotAvailable(RobotTypeIndex::Dozer) || !mv.mRobotPool.isControlCapacityAvailable()) { break; }
					mv.placeRobodozer(s->tile());
				}

				const int activeMines = countActiveMines(mv);
				if (!savingForVictory && activeMines < 4 && minersDeployed < 8)
				{
					if (mv.mRobotPool.robotAvailable(RobotTypeIndex::Miner) && mv.mRobotPool.isControlCapacityAvailable() && mv.mTurnCount - lastMinerTurn >= 10)
					{
						if (deployMinerNearCC(mv, 38)) { ++minersDeployed; lastMinerTurn = mv.mTurnCount; }
					}
					if (!hasOreInCommRange(mv, 38) && minersDeployed >= 2 && mv.mTurnCount >= 40 &&
						mv.mStructureManager.operationalCount(StructureID::Chap) >= 1 && mv.mTurnCount - lastCommTurn >= 12)
					{
						if (tryBuildCommTowerTowardOre(mv, 38)) { lastCommTurn = mv.mTurnCount; }
					}
				}

				for (auto* f : mv.mStructureManager.getStructures<Factory>())
				{
					const bool isSurface = (f->structureId() == StructureID::SeedFactory || f->structureId() == StructureID::SurfaceFactory);
					if (!f->isOperable()) { continue; }
					if (isSurface && f->productType() == ProductType::PRODUCT_NONE && !savingForVictory)
					{
						const bool coreBuilt = countExistingOrBuilding(mv, StructureID::Agridome) >= 1 &&
							countExistingOrBuilding(mv, StructureID::Chap) >= 1 &&
							countExistingOrBuilding(mv, StructureID::Smelter) >= 1 &&
							mv.mResourcesCount.resources[0] >= 15;
						if (coreBuilt && !minerSetCountDone) { f->productType(ProductType::PRODUCT_MINER); f->productionRemaining(3); minerSetCountDone = true; }
						else if (!truckSetCountDone && minerSetCountDone && mv.mStructureManager.operationalCount(StructureID::Warehouse) > 0) { f->productType(ProductType::PRODUCT_TRUCK); f->productionRemaining(4); truckSetCountDone = true; }
						else if (minerSetCountDone && truckSetCountDone && !extraDozerQueued && (static_cast<int>(mv.mRobotPool.dozers().size()) + totalWarehouseStock(mv, ProductType::PRODUCT_DOZER)) < 2 && mv.mResourcesCount.resources[0] >= 30) { f->productType(ProductType::PRODUCT_DOZER); f->productionRemaining(1); extraDozerQueued = true; }
						else if (minerSetCountDone && truckSetCountDone && activeMines < 4 && minersDeployed < 8 && !mv.mRobotPool.robotAvailable(RobotTypeIndex::Miner) && mv.mResourcesCount.resources[0] >= 30) { f->productType(ProductType::PRODUCT_MINER); f->productionRemaining(2); }
					}
					else if (f->structureId() == StructureID::UndergroundFactory)
					{
						if (casualUnderpoliced && mv.mTurnCount < 200) { continue; }
						const auto cur = f->productType();
						if (cur == ProductType::PRODUCT_NONE || (std::find(LuxuryProducts.begin(), LuxuryProducts.end(), cur) != LuxuryProducts.end() && totalWarehouseStock(mv, cur) >= 15))
						{
							const auto nextProd = lowestStockLuxury(mv);
							if (nextProd != cur) { f->productType(nextProd); f->productionRemaining(0); }
						}
					}
				}

				for (auto* mine : mv.mStructureManager.getStructures<MineFacility>())
				{
					if (mine->isOperable() && mine->assignedTrucks() < mine->maxTruckCount())
					{
						for (auto* wh : mv.mStructureManager.getStructures<Warehouse>())
						{
							if (wh->operational() && wh->products().pull(ProductType::PRODUCT_TRUCK, 1) > 0) { mine->addTruck(); break; }
						}
					}
					if (mine->isOperable() && mine->oreDeposit().availableResources().isEmpty() && mine->canExtend() && !mine->extending()) { mine->extend(); }
				}

				for (auto* maint : mv.mStructureManager.getStructures<MaintenanceFacility>())
				{
					const int want = (mv.mStructureManager.count() >= 90) ? 5 : 4;
					while (maint->personnel() < want) { maint->addPersonnel(); }
					while (maint->personnel() > want) { maint->removePersonnel(); }
				}

				if (!cargoDeployed && mv.mTurnCount >= 2)
				{
					int lx = 6;
					while (mv.mColonyShip.cargoLanders() > 0 && lx < 18) { tryPlaceLander(StructureID::CargoLander, lx, -4); ++lx; }
					cargoDeployed = (mv.mColonyShip.cargoLanders() == 0);
				}
				if (countExistingOrBuilding(mv, StructureID::Agridome) < 2) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::Agridome, 0); }
				if (countExistingOrBuilding(mv, StructureID::Chap) < 1) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::Chap, 0); }
				if (countExistingOrBuilding(mv, StructureID::StorageTanks) < 1) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::StorageTanks, 0); }
				if (!colonistsDeployed && mv.mTurnCount >= 2 && ((countExistingOrBuilding(mv, StructureID::Agridome) >= 1 && countExistingOrBuilding(mv, StructureID::Chap) >= 1) || mv.mTurnCount >= 12))
				{
					int lx = 6;
					while (mv.mColonyShip.colonistLanders() > 0 && lx < 22) { tryPlaceLander(StructureID::ColonistLander, lx, -2); ++lx; }
					colonistsDeployed = (mv.mColonyShip.colonistLanders() == 0);
				}

				const bool coreUp = countExistingOrBuilding(mv, StructureID::Agridome) >= 1 && countExistingOrBuilding(mv, StructureID::Chap) >= 1;
				if (coreUp && !savingForVictory)
				{
					if (countHealthy(mv, StructureID::Chap) < 1) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::Chap, 0); }
					// Scale CHAP capacity by population (with a backup CHAP after turn 95)
					const int desiredChaps = std::max(mv.mTurnCount >= 95 ? 2 : 1, popTotal / 95 + 1);
					if (countHealthy(mv, StructureID::Chap) < desiredChaps && mv.mResourcesCount.resources[0] >= 25)
					{
						tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::Chap, 15);
					}
					if (mv.mStructureManager.totalEnergyAvailable() < 15 && countExistingOrBuilding(mv, StructureID::SolarPanel1) < 10)
					{
						tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::SolarPanel1, 10);
					}
					if (countExistingOrBuilding(mv, StructureID::Smelter) < 1) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::Smelter, 0); }
					else
					{
						if (countHealthy(mv, StructureID::MaintenanceFacility) < 1) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::MaintenanceFacility, 0); }
						if (countExistingOrBuilding(mv, StructureID::SolarPanel1) < 2) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::SolarPanel1, 0); }
						if (countExistingOrBuilding(mv, StructureID::Warehouse) < 1) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::Warehouse, 10); }
						if (countExistingOrBuilding(mv, StructureID::Residence) < 5) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::Residence, 0); }
						if (countExistingOrBuilding(mv, StructureID::Park) < 2) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::Park, 0); }
						if (countExistingOrBuilding(mv, StructureID::Laboratory) < 2) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::Laboratory, 0); }
					}
					const bool basicsUp = countExistingOrBuilding(mv, StructureID::Residence) >= 4 &&
						countExistingOrBuilding(mv, StructureID::Park) >= 2 &&
						countExistingOrBuilding(mv, StructureID::Laboratory) >= 2 &&
						countExistingOrBuilding(mv, StructureID::Smelter) >= 1;
					if (basicsUp)
					{
						if (!casualUnderpoliced)
						{
							if (countExistingOrBuilding(mv, StructureID::UndergroundPolice) < 1) { tryBuildStructureOnSlot(mv, ugPoliceSlots, 1, StructureID::UndergroundPolice, 5); }
							if (countExistingOrBuilding(mv, StructureID::SurfacePolice) < 1 && freeWorkers >= 2) { tryBuildStructureOnSlot(mv, surfPoliceSlots, 0, StructureID::SurfacePolice, 15); }
						}
						if (countExistingOrBuilding(mv, StructureID::Recycling) < 1) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::Recycling, 10); }
						if (countExistingOrBuilding(mv, StructureID::University) < 1) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::University, 10); }
						for (auto sid : {StructureID::Chap, StructureID::University, StructureID::UndergroundFactory})
						{
							auto list = mv.mStructureManager.structureList(sid);
							if (!list.empty()) { list.front()->highPriority(true); }
						}
						if (workers >= 18)
						{
							if (mv.mTurnCount >= 110 && countHealthy(mv, StructureID::MaintenanceFacility) < 2 && mv.mResourcesCount.resources[0] >= 30) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::MaintenanceFacility, 20); }
							const int perFood = PopulationModel::colonistsPerFood(popTotal, mv.mResearchEffects.enrichedDiet);
							const int needFoodPerT = (popTotal + perFood - 1) / perFood;
							const int farmCap = countExistingOrBuilding(mv, StructureID::Agridome) * 10;
							if (farmCap < needFoodPerT + 5 || mv.mFood < 400 || countExistingOrBuilding(mv, StructureID::Agridome) < 2) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::Agridome, 15); }
							if (mv.mStructureManager.totalRefinedOreStorageCapacity() < 1000 && countExistingOrBuilding(mv, StructureID::StorageTanks) < 4 && mv.mResourcesCount.resources[0] >= 25) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::StorageTanks, 20); }
							const int targetSmelters = std::min(3, std::max(1, (minersDeployed + 1) / 2));
							if (countExistingOrBuilding(mv, StructureID::Smelter) < targetSmelters && freeWorkers >= 2) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::Smelter, 25); }
							const int recCap = (mv.mResourcesCount.resources[0] >= 120) ? 3 : (mv.mResourcesCount.resources[0] >= 100 ? 2 : 1);
							if (countExistingOrBuilding(mv, StructureID::Recycling) < recCap && freeWorkers >= 2) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::Recycling, 55); }
							if (countExistingOrBuilding(mv, StructureID::Residence) < std::min(16, std::max(5, popTotal / 18 + 1))) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::Residence, 30); }
							const int targetParks = casualUnderpoliced ? 2 : std::min(5, std::max(2, popTotal / 75 + 1));
							if (countExistingOrBuilding(mv, StructureID::Park) < targetParks) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::Park, 25); }
							if (countExistingOrBuilding(mv, StructureID::Nursery) < (workers >= 26 ? 2 : 1)) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::Nursery, 40); }
							const int targetRec = casualUnderpoliced ? 1 : std::min(4, std::max(1, popTotal / 95 + 1));
							if (countExistingOrBuilding(mv, StructureID::RecreationCenter) < targetRec) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::RecreationCenter, 35); }
							if (countExistingOrBuilding(mv, StructureID::MedicalCenter) < 1 && freeScientists >= 2) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::MedicalCenter, 40); }
							if (countExistingOrBuilding(mv, StructureID::UndergroundFactory) < 1 && freeWorkers >= 2) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::UndergroundFactory, 35); }
							const int targetComm = casualUnderpoliced ? 1 : std::min(4, std::max(1, popTotal / 115 + 1));
							if (countExistingOrBuilding(mv, StructureID::Commercial) < targetComm && freeWorkers >= 2 && (!casualUnderpoliced || mv.mTurnCount >= 180)) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::Commercial, 35); }
							if (!casualUnderpoliced)
							{
								if (countExistingOrBuilding(mv, StructureID::UndergroundPolice) < 2 && workers >= 22 && freeWorkers >= 2) { tryBuildStructureOnSlot(mv, ugPoliceSlots, 1, StructureID::UndergroundPolice, 25); }
								if (countExistingOrBuilding(mv, StructureID::SurfacePolice) < 2 && workers >= 22 && freeWorkers >= 2) { tryBuildStructureOnSlot(mv, surfPoliceSlots, 0, StructureID::SurfacePolice, 25); }
							}
							const int targetStdLabs = std::min(5, std::max(2, scientists / 10));
							const int targetHotLabs = std::min(2, std::max(1, scientists / 18));
							if (countExistingOrBuilding(mv, StructureID::Laboratory) < targetStdLabs && freeScientists >= 3) { tryBuildStructureOnSlot(mv, ugSlots, 1, StructureID::Laboratory, 40); }
							if (countExistingOrBuilding(mv, StructureID::HotLaboratory) < targetHotLabs && freeScientists >= 3) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::HotLaboratory, 40); }
							if (countExistingOrBuilding(mv, StructureID::SurfaceFactory) < 1 && mv.mTurnCount >= 140 && freeWorkers >= 4) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::SurfaceFactory, 45); }
							if (countExistingOrBuilding(mv, StructureID::FusionReactor) < 1) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::FusionReactor, 35); }
							if (countExistingOrBuilding(mv, StructureID::MassDriver) < 1) { tryBuildStructureOnSlot(mv, surfSlots, 0, StructureID::MassDriver, 35); }
						}
					}
				}

				for (auto lt : {LabType::Standard, LabType::Hot})
				{
					if (mv.mResearchTracker.activeResearch(lt)) { continue; }
					bool picked = false;
					for (int id : techOrder)
					{
						if (mv.mResearchTracker.isCompleted(id)) { continue; }
						const auto& tech = mv.mTechnologyReader.technologyFromId(id);
						if (tech.labType == lt && mv.mResearchTracker.prerequisitesMet(tech)) { mv.mResearchTracker.setActiveResearch(tech); picked = true; break; }
					}
					if (!picked)
					{
						for (const auto& cat : mv.mTechnologyReader.categories())
						{
							for (const auto& tech : cat.technologies)
							{
								if (tech.labType == lt && !mv.mResearchTracker.isCompleted(tech.id) && mv.mResearchTracker.prerequisitesMet(tech)) { mv.mResearchTracker.setActiveResearch(tech); picked = true; break; }
							}
							if (picked) { break; }
						}
					}
				}

				if (mv.mStructureManager.operationalCount(StructureID::MassDriver) > 0)
				{
					for (auto st : {SatelliteType::Commsat, SatelliteType::SolarPowerSat, SatelliteType::SurveySat})
					{
						if (mv.mSpaceProgram.satelliteCount(st) == 0 &&
							mv.mResearchTracker.isCompleted(SpaceProgram::requiredTechForSatellite(st)) &&
							SpaceProgram::satelliteCost(st) <= mv.mResourcesCount)
						{
							mv.onLaunchSatellite(st);
						}
					}
					if (mv.mSpaceProgram.canLaunchOrbitalPayload(reqs) && SpaceProgram::orbitalColonyPayloadCost() <= mv.mResourcesCount)
					{
						mv.onLaunchOrbitalColonyPayload();
						outcome = "VICTORY";
						break;
					}
				}
			}

			if (mv.mTurnCount % 100 == 0)
			{
				if (!firstMilestone) { milestones << ","; }
				firstMilestone = false;
				const auto& p = mv.mPopulationModel.getPopulations();
				const int ppf = PopulationModel::colonistsPerFood(p.size(), mv.mResearchEffects.enrichedDiet);
				milestones << "{\"t\":" << mv.mTurnCount
					<< ",\"pop\":" << p.size()
					<< ",\"w\":" << p.worker
					<< ",\"s\":" << p.scientist
					<< ",\"mor\":" << mv.mMorale.currentMorale()
					<< ",\"crm\":" << mv.mCrimeRateUpdate.meanCrimeRate()
					<< ",\"food\":" << mv.mFood
					<< ",\"ppf\":" << ppf
					<< ",\"cm\":" << mv.mResourcesCount.resources[0]
					<< ",\"techs\":" << mv.mResearchTracker.completedResearch().size()
					<< ",\"dis\":" << countDisabled(mv)
					<< "}";
			}

			if (popTotal == 0 && mv.mTurnCount > 25) { outcome = "COLLAPSED"; break; }
			mv.nextTurn();
		}
		milestones << "]";

		const auto& fp = mv.mPopulationModel.getPopulations();
		const int moraleAvg = moraleSamples > 0 ? static_cast<int>(moraleSum / moraleSamples) : 0;
		const int policeCount = countExistingOrBuilding(mv, StructureID::SurfacePolice) + countExistingOrBuilding(mv, StructureID::UndergroundPolice);
		const int chapCount = countExistingOrBuilding(mv, StructureID::Chap);
		const int popPerFood = PopulationModel::colonistsPerFood(fp.size(), mv.mResearchEffects.enrichedDiet);

		std::cout << "RESULT_JSON:{"
			<< "\"seed\":" << usedSeed << ","
			<< "\"profile\":\"" << jsonEscape(opts.profile) << "\","
			<< "\"planet\":\"" << jsonEscape(opts.planet) << "\","
			<< "\"difficulty\":\"" << jsonEscape(opts.difficulty) << "\","
			<< "\"style\":\"" << jsonEscape(opts.style) << "\","
			<< "\"outcome\":\"" << jsonEscape(outcome) << "\","
			<< "\"start_turn\":" << startTurn << ","
			<< "\"end_turn\":" << mv.mTurnCount << ","
			<< "\"start_pop\":" << startPop << ","
			<< "\"pop_final\":" << fp.size() << ","
			<< "\"pop_w\":" << fp.worker << ","
			<< "\"pop_s\":" << fp.scientist << ","
			<< "\"pop_peak\":" << popPeak << ","
			<< "\"start_morale\":" << startMorale << ","
			<< "\"morale_min\":" << (moraleSamples == 0 ? 0 : moraleMin) << ","
			<< "\"morale_avg\":" << moraleAvg << ","
			<< "\"morale_final\":" << mv.mMorale.currentMorale() << ","
			<< "\"crime_peak\":" << crimeMeanPeak << ","
			<< "\"crime_final\":" << mv.mCrimeRateUpdate.meanCrimeRate() << ","
			<< "\"police\":" << policeCount << ","
			<< "\"chaps\":" << chapCount << ","
			<< "\"enriched_diet\":" << (mv.mResearchEffects.enrichedDiet ? 1 : 0) << ","
			<< "\"pop_per_food\":" << popPerFood << ","
			<< "\"food_final\":" << mv.mFood << ","
			<< "\"res_final\":[" << mv.mResourcesCount.resources[0] << "," << mv.mResourcesCount.resources[1] << "," << mv.mResourcesCount.resources[2] << "," << mv.mResourcesCount.resources[3] << "],"
			<< "\"disabled_max\":" << disabledMax << ","
			<< "\"start_techs\":" << startTechs << ","
			<< "\"techs\":" << mv.mResearchTracker.completedResearch().size() << ","
			<< "\"sats\":" << mv.mSpaceProgram.totalSatellites() << ","
			<< "\"terraforming_pct\":" << mv.mTerraforming.overallPercent() << ","
			<< "\"rebel_status\":" << static_cast<int>(mv.mRebelColony.status) << ","
			<< "\"milestones\":" << milestones.str()
			<< "}" << std::endl;
		std::_Exit(0);
	}
};


int main(int argc, char* argv[])
{
	try
	{
		const DriverOptions opts = parseArgs(argc, argv);
		if (opts.showHelp)
		{
			printUsage(std::cout, argc > 0 ? argv[0] : "headless_driver");
			return 0;
		}
		HeadlessPlaythroughDriver::run(opts);
		return 0;
	}
	catch (const std::exception& e)
	{
		std::cerr << "DRIVER ERROR: " << e.what() << std::endl;
		return 1;
	}
}
