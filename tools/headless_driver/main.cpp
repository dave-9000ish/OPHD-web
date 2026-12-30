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
#include <libOPHD/Population/MoraleChangeEntry.h>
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
#include <NAS2D/Xml/XmlMemoryBuffer.h>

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
#include "appOPHD/SavedGameFile.h"
#include "appOPHD/States/GameState.h"
#include "appOPHD/States/MapViewState.h"
#include "appOPHD/States/StructureTracker.h"
#include "appOPHD/StructureCatalog.h"
#include "appOPHD/StructureManager.h"
#include "appOPHD/UI/NotificationArea.h"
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
		bool interactive{false};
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
			<< "  --interactive              Run stdin/stdout BRIDGE_JSON commander bridge for LLM agents\n"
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
			else if (arg == "--interactive") { opts.interactive = true; }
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

	static bool isConnectingStructure(const Tile& t)
	{
		if (!t.hasStructure()) { return false; }
		const auto* s = t.structure();
		return s->isTube() || s->isCommand() || s->isAirShaft();
	}

	static bool hasConnectedNeighbor(MapViewState& mv, NAS2D::Point<int> pt, int depth)
	{
		static constexpr std::array<NAS2D::Point<int>, 4> kDirs = {{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
		for (const auto& d : kDirs)
		{
			const MapCoordinate np{{pt.x + d.x, pt.y + d.y}, depth};
			if (!mv.mTileMap->isValidPosition(np)) { continue; }
			const auto& nt = mv.mTileMap->getTile(np);
			if (isConnectingStructure(nt) && nt.structure()->connected()) { return true; }
		}
		return false;
	}

	static bool isTubePassable(MapViewState& mv, NAS2D::Point<int> pt, int depth)
	{
		const MapCoordinate mp{pt, depth};
		if (!mv.mTileMap->isValidPosition(mp)) { return false; }
		const auto& t = mv.mTileMap->getTile(mp);
		if (isConnectingStructure(t)) { return true; }
		if (t.hasMapObject() || t.oreDeposit()) { return false; }
		if (depth == 0 && t.index() == TerrainType::Impassable) { return false; }
		return true;
	}

	static bool connectTileWithTubes(MapViewState& mv, NAS2D::Point<int> target, int depth, NAS2D::Point<int> anchor)
	{
		if (hasConnectedNeighbor(mv, target, depth)) { return true; }

		// 1. Clean L-corridor attempt (tidy city grid feel)
		const int corridorX = (target.x < anchor.x) ? (target.x + 1) : (target.x - 1);
		std::vector<NAS2D::Point<int>> path;
		bool lClear = true;
		const int stepX = (corridorX >= anchor.x) ? 1 : -1;
		for (int x = anchor.x; x != corridorX + stepX; x += stepX)
		{
			const NAS2D::Point<int> pt{x, anchor.y};
			if (!isTubePassable(mv, pt, depth)) { lClear = false; break; }
			if (pt != target) { path.push_back(pt); }
		}
		if (lClear)
		{
			const int stepY = (target.y >= anchor.y) ? 1 : -1;
			for (int y = anchor.y + stepY; y != target.y; y += stepY)
			{
				const NAS2D::Point<int> pt{corridorX, y};
				if (!isTubePassable(mv, pt, depth)) { lClear = false; break; }
				if (pt != target) { path.push_back(pt); }
			}
		}
		if (lClear && !path.empty())
		{
			for (const auto& pt : path)
			{
				auto& t = mv.mTileMap->getTile({pt, depth});
				if (isConnectingStructure(t)) { continue; }
				if (depth == 1 && !t.excavated()) { t.excavate(); }
				if (!t.isBulldozed()) { t.bulldoze(); }
				mv.insertTube(t);
			}
			mv.updateConnectedness();
			if (hasConnectedNeighbor(mv, target, depth)) { return true; }
		}

		// 2. Bounded BFS fallback from target to any connected tube/CC/AirShaft
		struct KeyHash
		{
			std::size_t operator()(const std::pair<int, int>& p) const noexcept
			{
				return (static_cast<std::size_t>(static_cast<uint32_t>(p.first)) << 32) ^ static_cast<uint32_t>(p.second);
			}
		};
		static constexpr std::array<NAS2D::Point<int>, 4> kDirs = {{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
		std::deque<NAS2D::Point<int>> q;
		std::unordered_map<std::pair<int, int>, std::pair<int, int>, KeyHash> parent;
		q.push_back(target);
		parent[{target.x, target.y}] = {target.x, target.y};
		std::optional<NAS2D::Point<int>> goal;

		while (!q.empty() && !goal)
		{
			const auto cur = q.front();
			q.pop_front();
			for (const auto& d : kDirs)
			{
				const NAS2D::Point<int> nxt{cur.x + d.x, cur.y + d.y};
				if (std::abs(nxt.x - anchor.x) > 18 || std::abs(nxt.y - anchor.y) > 14) { continue; }
				if (parent.contains({nxt.x, nxt.y})) { continue; }
				if (!isTubePassable(mv, nxt, depth)) { continue; }
				parent[{nxt.x, nxt.y}] = {cur.x, cur.y};
				const auto& nt = mv.mTileMap->getTile({nxt, depth});
				if (isConnectingStructure(nt) && nt.structure()->connected())
				{
					goal = nxt;
					break;
				}
				q.push_back(nxt);
			}
		}
		if (!goal) { return false; }

		std::pair<int, int> cur{goal->x, goal->y};
		while (cur != std::pair<int, int>{target.x, target.y})
		{
			const NAS2D::Point<int> pt{cur.first, cur.second};
			auto& t = mv.mTileMap->getTile({pt, depth});
			if (!isConnectingStructure(t))
			{
				if (depth == 1 && !t.excavated()) { t.excavate(); }
				if (!t.isBulldozed()) { t.bulldoze(); }
				mv.insertTube(t);
			}
			cur = parent.at(cur);
		}
		mv.updateConnectedness();
		return hasConnectedNeighbor(mv, target, depth);
	}

	static int countOpenAdjacentTruckTiles(MapViewState& mv, NAS2D::Point<int> pt, int depth)
	{
		static constexpr std::array<NAS2D::Point<int>, 4> kDirs = {{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
		int open = 0;
		for (const auto& d : kDirs)
		{
			const MapCoordinate np{{pt.x + d.x, pt.y + d.y}, depth};
			if (!mv.mTileMap->isValidPosition(np)) { continue; }
			const auto& nt = mv.mTileMap->getTile(np);
			if (!nt.hasMapObject() && !nt.oreDeposit() && nt.index() != TerrainType::Impassable)
			{
				++open;
			}
		}
		return open;
	}

	static bool tryBuildStructureOnSlot(MapViewState& mv, const std::vector<NAS2D::Point<int>>& slots, int depth, StructureID id, int minCMReserve)
	{
		if (!isUnlocked(mv, id, depth)) { return false; }
		const auto cost = mv.mResearchEffects.applyStructureCost(StructureCatalog::costToBuild(id));
		if (!(cost <= mv.mResourcesCount)) { return false; }
		if (mv.mResourcesCount.resources[0] - cost.resources[0] < minCMReserve) { return false; }
		const auto ccPos = mv.mStructureManager.firstCc().xyz().xy;
		const NAS2D::Point<int> anchor = (depth == 0) ? ccPos : NAS2D::Point<int>{ccPos.x - 2, ccPos.y + 1};

		for (const auto& pt : slots)
		{
			const MapCoordinate mp{pt, depth};
			if (!mv.mTileMap->isValidPosition(mp)) { continue; }
			auto& t = mv.mTileMap->getTile(mp);
			if (t.hasMapObject() || t.oreDeposit()) { continue; }
			if (depth == 0 && t.index() == TerrainType::Impassable) { continue; }
			if (id == StructureID::Smelter && countOpenAdjacentTruckTiles(mv, pt, depth) < 2) { continue; }
			if (depth == 1 && !t.excavated()) { t.excavate(); }
			if (!t.isBulldozed()) { t.bulldoze(); }
			if (!connectTileWithTubes(mv, pt, depth, anchor)) { continue; }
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

	static std::string toLowerAscii(std::string_view s)
	{
		std::string out;
		out.reserve(s.size());
		for (char c : s)
		{
			out.push_back((c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c);
		}
		return out;
	}

	static std::string structureShortName(StructureID id)
	{
		switch (id)
		{
		case StructureID::Agridome: return "Agridome";
		case StructureID::AirShaft: return "AirShaft";
		case StructureID::AtmosphereProcessor: return "AtmosphereProcessor";
		case StructureID::CargoLander: return "CargoLander";
		case StructureID::Chap: return "Chap";
		case StructureID::ColonistLander: return "ColonistLander";
		case StructureID::CommandCenter: return "CommandCenter";
		case StructureID::Commercial: return "Commercial";
		case StructureID::CommTower: return "CommTower";
		case StructureID::FusionReactor: return "FusionReactor";
		case StructureID::HotLaboratory: return "HotLaboratory";
		case StructureID::Laboratory: return "Laboratory";
		case StructureID::MaintenanceFacility: return "MaintenanceFacility";
		case StructureID::MassDriver: return "MassDriver";
		case StructureID::MedicalCenter: return "MedicalCenter";
		case StructureID::MineFacility: return "MineFacility";
		case StructureID::MineShaft: return "MineShaft";
		case StructureID::Nursery: return "Nursery";
		case StructureID::Park: return "Park";
		case StructureID::RecreationCenter: return "RecreationCenter";
		case StructureID::Recycling: return "Recycling";
		case StructureID::RedLightDistrict: return "RedLightDistrict";
		case StructureID::Residence: return "Residence";
		case StructureID::Road: return "Road";
		case StructureID::RobotCommand: return "RobotCommand";
		case StructureID::SeedFactory: return "SeedFactory";
		case StructureID::SeedLander: return "SeedLander";
		case StructureID::SeedPower: return "SeedPower";
		case StructureID::SeedSmelter: return "SeedSmelter";
		case StructureID::Smelter: return "Smelter";
		case StructureID::SolarPanel1: return "SolarPanel1";
		case StructureID::SolarPlant: return "SolarPlant";
		case StructureID::StorageTanks: return "StorageTanks";
		case StructureID::SurfaceFactory: return "SurfaceFactory";
		case StructureID::SurfacePolice: return "SurfacePolice";
		case StructureID::Tube: return "Tube";
		case StructureID::UndergroundFactory: return "UndergroundFactory";
		case StructureID::UndergroundPolice: return "UndergroundPolice";
		case StructureID::University: return "University";
		case StructureID::Warehouse: return "Warehouse";
		default: return "Unknown";
		}
	}

	static std::optional<StructureID> parseStructureName(const std::string& raw)
	{
		const std::string key = toLowerAscii(raw);
		static const std::pair<const char*, StructureID> kTable[] = {
			{"agridome", StructureID::Agridome},
			{"atmosphereprocessor", StructureID::AtmosphereProcessor},
			{"atmosphere_processor", StructureID::AtmosphereProcessor},
			{"chap", StructureID::Chap},
			{"commercial", StructureID::Commercial},
			{"commtower", StructureID::CommTower},
			{"comm_tower", StructureID::CommTower},
			{"fusionreactor", StructureID::FusionReactor},
			{"fusion_reactor", StructureID::FusionReactor},
			{"hotlaboratory", StructureID::HotLaboratory},
			{"hot_laboratory", StructureID::HotLaboratory},
			{"hotlab", StructureID::HotLaboratory},
			{"laboratory", StructureID::Laboratory},
			{"lab", StructureID::Laboratory},
			{"maintenancefacility", StructureID::MaintenanceFacility},
			{"maintenance_facility", StructureID::MaintenanceFacility},
			{"maintenance", StructureID::MaintenanceFacility},
			{"massdriver", StructureID::MassDriver},
			{"mass_driver", StructureID::MassDriver},
			{"medicalcenter", StructureID::MedicalCenter},
			{"medical_center", StructureID::MedicalCenter},
			{"nursery", StructureID::Nursery},
			{"park", StructureID::Park},
			{"recreationcenter", StructureID::RecreationCenter},
			{"recreation_center", StructureID::RecreationCenter},
			{"rec", StructureID::RecreationCenter},
			{"recycling", StructureID::Recycling},
			{"redlightdistrict", StructureID::RedLightDistrict},
			{"red_light_district", StructureID::RedLightDistrict},
			{"residence", StructureID::Residence},
			{"road", StructureID::Road},
			{"robotcommand", StructureID::RobotCommand},
			{"robot_command", StructureID::RobotCommand},
			{"seedfactory", StructureID::SeedFactory},
			{"seedsmelter", StructureID::SeedSmelter},
			{"smelter", StructureID::Smelter},
			{"solarpanel1", StructureID::SolarPanel1},
			{"solarpanel", StructureID::SolarPanel1},
			{"solar_panel", StructureID::SolarPanel1},
			{"solar", StructureID::SolarPanel1},
			{"solarplant", StructureID::SolarPlant},
			{"solar_plant", StructureID::SolarPlant},
			{"storagetanks", StructureID::StorageTanks},
			{"storage_tanks", StructureID::StorageTanks},
			{"storage", StructureID::StorageTanks},
			{"surfacefactory", StructureID::SurfaceFactory},
			{"surface_factory", StructureID::SurfaceFactory},
			{"surfacepolice", StructureID::SurfacePolice},
			{"surface_police", StructureID::SurfacePolice},
			{"undergroundfactory", StructureID::UndergroundFactory},
			{"underground_factory", StructureID::UndergroundFactory},
			{"undergroundpolice", StructureID::UndergroundPolice},
			{"underground_police", StructureID::UndergroundPolice},
			{"university", StructureID::University},
			{"warehouse", StructureID::Warehouse},
		};
		for (const auto& [name, id] : kTable)
		{
			if (key == name) { return id; }
		}
		return std::nullopt;
	}

	static const char* disabledReasonShort(DisabledReason r)
	{
		switch (r)
		{
		case DisabledReason::None: return "none";
		case DisabledReason::Chap: return "chap";
		case DisabledReason::Disconnected: return "disconnected";
		case DisabledReason::Energy: return "energy";
		case DisabledReason::Population: return "population";
		case DisabledReason::RefinedResources: return "resources";
		case DisabledReason::StructuralIntegrity: return "integrity";
		default: return "other";
		}
	}

	static const char* productShortName(ProductType p)
	{
		switch (p)
		{
		case ProductType::PRODUCT_NONE: return "none";
		case ProductType::PRODUCT_DIGGER: return "digger";
		case ProductType::PRODUCT_DOZER: return "dozer";
		case ProductType::PRODUCT_MINER: return "miner";
		case ProductType::PRODUCT_EXPLORER: return "explorer";
		case ProductType::PRODUCT_TRUCK: return "truck";
		case ProductType::PRODUCT_MAINTENANCE_PARTS: return "maint";
		case ProductType::PRODUCT_CLOTHING: return "clothing";
		case ProductType::PRODUCT_MEDICINE: return "medicine";
		case ProductType::PRODUCT_TOYS: return "toys";
		case ProductType::PRODUCT_SPORTING_GOODS: return "sporting";
		default: return "other";
		}
	}

	static std::optional<ProductType> parseProductName(const std::string& raw)
	{
		const std::string k = toLowerAscii(raw);
		if (k == "none" || k == "off") { return ProductType::PRODUCT_NONE; }
		if (k == "digger") { return ProductType::PRODUCT_DIGGER; }
		if (k == "dozer") { return ProductType::PRODUCT_DOZER; }
		if (k == "miner") { return ProductType::PRODUCT_MINER; }
		if (k == "explorer") { return ProductType::PRODUCT_EXPLORER; }
		if (k == "truck") { return ProductType::PRODUCT_TRUCK; }
		if (k == "maint" || k == "maintenance" || k == "parts") { return ProductType::PRODUCT_MAINTENANCE_PARTS; }
		if (k == "clothing" || k == "clothes") { return ProductType::PRODUCT_CLOTHING; }
		if (k == "medicine" || k == "meds") { return ProductType::PRODUCT_MEDICINE; }
		if (k == "toys") { return ProductType::PRODUCT_TOYS; }
		if (k == "sporting" || k == "sports") { return ProductType::PRODUCT_SPORTING_GOODS; }
		return std::nullopt;
	}

	static bool isSurfaceBuildableId(const MapViewState& mv, StructureID id)
	{
		const auto& list = mv.mStructureTracker.availableSurfaceStructures();
		return std::find(list.begin(), list.end(), id) != list.end();
	}

	static bool isUndergroundBuildableId(const MapViewState& mv, StructureID id)
	{
		const auto& list = mv.mStructureTracker.availableUndergroundStructures();
		return std::find(list.begin(), list.end(), id) != list.end();
	}

	static std::string buildBridgeStateJson(
		MapViewState& mv,
		const DriverOptions& opts,
		bool ok,
		const std::string& msg,
		const std::string& gameOver)
	{
		const auto& pop = mv.mPopulationModel.getPopulations();
		const int popTotal = static_cast<int>(pop.size());
		const int perFood = PopulationModel::colonistsPerFood(popTotal, mv.mResearchEffects.enrichedDiet);
		const int foodNeed = popTotal > 0 ? (popTotal + perFood - 1) / perFood : 0;
		const int chapCap = static_cast<int>(std::lround(static_cast<float>(mv.mStructureManager.totalChapCapacity()) * mv.mTerraforming.chapCapacityMultiplier()));
		int maxCrime = 0;
		int agingSoon = 0;
		std::map<StructureID, std::array<int, 4>> stCounts; // op, uc, dis, idle
		std::map<std::pair<StructureID, DisabledReason>, int> disCounts;
		for (const auto* s : mv.mStructureManager.allStructures())
		{
			maxCrime = std::max(maxCrime, s->crimeRate());
			if (s->isTube()) { continue; }
			auto& c = stCounts[s->structureId()];
			if (s->underConstruction()) { ++c[1]; }
			else if (s->disabled())
			{
				++c[2];
				++disCounts[{s->structureId(), s->disabledReason()}];
			}
			else if (s->isIdle()) { ++c[3]; }
			else if (s->operational())
			{
				++c[0];
				if (s->ages() && (s->maxAge() - s->age()) <= 25) { ++agingSoon; }
			}
		}

		std::ostringstream os;
		os << "BRIDGE_JSON:{"
			<< "\"ok\":" << (ok ? "true" : "false") << ","
			<< "\"msg\":\"" << jsonEscape(msg) << "\","
			<< "\"game_over\":\"" << jsonEscape(gameOver) << "\","
			<< "\"turn\":" << mv.mTurnCount << ","
			<< "\"planet\":\"" << jsonEscape(opts.planet) << "\","
			<< "\"difficulty\":\"" << jsonEscape(opts.difficulty) << "\","
			<< "\"orbit_turns_left\":" << mv.mColonyShip.turnsOfManeuveringFuel() << ","
			<< "\"cargo_landers\":" << mv.mColonyShip.cargoLanders() << ","
			<< "\"colonist_landers\":" << mv.mColonyShip.colonistLanders() << ","
			<< "\"pop\":{"
				<< "\"total\":" << popTotal << ","
				<< "\"children\":" << pop.child << ","
				<< "\"students\":" << pop.student << ","
				<< "\"workers\":" << pop.worker << ","
				<< "\"scientists\":" << pop.scientist << ","
				<< "\"retired\":" << pop.retiree << ","
				<< "\"free_workers\":" << mv.mPopulationPool.availableWorkers() << ","
				<< "\"free_scientists\":" << mv.mPopulationPool.availableScientists()
			<< "},"
			<< "\"cap\":{"
				<< "\"housing\":" << mv.mResidentialCapacity << ","
				<< "\"chap\":" << chapCap << ","
				<< "\"food_storage\":" << mv.mStructureManager.totalFoodStorageCapacity() << ","
				<< "\"refined_storage\":" << mv.mStructureManager.totalRefinedOreStorageCapacity()
			<< "},"
			<< "\"morale\":{"
				<< "\"cur\":" << mv.mMorale.currentMorale() << ","
				<< "\"prev\":" << mv.mMorale.previousMorale() << ","
				<< "\"delta\":" << (mv.mMorale.currentMorale() - mv.mMorale.previousMorale()) << ","
				<< "\"reasons\":[";
		bool first = true;
		for (const auto& [label, val] : mv.mMorale.moraleChangeJournal())
		{
			if (val == 0) { continue; }
			if (!first) { os << ","; }
			first = false;
			os << "[\"" << jsonEscape(label) << "\"," << val << "]";
		}
		os << "]},"
			<< "\"res\":[" << mv.mResourcesCount.resources[0] << "," << mv.mResourcesCount.resources[1] << "," << mv.mResourcesCount.resources[2] << "," << mv.mResourcesCount.resources[3] << "],"
			<< "\"food\":{\"stock\":" << mv.mFood << ",\"need\":" << foodNeed << "},"
			<< "\"power\":{\"avail\":" << mv.mStructureManager.totalEnergyAvailable() << ",\"prod\":" << mv.mStructureManager.totalEnergyProduction() << "},"
			<< "\"crime\":{\"mean\":" << mv.mCrimeRateUpdate.meanCrimeRate() << ",\"peak\":" << maxCrime << "},"
			<< "\"tf_pct\":" << mv.mTerraforming.overallPercent() << ","
			<< "\"sats\":[" << mv.mSpaceProgram.commSats << "," << mv.mSpaceProgram.solarPowerSats << "," << mv.mSpaceProgram.surveySats << "],"
			<< "\"rebel_status\":" << static_cast<int>(mv.mRebelColony.status) << ","
			<< "\"robots\":{"
				<< "\"dozers\":" << mv.mRobotPool.dozers().size() << ","
				<< "\"diggers\":" << mv.mRobotPool.diggers().size() << ","
				<< "\"miners\":" << mv.mRobotPool.miners().size() << ","
				<< "\"cmd_used\":" << mv.mRobotPool.currentControlCount() << ","
				<< "\"cmd_cap\":" << mv.mRobotPool.robotControlMax()
			<< "},"
			<< "\"structures\":{";
		first = true;
		for (const auto& [id, c] : stCounts)
		{
			if (!first) { os << ","; }
			first = false;
			os << "\"" << jsonEscape(structureShortName(id)) << "\":[" << c[0] << "," << c[1] << "," << c[2] << "," << c[3] << "]";
		}
		os << "},\"disabled\":[";
		first = true;
		for (const auto& [k, cnt] : disCounts)
		{
			if (!first) { os << ","; }
			first = false;
			os << "[\"" << jsonEscape(structureShortName(k.first)) << "\",\"" << disabledReasonShort(k.second) << "\"," << cnt << "]";
		}
		os << "],\"aging_soon\":" << agingSoon << ",\"mines\":[";
		first = true;
		for (const auto* mine : mv.mStructureManager.getStructures<MineFacility>())
		{
			if (!first) { os << ","; }
			first = false;
			const int mcap = mine->rawOreStorageCapacity() * 4;
			const int bufPct = mcap > 0 ? (mine->storage().total() * 100) / mcap : 0;
			const auto& dep = mine->oreDeposit();
			const auto vein = dep.availableResources();
			os << "{"
				<< "\"x\":" << mine->xyz().xy.x << ","
				<< "\"y\":" << mine->xyz().xy.y << ","
				<< "\"depth\":" << dep.digDepth() << ","
				<< "\"max_d\":" << mine->maxDepth() << ","
				<< "\"trucks\":" << mine->assignedTrucks() << ","
				<< "\"max_t\":" << mine->maxTruckCount() << ","
				<< "\"can_ext\":" << (mine->canExtend() ? "true" : "false") << ","
				<< "\"ext\":" << (mine->extending() ? "true" : "false") << ","
				<< "\"exh\":" << (dep.isExhausted() ? "true" : "false") << ","
				<< "\"buf_pct\":" << bufPct << ","
				<< "\"vein\":[" << vein.resources[0] << "," << vein.resources[1] << "," << vein.resources[2] << "," << vein.resources[3] << "]"
				<< "}";
		}
		os << "],\"factories\":[";
		first = true;
		for (const auto* f : mv.mStructureManager.getStructures<Factory>())
		{
			if (!first) { os << ","; }
			first = false;
			const bool isSurf = (f->structureId() == StructureID::SeedFactory || f->structureId() == StructureID::SurfaceFactory);
			os << "{"
				<< "\"type\":\"" << (isSurf ? "surface" : "underground") << "\","
				<< "\"product\":\"" << productShortName(f->productType()) << "\","
				<< "\"rem\":" << f->productionRemaining() << ","
				<< "\"state\":\"" << (f->underConstruction() ? "building" : (f->disabled() ? "disabled" : (f->isIdle() ? "idle" : "op"))) << "\""
				<< "}";
		}
		os << "],\"warehouse\":{"
			<< "\"trucks\":" << totalWarehouseStock(mv, ProductType::PRODUCT_TRUCK) << ","
			<< "\"miners\":" << totalWarehouseStock(mv, ProductType::PRODUCT_MINER) << ","
			<< "\"dozers\":" << totalWarehouseStock(mv, ProductType::PRODUCT_DOZER) << ","
			<< "\"diggers\":" << totalWarehouseStock(mv, ProductType::PRODUCT_DIGGER) << ","
			<< "\"maint\":" << totalWarehouseStock(mv, ProductType::PRODUCT_MAINTENANCE_PARTS) << ","
			<< "\"clothing\":" << totalWarehouseStock(mv, ProductType::PRODUCT_CLOTHING) << ","
			<< "\"medicine\":" << totalWarehouseStock(mv, ProductType::PRODUCT_MEDICINE) << ","
			<< "\"toys\":" << totalWarehouseStock(mv, ProductType::PRODUCT_TOYS) << ","
			<< "\"sporting\":" << totalWarehouseStock(mv, ProductType::PRODUCT_SPORTING_GOODS)
			<< "},\"research\":{";
		int stdPts = 0, hotPts = 0;
		for (const auto* lab : mv.mStructureManager.getStructures<ResearchFacility>())
		{
			if (lab->operational())
			{
				if (lab->structureId() == StructureID::HotLaboratory) { hotPts += lab->regularResearchProduced(); }
				else { stdPts += lab->regularResearchProduced(); }
			}
		}
		auto writeActiveTech = [&](LabType lt) {
			const auto tid = mv.mResearchTracker.activeResearch(lt);
			if (tid)
			{
				const auto& tech = mv.mTechnologyReader.technologyFromId(*tid);
				const int prog = mv.mResearchTracker.isInProgress(*tid) ? mv.mResearchTracker.researchProgress(*tid).progress : 0;
				os << "[" << tech.id << ",\"" << jsonEscape(tech.name) << "\"," << prog << "," << tech.cost << "]";
			}
			else
			{
				os << "null";
			}
		};
		os << "\"done\":" << mv.mResearchTracker.completedResearch().size() << ","
			<< "\"std_pts\":" << stdPts << ","
			<< "\"hot_pts\":" << hotPts << ","
			<< "\"active_std\":";
		writeActiveTech(LabType::Standard);
		os << ",\"active_hot\":";
		writeActiveTech(LabType::Hot);
		auto writeAvail = [&](LabType lt) {
			os << "[";
			bool f = true;
			int n = 0;
			for (const auto& cat : mv.mTechnologyReader.categories())
			{
				for (const auto& tech : cat.technologies)
				{
					if (tech.labType == lt && !mv.mResearchTracker.isCompleted(tech.id) && mv.mResearchTracker.prerequisitesMet(tech))
					{
						if (!f) { os << ","; }
						f = false;
						os << "[" << tech.id << ",\"" << jsonEscape(tech.name) << "\"," << tech.cost << "]";
						if (++n >= 12) { os << "]"; return; }
					}
				}
			}
			os << "]";
		};
		os << ",\"avail_std\":";
		writeAvail(LabType::Standard);
		os << ",\"avail_hot\":";
		writeAvail(LabType::Hot);
		os << "},\"buildable_surface\":[";
		auto writeBuildable = [&](const std::vector<StructureID>& ids) {
			bool f = true;
			for (StructureID id : ids)
			{
				if (id == StructureID::Road) { continue; }
				const auto& t = StructureCatalog::getType(id);
				const auto cost = mv.mResearchEffects.applyStructureCost(t.buildCost);
				if (!f) { os << ","; }
				f = false;
				os << "[\"" << jsonEscape(structureShortName(id)) << "\",[" << cost.resources[0] << "," << cost.resources[1] << "," << cost.resources[2] << "," << cost.resources[3] << "]," << t.populationRequirements.workers << "," << t.populationRequirements.scientists << "," << t.energyRequired << "]";
			}
		};
		writeBuildable(mv.mStructureTracker.availableSurfaceStructures());
		os << "],\"buildable_underground\":[";
		writeBuildable(mv.mStructureTracker.availableUndergroundStructures());
		os << "],\"alerts\":[";
		first = true;
		for (const auto& n : mv.mNotificationArea.mNotificationList)
		{
			if (!first) { os << ","; }
			first = false;
			const char* lvl = "info";
			if (n.type == NotificationArea::NotificationType::Critical) { lvl = "crit"; }
			else if (n.type == NotificationArea::NotificationType::Warning) { lvl = "warn"; }
			else if (n.type == NotificationArea::NotificationType::Success) { lvl = "ok"; }
			os << "[\"" << lvl << "\",\"" << jsonEscape(n.brief) << "\",\"" << jsonEscape(n.message) << "\"]";
		}
		os << "]}";
		mv.mNotificationArea.clear();
		return os.str();
	}

	static void runInteractiveBridge(
		MapViewState& mv,
		const DriverOptions& opts,
		unsigned long usedSeed,
		std::vector<NAS2D::Point<int>>& surfSlots,
		std::vector<NAS2D::Point<int>>& ugSlots,
		std::vector<NAS2D::Point<int>>& surfPoliceSlots,
		std::vector<NAS2D::Point<int>>& ugPoliceSlots)
	{
		const bool isContinuation = !opts.loadSavePath.empty();
		int popPeak = 0, moraleMin = 1000, crimeMeanPeak = 0;
		long long moraleSum = 0;
		int moraleSamples = 0, disabledMax = 0;
		const int startTurn = mv.mTurnCount;
		const int startPop = static_cast<int>(mv.mPopulationModel.getPopulations().size());
		const int startMorale = mv.mMorale.currentMorale();
		const int startTechs = static_cast<int>(mv.mResearchTracker.completedResearch().size());
		std::string gameOver;

		auto tryPlaceLander = [&](StructureID landerId, int dx, int dy) -> bool {
			const auto ccPos = mv.mStructureManager.firstCc().xyz().xy;
			auto& t = mv.mTileMap->getTile({{ccPos.x + dx, ccPos.y + dy}, 0});
			if (t.hasMapObject() || t.oreDeposit()) { return false; }
			t.bulldoze();
			mv.placeStructure(t, landerId);
			return t.hasStructure() && t.structure()->structureId() == landerId;
		};

		auto sampleStats = [&]() {
			const int popTotal = static_cast<int>(mv.mPopulationModel.getPopulations().size());
			popPeak = std::max(popPeak, popTotal);
			if (mv.mTurnCount >= 20 || isContinuation)
			{
				const int mor = mv.mMorale.currentMorale();
				moraleMin = std::min(moraleMin, mor);
				moraleSum += mor;
				++moraleSamples;
				crimeMeanPeak = std::max(crimeMeanPeak, mv.mCrimeRateUpdate.meanCrimeRate());
				disabledMax = std::max(disabledMax, countDisabled(mv));
			}
		};

		auto checkGameOver = [&]() -> bool {
			const int popTotal = static_cast<int>(mv.mPopulationModel.getPopulations().size());
			if (mv.mSpaceProgram.victoryAchieved) { gameOver = "VICTORY"; return true; }
			if (popTotal == 0 && mv.mColonyShip.colonistLanders() == 0 && mv.mTurnCount > 25) { gameOver = "COLLAPSED"; return true; }
			return false;
		};

		if (!isContinuation)
		{
			deployMinerNearCC(mv, 38);
		}
		sampleStats();
		std::cout << buildBridgeStateJson(mv, opts, true, "ready", gameOver) << std::endl;

		std::string line;
		while (std::getline(std::cin, line))
		{
			std::istringstream iss(line);
			std::string cmd;
			if (!(iss >> cmd)) { continue; }
			cmd = toLowerAscii(cmd);
			bool ok = true;
			std::string msg = "ok";

			if (cmd == "quit" || cmd == "exit")
			{
				break;
			}
			else if (cmd == "state")
			{
				msg = "state";
			}
			else if (cmd == "advance")
			{
				int n = 1;
				if (iss >> n) { n = std::clamp(n, 1, 10); }
				const std::size_t prevTechs = mv.mResearchTracker.completedResearch().size();
				int stepped = 0;
				std::string stopReason;
				for (int i = 0; i < n; ++i)
				{
					if (checkGameOver()) { stopReason = gameOver; break; }
					mv.nextTurn();
					++stepped;
					sampleStats();
					if (checkGameOver()) { stopReason = gameOver; break; }
					if (mv.mResearchTracker.completedResearch().size() > prevTechs) { stopReason = "research_done"; break; }
					bool urgentAlert = false;
					for (const auto& al : mv.mNotificationArea.mNotificationList)
					{
						if (al.type == NotificationArea::NotificationType::Critical || al.type == NotificationArea::NotificationType::Warning)
						{
							urgentAlert = true;
							break;
						}
					}
					if (urgentAlert) { stopReason = "alert"; break; }
					if (mv.mColonyShip.turnsOfManeuveringFuel() <= 3 && (mv.mColonyShip.cargoLanders() > 0 || mv.mColonyShip.colonistLanders() > 0))
					{
						stopReason = "orbit_low";
						break;
					}
					if (mv.mStructureManager.totalEnergyAvailable() <= 0 && mv.mStructureManager.totalEnergyProduction() > 0)
					{
						stopReason = "power_low";
						break;
					}
					if (mv.mFood < 120 && mv.mPopulationModel.getPopulations().size() > 0)
					{
						stopReason = "food_low";
						break;
					}
				}
				msg = "advanced " + std::to_string(stepped) + (stopReason.empty() ? "" : (" (" + stopReason + ")"));
			}
			else if (cmd == "deploy_cargo")
			{
				int lx = 6;
				int placed = 0;
				while (mv.mColonyShip.cargoLanders() > 0 && lx < 18)
				{
					if (tryPlaceLander(StructureID::CargoLander, lx, -4)) { ++placed; }
					++lx;
				}
				ok = placed > 0;
				msg = ok ? ("deployed " + std::to_string(placed) + " cargo lander(s)") : "no cargo landers to deploy";
			}
			else if (cmd == "deploy_colonists")
			{
				int lx = 6;
				int placed = 0;
				while (mv.mColonyShip.colonistLanders() > 0 && lx < 22)
				{
					if (tryPlaceLander(StructureID::ColonistLander, lx, -2)) { ++placed; }
					++lx;
				}
				ok = placed > 0;
				msg = ok ? ("deployed " + std::to_string(placed) + " colonist lander(s)") : "no colonist landers to deploy";
			}
			else if (cmd == "build")
			{
				std::string name;
				iss >> name;
				const auto sidOpt = parseStructureName(name);
				if (!sidOpt)
				{
					ok = false;
					msg = "unknown structure: " + name;
				}
				else
				{
					const StructureID sid = *sidOpt;
					const bool surf = isSurfaceBuildableId(mv, sid);
					const bool ug = isUndergroundBuildableId(mv, sid);
					if (!surf && !ug)
					{
						ok = false;
						msg = structureShortName(sid) + " is not unlocked yet";
					}
					else
					{
						const int depth = surf ? 0 : 1;
						const auto& slots = (sid == StructureID::SurfacePolice) ? surfPoliceSlots :
							(sid == StructureID::UndergroundPolice) ? ugPoliceSlots :
							(surf ? surfSlots : ugSlots);
						const auto cost = mv.mResearchEffects.applyStructureCost(StructureCatalog::costToBuild(sid));
						if (!(cost <= mv.mResourcesCount))
						{
							ok = false;
							msg = "insufficient resources for " + structureShortName(sid);
						}
						else if (tryBuildStructureOnSlot(mv, slots, depth, sid, 0))
						{
							msg = "built " + structureShortName(sid);
						}
						else if ((sid == StructureID::SurfacePolice || sid == StructureID::UndergroundPolice) &&
							tryBuildStructureOnSlot(mv, surf ? surfSlots : ugSlots, depth, sid, 0))
						{
							msg = "built " + structureShortName(sid) + " (fallback slot)";
						}
						else
						{
							ok = false;
							msg = "no free slot for " + structureShortName(sid);
						}
					}
				}
			}
			else if (cmd == "doze_broken")
			{
				int count = 0;
				std::vector<Structure*> toDoze;
				for (auto* s : mv.mStructureManager.allStructures())
				{
					if (s->isCommand() || s->isAirShaft() || s->isTube()) { continue; }
					if (s->isMineFacility())
					{
						auto& t = s->tile();
						if (t.oreDeposit() && t.oreDeposit()->digDepth() == mv.mTileMap->maxDepth() && t.oreDeposit()->isExhausted())
						{
							toDoze.push_back(s);
						}
						continue;
					}
					const bool brokenPerm = s->disabled() && s->disabledReason() == DisabledReason::StructuralIntegrity && (!s->repairable() || s->integrity() == 0);
					const bool spentLander = s->isLander() && s->age() > s->turnsToBuild() + 2 && countExistingOrBuilding(mv, StructureID::StorageTanks) >= 1;
					if (s->destroyed() || brokenPerm || spentLander) { toDoze.push_back(s); }
				}
				for (auto* s : toDoze)
				{
					if (!mv.mRobotPool.robotAvailable(RobotTypeIndex::Dozer) || !mv.mRobotPool.isControlCapacityAvailable()) { break; }
					mv.placeRobodozer(s->tile());
					++count;
				}
				ok = count > 0;
				msg = ok ? ("dispatched " + std::to_string(count) + " dozer(s)") : "nothing to doze or no dozer/cmd slot";
			}
			else if (cmd == "deploy_miner")
			{
				if (!mv.mRobotPool.robotAvailable(RobotTypeIndex::Miner) || !mv.mRobotPool.isControlCapacityAvailable())
				{
					ok = false;
					msg = "no available miner or robot command capacity";
				}
				else if (deployMinerNearCC(mv, 38))
				{
					msg = "deployed miner";
				}
				else
				{
					ok = false;
					msg = "no accessible ore deposit in comm range";
				}
			}
			else if (cmd == "build_comm_toward_ore")
			{
				if (tryBuildCommTowerTowardOre(mv, 38))
				{
					msg = "built comm tower toward ore";
				}
				else
				{
					ok = false;
					msg = "cannot build comm tower toward ore";
				}
			}
			else if (cmd == "research")
			{
				int tid = 0;
				if (!(iss >> tid))
				{
					ok = false;
					msg = "missing tech_id";
				}
				else
				{
					bool found = false;
					for (const auto& cat : mv.mTechnologyReader.categories())
					{
						for (const auto& tech : cat.technologies)
						{
							if (tech.id == tid)
							{
								found = true;
								if (mv.mResearchTracker.isCompleted(tid))
								{
									ok = false;
									msg = "tech already completed: " + std::to_string(tid);
								}
								else if (!mv.mResearchTracker.prerequisitesMet(tech))
								{
									ok = false;
									msg = "prerequisites not met for: " + std::to_string(tid);
								}
								else
								{
									mv.mResearchTracker.setActiveResearch(tech);
									msg = "researching " + std::to_string(tid) + " " + tech.name;
								}
								break;
							}
						}
						if (found) { break; }
					}
					if (!found) { ok = false; msg = "unknown tech_id: " + std::to_string(tid); }
				}
			}
			else if (cmd == "factory_set")
			{
				std::string ftype, prodStr;
				int cnt = 0;
				iss >> ftype >> prodStr >> cnt;
				ftype = toLowerAscii(ftype);
				const auto prodOpt = parseProductName(prodStr);
				if (!prodOpt)
				{
					ok = false;
					msg = "unknown product: " + prodStr;
				}
				else
				{
					const bool wantSurf = (ftype == "surface" || ftype == "surf" || ftype == "seed");
					bool updated = false;
					for (auto* f : mv.mStructureManager.getStructures<Factory>())
					{
						const bool isSurf = (f->structureId() == StructureID::SeedFactory || f->structureId() == StructureID::SurfaceFactory);
						if (isSurf == wantSurf && f->isOperable())
						{
							f->productType(*prodOpt);
							f->productionRemaining(std::clamp(cnt, 0, 99));
							updated = true;
							msg = "factory " + std::string(wantSurf ? "surface" : "underground") + " set to " + productShortName(*prodOpt) + " x" + std::to_string(std::clamp(cnt, 0, 99));
							break;
						}
					}
					if (!updated) { ok = false; msg = "no operable matching factory"; }
				}
			}
			else if (cmd == "assign_truck")
			{
				MineFacility* best = nullptr;
				int bestScore = -1;
				for (auto* mine : mv.mStructureManager.getStructures<MineFacility>())
				{
					if (!mine->isOperable() || mine->assignedTrucks() >= mine->maxTruckCount()) { continue; }
					const int score = mine->storage().total() - mine->assignedTrucks() * 50;
					if (!best || score > bestScore) { best = mine; bestScore = score; }
				}
				if (!best)
				{
					ok = false;
					msg = "no operable mine needs trucks";
				}
				else
				{
					bool pulled = false;
					for (auto* wh : mv.mStructureManager.getStructures<Warehouse>())
					{
						if (wh->operational() && wh->products().pull(ProductType::PRODUCT_TRUCK, 1) > 0)
						{
							best->addTruck();
							pulled = true;
							msg = "assigned truck to mine (" + std::to_string(best->assignedTrucks()) + " total)";
							break;
						}
					}
					if (!pulled) { ok = false; msg = "no trucks in warehouse"; }
				}
			}
			else if (cmd == "extend_mine")
			{
				MineFacility* best = nullptr;
				int lowestTotal = 9999999;
				for (auto* mine : mv.mStructureManager.getStructures<MineFacility>())
				{
					if (!mine->isOperable() || !mine->canExtend() || mine->extending()) { continue; }
					const int tot = mine->oreDeposit().availableResources().total();
					if (!best || tot < lowestTotal) { best = mine; lowestTotal = tot; }
				}
				if (best)
				{
					best->extend();
					msg = "extending mine shaft at (" + std::to_string(best->xyz().xy.x) + "," + std::to_string(best->xyz().xy.y) + ")";
				}
				else
				{
					ok = false;
					msg = "no extendable mine";
				}
			}
			else if (cmd == "set_priority")
			{
				std::string name;
				int val = 1;
				iss >> name >> val;
				const auto sidOpt = parseStructureName(name);
				if (!sidOpt) { ok = false; msg = "unknown structure: " + name; }
				else
				{
					auto list = mv.mStructureManager.structureList(*sidOpt);
					for (auto* s : list) { s->highPriority(val != 0); }
					ok = !list.empty();
					msg = ok ? ("set priority=" + std::to_string(val != 0) + " on " + std::to_string(list.size()) + " " + structureShortName(*sidOpt)) : "none built";
				}
			}
			else if (cmd == "set_idle")
			{
				std::string name;
				int val = 1;
				iss >> name >> val;
				const auto sidOpt = parseStructureName(name);
				if (!sidOpt) { ok = false; msg = "unknown structure: " + name; }
				else
				{
					bool did = false;
					for (auto* s : mv.mStructureManager.structureList(*sidOpt))
					{
						if (s->forceIdle() != (val != 0))
						{
							s->forceIdle(val != 0);
							did = true;
							break;
						}
					}
					ok = did;
					msg = ok ? ("set forced_idle=" + std::to_string(val != 0) + " on 1 " + structureShortName(*sidOpt)) : "no matching structure changed";
				}
			}
			else if (cmd == "maint_crew")
			{
				int want = 4;
				iss >> want;
				want = std::clamp(want, 1, 10);
				int updated = 0;
				for (auto* m : mv.mStructureManager.getStructures<MaintenanceFacility>())
				{
					while (m->personnel() < want) { m->addPersonnel(); }
					while (m->personnel() > want) { m->removePersonnel(); }
					++updated;
				}
				ok = updated > 0;
				msg = ok ? ("set maintenance crew to " + std::to_string(want)) : "no maintenance facility";
			}
			else if (cmd == "launch_sat")
			{
				std::string st;
				iss >> st;
				st = toLowerAscii(st);
				SatelliteType type = SatelliteType::Commsat;
				if (st == "solar" || st == "solarpowersat") { type = SatelliteType::SolarPowerSat; }
				else if (st == "survey" || st == "surveysat") { type = SatelliteType::SurveySat; }
				else if (st != "comm" && st != "commsat") { ok = false; msg = "unknown sat: " + st; }
				if (ok)
				{
					if (mv.mStructureManager.operationalCount(StructureID::MassDriver) <= 0) { ok = false; msg = "no operational MassDriver"; }
					else if (!mv.mResearchTracker.isCompleted(SpaceProgram::requiredTechForSatellite(type))) { ok = false; msg = "required tech not completed"; }
					else if (!(SpaceProgram::satelliteCost(type) <= mv.mResourcesCount)) { ok = false; msg = "insufficient resources"; }
					else { mv.onLaunchSatellite(type); msg = "launched satellite " + st; }
				}
			}
			else if (cmd == "launch_payload")
			{
				const auto& fp = mv.mPopulationModel.getPopulations();
				const OrbitalPayloadRequirements reqs{
					mv.mStructureManager.operationalCount(StructureID::MassDriver) > 0,
					mv.mStructureManager.operationalCount(StructureID::FusionReactor) > 0,
					mv.mResearchTracker.isCompleted(SpaceProgram::TechIdOrbitalArchitecture),
					static_cast<int>(fp.size()),
				};
				if (!mv.mSpaceProgram.canLaunchOrbitalPayload(reqs) || !(SpaceProgram::orbitalColonyPayloadCost() <= mv.mResourcesCount))
				{
					ok = false;
					msg = "victory payload prerequisites/resources not met";
				}
				else
				{
					mv.onLaunchOrbitalColonyPayload();
					gameOver = "VICTORY";
					msg = "launched Orbital Colony Payload - VICTORY";
				}
			}
			else if (cmd == "save")
			{
				std::string outPath;
				iss >> outPath;
				if (outPath.empty())
				{
					ok = false;
					msg = "missing save path";
				}
				else
				{
					try
					{
						const std::filesystem::path p{outPath};
						if (p.has_parent_path()) { std::filesystem::create_directories(p.parent_path()); }
						SavedGameFile savedGameFile;
						mv.save(savedGameFile);
						NAS2D::Xml::XmlMemoryBuffer buff;
						savedGameFile.savedGameDocument().accept(&buff);
						std::ofstream out(p, std::ios::binary | std::ios::trunc);
						if (!out) { throw std::runtime_error("cannot open output file"); }
						out << buff.buffer();
						out.close();
						msg = "saved " + outPath;
					}
					catch (const std::exception& e)
					{
						ok = false;
						msg = std::string("save failed: ") + e.what();
					}
				}
			}
			else
			{
				ok = false;
				msg = "unknown command: " + cmd;
			}

			std::cout << buildBridgeStateJson(mv, opts, ok, msg, gameOver) << std::endl;
		}

		const auto& fp = mv.mPopulationModel.getPopulations();
		const int moraleAvg = moraleSamples > 0 ? static_cast<int>(moraleSum / moraleSamples) : mv.mMorale.currentMorale();
		const int policeCount = countExistingOrBuilding(mv, StructureID::SurfacePolice) + countExistingOrBuilding(mv, StructureID::UndergroundPolice);
		const int chapCount = countExistingOrBuilding(mv, StructureID::Chap);
		const int popPerFood = PopulationModel::colonistsPerFood(fp.size(), mv.mResearchEffects.enrichedDiet);
		const std::string finalOutcome = gameOver.empty() ? ("STOPPED_" + std::to_string(mv.mTurnCount)) : gameOver;

		std::cout << "RESULT_JSON:{"
			<< "\"seed\":" << usedSeed << ","
			<< "\"profile\":\"" << jsonEscape(opts.profile) << "\","
			<< "\"planet\":\"" << jsonEscape(opts.planet) << "\","
			<< "\"difficulty\":\"" << jsonEscape(opts.difficulty) << "\","
			<< "\"style\":\"interactive\","
			<< "\"outcome\":\"" << jsonEscape(finalOutcome) << "\","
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
			<< "\"rebel_status\":" << static_cast<int>(mv.mRebelColony.status)
			<< "}" << std::endl;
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
			// Minimal starter spine: just 2 tubes linking Command Center to the AirShaft
			tryBuildTube(mv, {{ccPos.x - 1, ccPos.y}, 0});
			tryBuildTube(mv, {{ccPos.x - 2, ccPos.y}, 0});

			auto& shaftTile = mv.mTileMap->getTile({{ccPos.x - 2, ccPos.y + 1}, 0});
			if (shaftTile.hasStructure() && shaftTile.structure()->isTube()) { mv.mStructureManager.removeStructure(*shaftTile.structure()); }
			shaftTile.bulldoze();
			mv.mStructureManager.create(StructureID::AirShaft, shaftTile);

			// Minimal underground landing apron around the AirShaft
			excavateRect(mv, ccPos.x - 3, ccPos.y, ccPos.x - 1, ccPos.y + 2, 1);
			mv.mStructureManager.create(StructureID::AirShaft, mv.mTileMap->getTile({{ccPos.x - 2, ccPos.y + 1}, 1}));
			mv.updateConnectedness();

			// Central Police Hubs so a single station covers ~25+ compactly clustered structures
			const NAS2D::Point<int> surfHub{ccPos.x - 3, ccPos.y};
			const NAS2D::Point<int> ugHub{ccPos.x - 3, ccPos.y + 1};
			surfPoliceSlots = {
				{ccPos.x - 3, ccPos.y},
				{ccPos.x - 7, ccPos.y},
				{ccPos.x - 3, ccPos.y - 4},
				{ccPos.x - 3, ccPos.y + 4},
			};
			ugPoliceSlots = {
				{ccPos.x - 3, ccPos.y + 1},
				{ccPos.x - 7, ccPos.y + 1},
				{ccPos.x - 3, ccPos.y - 3},
				{ccPos.x - 3, ccPos.y + 5},
			};
			auto isReserved = [](const std::vector<NAS2D::Point<int>>& res, NAS2D::Point<int> pt) {
				return std::find(res.begin(), res.end(), pt) != res.end();
			};
			auto sortRadially = [&](std::vector<NAS2D::Point<int>>& slots, NAS2D::Point<int> hub) {
				std::sort(slots.begin(), slots.end(), [&](const NAS2D::Point<int>& a, const NAS2D::Point<int>& b) {
					const int da = (a.x - hub.x) * (a.x - hub.x) + (a.y - hub.y) * (a.y - hub.y);
					const int db = (b.x - hub.x) * (b.x - hub.x) + (b.y - hub.y) * (b.y - hub.y);
					if (da != db) { return da < db; }
					const int ca = (a.x - ccPos.x) * (a.x - ccPos.x) + (a.y - ccPos.y) * (a.y - ccPos.y);
					const int cb = (b.x - ccPos.x) * (b.x - ccPos.x) + (b.y - ccPos.y) * (b.y - ccPos.y);
					return ca < cb;
				});
			};

			for (int dy = -6; dy <= 6; ++dy)
			{
				if (dy == 0) { continue; }
				for (int dx : {-1, -3, -5, -7, -9, -11, -13})
				{
					const NAS2D::Point<int> pt{ccPos.x + dx, ccPos.y + dy};
					if (!isReserved(surfPoliceSlots, pt)) { surfSlots.push_back(pt); }
				}
			}
			sortRadially(surfSlots, surfHub);

			for (int dy = -5; dy <= 7; ++dy)
			{
				if (dy == 1) { continue; }
				for (int dx : {-1, -3, -5, -7, -9, -11, -13})
				{
					const NAS2D::Point<int> pt{ccPos.x + dx, ccPos.y + dy};
					if (!isReserved(ugPoliceSlots, pt)) { ugSlots.push_back(pt); }
				}
			}
			sortRadially(ugSlots, ugHub);
		}

		if (opts.interactive)
		{
			runInteractiveBridge(mv, opts, usedSeed, surfSlots, ugSlots, surfPoliceSlots, ugPoliceSlots);
			std::_Exit(0);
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
