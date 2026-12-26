#include "HelpDialog.h"

#include "../CacheFont.h"
#include "../Constants/UiConstants.h"

#include <NAS2D/EnumKeyCode.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Utility.h>

#include <array>
#include <string>


namespace
{
	struct HelpTopic
	{
		const char* title;
		const char* body;
	};

	constexpr std::array HelpTopics{
		HelpTopic{
			"Getting Started",
			"1. Place the SEED Lander on a flat surface tile near an ore deposit.\n"
			"   Keep at least 4 tiles from the map edges and leave adjacent tiles clear.\n\n"
			"2. Click the Next Turn button (or press Enter) to deploy your initial\n"
			"   colony: Command Center, SEED Power, SEED Factory, and SEED Smelter.\n\n"
			"3. Deploy your RoboMiner onto a nearby ore deposit inside Comm Range\n"
			"   (light blue circle on the minimap) to start producing ore.\n\n"
			"4. Land your Cargo and Colonist Landers before the colony ship de-orbits.\n"
			"   Watch the 'Orbit: N turns' countdown next to the turn counter.\n\n"
			"5. Survival tips (early balance is unforgiving):\n"
			"   - Land near 2-3 ore deposits so you can scale mining early.\n"
			"   - Hold off on building a 2nd Smelter until around turn 150.\n"
			"   - Build Storage Tanks BEFORE bulldozing Landers! Your Command Center\n"
			"     only holds 62 of each resource, so excess salvage is lost."
		},
		HelpTopic{
			"Pre-Lander Checklist",
			"Before deploying your Colonist Landers from orbit, verify these items:\n\n"
			"- CHAP Facility: Operational and connected to your Command Center.\n"
			"- Power Margin: Positive surplus energy before adding new buildings.\n"
			"- Food Production: At least 1 operational Agricultural Dome.\n"
			"- Housing: Dig an Air Shaft down, excavate a cavern, and build at\n"
			"  least 1 Underground Residence connected by Tubes.\n"
			"- Storage Tanks: Build before bulldozing spent landers (CC cap is 62).\n"
			"- Warehouse: Needed to hold Trucks, Clothing, Medicine, Maintenance\n"
			"  Parts, and overflow Robots from your factories.\n\n"
			"Watch the 'Orbit: N turns' counter in the top-right bar so you land\n"
			"all Colonist and Cargo Landers before the colony ship de-orbits."
		},
		HelpTopic{
			"Mining & Minerals",
			"Note: The old red 'Not Implemented' icon on the Mine window was only a\n"
			"placeholder portrait. Mining IS implemented!\n\n"
			"How the ore chain works:\n"
			"- Deploy a RoboMiner onto a surface ore deposit inside Comm Range to\n"
			"  build a Mine Facility.\n"
			"- Trucks automatically haul raw ore from each Mine Facility to the\n"
			"  nearest operational Smelter (or SEED Smelter).\n"
			"- Trucks REQUIRE an unobstructed surface path! Do NOT surround your\n"
			"  SEED Smelter with tubes, buildings, landers, or robots.\n"
			"- Toggle the Truck Route overlay (2nd icon on the bottom-right column)\n"
			"  to verify an active haul route exists between your mine and smelter.\n"
			"- If a mine has no route, its internal raw-ore buffer fills up and it\n"
			"  switches to Idle (Storage Full) even with hundreds of ore remaining.\n"
			"- Smelters refine 20 raw ore at a time into Common/Rare Metals and\n"
			"  Minerals, which transfer automatically to Storage Tanks (or the CC).\n\n"
			"Scaling up:\n"
			"- Build Roads along haul paths to speed up truck trips.\n"
			"- Manufacture extra Trucks in a Factory, store them in an operational\n"
			"  Warehouse, then click 'Add Truck' in the Mine Operations window.\n"
			"- When a mine depth runs dry, click 'Dig New Level' to go deeper."
		},
		HelpTopic{
			"Power, Food & CHAP",
			"- CHAP Facility: Provides air and life support required by most colony\n"
			"  structures. Without an operational CHAP, connected buildings disable.\n\n"
			"- Power: Solar Panel Arrays and SEED Power supply surface energy; build\n"
			"  more power before expanding. Research unlocks the Fusion Reactor.\n\n"
			"- Food: Agricultural Domes produce and store food for your colonists.\n"
			"  Food is transferred to Command Centers as backup storage.\n\n"
			"- Residential & Morale: Build Residences underground (connected by Air\n"
			"  Shafts and Tubes). Parks, Recreation Centers, Commercial buildings,\n"
			"  and research bonuses keep morale high and drive population growth."
		},
		HelpTopic{
			"Robots & Factories",
			"- RoboDozer: Clears/bulldozes rough terrain and demolishes structures or\n"
			"  exhausted mines to reclaim materials.\n"
			"- RoboDigger: Excavates underground caverns and digs Air Shafts down.\n"
			"- RoboMiner: Builds a Mine Facility on a surface ore deposit (consumed).\n\n"
			"Robot Command & Warehouses:\n"
			"- You start with 3 robot command slots. Build Robot Command Centers\n"
			"  to command more active robots.\n"
			"- Finished non-robot products (Trucks, Clothing, Medicine) require an\n"
			"  operational Warehouse with free space.\n"
			"- If Robot Command capacity is full when a robot finishes, it is now\n"
			"  moved to an operational Warehouse and auto-deployed when slots open."
		},
		HelpTopic{
			"Research & Upgrades",
			"- Build a Laboratory (underground) for Standard research and a Hot\n"
			"  Laboratory (surface) for Hot research.\n"
			"- Open Reports (F1) -> Research tab to pick active topics.\n"
			"- Use the All / Available / Completed filter buttons to browse the\n"
			"  full tech tree, see prerequisites ([Done]/[Needed]), and inspect\n"
			"  each topic's exact Effects before researching.\n"
			"- Researched modifiers (maintenance cost, recycling return, decay,\n"
			"  breakdown risk, build cost, morale, fertility, mortality) and Mk II\n"
			"  upgrades (Comm Tower range, Solar/Smelter output, Robot Command\n"
			"  capacity, Lab/Factory speed) apply automatically across your colony."
		},
		HelpTopic{
			"Controls & Shortcuts",
			"Camera & Depth:\n"
			"- Click & Drag (LMB / RMB / MMB / Touch): Pan the map directly\n"
			"- Mouse Wheel over map: Change depth (Surface <-> Underground 1-4)\n"
			"- W / A / S / D or Arrow keys: Pan map (hold Shift to move 5 tiles)\n"
			"- C (or CC [C] HUD button): Jump to Command Center / Seed Lander\n"
			"- 0: Surface   1-4: Underground levels 1-4\n"
			"- Page Up / Page Down: Move up/down one depth level\n"
			"- Home / End: Jump to surface / max depth\n"
			"- Left-click an Air Shaft: Jump to connected level (Shift+click = up)\n\n"
			"Actions & Windows:\n"
			"- Enter: End turn (auto-saves to autosave.xml if enabled in config.xml)\n"
			"- Right-click (or Middle-click): Inspect tile / structure / robot\n"
			"- Double-click a structure: Open its matching Report panel (or press F1)\n"
			"- Escape: Cancel placement / close windows\n"
			"- F1: Reports   F2: Save   F3: Load   F5: Quick-Save   F9: Quick-Load\n"
			"- O: Colony Objectives   H: Colony Guide & FAQ   C: Command Center\n"
			"- Tab: Cycle Idle/Disabled Facilities   N: Next Track   M: Mute Music"
		},
		HelpTopic{
			"Space Program & Mass Driver",
			"Achieve Colony Victory by completing the orbital Space Program:\n\n"
			"1. Research 'Orbital Mechanics' in a Standard Laboratory (Reports ->\n"
			"   Research). This unlocks the Mass Driver (Surface Spaceport) and\n"
			"   the Solar Powersat Receiver Array.\n\n"
			"2. Build and power a Mass Driver on the surface (requires 2 workers,\n"
			"   2 scientists, 40 energy, and 9 turns to construct).\n\n"
			"3. Open Reports (F1) -> Space Ports tab (or double-click your Mass\n"
			"   Driver) to launch orbital satellites:\n"
			"   - Commsat: Grants global planetary communications across the map.\n"
			"   - Solar PowerSat: +250 energy each (+500 per operational Receiver\n"
			"     Array, up to 4 satellites).\n"
			"   - Survey Satellite: +5 colony morale each (capped at +15).\n\n"
			"4. Once at least 1 satellite is in orbit, fire the Orbital Colony\n"
			"   Payload from the Space Ports tab to trigger Colony Victory!"
		},
		HelpTopic{
			"About & Credits",
			"OutpostHD\n"
			"Copyright (c) 2015-2020 Leeor Dicker and Outpost Universe contributors.\n"
			"Distributed under the BSD 3-Clause License.\n\n"
			"NAS2D Game Engine\n"
			"Copyright (c) 2008-2017 LairWorks Entertainment.\n"
			"Distributed under the zlib License.\n\n"
			"Inspiration\n"
			"Inspired by Sierra On-Line's classic strategy game Outpost (1994).\n\n"
			"This Edition\n"
			"Includes the WebAssembly / WebGL browser port, Space Program and\n"
			"Mass Driver endgame victory, Colony Events and countermeasures,\n"
			"modernized obsidian-slate UI, and an original ambient soundtrack.\n\n"
			"Tip: Startup splash logos are skipped by default; set\n"
			"skip-splash=false in config.xml to view the classic intro logos."
		},
	};
}


HelpDialog::HelpDialog() :
	Window{"OutpostHD - Colony Guide & FAQ"},
	lstTopics{{this, &HelpDialog::onTopicSelected}},
	txtContent{getFontMedium(), constants::PrimaryTextColor},
	btnClose{"Close", {80, 24}, {this, &HelpDialog::onClose}}
{
	size({760, 470});

	lstTopics.size({215, 400});
	for (std::size_t i = 0; i < HelpTopics.size(); ++i)
	{
		lstTopics.add(HelpTopics[i].title, static_cast<int>(i));
	}
	add(lstTopics, {constants::Margin, sWindowTitleBarHeight + constants::Margin});

	txtContent.size({mRect.size.x - lstTopics.size().x - constants::Margin * 3, 400});
	add(txtContent, {lstTopics.size().x + constants::Margin * 2, sWindowTitleBarHeight + constants::Margin});

	add(btnClose, {mRect.size.x - btnClose.size().x - constants::Margin, mRect.size.y - btnClose.size().y - constants::Margin});

	anchored(true);
	lstTopics.selectedIndex(0);
	onTopicSelected();

	NAS2D::Utility<NAS2D::EventHandler>::get().keyDown().connect({this, &HelpDialog::onKeyDown});
}


HelpDialog::~HelpDialog()
{
	NAS2D::Utility<NAS2D::EventHandler>::get().keyDown().disconnect({this, &HelpDialog::onKeyDown});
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


void HelpDialog::onTopicSelected()
{
	if (!lstTopics.isItemSelected())
	{
		txtContent.text("");
		return;
	}

	const auto index = static_cast<std::size_t>(lstTopics.selected().userData);
	if (index < HelpTopics.size())
	{
		txtContent.text(HelpTopics[index].body);
	}
}


void HelpDialog::showTopic(std::size_t index)
{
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


void HelpDialog::onClose()
{
	hide();
}
