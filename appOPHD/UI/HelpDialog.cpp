#include "HelpDialog.h"

#include "../CacheFont.h"
#include "../Constants/UiConstants.h"

#include <NAS2D/EnumKeyCode.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Utility.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>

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
			"- Place the SEED Lander on a flat surface tile near 2-3 ore deposits. Leave at least 4 tiles from the map edges and keep adjacent tiles clear.\n"
			"- Advance the turn (Enter or Next Turn button) to deploy your Command Center, SEED Power, SEED Factory, and SEED Smelter.\n"
			"- Deploy your RoboMiner on a surface ore deposit inside Comm Range (blue circle on the minimap) to start mining ore.\n"
			"- Watch the Orbit countdown in the top-right bar and deploy your Cargo and Colonist Landers before the colony ship de-orbits.\n"
			"\n"
			"## Early Survival Tips\n"
			"! Build Storage Tanks BEFORE bulldozing spent landers. Your Command Center holds only 62 of each resource, so excess salvage is lost.\n"
			"- Hold off on a second Smelter until your economy stabilizes (around turn 150).\n"
			"- Keep power positive and build a Warehouse early for Trucks and supplies."
		},
		HelpTopic{
			"COLONY HANDBOOK",
			"Pre-Lander Checklist",
			"## Ready for Colonists?\n"
			"Check every item below before bringing Colonist Landers down from orbit:\n"
			"- CHAP Facility operational and connected to the Command Center.\n"
			"- Positive power surplus with margin for upcoming buildings.\n"
			"- At least one operational Agricultural Dome producing food.\n"
			"- Air Shaft dug underground with at least one connected Residence.\n"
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
			"- Parks, Recreation Centers, Commercial structures, and research upgrades raise morale and support population growth."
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
			"- Open Reports (F1) and select the Research tab to choose active topics across all 6 branches.\n"
			"- Mid- and late-game structures (Hot Lab, Recycling, Medical Center, Recreation Center, Nursery, University, Commercial, Fusion Reactor, Solar Receiver, Mass Driver) unlock through research.\n"
			"- Prerequisite lines show each required tech's branch in parentheses so cross-branch paths are easy to follow.\n"
			"\n"
			"## Automatic Colony Bonuses\n"
			"- Completed techs apply automatically: lower maintenance, better recycling, reduced decay and breakdown risk, cheaper structures, and morale or fertility boosts.\n"
			"- Mk II upgrades expand Comm Tower range, Solar and Smelter output, Robot Command capacity, and Lab or Factory throughput."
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
			"- 0 jumps to Surface, 1-4 select underground levels, Page Up / Down step one level.\n"
			"- Click an Air Shaft to descend or ascend (Shift + click to move up).\n"
			"\n"
			"## Colony Actions & Windows\n"
			"- Enter ends the turn and auto-saves when enabled.\n"
			"- Right-click (or Inspect button on touch) inspects a tile, structure, or robot.\n"
			"- Double-click a structure to open its matching Report tab.\n"
			"- F1 Reports, O Objectives, H Guide, Tab cycle idle facilities.\n"
			"- F2 Save, F3 Load, F5 Quick-Save, F9 Quick-Load.\n"
			"- N skips to the next ambient track, M toggles music mute, Esc cancels or closes."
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
			"- Survey Satellite (Autonomous Surveyor Platform): +5 colony morale each (capped at +15).\n"
			"\n"
			"! With all 3 satellite types in orbit, Fusion Reactor online, Orbital Colony Architecture researched, and 75+ population, fire the Orbital Colony Payload to achieve Colony Victory."
		},
		HelpTopic{
			"ABOUT & CREDITS",
			"About OutpostHD",
			"## OutpostHD\n"
			"Copyright (c) 2015-2020 Leeor Dicker and Outpost Universe contributors.\n"
			"Distributed under the BSD 3-Clause License.\n"
			"\n"
			"## NAS2D Game Engine\n"
			"Copyright (c) 2008-2017 LairWorks Entertainment.\n"
			"Distributed under the zlib License.\n"
			"\n"
			"## Inspiration\n"
			"Inspired by Sierra On-Line's classic colony strategy game Outpost (1994).\n"
			"\n"
			"## Web Edition\n"
			"Features the WebAssembly / WebGL browser port, Space Program and Mass Driver victory, Colony Events with tech countermeasures, modernized obsidian-slate interface, touch and drag navigation, and an original ambient soundtrack."
		},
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
	Window{"OutpostHD - Colony Guide & FAQ"},
	lstTopics{{this, &HelpDialog::onTopicSelected}},
	btnClose{"Close", {84, 26}, {this, &HelpDialog::onClose}}
{
	size({780, 500});

	lstTopics.size({218, 424});
	for (std::size_t i = 0; i < HelpTopics.size(); ++i)
	{
		lstTopics.add(HelpTopics[i].title, static_cast<int>(i));
	}
	add(lstTopics, {12, sWindowTitleBarHeight + 10});

	add(btnClose, {mRect.size.x - btnClose.size().x - 12, mRect.size.y - btnClose.size().y - 10});

	anchored(true);
	lstTopics.selectedIndex(0);
	onTopicSelected();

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
	if (!visible() || mMaxScrollOffset <= 0)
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
