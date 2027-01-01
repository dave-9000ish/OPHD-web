#include "HelpDialog.h"

#include "../CacheFont.h"
#include "../CacheImage.h"
#include "../ShellOpenPath.h"
#include "../StructureCatalog.h"
#include "../Constants/UiConstants.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/MapObjects/StructureType.h>

#include <NAS2D/EnumKeyCode.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Resource/Image.h>
#include <NAS2D/Resource/Sprite.h>

#include <algorithm>
#include <array>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>


namespace
{
	struct HelpTopic
	{
		const char* kicker;
		const char* title;
		const char* body;
	};

	constexpr std::array HelpTopics{
		HelpTopic{
			"COLONY HANDBOOK",
			"Getting Started",
			"## First Colony Turn\n"
			"- Choose Tutorial under New Game on the main menu for a guided landing on Mars. Save with F2 and resume from Continue.\n"
			"- The landing survey favors short routes and a good supply of both common metals and common minerals. Use Choose manually to pick your own site.\n"
			"- Gold outlines mark reachable ore. Open Details for first-level reserves and truck estimates on the two lowest-cost routes.\n"
			"- Select Land here to place the SEED Lander. Keep the center four tiles from the edge and the 3x3 footprint clear of ore and impassable terrain.\n"
			"- Advance the turn (Enter or Next Turn button) to deploy a 3x3 SEED cluster connected by Tubes:\n"
			"  NW: SEED Power (+50 energy, unmanned)  |  NE: Command Center\n"
			"  SW: SEED Factory (builds robots/trucks)  |  SE: SEED Smelter (refines ore)\n"
			"- Both the SEED Factory and SEED Smelter require 2 workers each, so they come online once colonists land. All three SEED modules last ~150 turns before expiring.\n"
			"- Deploy your RoboMiner on a surface ore deposit inside Comm Range (blue circle on the minimap) to start mining ore (it queues safely at the mine until colonists staff your SEED Smelter).\n"
			"- Watch the Orbit countdown in the top-right bar and deploy your Cargo and Colonist Landers before the colony ship de-orbits.\n"
			"\n"
			"## Early Survival Tips\n"
			"! Build your first Agricultural Dome and CHAP Facility BEFORE spending early Common Metals on extra robots or storage.\n"
			"! Build Storage Tanks BEFORE bulldozing spent landers. Your Command Center holds only 62 of each resource, so excess salvage is lost.\n"
			"- Build Police stations (surface and underground) early to keep crime below 30.\n"
			"- Match Lab and Factory expansion to your available Workers and Scientists so unstaffed buildings do not drag down morale.\n"
			"- Hold off on a second Smelter until your economy stabilizes (around turn 150).\n"
			"- Keep power positive and build a Warehouse early for Trucks and supplies."
		},
		HelpTopic{
			"COLONY HANDBOOK",
			"Controls & Shortcuts",
			"## Camera & Navigation\n"
			"- Click & Drag (mouse or touch) on the map to pan directly.\n"
			"- Mouse Wheel over the map switches between Surface and Underground 1-4.\n"
			"- Ctrl + Scroll, Shift + Scroll, + / - keys, or the zoom pill zoom out/in (45%-150%, Backspace resets to 100%).\n"
			"- W / A / S / D or Arrow keys pan the camera (hold Shift for 5-tile steps).\n"
			"- C or the CC [C] / Lander [C] HUD pill jumps straight to your Command Center.\n"
			"- Press R or click the antenna beside the minimap to see Command Center range in cyan and extra robot coverage in gold.\n"
			"- 0 jumps to Surface, 1-4 select underground levels, Page Up / Down step one level.\n"
			"- Click an Air Shaft to descend or ascend (Shift + click to move up).\n"
			"\n"
			"## Colony Actions & Windows\n"
			"- Enter ends the turn and auto-saves when enabled.\n"
			"- Click & Drag with Dozer, Tube, or Road selected to queue multi-tile bulldozing, pipes, or roads.\n"
			"- Right-click (or Inspect button on touch) inspects a tile, structure, or robot.\n"
			"- Double-click a structure to open its matching Report tab.\n"
			"- F1 Reports, O Objectives, H Guide, I Integrity overlay, Tab cycle idle facilities.\n"
			"- F2 Save, F3 Load, F5 Quick-Save, F9 Quick-Load.\n"
			"- N skips to the next ambient track, M toggles music mute, Esc cancels or closes.\n"
			"\n"
			"## Top Bar Tools (Web Edition)\n"
			"- Inspect: arms right-click inspection for the next tap or click.\n"
			"- Esc: cancels active placement or closes the current dialog.\n"
			"- Export Saves / Import Save: download saves (.xml or .zip) or import .xml saves into Load Game (F3).\n"
			"- Fullscreen: expands the colony viewport to fill your screen (Esc to exit).\n"
			"- Guide: opens or closes this Colony Guide & Structure Reference (shortcut: H)."
		},
		HelpTopic{
			"COLONY HANDBOOK",
			"Pre-Lander Checklist",
			"## Ready for Colonists?\n"
			"Check every item below before bringing Colonist Landers down from orbit:\n"
			"- CHAP Facility built and connected to the Command Center. It needs workers from your first lander.\n"
			"- Positive power surplus with margin for upcoming buildings.\n"
			"- An Agricultural Dome ready for workers and enough food from Cargo Landers to feed the first crew.\n"
			"- An Air Shaft with two connected Residential Facilities for each group of 50 colonists.\n"
			"- Storage Tanks built before salvaging spent landers.\n"
			"- Operational Warehouse ready for Trucks, Clothing, Medicine, Maintenance Parts, and overflow Robots.\n"
			"\n"
			"! Keep an eye on the Orbit countdown in the top HUD bar so no landers are stranded in orbit."
		},
		HelpTopic{
			"COLONY HANDBOOK",
			"Mining & Minerals",
			"## The Ore Production Chain\n"
			"- Deploy a RoboMiner onto a surface ore deposit inside Comm Range to construct a Mine Facility.\n"
			"- Trucks automatically haul raw ore from each Mine Facility to the nearest operational Smelter.\n"
			"- Your starter SEED Smelter (SE corner of the deployed SEED cluster) refines early ore once staffed by 2 workers. Replace it with a permanent Smelter before it ages out around turn ~150.\n"
			"- Smelters refine 20 raw ore per batch into Common Metals, Common Minerals, Rare Metals, and Rare Minerals, transferring output to Storage Tanks.\n"
			"\n"
			"## Keeping Haul Routes Open\n"
			"! Trucks require a clear surface path. Do not surround your Smelter with tubes, buildings, landers, or idle robots.\n"
			"- Toggle the Truck Route overlay (2nd icon on the bottom-right column) to confirm active haul routes.\n"
			"- If a mine stops with ore remaining, its buffer is full because no truck can reach a smelter.\n"
			"\n"
			"## Scaling Output\n"
			"- Build Roads along haul paths to speed up truck cycles.\n"
			"- Build extra Trucks in a Factory, store them in a Warehouse, and assign them from Mine Operations.\n"
			"- When a mine vein runs dry, use Dig New Level to reach deeper reserves."
		},
		HelpTopic{
			"COLONY HANDBOOK",
			"Power, Food & CHAP",
			"## Core Life Support\n"
			"- CHAP Facility supplies air and life support to connected structures. Without an operational CHAP, colony buildings shut down.\n"
			"- Solar Panel Arrays and SEED Power run your early grid. Research unlocks higher-output generators including the Fusion Reactor.\n"
			"- Agricultural Domes grow and store food, automatically backing up surplus to Command Centers.\n"
			"\n"
			"## Housing & Morale\n"
			"- Build Residences underground via Air Shafts and Tubes.\n"
			"- Parks, Recreation Centers, Commercial structures, and research upgrades raise morale and support population growth.\n"
			"- Civic Amenities: Colonists expect 1 operational Park per 85 pop, 1 Recreation Center per 125 pop (tech-unlocked), and 1 Commercial facility per 140 pop (tech-unlocked). Each missing amenity gives -2 morale/turn (Civic Amenities Shortage, capped at -10).\n"
			"- Nurseries boost birth rates (+15% each, up to +45%) and protect children; Universities scale scientist graduation (40-50%) and upskill surplus idle workers into scientists.\n"
			"- Food complexity scales with colony growth (10 colonists/food up to 60 pop, 9 up to 120, 8 above 120, and -1 further with Administration Facility's enriched diet, floor 7).\n"
			"- Roads halve truck haul cost (cost 2.0 vs 6.0-10.0 on rough/difficult terrain) when maintained above 75% integrity.\n"
			"- Click any staffed building and toggle Priority: High to pin its workers/scientists ahead of non-essential structures."
		},
		HelpTopic{
			"COLONY HANDBOOK",
			"Robots & Factories",
			"## Specialized Field Robots\n"
			"- RoboDozer clears rough terrain and demolishes structures or exhausted mines to reclaim materials.\n"
			"- RoboDigger excavates underground caverns and cuts Air Shafts down to deeper levels.\n"
			"- RoboMiner establishes a Mine Facility on a surface ore deposit (consumed on deploy).\n"
			"\n"
			"## Robot Command & Warehousing\n"
			"- You begin with 3 robot command slots. Build Robot Command Centers to expand active capacity.\n"
			"- Non-robot factory outputs (Trucks, Clothing, Medicine, Maintenance Parts) require an operational Warehouse with open capacity.\n"
			"- When robot command capacity is full, finished robots store inside a Warehouse and auto-deploy when a slot frees up."
		},
		HelpTopic{
			"COLONY HANDBOOK",
			"Research & Upgrades",
			"## Labs & Tech Tree\n"
			"- Start with underground Standard Laboratories. Research Theoretical Physics (Xeno Electronics -> Theoretical Physics) to unlock surface Hot Laboratories.\n"
			"- You can research 1 Standard topic and 1 Hot topic concurrently. Building extra labs stacks research points per turn and speeds up completion!\n"
			"- Open Reports (F1) and select the Research tab to choose active topics across all 6 branches and inspect live pts/t output.\n"
			"- Mid- and late-game structures (Hot Lab, Medical Center, Recreation Center, Nursery, University, Commercial, Fusion Reactor, Solar Receiver, Mass Driver) unlock through research.\n"
			"- Prerequisite lines show each required tech's branch in parentheses so cross-branch paths are easy to follow.\n"
			"\n"
			"## Automatic Colony Bonuses\n"
			"- Completed techs apply automatically: lower maintenance, better recycling, reduced decay and breakdown risk, cheaper structures, and morale or fertility boosts.\n"
			"- Mk II upgrades expand Comm Tower range, Solar and Smelter output, Robot Command capacity, and Lab or Factory throughput."
		},
		HelpTopic{
			"COLONY HANDBOOK",
			"Space Program & Mass Driver",
			"## Path to Colony Victory\n"
			"Complete the multi-era Space Program across all 6 research branches:\n"
			"- Unlock the Hot Laboratory, then advance Physics, Material Science, Planetary Science, CS & Engineering, Health, and Astronomy to research Electromagnetic Mass Driver.\n"
			"- Construct and power both a surface Mass Driver and a Fusion Reactor.\n"
			"- Research each satellite's tech (Transponder Arrays, Orbital Mechanics, Autonomous Surveyor Platform) and launch all 3 satellite types from Space Ports.\n"
			"- Research Orbital Colony Architecture and grow your colony to 75+ colonists.\n"
			"\n"
			"## Orbital Satellites\n"
			"- Commsat (Transponder Arrays): Global planetary communications across the entire map.\n"
			"- Solar PowerSat (Orbital Mechanics): +250 energy each (+500 per operational Receiver Array, up to 4 sats).\n"
			"- Survey Satellite (Autonomous Surveyor Platform): +2 colony morale each (capped at +6).\n"
			"\n"
			"! With all 3 satellite types in orbit, Fusion Reactor online, Orbital Colony Architecture researched, and 75+ population, fire the Orbital Colony Payload to achieve Colony Victory."
		},
		HelpTopic{
			"ABOUT & CREDITS",
			"About OutpostHD",
			"## Original Project & Team\n"
			"OutpostHD is created and maintained by Leeor Dicker and the Outpost Universe team.\n"
			"Copyright (c) 2015-2020 Leeor Dicker and Outpost Universe contributors.\n"
			"Distributed under the BSD 3-Clause License.\n"
			"- Official GitHub: https://github.com/OutpostUniverse/OPHD\n"
			"- Outpost Universe Community: https://outpost2.net\n"
			"\n"
			"## NAS2D Game Engine\n"
			"Copyright (c) 2008-2017 LairWorks Entertainment.\n"
			"Distributed under the zlib License.\n"
			"\n"
			"## Inspiration\n"
			"Inspired by Sierra On-Line's classic colony strategy game Outpost (1994).\n"
			"\n"
			"## Unofficial Community Web Fork\n"
			"OutpostHD Web Edition (v0.8.10-web.103) is an unofficial community web fork built on upstream OutpostHD v0.8.10.\n"
			"- Web Edition GitHub: https://github.com/dave-9000ish/OPHD-web\n"
			"Please support and follow the upstream OutpostHD project on GitHub."
		},
	};


	struct StructureRef
	{
		StructureID id;
		const char* placement;
		const char* unlockTech;
		const char* guideImage;
		const char* overview;
		const char* tips;
	};

	constexpr std::array StructureCatalogRefs{
		// Surface structures
		StructureRef{StructureID::CommandCenter, "SURFACE", "Deployed by SEED Lander", "command_center.png", "Core nerve center of your colony. Houses temporary rations, minimal refined ore storage (62 each), and initial robot command (3 slots).", "Build Storage Tanks before salvaging spent landers. Keep connected via Tubes to all active colony buildings."},
		StructureRef{StructureID::SeedPower, "SURFACE", "Deployed by SEED Lander", "seed_power.png", "Starter power module deployed on the NW corner of the SEED cluster (+50 energy, zero workers required).", "Lasts ~150 turns. Build Solar Panel Arrays or advanced generators before it ages out."},
		StructureRef{StructureID::SeedFactory, "SURFACE", "Deployed by SEED Lander", "seed_factory.png", "Compact starter factory on the SW corner of the SEED cluster. Manufactures field Robots and Haul Trucks.", "Requires 2 workers (activates once colonists land) and expires at ~150 turns. Replace with a permanent Surface Factory before then."},
		StructureRef{StructureID::SeedSmelter, "SURFACE", "Deployed by SEED Lander", "seed_smelter.png", "Compact starter smelter on the SE corner of the SEED cluster (250 raw / 125 refined storage).", "Requires 2 workers (activates once colonists land) and expires at ~150 turns. Keep adjacent surface tiles clear for haul trucks and build a permanent Smelter before turn ~150."},
		StructureRef{StructureID::Agridome, "SURFACE", "Available at Start", "agridome.png", "Produces fresh food (+10/turn) and stores up to 1,000 rations. Keeps colonists fed and boosts confidence that the colony will not starve.", "Build extra domes before landing large waves of colonists. Surplus food automatically backs up to Command Centers."},
		StructureRef{StructureID::Chap, "SURFACE", "Available at Start", "chap.png", "Closed Habitat Atmospheric Production supplies breathable air and life support to all Tube-connected structures.", "Without an operational CHAP, connected buildings shut down. Keep power surplus high to avoid life-support blackouts."},
		StructureRef{StructureID::CommTower, "SURFACE", "Available at Start", "comm_tower.png", "Extends remote telemetry range for field robots (RoboMiners, RoboDiggers, RoboDozers) beyond the Command Center.", "Build chains of towers toward distant ore veins. Research Communications upgrades or launch a Commsat for global range."},
		StructureRef{StructureID::Smelter, "SURFACE", "Available at Start", "smelter.png", "Refines raw ore hauled by Trucks from Mine Facilities into Common Metals, Common Minerals, Rare Metals, and Rare Minerals.", "Keep adjacent surface tiles clear of Tubes and buildings so Trucks can reach it. Replace your aging SEED Smelter before turn ~150."},
		StructureRef{StructureID::SolarPanel1, "SURFACE", "Available at Start", "solar_panel.png", "Generates clean baseline electricity from sunlight with zero workers required.", "Low upkeep early power. Photovoltaic Cells and Solar Physics research permanently boost solar panel output."},
		StructureRef{StructureID::StorageTanks, "SURFACE", "Available at Start", "storage_tanks.png", "High-capacity tanks storing refined Metals and Minerals for construction and factory production.", "Always build Storage Tanks before bulldozing spent landers so salvage is not wasted above the Command Center's 62-unit cap."},
		StructureRef{StructureID::Warehouse, "SURFACE", "Available at Start", "warehouse.png", "Stores manufactured goods (Trucks, Clothing, Medicine, Maintenance Parts) and overflow Robots when Command Capacity is full.", "Factories producing non-robot items pause without an operational Warehouse that has free space."},
		StructureRef{StructureID::SurfaceFactory, "SURFACE", "Available at Start", "surface_factory.png", "Manufactures field Robots (Dozer, Digger, Miner) and Trucks using refined metals and minerals.", "Use the new Always On vs Set Count (x1-x99) mode so you do not flood your colony with unwanted robots."},
		StructureRef{StructureID::RobotCommand, "SURFACE", "Available at Start", "robot_command.png", "Centralized robot control hub adding +10 active Robot Command capacity above your base 3 slots.", "Only build extra centers once you plan to operate more than 3 robots (or 13 with one center). Research boosts capacity per center."},
		StructureRef{StructureID::MaintenanceFacility, "SURFACE", "Available at Start", "maintenance.png", "Houses repair crews who consume Maintenance Parts to restore damaged or aging structures.", "Inspect a Maintenance Facility directly to adjust crew size (1-10) using the - Crew / + Crew buttons."},
		StructureRef{StructureID::SurfacePolice, "SURFACE", "Available at Start", "police_surface.png", "Reduces crime in nearby surface structures to keep morale steady and prevent sabotage.", "Toggle the Police overlay (bottom-right star icon) to check coverage radius."},
		StructureRef{StructureID::Road, "SURFACE", "Available at Start", "road.png", "Paved surface lanes that allow Ore Haul Trucks to move faster between Mines and Smelters.", "Lay straight road runs linking busy Mine Facilities directly to your primary Smelter."},
		StructureRef{StructureID::HotLaboratory, "SURFACE", "Tech: Theoretical Physics", "hot_lab.png", "Dedicated high-energy research facility for hazardous experiments (Hot research topics).", "Unlocks via Standard Lab research (Xeno Electronics -> Theoretical Physics). Additional Hot Labs stack Hot pts/turn."},
		StructureRef{StructureID::Recycling, "SURFACE", "Available at Start", "recycling.png", "Processes colony biowaste overflow from Residences and supports cleaner long-term colony growth.", "Research Closed-Loop Waste Reclamation so active Recycling Facilities reclaim +1 CM & +1 CN/t."},
		StructureRef{StructureID::FusionReactor, "SURFACE", "Tech: Fusion Reactor", "fusion_reactor.png", "Endgame high-output power plant using magnetically confined plasma to drive late-game industry.", "Required to be operational before firing the final Orbital Colony Payload."},
		StructureRef{StructureID::SolarPlant, "SURFACE", "Tech: Orbital Mechanics", "solar_plant.png", "Solar Powersat Receiver Array (rectenna) that harvests microwave power beamed from Solar PowerSats in orbit.", "Each operational array adds +500 energy per Solar PowerSat in orbit (up to 4 satellites)."},
		StructureRef{StructureID::MassDriver, "SURFACE", "Tech: Electromagnetic Mass Driver", "mass_driver.png", "Electromagnetic rail launcher that accelerates satellites and the final Orbital Colony Payload into orbit.", "Double-click the Mass Driver (or open Reports -> Space Ports) to launch satellites and track victory requirements."},
		StructureRef{StructureID::AtmosphereProcessor, "SURFACE", "Tech: Atmospheric Engineering", "atmosphere_processor.png", "Extracts subsurface volatiles and releases greenhouse compounds to raise pressure, water, and O2 across the planet.", "Open Reports -> Planetary -> Terraforming to monitor progress, launch Orbital Mirrors/Sunshades, and reach a Shirt-Sleeve World."},
		// Underground structures
		StructureRef{StructureID::AirShaft, "UNDERGROUND", "Dug by RoboDigger", "air_shaft.png", "Vertical shaft connecting the surface to underground levels (1-4) and carrying power, air, and Tube access.", "Click an Air Shaft to descend (Shift + click to ascend). Dig deeper levels for extra space and ore."},
		StructureRef{StructureID::Residence, "UNDERGROUND", "Available at Start", "residence.png", "Sheltered underground housing for colonists. Supports growth and protects inhabitants from solar storms.", "Keep residential capacity above population to avoid crowding penalties and morale loss."},
		StructureRef{StructureID::UndergroundFactory, "UNDERGROUND", "Available at Start", "ug_factory.png", "Produces colony consumer goods: Clothing, Toys, Electronics, Sporting Goods, and Medicine.", "Medicine lowers mortality and softens plagues. Supplying 2+ distinct luxury types unlocks a Luxury Variety morale bonus."},
		StructureRef{StructureID::Laboratory, "UNDERGROUND", "Available at Start", "laboratory.png", "Standard research laboratory generating Standard research points each turn (3 scientists).", "Runs concurrently with Hot Labs! Building more Standard Labs stacks pts/turn so techs finish much faster."},
		StructureRef{StructureID::Park, "UNDERGROUND", "Available at Start", "park.png", "Open green space and reservoir providing a steady passive morale boost to underground colonists.", "Low cost and reliable morale stabilizer during early colony expansion."},
		StructureRef{StructureID::UndergroundPolice, "UNDERGROUND", "Available at Start", "police_ug.png", "Maintains order across nearby underground caverns and suppresses crime.", "Place centrally among Residences, Commercial Districts, and Underground Factories."},
		StructureRef{StructureID::RedLightDistrict, "UNDERGROUND", "Available at Start", "red_light.png", "Entertainment district providing a morale boost at the trade-off of higher local crime.", "Pair with a nearby Police station to keep crime penalties under control."},
		StructureRef{StructureID::RecreationCenter, "UNDERGROUND", "Tech: Environmental Psychology", "rec_center.png", "High-quality recreational facility giving a strong, clean morale boost with low drawbacks.", "Ideal for sustaining morale above 700+ as your population approaches 75+."},
		StructureRef{StructureID::Nursery, "UNDERGROUND", "Tech: Centralized Pediatrics", "nursery.png", "Supports childcare and raises colony birth rate and long-term population growth.", "Unlocks early in Health & Wellness; great for reaching the 75+ victory population target."},
		StructureRef{StructureID::MedicalCenter, "UNDERGROUND", "Tech: Pharmacology", "medical.png", "Reduces colonist mortality and cushions health crises and outbreak events.", "Pairs well with Nano-Immunology to keep your workforce healthy."},
		StructureRef{StructureID::University, "UNDERGROUND", "Tech: Systems Analysis", "university.png", "Trains students into scientists (scaling across up to 3 campuses) and automatically upskills surplus idle workers into scientists while preserving a worker buffer.", "Costs only 2 Scientists to staff. Essential before expanding Laboratories, Hot Labs, Fusion Reactors, and a Mass Driver."},
		StructureRef{StructureID::Commercial, "UNDERGROUND", "Tech: Administration Facility", "commercial.png", "Consumes luxury goods (Clothing, Toys, Electronics, Sporting Goods) from Warehouses to boost colony morale.", "Diversify Underground Factories across 2+ luxury types for Luxury Variety, Family Welfare (Toys), and Recreation (Sporting Goods) bonuses."},
	};


	std::vector<std::string> wrapText(const NAS2D::Font& font, std::string_view text, int maxWidth)
	{
		std::vector<std::string> lines;
		if (text.empty())
		{
			return lines;
		}
		std::istringstream stream{std::string{text}};
		std::string word;
		std::string current;
		while (stream >> word)
		{
			const std::string candidate = current.empty() ? word : (current + " " + word);
			if (!current.empty() && font.width(candidate) > maxWidth)
			{
				lines.push_back(std::move(current));
				current = std::move(word);
			}
			else
			{
				current = candidate;
			}
		}
		if (!current.empty())
		{
			lines.push_back(std::move(current));
		}
		return lines;
	}
}


HelpDialog::HelpDialog() :
	Window{"OutpostHD - Colony Guide & Structure Details"},
	btnGuideTab{"Colony Guide", {119, 24}, {this, &HelpDialog::onGuideTab}},
	btnStructuresTab{"Structures", {119, 24}, {this, &HelpDialog::onStructuresTab}},
	lstTopics{{this, &HelpDialog::onTopicSelected}},
	lstStructures{{this, &HelpDialog::onStructureSelected}},
	btnOpenUpstream{"Original Project (GitHub)", {196, 26}, {this, &HelpDialog::onOpenUpstream}},
	btnClose{"Close", {84, 26}, {this, &HelpDialog::onClose}}
{
	size({940, 580});

	btnGuideTab.type(Button::Type::Toggle);
	btnStructuresTab.type(Button::Type::Toggle);
	btnGuideTab.toggle(true);
	add(btnGuideTab, {12, sWindowTitleBarHeight + 10});
	add(btnStructuresTab, {137, sWindowTitleBarHeight + 10});

	const int listY = sWindowTitleBarHeight + 40;
	const int listH = mRect.size.y - listY - 12;
	lstTopics.size({244, listH});
	for (std::size_t i = 0; i < HelpTopics.size(); ++i)
	{
		lstTopics.add(HelpTopics[i].title, static_cast<int>(i));
	}
	add(lstTopics, {12, listY});

	lstStructures.size({244, listH});
	if (StructureCatalog::count() > 0)
	{
		for (std::size_t i = 0; i < StructureCatalogRefs.size(); ++i)
		{
			const auto& ref = StructureCatalogRefs[i];
			const bool isUg = std::string_view{ref.placement} == "UNDERGROUND";
			const std::string label = (isUg ? "[U] " : "[S] ") + StructureCatalog::getType(ref.id).name;
			lstStructures.add(label, static_cast<int>(i));
		}
	}
	add(lstStructures, {12, listY});

	add(btnOpenUpstream, {lstTopics.size().x + 22, mRect.size.y - btnClose.size().y - 10});
	add(btnClose, {mRect.size.x - btnClose.size().x - 12, mRect.size.y - btnClose.size().y - 10});

	anchored(true);
	lstTopics.selectedIndex(0);
	if (!lstStructures.isEmpty())
	{
		lstStructures.selectedIndex(0);
	}
	applyMode();

	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.keyDown().connect({this, &HelpDialog::onKeyDown});
	eventHandler.mouseWheel().connect({this, &HelpDialog::onMouseWheel});
}


HelpDialog::~HelpDialog()
{
	auto& eventHandler = NAS2D::Utility<NAS2D::EventHandler>::get();
	eventHandler.keyDown().disconnect({this, &HelpDialog::onKeyDown});
	eventHandler.mouseWheel().disconnect({this, &HelpDialog::onMouseWheel});
}


NAS2D::Rectangle<int> HelpDialog::contentCardRect() const
{
	const auto origin = position();
	const int x = origin.x + lstTopics.size().x + 22;
	const int y = origin.y + sWindowTitleBarHeight + 10;
	const int w = mRect.size.x - lstTopics.size().x - 34;
	const int h = mRect.size.y - sWindowTitleBarHeight - btnClose.size().y - 28;
	return {{x, y}, {w, h}};
}


void HelpDialog::onVisibilityChange(bool visible)
{
	Window::onVisibilityChange(visible);
	if (visible)
	{
		applyMode();
	}
}


void HelpDialog::applyMode()
{
	const bool isGuide = (mMode == Mode::Guide);
	btnGuideTab.toggle(isGuide);
	btnStructuresTab.toggle(!isGuide);
	lstTopics.visible(isGuide);
	lstStructures.visible(!isGuide);
	mScrollOffset = 0;
	updateActionButtons();
}


void HelpDialog::updateActionButtons()
{
	const bool isAboutTopic = (mMode == Mode::Guide) &&
		lstTopics.isItemSelected() &&
		(lstTopics.selectedIndex() == HelpTopics.size() - 1);
	btnOpenUpstream.visible(isAboutTopic);
}


void HelpDialog::onGuideTab()
{
	mMode = Mode::Guide;
	applyMode();
}


void HelpDialog::onStructuresTab()
{
	mMode = Mode::Structures;
	applyMode();
}


void HelpDialog::showTopic(std::size_t index)
{
	mMode = Mode::Guide;
	applyMode();
	if (index < HelpTopics.size())
	{
		lstTopics.selectedIndex(index);
		onTopicSelected();
	}
	show();
}


void HelpDialog::showAbout()
{
	showTopic(HelpTopics.size() - 1);
}


void HelpDialog::onKeyDown(NAS2D::KeyCode key, NAS2D::KeyModifier /*mod*/, bool /*repeat*/)
{
	if (!visible())
	{
		return;
	}

	if (key == NAS2D::KeyCode::Escape || key == NAS2D::KeyCode::H)
	{
		onClose();
	}
}


void HelpDialog::onMouseWheel(NAS2D::Vector<int> scrollAmount)
{
	if (!visible() || mMode != Mode::Guide || mMaxScrollOffset <= 0)
	{
		return;
	}

	if (scrollAmount.y > 0)
	{
		mScrollOffset = std::max(0, mScrollOffset - 36);
	}
	else if (scrollAmount.y < 0)
	{
		mScrollOffset = std::min(mMaxScrollOffset, mScrollOffset + 36);
	}
}


void HelpDialog::onTopicSelected()
{
	mScrollOffset = 0;
	updateActionButtons();
}


void HelpDialog::onStructureSelected()
{
}


void HelpDialog::onOpenUpstream()
{
	shellOpenPath("https://github.com/OutpostUniverse/OPHD");
}


void HelpDialog::onClose()
{
	hide();
}


void HelpDialog::drawClientArea(NAS2D::Renderer& renderer) const
{
	const auto card = contentCardRect();
	renderer.drawBoxFilled(card, NAS2D::Color{17, 23, 33});
	renderer.drawBox(card, NAS2D::Color{44, 58, 78});
	renderer.drawBoxFilled(NAS2D::Rectangle<int>{card.position, {card.size.x, 3}}, NAS2D::Color{64, 204, 236});

	if (mMode == Mode::Structures)
	{
		drawStructureCard(renderer, card);
	}
	else
	{
		drawGuideCard(renderer, card);
	}
}


void HelpDialog::drawStructureCard(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& card) const
{
	if (StructureCatalog::count() == 0)
	{
		return;
	}

	std::size_t idx = 0;
	const auto highlightIdx = lstStructures.highlightIndex();
	if (highlightIdx != ListBoxBase::NoSelection && highlightIdx < StructureCatalogRefs.size())
	{
		idx = highlightIdx;
	}
	else if (lstStructures.isItemSelected())
	{
		idx = static_cast<std::size_t>(lstStructures.selected().userData);
	}
	if (idx >= StructureCatalogRefs.size())
	{
		return;
	}

	const auto& ref = StructureCatalogRefs[idx];
	const auto& type = StructureCatalog::getType(ref.id);
	const auto& bodyFont = Control::getDefaultFont();
	const auto& boldFont = getFontBold();
	const auto& titleFont = getFontMediumBold();

	const bool isUg = std::string_view{ref.placement} == "UNDERGROUND";
	const NAS2D::Color placeColor = isUg ? NAS2D::Color{140, 175, 255} : NAS2D::Color{64, 204, 236};
	const bool isStarter = std::string_view{ref.unlockTech} == "Available at Start" || std::string_view{ref.unlockTech} == "Deployed by SEED Lander";

	// Top-left high-resolution structure showcase pedestal
	const NAS2D::Rectangle<int> pedestal{{card.position.x + 16, card.position.y + 16}, {216, 192}};
	renderer.drawBoxFilled(pedestal, NAS2D::Color{11, 16, 24});
	renderer.drawBox(pedestal, NAS2D::Color{44, 58, 78});

	bool drewShowcase = false;
	if (ref.guideImage && ref.guideImage[0] != '\0')
	{
		try
		{
			const auto& showcase = getImage(std::string{"ui/guide_structures/"} + ref.guideImage);
			const auto inner = pedestal.inset(1);
			const auto drawPos = inner.position + (inner.size - showcase.size()) / 2;
			renderer.clipRect(inner.to<float>());
			renderer.drawImage(showcase, drawPos);
			renderer.clipRectClear();
			drewShowcase = true;
		}
		catch (...)
		{
		}
	}

	if (!drewShowcase)
	{
		const std::string& spritePath = (isUg && !type.spritePathUnderground.empty()) ? type.spritePathUnderground : type.spritePath;
		if (!spritePath.empty())
		{
			try
			{
				NAS2D::Sprite sprite{getAnimationSet(spritePath), "operational"};
				const int spriteScale = (sprite.size().x >= 256) ? 2 : 1;
				const auto logicalSize = sprite.size() / spriteScale;
				const bool isTall = spritePath.find("mass_driver") != std::string::npos;
				const bool isFlat = logicalSize.y <= 64;
				const float scale = (!isTall && !isFlat) ? 1.55f : 1.15f;
				const int visualOffsetY = (!isTall && !isFlat) ? -14 : 0;
				const auto anchorOffset = (NAS2D::Point<int>{0, 0} - sprite.origin({0, 0})) / spriteScale;
				const auto topLeft = pedestal.position + (pedestal.size - logicalSize) / 2;
				renderer.clipRect(pedestal.inset(1).to<float>());
				if (scale > 1.01f || spriteScale > 1)
				{
					const auto screenSize = renderer.size().to<float>();
					const auto center = pedestal.center().to<float>();
					const float sf = static_cast<float>(spriteScale);
					renderer.setOrthoProjection({{(center.x - center.x / scale) * sf, (center.y - center.y / scale) * sf}, (screenSize / scale) * sf});
				}
				const auto drawPt = topLeft + anchorOffset + NAS2D::Vector<int>{0, visualOffsetY};
				sprite.draw({drawPt.x * spriteScale, drawPt.y * spriteScale});
				if (scale > 1.01f || spriteScale > 1)
				{
					renderer.setOrthoProjection({{0.0f, 0.0f}, renderer.size().to<float>()});
				}
				renderer.clipRectClear();
			}
			catch (...)
			{
			}
		}
	}

	// Title & badges
	const int infoX = pedestal.endPoint().x + 18;
	int y = card.position.y + 18;
	renderer.drawText(titleFont, type.name, NAS2D::Point<int>{infoX, y}, NAS2D::Color{240, 246, 252});
	y += titleFont.height() + 6;
	renderer.drawText(boldFont, std::string{ref.placement} + "   |   " + ref.unlockTech, NAS2D::Point<int>{infoX, y}, isStarter ? placeColor : NAS2D::Color{242, 188, 78});
	y += boldFont.height() + 10;

	// Live stats grid
	const std::string costLine = "Build Cost: CM " + std::to_string(type.buildCost.resources[0]) +
		"  CN " + std::to_string(type.buildCost.resources[1]) +
		"  RM " + std::to_string(type.buildCost.resources[2]) +
		"  RN " + std::to_string(type.buildCost.resources[3]);
	renderer.drawText(bodyFont, costLine, NAS2D::Point<int>{infoX, y}, NAS2D::Color{215, 228, 242});
	y += bodyFont.height() + 4;

	if (!type.operationalCost.isEmpty())
	{
		std::string upkeepLine = "Upkeep/Turn:";
		const char* tags[4] = {"CM", "CN", "RM", "RN"};
		for (std::size_t i = 0; i < 4; ++i)
		{
			if (type.operationalCost.resources[i] > 0)
			{
				upkeepLine += " " + std::to_string(type.operationalCost.resources[i]) + " " + tags[i];
			}
		}
		renderer.drawText(bodyFont, upkeepLine, NAS2D::Point<int>{infoX, y}, NAS2D::Color{242, 188, 78});
		y += bodyFont.height() + 4;
	}

	std::string powerStaff = (type.energyProduced > 0)
		? ("Power: +" + std::to_string(type.energyProduced))
		: ("Power: -" + std::to_string(type.energyRequired));
	powerStaff += "   |   Workers: " + std::to_string(type.populationRequirements.workers);
	if (type.populationRequirements.scientists > 0)
	{
		powerStaff += "   Scientists: " + std::to_string(type.populationRequirements.scientists);
	}
	renderer.drawText(bodyFont, powerStaff, NAS2D::Point<int>{infoX, y}, NAS2D::Color{185, 205, 224});
	y += bodyFont.height() + 4;

	std::string timing = "Build Time: " + std::to_string(type.turnsToBuild) + " turns";
	if (type.maxAge > 0)
	{
		timing += "   |   Max Age: " + std::to_string(type.maxAge) + " turns";
	}
	renderer.drawText(bodyFont, timing, NAS2D::Point<int>{infoX, y}, NAS2D::Color{155, 175, 196});
	y += bodyFont.height() + 4;

	std::string special;
	if (type.robotCommandCapacity > 0) { special = "Robot Command: +" + std::to_string(type.robotCommandCapacity) + " slots"; }
	else if (type.foodProduced > 0) { special = "Food: +" + std::to_string(type.foodProduced) + "/t  |  Storage: " + std::to_string(type.foodStorageCapacity); }
	else if (type.residentialCapacity > 0) { special = "Housing: " + std::to_string(type.residentialCapacity) + " colonists"; }
	else if (type.commRange > 0) { special = "Comm Range: " + std::to_string(type.commRange) + " tiles"; }
	else if (type.oreStorageCapacity > 0) { special = "Refined Storage: " + std::to_string(type.oreStorageCapacity) + " each"; }
	else if (type.bioWasteProcessingCapacity > 0) { special = "Waste Processing: " + std::to_string(type.bioWasteProcessingCapacity) + "/t"; }
	else if (ref.id == StructureID::Laboratory) { special = "Research: +3 Std pts/t (stacks per lab)"; }
	else if (ref.id == StructureID::HotLaboratory) { special = "Research: +3 Hot pts/t (stacks per lab)"; }
	if (!special.empty())
	{
		renderer.drawText(boldFont, special, NAS2D::Point<int>{infoX, y}, NAS2D::Color{82, 224, 146});
		y += boldFont.height() + 4;
	}

	// Divider & overview + tips
	const int divY = std::max(pedestal.endPoint().y + 18, y + 8);
	renderer.drawLine(NAS2D::Point<int>{card.position.x + 16, divY}, NAS2D::Point<int>{card.endPoint().x - 16, divY}, NAS2D::Color{42, 56, 76});

	int textY = divY + 14;
	const int textX = card.position.x + 18;
	const int maxW = card.size.x - 36;
	renderer.drawText(boldFont, "OVERVIEW", NAS2D::Point<int>{textX, textY}, NAS2D::Color{64, 204, 236});
	textY += boldFont.height() + 6;
	for (const auto& line : wrapText(bodyFont, ref.overview, maxW))
	{
		renderer.drawText(bodyFont, line, NAS2D::Point<int>{textX, textY}, NAS2D::Color{224, 234, 244});
		textY += bodyFont.height() + 5;
	}

	textY += 12;
	renderer.drawText(boldFont, "COLONIST TIPS", NAS2D::Point<int>{textX, textY}, NAS2D::Color{242, 188, 78});
	textY += boldFont.height() + 6;
	for (const auto& line : wrapText(bodyFont, ref.tips, maxW))
	{
		renderer.drawText(bodyFont, line, NAS2D::Point<int>{textX, textY}, NAS2D::Color{245, 224, 175});
		textY += bodyFont.height() + 5;
	}

	// Footer hint
	renderer.drawText(bodyFont, "Hover any structure on the left to preview details instantly.", NAS2D::Point<int>{textX, card.endPoint().y - bodyFont.height() - 10}, NAS2D::Color{115, 134, 156});
}


void HelpDialog::drawGuideCard(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& card) const
{

	if (!lstTopics.isItemSelected())
	{
		mMaxScrollOffset = 0;
		return;
	}

	const auto index = static_cast<std::size_t>(lstTopics.selected().userData);
	if (index >= HelpTopics.size())
	{
		mMaxScrollOffset = 0;
		return;
	}

	const auto& topic = HelpTopics[index];
	const auto& bodyFont = Control::getDefaultFont();
	const auto& boldFont = getFontBold();
	const auto& titleFont = getFontMediumBold();

	// Header band
	const int padX = 18;
	renderer.drawText(boldFont, topic.kicker, NAS2D::Point<int>{card.position.x + padX, card.position.y + 12}, NAS2D::Color{64, 204, 236});
	renderer.drawText(titleFont, topic.title, NAS2D::Point<int>{card.position.x + padX, card.position.y + 28}, NAS2D::Color{240, 246, 252});
	const int dividerY = card.position.y + 56;
	renderer.drawLine(
		NAS2D::Point<int>{card.position.x + padX, dividerY},
		NAS2D::Point<int>{card.endPoint().x - padX, dividerY},
		NAS2D::Color{42, 56, 76}
	);

	// Body region
	const NAS2D::Rectangle<int> bodyRect{
		{card.position.x + 1, dividerY + 8},
		{card.size.x - 2, card.endPoint().y - dividerY - 14}
	};

	const int textX = card.position.x + padX;
	const int maxLineW = card.size.x - padX * 2 - 8;

	// Parse semantic lines and calculate total height first for scrollbar accuracy
	struct RenderLine
	{
		enum class Kind { Heading, Bullet, Tip, Body, Gap };
		Kind kind;
		std::string text;
		bool firstOfItem;
	};
	std::vector<RenderLine> renderLines;

	std::istringstream stream{std::string{topic.body}};
	std::string raw;
	while (std::getline(stream, raw))
	{
		if (raw.empty())
		{
			renderLines.push_back({RenderLine::Kind::Gap, {}, false});
		}
		else if (raw.starts_with("## "))
		{
			renderLines.push_back({RenderLine::Kind::Heading, raw.substr(3), true});
		}
		else if (raw.starts_with("- "))
		{
			const auto wrapped = wrapText(bodyFont, raw.substr(2), maxLineW - 14);
			for (std::size_t i = 0; i < wrapped.size(); ++i)
			{
				renderLines.push_back({RenderLine::Kind::Bullet, wrapped[i], i == 0});
			}
		}
		else if (raw.starts_with("! "))
		{
			const auto wrapped = wrapText(bodyFont, raw.substr(2), maxLineW - 14);
			for (std::size_t i = 0; i < wrapped.size(); ++i)
			{
				renderLines.push_back({RenderLine::Kind::Tip, wrapped[i], i == 0});
			}
		}
		else
		{
			const auto wrapped = wrapText(bodyFont, raw, maxLineW);
			for (std::size_t i = 0; i < wrapped.size(); ++i)
			{
				renderLines.push_back({RenderLine::Kind::Body, wrapped[i], i == 0});
			}
		}
	}

	const int bodyLineH = bodyFont.height() + 5;
	const int headingLineH = boldFont.height() + 7;
	int contentHeight = 0;
	for (const auto& line : renderLines)
	{
		if (line.kind == RenderLine::Kind::Gap) { contentHeight += 8; }
		else if (line.kind == RenderLine::Kind::Heading) { contentHeight += headingLineH; }
		else { contentHeight += bodyLineH; }
	}

	mMaxScrollOffset = std::max(0, contentHeight - bodyRect.size.y);
	const int scrollY = std::clamp(mScrollOffset, 0, mMaxScrollOffset);

	renderer.clipRect(bodyRect.to<float>());
	int y = bodyRect.position.y + 2 - scrollY;
	for (const auto& line : renderLines)
	{
		if (line.kind == RenderLine::Kind::Gap)
		{
			y += 8;
			continue;
		}
		if (line.kind == RenderLine::Kind::Heading)
		{
			renderer.drawText(boldFont, line.text, NAS2D::Point<int>{textX, y}, NAS2D::Color{64, 204, 236});
			y += headingLineH;
		}
		else if (line.kind == RenderLine::Kind::Bullet)
		{
			if (line.firstOfItem)
			{
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{textX + 2, y + bodyFont.height() / 2 - 2}, {4, 4}}, NAS2D::Color{82, 224, 146});
			}
			renderer.drawText(bodyFont, line.text, NAS2D::Point<int>{textX + 14, y}, NAS2D::Color{224, 234, 244});
			y += bodyLineH;
		}
		else if (line.kind == RenderLine::Kind::Tip)
		{
			if (line.firstOfItem)
			{
				renderer.drawBoxFilled(NAS2D::Rectangle<int>{{textX + 2, y + bodyFont.height() / 2 - 3}, {4, 6}}, NAS2D::Color{242, 188, 78});
			}
			renderer.drawText(bodyFont, line.text, NAS2D::Point<int>{textX + 14, y}, NAS2D::Color{245, 224, 175});
			y += bodyLineH;
		}
		else
		{
			renderer.drawText(bodyFont, line.text, NAS2D::Point<int>{textX, y}, NAS2D::Color{192, 206, 224});
			y += bodyLineH;
		}
	}
	renderer.clipRectClear();

	// Subtle scrollbar when content overflows
	if (mMaxScrollOffset > 0)
	{
		const int trackX = card.endPoint().x - 8;
		const int trackY = bodyRect.position.y;
		const int trackH = bodyRect.size.y;
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{trackX, trackY}, {4, trackH}}, NAS2D::Color{26, 34, 46});
		const int thumbH = std::max(28, trackH * bodyRect.size.y / contentHeight);
		const int thumbY = trackY + (trackH - thumbH) * scrollY / mMaxScrollOffset;
		renderer.drawBoxFilled(NAS2D::Rectangle<int>{{trackX, thumbY}, {4, thumbH}}, NAS2D::Color{64, 204, 236});
	}
}
