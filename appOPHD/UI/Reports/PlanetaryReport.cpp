#include "PlanetaryReport.h"

#include "ReportTheme.h"

#include "../../CacheFont.h"
#include "../../StructureManager.h"

#include <libOPHD/EnumStructureID.h>
#include <libOPHD/RebelColony.h>
#include <libOPHD/SpaceProgram.h>
#include <libOPHD/StorableResources.h>
#include <libOPHD/Technology/ResearchTracker.h>
#include <libOPHD/Terraforming.h>

#include <NAS2D/EnumMouseButton.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Renderer/Renderer.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Utility.h>

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string>


namespace
{
	std::string formatRate(float rate)
	{
		std::ostringstream oss;
		oss << std::fixed << std::setprecision(2) << (rate >= 0.0f ? "+" : "") << rate << "%/t";
		return oss.str();
	}


	std::string formatCost(const StorableResources& cost)
	{
		return "CM:" + std::to_string(cost.resources[0]) +
			"  CN:" + std::to_string(cost.resources[1]) +
			"  RM:" + std::to_string(cost.resources[2]) +
			"  RN:" + std::to_string(cost.resources[3]);
	}


	bool canAffordResources(const StorableResources* resources, const StorableResources& cost)
	{
		if (!resources) { return false; }
		for (std::size_t i = 0; i < cost.resources.size(); ++i)
		{
			if (resources->resources[i] < cost.resources[i]) { return false; }
		}
		return true;
	}


	void drawMeter(NAS2D::Renderer& renderer, const NAS2D::Rectangle<int>& rect, float pct, NAS2D::Color fillCol)
	{
		renderer.drawBoxFilled(rect, NAS2D::Color{12, 18, 28});
		renderer.drawBox(rect, reportTheme::CardBorder);
		const float clamped = std::clamp(pct / 100.0f, 0.0f, 1.0f);
		const int fw = static_cast<int>(clamped * static_cast<float>(rect.size.x - 2));
		if (fw > 0)
		{
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{rect.position.x + 1, rect.position.y + 1}, {fw, rect.size.y - 2}}, fillCol);
		}
	}
}


PlanetaryReport::PlanetaryReport(const StructureManager& structureManager, TakeMeThereDelegate takeMeThereHandler) :
	mStructureManager{structureManager},
	mTakeMeThereHandler{takeMeThereHandler},
	btnLaunchMirror{"Launch Orbital Mirror", {220, 28}, {this, &PlanetaryReport::onLaunchMirror}},
	btnLaunchComet{"Redirect Ice Comet", {220, 28}, {this, &PlanetaryReport::onLaunchComet}},
	btnAcceptOffer{"Accept Offer", {136, 26}, {this, &PlanetaryReport::onAcceptOffer}},
	btnDeclineOffer{"Decline", {100, 26}, {this, &PlanetaryReport::onDeclineOffer}},
	btnSendFoodAid{"Send 150 Food Aid (+12)", {205, 26}, {this, &PlanetaryReport::onSendFoodAid}},
	btnTradeCmRm{"Trade 60 CM -> 25 RM (+5)", {205, 26}, {this, &PlanetaryReport::onTradeCmRm}},
	btnTradeCnRn{"Trade 60 CN -> 25 RN (+5)", {205, 26}, {this, &PlanetaryReport::onTradeCnRn}}
{
	add(btnLaunchMirror, {0, 0});
	add(btnLaunchComet, {0, 0});
	add(btnAcceptOffer, {0, 0});
	add(btnDeclineOffer, {0, 0});
	add(btnSendFoodAid, {0, 0});
	add(btnTradeCmRm, {0, 0});
	add(btnTradeCnRn, {0, 0});

	NAS2D::Utility<NAS2D::EventHandler>::get().mouseButtonDown().connect({this, &PlanetaryReport::onMouseDown});
}


PlanetaryReport::~PlanetaryReport()
{
	NAS2D::Utility<NAS2D::EventHandler>::get().mouseButtonDown().disconnect({this, &PlanetaryReport::onMouseDown});
}


void PlanetaryReport::injectState(
	const Terraforming& terraforming,
	const RebelColony& rebels,
	const SpaceProgram& spaceProgram,
	const StorableResources& resources,
	const ResearchTracker& researchTracker,
	const PopulationModel& populationModel,
	LaunchMissionDelegate launchMirrorHandler,
	LaunchMissionDelegate launchCometHandler,
	RebelActionDelegate rebelActionHandler)
{
	mTerraforming = &terraforming;
	mRebels = &rebels;
	mSpaceProgram = &spaceProgram;
	mResources = &resources;
	mResearchTracker = &researchTracker;
	mPopulationModel = &populationModel;
	mLaunchMirrorHandler = launchMirrorHandler;
	mLaunchCometHandler = launchCometHandler;
	mRebelActionHandler = rebelActionHandler;
	updateButtonState();
}


void PlanetaryReport::showDiplomacyTab()
{
	mActiveSubTab = 1;
	updateButtonState();
}


void PlanetaryReport::fillLists()
{
	updateButtonState();
}


void PlanetaryReport::refresh()
{
	updateButtonPositions();
	updateButtonState();
}


void PlanetaryReport::onResize()
{
	Report::onResize();
	updateButtonPositions();
}


void PlanetaryReport::onVisibilityChange(bool visible)
{
	Report::onVisibilityChange(visible);
	if (visible)
	{
		updateButtonPositions();
		updateButtonState();
	}
}


void PlanetaryReport::onLaunchMirror()
{
	if (mLaunchMirrorHandler) { mLaunchMirrorHandler(); }
	updateButtonState();
}


void PlanetaryReport::onLaunchComet()
{
	if (mLaunchCometHandler) { mLaunchCometHandler(); }
	updateButtonState();
}


void PlanetaryReport::onAcceptOffer()
{
	if (mRebelActionHandler) { mRebelActionHandler(0); }
	updateButtonState();
}


void PlanetaryReport::onDeclineOffer()
{
	if (mRebelActionHandler) { mRebelActionHandler(1); }
	updateButtonState();
}


void PlanetaryReport::onSendFoodAid()
{
	if (mRebelActionHandler) { mRebelActionHandler(2); }
	updateButtonState();
}


void PlanetaryReport::onTradeCmRm()
{
	if (mRebelActionHandler) { mRebelActionHandler(3); }
	updateButtonState();
}


void PlanetaryReport::onTradeCnRn()
{
	if (mRebelActionHandler) { mRebelActionHandler(4); }
	updateButtonState();
}


void PlanetaryReport::onMouseDown(NAS2D::MouseButton button, NAS2D::Point<int> position)
{
	if (!enabled() || !visible() || button != NAS2D::MouseButton::Left)
	{
		return;
	}

	if (mSubTabTerraformRect.contains(position))
	{
		mActiveSubTab = 0;
		updateButtonState();
	}
	else if (mSubTabDiplomacyRect.contains(position))
	{
		mActiveSubTab = 1;
		updateButtonState();
	}
}


void PlanetaryReport::updateButtonPositions()
{
	const auto o = position();
	const int w = size().x;
	const int tabW = std::min(220, (w - 48) / 2);
	mSubTabTerraformRect = {{o.x + 20, o.y + 16}, {tabW, 32}};
	mSubTabDiplomacyRect = {{o.x + 28 + tabW, o.y + 16}, {tabW, 32}};

	// Terraforming mission buttons
	const int leftW = std::max(360, w - 340);
	const int rx = o.x + leftW + 36;
	const int rightX = rx + 14;
	btnLaunchMirror.position({rightX, o.y + 190});
	btnLaunchComet.position({rightX, o.y + 274});

	// Diplomacy buttons
	btnAcceptOffer.position({o.x + 40, o.y + 246});
	btnDeclineOffer.position({o.x + 188, o.y + 246});
	btnSendFoodAid.position({o.x + 40, o.y + 340});
	btnTradeCmRm.position({o.x + 258, o.y + 340});
	btnTradeCnRn.position({o.x + 476, o.y + 340});
}


void PlanetaryReport::updateButtonState()
{
	const bool showTf = (mActiveSubTab == 0);
	const bool showDip = (mActiveSubTab == 1);

	btnLaunchMirror.visible(showTf);
	btnLaunchComet.visible(showTf);
	btnAcceptOffer.visible(showDip);
	btnDeclineOffer.visible(showDip);
	btnSendFoodAid.visible(showDip);
	btnTradeCmRm.visible(showDip);
	btnTradeCnRn.visible(showDip);

	if (mTerraforming)
	{
		if (mTerraforming->pendingMirrorTurns > 0)
		{
			btnLaunchMirror.text("In Transit (" + std::to_string(mTerraforming->pendingMirrorTurns) + "t left)");
		}
		else
		{
			btnLaunchMirror.text(std::string("Launch ") + std::string(Terraforming::mirrorLabel(mTerraforming->planet)));
		}
		if (mTerraforming->pendingCometTurns > 0)
		{
			btnLaunchComet.text("In Transit (" + std::to_string(mTerraforming->pendingCometTurns) + "t left)");
		}
		else
		{
			btnLaunchComet.text("Redirect Ice Comet");
		}
		const bool hasTech = mResearchTracker && mResearchTracker->isCompleted(Terraforming::TechIdOrbitalClimateControl);
		const bool hasMd = mStructureManager.operationalCount(StructureID::MassDriver) > 0;
		btnLaunchMirror.enabled(hasTech && hasMd && mTerraforming->canLaunchOrbitalMirror() && canAffordResources(mResources, Terraforming::orbitalMirrorCost()));
		btnLaunchComet.enabled(hasTech && hasMd && mTerraforming->canLaunchCometRedirect() && canAffordResources(mResources, Terraforming::cometRedirectCost()));
	}
	else
	{
		btnLaunchMirror.enabled(false);
		btnLaunchComet.enabled(false);
	}

	if (mRebels)
	{
		const bool active = (mRebels->status == RebelStatus::Active);
		const bool hasOffer = active && mRebels->standingOffer.active;
		btnAcceptOffer.enabled(hasOffer);
		btnDeclineOffer.enabled(hasOffer);
		btnSendFoodAid.enabled(active);
		btnTradeCmRm.enabled(active && mResources && mResources->resources[0] >= 60);
		btnTradeCnRn.enabled(active && mResources && mResources->resources[1] >= 60);
	}
	else
	{
		btnAcceptOffer.enabled(false);
		btnDeclineOffer.enabled(false);
		btnSendFoodAid.enabled(false);
		btnTradeCmRm.enabled(false);
		btnTradeCnRn.enabled(false);
	}
}


void PlanetaryReport::update()
{
	if (!visible()) { return; }
	auto& renderer = NAS2D::Utility<NAS2D::Renderer>::get();
	draw(renderer);
	Report::update();
}


void PlanetaryReport::drawTerraformingTab(NAS2D::Renderer& renderer) const
{
	const auto& font = getFont();
	const auto& fontBold = getFontBold();
	const auto& fontBigBold = getFontHugeBold();
	const auto o = position();
	const int w = size().x;

	if (!mTerraforming)
	{
		renderer.drawText(font, "Terraforming telemetry unavailable.", NAS2D::Point<int>{o.x + 24, o.y + 80}, reportTheme::TextSecondary);
		return;
	}

	const int pct = mTerraforming->overallPercent();
	const int procCount = mStructureManager.operationalCount(StructureID::AtmosphereProcessor);
	const int domeCount = mStructureManager.operationalCount(StructureID::Agridome);
	const bool ecoUnlocked = mResearchTracker && mResearchTracker->isCompleted(Terraforming::TechIdPlanetaryEcoSeeding);
	const auto rates = mTerraforming->estimateRates({0, procCount, domeCount, ecoUnlocked});

	// Overall index header card
	const NAS2D::Rectangle<int> hdrCard{{o.x + 20, o.y + 62}, {w - 40, 68}};
	reportTheme::drawCard(renderer, hdrCard, NAS2D::Color{78, 224, 152});
	renderer.drawText(fontBigBold, "Planetary Terraforming: " + std::to_string(pct) + "%  [" + std::string(mTerraforming->stageName()) + "]", NAS2D::Point<int>{o.x + 36, o.y + 72}, reportTheme::TextPrimary);
	const int eta = mTerraforming->estimateTurnsToComplete({0, procCount, domeCount, ecoUnlocked});
	const std::string etaText = (pct >= 100)
		? "Complete!"
		: (eta < 0 ? "ETA: Stalled (Build Atmosphere Processors)" : ("Est. ~" + std::to_string(eta) + "t  (More Processors = Faster)"));
	const NAS2D::Color etaCol = (pct >= 100) ? reportTheme::StatusGood : (eta < 0 ? reportTheme::StatusWarn : reportTheme::TextSecondary);
	renderer.drawText(font, etaText, NAS2D::Point<int>{hdrCard.endPoint().x - font.width(etaText) - 16, o.y + 78}, etaCol);
	drawMeter(renderer, {{o.x + 36, o.y + 104}, {w - 72, 16}}, static_cast<float>(pct), NAS2D::Color{78, 224, 152});

	// Left column: 4 climate metrics
	const int leftW = std::max(360, w - 340);
	const NAS2D::Rectangle<int> metricCard{{o.x + 20, o.y + 144}, {leftW, 240}};
	reportTheme::drawCard(renderer, metricCard);
	renderer.drawText(fontBold, "Climate Metrics   (Active Processors: " + std::to_string(procCount) + ")", NAS2D::Point<int>{o.x + 36, o.y + 156}, reportTheme::TextPrimary);

	struct MetricRow { const char* name; float val; float rate; NAS2D::Color col; };
	const MetricRow rows[] = {
		{"Atmosphere Pressure", mTerraforming->atmosphere, rates.atmosphere, {92, 208, 248}},
		{"Thermal Habitability", mTerraforming->temperature, rates.temperature, {245, 168, 78}},
		{"Hydrosphere (Water)", mTerraforming->water, rates.water, {68, 152, 242}},
		{"Biosphere (O2 & Flora)", mTerraforming->biomass, rates.biomass, {82, 224, 146}},
	};

	int my = o.y + 190;
	for (const auto& r : rows)
	{
		renderer.drawText(font, std::string(r.name) + ": " + std::to_string(static_cast<int>(r.val)) + "%", NAS2D::Point<int>{o.x + 36, my}, reportTheme::TextPrimary);
		renderer.drawText(font, formatRate(r.rate), NAS2D::Point<int>{o.x + leftW - 76, my}, reportTheme::TextSecondary);
		drawMeter(renderer, {{o.x + 36, my + 20}, {leftW - 36, 14}}, r.val, r.col);
		my += 46;
	}

	// Right column: Orbital Climate Missions card
	const int rx = o.x + leftW + 36;
	const int rw = w - leftW - 56;
	const NAS2D::Rectangle<int> orbCard{{rx, o.y + 144}, {rw, 240}};
	reportTheme::drawCard(renderer, orbCard);
	renderer.drawText(fontBold, "Orbital Climate Missions", NAS2D::Point<int>{rx + 14, o.y + 156}, reportTheme::TextPrimary);

	const int commSats = mSpaceProgram ? mSpaceProgram->commSats : 0;
	const int surveySats = mSpaceProgram ? mSpaceProgram->surveySats : 0;
	const bool hasAgi = mResearchTracker && mResearchTracker->isCompleted(5069);
	const int mirrorChance = Terraforming::mirrorSuccessChancePct(commSats, surveySats, hasAgi);
	const int cometChance = Terraforming::cometSuccessChancePct(commSats, surveySats, hasAgi);

	renderer.drawText(font, std::string(Terraforming::mirrorLabel(mTerraforming->planet)) + " (" + std::to_string(mTerraforming->orbitalMirrors) + "/" + std::to_string(Terraforming::MaxOrbitalMirrors) + ")", NAS2D::Point<int>{rx + 14, o.y + 172}, reportTheme::TextSecondary);
	renderer.drawText(font, formatCost(Terraforming::orbitalMirrorCost()) + "  |  " + std::to_string(mirrorChance) + "%  (" + std::to_string(Terraforming::MirrorTransitTurns) + "t)", NAS2D::Point<int>{rx + 14, o.y + 222}, reportTheme::TextMuted);

	renderer.drawText(font, "Ice Comet Redirect (" + std::to_string(mTerraforming->cometRedirects) + "/" + std::to_string(Terraforming::MaxCometRedirects) + ")", NAS2D::Point<int>{rx + 14, o.y + 256}, reportTheme::TextSecondary);
	renderer.drawText(font, formatCost(Terraforming::cometRedirectCost()) + "  |  " + std::to_string(cometChance) + "%  (" + std::to_string(Terraforming::CometTransitTurns) + "t)", NAS2D::Point<int>{rx + 14, o.y + 306}, reportTheme::TextMuted);

	const bool hasTech = mResearchTracker && mResearchTracker->isCompleted(Terraforming::TechIdOrbitalClimateControl);
	const bool hasMd = mStructureManager.operationalCount(StructureID::MassDriver) > 0;
	const std::string reqNote = !hasTech
		? "Requires: Orbital Climate Control"
		: (!hasMd
			? "Requires: Operational Mass Driver"
			: (!mTerraforming->lastMissionReport.empty()
				? mTerraforming->lastMissionReport
				: "Boost odds with Survey & Comm Sats."));
	renderer.drawText(font, reqNote, NAS2D::Point<int>{rx + 14, o.y + 344}, (hasTech && hasMd) ? NAS2D::Color{82, 224, 146} : NAS2D::Color{242, 188, 78});

	// Bottom card: Milestone payoffs checklist
	const NAS2D::Rectangle<int> msCard{{o.x + 20, o.y + 398}, {w - 40, 128}};
	reportTheme::drawCard(renderer, msCard);
	renderer.drawText(fontBold, "Terraforming Milestone Payoffs", NAS2D::Point<int>{o.x + 36, o.y + 410}, reportTheme::TextPrimary);

	const struct { int pct; const char* text; } milestones[] = {
		{25, "25% Thickened Haze: -40% Storm & Meteor Surface Damage"},
		{50, "50% Liquid Hydrosphere: +50% CHAP Air Capacity, +20% Agridome Food, -1 Hostility, +2 Morale"},
		{75, "75% Living Tundra: +100% CHAP Air Capacity, +35% Agridome Food, -2 Hostility, +5 Morale"},
		{100, "100% Shirt-Sleeve World: Open-Air (No CHAP Required), 0 Hostility, +8 Morale, Terraforming Victory!"},
	};
	int sy = o.y + 436;
	for (const auto& m : milestones)
	{
		const bool done = pct >= m.pct;
		const NAS2D::Color col = done ? NAS2D::Color{82, 224, 146} : reportTheme::TextSecondary;
		renderer.drawText(font, std::string(done ? "[OK] " : "[  ] ") + m.text, NAS2D::Point<int>{o.x + 36, sy}, col);
		sy += 21;
	}
}


void PlanetaryReport::drawDiplomacyTab(NAS2D::Renderer& renderer) const
{
	const auto& font = getFont();
	const auto& fontBold = getFontBold();
	const auto& fontBigBold = getFontHugeBold();
	const auto o = position();
	const int w = size().x;

	if (!mRebels)
	{
		renderer.drawText(font, "Diplomatic telemetry unavailable.", NAS2D::Point<int>{o.x + 24, o.y + 80}, reportTheme::TextSecondary);
		return;
	}

	// Status card
	const NAS2D::Rectangle<int> statusCard{{o.x + 20, o.y + 62}, {w - 40, 108}};
	reportTheme::drawCard(renderer, statusCard, mRebels->isHostile() ? reportTheme::StatusDanger : reportTheme::AccentCyan);

	renderer.drawText(fontBigBold, "Rebel Colony: " + std::string(mRebels->statusLabel()) + "  [" + std::string(mRebels->attitudeLabel()) + "]", NAS2D::Point<int>{o.x + 36, o.y + 72}, reportTheme::TextPrimary);

	if (mRebels->status == RebelStatus::Dormant)
	{
		renderer.drawText(font, "No rival splinter outpost has emerged yet. Low morale or high crime can trigger a schism,", NAS2D::Point<int>{o.x + 36, o.y + 110}, reportTheme::TextSecondary);
		renderer.drawText(font, "and dissident colonists may establish an independent sector later on Medium/Hard difficulty.", NAS2D::Point<int>{o.x + 36, o.y + 130}, reportTheme::TextSecondary);
	}
	else if (mRebels->status == RebelStatus::Reunified)
	{
		renderer.drawText(font, "The rival outpost peacefully reunified with your colony! (+6 Unity Morale active).", NAS2D::Point<int>{o.x + 36, o.y + 116}, NAS2D::Color{82, 224, 146});
	}
	else
	{
		renderer.drawText(font, "Attitude: " + std::to_string(mRebels->attitude) + " / 100   |   Pop: " + std::to_string(mRebels->population) + "   |   Sector: (" + std::to_string(mRebels->sectorX) + ", " + std::to_string(mRebels->sectorY) + ")   |   Trades: " + std::to_string(mRebels->tradesCompleted), NAS2D::Point<int>{o.x + 36, o.y + 108}, reportTheme::TextPrimary);
		const NAS2D::Color attCol = mRebels->attitude < 25 ? reportTheme::StatusDanger : (mRebels->attitude >= 75 ? reportTheme::StatusGood : reportTheme::StatusWarn);
		drawMeter(renderer, {{o.x + 36, o.y + 134}, {w - 72, 16}}, static_cast<float>(mRebels->attitude), attCol);
	}

	// Standing Offer card
	const NAS2D::Rectangle<int> offerCard{{o.x + 20, o.y + 184}, {w - 40, 102}};
	const bool hasOffer = (mRebels->status == RebelStatus::Active && mRebels->standingOffer.active);
	reportTheme::drawCard(renderer, offerCard, hasOffer ? reportTheme::StatusWarn : NAS2D::Color{0, 0, 0, 0});
	renderer.drawText(fontBold, "Standing Trade Offer", NAS2D::Point<int>{o.x + 36, o.y + 196}, reportTheme::TextPrimary);
	if (hasOffer)
	{
		const auto& off = mRebels->standingOffer;
		renderer.drawText(font,
			"Send " + std::to_string(off.giveAmount) + " " + std::string(RebelColony::resourceLabel(off.giveType)) +
			"  ->  Receive " + std::to_string(off.getAmount) + " " + std::string(RebelColony::resourceLabel(off.getType)) +
			"   (Expires Turn " + std::to_string(off.expiresTurn) + ")",
			NAS2D::Point<int>{o.x + 36, o.y + 220}, reportTheme::StatusWarn);
	}
	else
	{
		renderer.drawText(font, "No standing trade broadcast right now.", NAS2D::Point<int>{o.x + 36, o.y + 220}, reportTheme::TextMuted);
	}

	// Direct Diplomatic Actions card
	const NAS2D::Rectangle<int> actCard{{o.x + 20, o.y + 300}, {w - 40, 82}};
	reportTheme::drawCard(renderer, actCard);
	renderer.drawText(fontBold, "Diplomatic Actions  (Reach Attitude 85+ with high morale & 2+ trades for Peaceful Reunification)", NAS2D::Point<int>{o.x + 36, o.y + 312}, reportTheme::TextPrimary);

	// Recent Log card
	const NAS2D::Rectangle<int> logCard{{o.x + 20, o.y + 396}, {w - 40, 140}};
	reportTheme::drawCard(renderer, logCard);
	renderer.drawText(fontBold, "Diplomatic Log", NAS2D::Point<int>{o.x + 36, o.y + 408}, reportTheme::TextPrimary);
	int ly = o.y + 432;
	if (mRebels->recentLog.empty())
	{
		renderer.drawText(font, "No diplomatic transmissions recorded.", NAS2D::Point<int>{o.x + 36, ly}, reportTheme::TextMuted);
	}
	else
	{
		for (const auto& entry : mRebels->recentLog)
		{
			if (ly > o.y + 520) { break; }
			renderer.drawText(font, entry, NAS2D::Point<int>{o.x + 36, ly}, reportTheme::TextSecondary);
			ly += 16;
		}
	}
}


void PlanetaryReport::draw(NAS2D::Renderer& renderer) const
{
	if (!visible()) { return; }

	const auto& fontBold = getFontBold();
	const auto drawSubTab = [&](const NAS2D::Rectangle<int>& rect, const std::string& label, bool active, bool alert)
	{
		renderer.drawBoxFilled(rect, active ? reportTheme::TabActiveBg : reportTheme::CardBgSubtle);
		renderer.drawBox(rect, active ? reportTheme::AccentCyan : reportTheme::CardBorder);
		const auto ts = fontBold.size(label);
		renderer.drawText(fontBold, label, NAS2D::Point<int>{rect.position.x + (rect.size.x - ts.x) / 2, rect.position.y + (rect.size.y - ts.y) / 2}, active ? reportTheme::TextPrimary : reportTheme::TextSecondary);
		if (alert)
		{
			renderer.drawBoxFilled(NAS2D::Rectangle<int>{{rect.endPoint().x - 14, rect.position.y + 11}, {8, 8}}, reportTheme::StatusWarn);
		}
	};

	const bool hasOfferAlert = mRebels && mRebels->status == RebelStatus::Active && mRebels->standingOffer.active;
	drawSubTab(mSubTabTerraformRect, "Terraforming", mActiveSubTab == 0, false);
	drawSubTab(mSubTabDiplomacyRect, "Diplomacy & Rebels", mActiveSubTab == 1, hasOfferAlert);

	if (mActiveSubTab == 0)
	{
		drawTerraformingTab(renderer);
	}
	else
	{
		drawDiplomacyTab(renderer);
	}
}
