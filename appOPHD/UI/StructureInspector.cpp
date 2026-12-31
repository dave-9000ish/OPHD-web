#include "StructureInspector.h"

#include "../CacheImage.h"
#include "../Constants/UiConstants.h"
#include "../StructureManager.h"
#include "../MapObjects/Structure.h"
#include "../MapObjects/Structures/FoodProduction.h"
#include "../MapObjects/Structures/MaintenanceFacility.h"
#include "../MapObjects/Structures/OreRefining.h"
#include "../MapObjects/Structures/ResearchFacility.h"
#include "../MapObjects/Structures/Residence.h"
#include "../Resources.h"
#include "StringTable.h"
#include "TextRender.h"

#include <libOPHD/EnumDisabledReason.h>
#include <libOPHD/EnumIdleReason.h>
#include <libOPHD/EnumStructureID.h>
#include <libOPHD/MapObjects/StructureType.h>

#include <algorithm>
#include <stdexcept>


namespace
{
	constexpr auto windowSizeMin = NAS2D::Vector{390, 250};


	const std::map<DisabledReason, std::string> disabledReasonTable =
	{
		{DisabledReason::None, "Not Disabled"},

		{DisabledReason::Chap, "CHAP Facility unavailable"},
		{DisabledReason::Disconnected, "Not connected to a Command Center"},
		{DisabledReason::Energy, "Insufficient Energy"},
		{DisabledReason::Population, "Insufficient Population"},
		{DisabledReason::RefinedResources, "Insufficient refined resources"},
		{DisabledReason::StructuralIntegrity, "Structural Integrity is compromised"}
	};

	const std::map<IdleReason, std::string> idleReadonTable =
	{
		{IdleReason::None, "Not Idle"},

		{IdleReason::PlayerSet, "Manually set to Idle"},
		{IdleReason::InternalStorageFull, "Internal storage pool full"},
		{IdleReason::FactoryProductionComplete, "Production complete, awaiting shipment"},
		{IdleReason::FactoryInsufficientResources, "Insufficient resources"},
		{IdleReason::FactoryInsufficientRobotCommandCapacity, "Lack of robot command capacity"},
		{IdleReason::FactoryInsufficientWarehouseSpace, "Lack of Warehouse space"},
		{IdleReason::MineExhausted, "Mine exhausted"},
		{IdleReason::MineInactive, "Mine inactive"},
		{IdleReason::InsufficientLuxuryProduct, "Insufficient Luxury Product"}
	};


	std::string getDisabledReason(const Structure& structure)
	{
		return (structure.disabled()) ?
			disabledReasonTable.at(structure.disabledReason()) :
			(structure.isIdle()) ?
				idleReadonTable.at(structure.idleReason()) :
				"";
	}


	std::string formatAge(const Structure& structure)
	{
		return structure.ages() ? std::to_string(structure.age()) + " of " + std::to_string(structure.maxAge()) : "N/A";
	}


	bool canPinPriority(const Structure& structure)
	{
		if (structure.underConstruction() || structure.destroyed()) { return false; }
		if (structure.energyProducedMax() > 0 || structure.isChap()) { return false; }
		const auto& req = structure.populationRequirements();
		return req.workers > 0 || req.scientists > 0 || dynamic_cast<const ResearchFacility*>(&structure) != nullptr;
	}


	StringTable buildGenericStructureAttributesStringTable(const Structure& structure)
	{
		StringTable stringTable{2, structure.highPriority() ? std::size_t{10} : std::size_t{9}};

		stringTable[{0, 0}].text = "Type:";
		stringTable[{1, 0}].text = structure.classDescription();

		stringTable[{0, 1}].text = "State:";
		stringTable[{1, 1}].text = structure.stateDescription(structure.state());

		stringTable[{1, 2}].text = getDisabledReason(structure);

		if (structure.underConstruction())
		{
			stringTable[{0, 3}].text = "Turns Remaining:";
			stringTable[{1, 3}].text = std::to_string(structure.turnsToBuild() - structure.age());
		}
		else
		{
			stringTable[{0, 3}].text = "Age:";
			stringTable[{1, 3}].text = formatAge(structure);
		}

		if (!structure.underConstruction() && !structure.destroyed())
		{
			stringTable[{0, 4}].text = "Integrity:";
			stringTable[{1, 4}].text = std::to_string(structure.integrity());
		}

		stringTable[{0, 5}].text = "Power Required:";
		stringTable[{1, 5}].text = std::to_string(structure.energyRequirement());

		const auto& populationAvailable = structure.populationAvailable();
		const auto& populationRequirements = structure.populationRequirements();

		if (populationRequirements.workers > 0)
		{
			stringTable[{0, 6}].text = "Workers:";
			stringTable[{1, 6}].text = std::to_string(populationAvailable.workers) + " / " + std::to_string(populationRequirements.workers);
			stringTable[{1, 6}].textColor = populationAvailable.workers >= populationRequirements.workers ? NAS2D::Color::White : NAS2D::Color{238, 92, 92};
		}

		if (populationRequirements.scientists > 0)
		{
			stringTable[{0, 7}].text = "Scientists:";
			stringTable[{1, 7}].text = std::to_string(populationAvailable.scientists) + " / " + std::to_string(populationRequirements.scientists);
			stringTable[{1, 7}].textColor = populationAvailable.scientists >= populationRequirements.scientists ? NAS2D::Color::White : NAS2D::Color{238, 92, 92};
		}

		if (structure.hasCrime())
		{
			stringTable[{0, 8}].text = "Crime Rate:";
			stringTable[{1, 8}].text = std::to_string(structure.crimeRate()) + "%";
		}

		if (structure.highPriority())
		{
			stringTable[{0, 9}].text = "Staffing:";
			stringTable[{1, 9}].text = "High Priority (Pinned)";
			stringTable[{1, 9}].textColor = NAS2D::Color{64, 204, 236};
		}

		return stringTable;
	}


	StringTable structureStringTable(const Structure& structure, const StructureManager& structureManager)
	{
		if (structure.energyProducedMax() > 0)
		{
			StringTable stringTable(2, 1);

			stringTable[{0, 0}].text = "Power Produced:";

			const auto baseProduced = structure.energyProduced();
			const auto effectiveProduced = structureManager.effectiveEnergyProduced(structure);
			const auto bonus = effectiveProduced - baseProduced;

			stringTable[{1, 0}].text = std::to_string(effectiveProduced) + " / " + std::to_string(structure.energyProducedMax());
			if (bonus > 0)
			{
				stringTable[{1, 0}].text += " (+" + std::to_string(bonus) + " research)";
			}

			if (effectiveProduced == 0)
			{
				stringTable[{1, 0}].textColor = constants::WarningTextColor;
			}

			return stringTable;
		}

		return StringTable(0, 0);
	}


	StringTable commRangeStringTable(const Structure& structure, const StructureManager& structureManager)
	{
		StringTable stringTable(2, 1);

		stringTable[{0, 0}].text = structure.isCommand() ? "Building range [R]:" : "Robot range [R]:";

		const auto baseRange = structure.commRange();
		const auto effectiveRange = structureManager.effectiveCommRange(structure);
		const auto bonus = effectiveRange - baseRange;
		stringTable[{1, 0}].text = std::to_string(effectiveRange) + " tiles";
		if (bonus > 0)
		{
			stringTable[{1, 0}].text += " (+" + std::to_string(bonus) + " research)";
		}

		if (effectiveRange == 0)
		{
			stringTable[{1, 0}].textColor = constants::WarningTextColor;
		}

		return stringTable;
	}


	StringTable robotCommandStringTable(const Structure& structure, const StructureManager& structureManager)
	{
		StringTable stringTable(2, 1);

		stringTable[{0, 0}].text = "Robot Command Capacity:";
		const auto baseCapacity = structure.type().robotCommandCapacity;
		const auto researchBonus = structureManager.researchEffects().robotCommandBonusPerCenter;
		const auto totalCapacity = baseCapacity + researchBonus;
		stringTable[{1, 0}].text = "+" + std::to_string(totalCapacity);
		if (researchBonus > 0)
		{
			stringTable[{1, 0}].text += " (+" + std::to_string(researchBonus) + " research)";
		}
		if (!structure.operational())
		{
			stringTable[{1, 0}].textColor = constants::WarningTextColor;
		}

		return stringTable;
	}


	StringTable massDriverStringTable(const Structure& structure)
	{
		StringTable stringTable(2, 1);
		stringTable[{0, 0}].text = "Launch System:";
		stringTable[{1, 0}].text = structure.operational() ? "Operational (Space Ports Report)" : "Offline";
		stringTable[{1, 0}].textColor = structure.operational() ? NAS2D::Color{82, 224, 146} : NAS2D::Color{242, 188, 78};
		return stringTable;
	}


	bool hasMatchingReport(const Structure& structure)
	{
		return structure.isFactory() ||
			structure.isWarehouse() ||
			structure.isMineFacility() ||
			structure.isSmelter() ||
			dynamic_cast<const ResearchFacility*>(&structure) != nullptr ||
			structure.structureId() == StructureID::MassDriver;
	}


	StringTable foodProductionStringTable(const FoodProduction& foodProduction)
	{
		StringTable stringTable(2, 2);

		stringTable[{0, 0}].text = "Food Stored:";
		stringTable[{1, 0}].text = std::to_string(foodProduction.foodLevel()) + " / " + std::to_string(foodProduction.foodStorageCapacity());

		stringTable[{0, 1}].text = "Production Rate:";
		stringTable[{1, 1}].text = std::to_string(foodProduction.foodProduced());

		return stringTable;
	}


	StringTable oreRefiningStringTable(const OreRefining& oreRefining)
	{
		StringTable stringTable(3, 5);

		stringTable.setColumnFont(0, stringTable.GetDefaultFont());
		stringTable.setRowFont(0, stringTable.GetDefaultTitleFont());
		stringTable.setHorizontalPadding(20);
		stringTable.setColumnJustification(1, StringTable::Justification::Center);
		stringTable.setColumnJustification(2, StringTable::Justification::Center);

		stringTable.setColumnText(
			0,
			{
				"",
				ResourceNamesRefined[0],
				ResourceNamesRefined[1],
				ResourceNamesRefined[2],
				ResourceNamesRefined[3],
			});

		stringTable.setRowText(
			0,
			{
				"Material",
				"Storage",
				"Ore Conversion Rate"
			});

		auto& resources = oreRefining.storage().resources;

		const auto capacity = oreRefining.refinedOreStorageCapacity();
		const auto formatStorageAmount = [capacity](int storageAmount) -> std::string
		{
			return std::to_string(storageAmount) + " / " + std::to_string(capacity);
		};

		stringTable[{1, 1}].text = formatStorageAmount(resources[0]);
		stringTable[{2, 1}].text = std::to_string(oreRefining.oreConversionDivisor(0)) + " : 1";

		stringTable[{1, 2}].text = formatStorageAmount(resources[1]);
		stringTable[{2, 2}].text = std::to_string(oreRefining.oreConversionDivisor(1)) + " : 1";

		stringTable[{1, 3}].text = formatStorageAmount(resources[2]);
		stringTable[{2, 3}].text = std::to_string(oreRefining.oreConversionDivisor(2)) + " : 1";

		stringTable[{1, 4}].text = formatStorageAmount(resources[3]);
		stringTable[{2, 4}].text = std::to_string(oreRefining.oreConversionDivisor(3)) + " : 1";

		return stringTable;
	}


	StringTable recyclingStringTable(const Structure& structure)
	{
		StringTable stringTable(2, 1);

		stringTable[{0, 0}].text = "Max Waste Processing Capacity:";
		stringTable[{1, 0}].text = std::to_string(structure.bioWasteProcessingCapacity());

		if (!structure.operational()) {
			stringTable[{1, 0}].textColor = constants::WarningTextColor;
		}

		return stringTable;
	}


	StringTable researchFacilityStringTable(const ResearchFacility& researchFacility)
	{
		StringTable stringTable(2, 3);

		stringTable[{0, 0}].text = "Research Produced:";
		stringTable[{0, 1}].text = "Regular";
		stringTable[{0, 2}].text = "Hot";

		stringTable[{1, 1}].text = std::to_string(researchFacility.regularResearchProduced());
		stringTable[{1, 2}].text = std::to_string(researchFacility.hotResearchProduced());

		return stringTable;
	}


	StringTable residenceStringTable(const Residence& residence)
	{
		StringTable stringTable(2, 6);

		stringTable[{0, 0}].text = "Colonist Capacity:";
		stringTable[{1, 0}].text = std::to_string(residence.residentialCapacity());

		stringTable[{0, 1}].text = "Colonists Assigned:";
		stringTable[{1, 1}].text = std::to_string(residence.assignedColonists());

		stringTable[{0, 3}].text = "Waste Capacity:";
		stringTable[{1, 3}].text = std::to_string(residence.bioWasteStorageCapacity());

		stringTable[{0, 4}].text = "Waste Accumulated:";
		stringTable[{1, 4}].text = std::to_string(residence.wasteAccumulated());

		stringTable[{0, 5}].text = "Waste Overflow:";
		stringTable[{1, 5}].text = std::to_string(residence.wasteOverflow());

		return stringTable;
	}


	StringTable storageTanksStringTable(const Structure& structure)
	{
		StringTable stringTable(2, 5);

		stringTable.setColumnText(
			0,
			{
				"Storage Capacity",
				ResourceNamesRefined[0],
				ResourceNamesRefined[1],
				ResourceNamesRefined[2],
				ResourceNamesRefined[3],
			});

		const auto& storage = structure.storage();
		stringTable.setColumnText(
			1,
			{
				std::to_string(storage.total()) + " / " + std::to_string(structure.refinedOreStorageCapacity() * 4),
				std::to_string(storage.resources[0]),
				std::to_string(storage.resources[1]),
				std::to_string(storage.resources[2]),
				std::to_string(storage.resources[3]),
			});

		return stringTable;
	}


	StringTable maintenanceFacilityStringTable(const MaintenanceFacility& facility)
	{
		StringTable stringTable(2, 2);

		stringTable[{0, 0}].text = "Maintenance Crew:";
		stringTable[{1, 0}].text = std::to_string(facility.personnel()) + " / 10";

		stringTable[{0, 1}].text = "Repair Supplies:";
		stringTable[{1, 1}].text = facility.suppliesAvailable() ? "Available" : "Depleted";
		stringTable[{1, 1}].textColor = facility.suppliesAvailable() ? NAS2D::Color{82, 224, 146} : NAS2D::Color{242, 188, 78};

		return stringTable;
	}


	StringTable buildingSpecificStringTable(const Structure& structure, const StructureManager& structureManager)
	{
		const auto structureId = structure.structureId();

		if (structure.isCommand() || structureId == StructureID::CommTower) { return commRangeStringTable(structure, structureManager); }
		if (structureId == StructureID::RobotCommand) { return robotCommandStringTable(structure, structureManager); }
		if (structureId == StructureID::MassDriver) { return massDriverStringTable(structure); }
		if (const auto* maintenance = dynamic_cast<const MaintenanceFacility*>(&structure)) { return maintenanceFacilityStringTable(*maintenance); }
		if (const auto* foodProduction = dynamic_cast<const FoodProduction*>(&structure)) { return foodProductionStringTable(*foodProduction); }
		if (const auto* oreRefining = dynamic_cast<const OreRefining*>(&structure)) { return oreRefiningStringTable(*oreRefining); }
		if (structureId == StructureID::Recycling) { return recyclingStringTable(structure); }
		if (const auto* researchFacility = dynamic_cast<const ResearchFacility*>(&structure)) { return researchFacilityStringTable(*researchFacility); }
		if (structureId == StructureID::Residence) { return residenceStringTable(dynamic_cast<const Residence&>(structure)); }
		if (structureId == StructureID::StorageTanks) { return storageTanksStringTable(structure); }

		return structureStringTable(structure, structureManager);
	}
}


StructureInspector::StructureInspector(const StructureManager& structureManager, OpenReportDelegate openReportHandler) :
	Window{"Structure Details"},
	mStructureManager{structureManager},
	mOpenReportHandler{openReportHandler},
	btnOpenReport{"Open Report", {95, 22}, {this, &StructureInspector::onOpenReport}},
	btnRemoveCrew{"- Crew", {68, 22}, {this, &StructureInspector::onRemoveCrew}},
	btnAddCrew{"+ Crew", {68, 22}, {this, &StructureInspector::onAddCrew}},
	btnPriority{"Priority: Normal", {126, 22}, {this, &StructureInspector::onTogglePriority}},
	btnClose{"Close", {56, 22}, {this, &StructureInspector::onClose}},
	mIcons{getImage("ui/icons.png")}
{
	size(windowSizeMin);
	add(btnOpenReport, {constants::Margin, area().size.y - btnOpenReport.size().y - constants::Margin});
	add(btnRemoveCrew, {constants::Margin, area().size.y - btnRemoveCrew.size().y - constants::Margin});
	add(btnAddCrew, {constants::Margin + 74, area().size.y - btnAddCrew.size().y - constants::Margin});
	btnPriority.type(Button::Type::Toggle);
	add(btnPriority, {constants::Margin, area().size.y - btnPriority.size().y - constants::Margin});
	add(btnClose, area().size - btnClose.size() - NAS2D::Vector{constants::Margin, constants::Margin});
	btnOpenReport.visible(false);
	btnRemoveCrew.visible(false);
	btnAddCrew.visible(false);
	btnPriority.visible(false);
}


void StructureInspector::showStructure(Structure& structure)
{
	mStructure = &structure;
	mEditableStructure = &structure;
	title(mStructure->name());

	const auto genericStructureAttributes = buildGenericStringTable();
	const auto specificAttributeTablePosition = genericStructureAttributes.area().crossYPoint() + NAS2D::Vector{0, 20 + constants::Margin};
	const auto specificStructureAttributes = buildSpecificStringTable(specificAttributeTablePosition);

	const int contentBottom = specificStructureAttributes.area().size.y > 0
		? specificStructureAttributes.area().endPoint().y
		: genericStructureAttributes.area().endPoint().y;

	auto windowSize = NAS2D::Vector{
		std::max({windowSizeMin.x, genericStructureAttributes.area().size.x + constants::Margin * 2, specificStructureAttributes.area().size.x + constants::Margin * 2}),
		std::max(windowSizeMin.y, (contentBottom - area().position.y) + btnClose.size().y + constants::Margin * 3)
	};

	size(windowSize);

	show();

	const int buttonY = area().endPoint().y - btnClose.size().y - constants::Margin;
	int nextButtonX = area().position.x + constants::Margin;

	if (mOpenReportHandler && hasMatchingReport(structure))
	{
		btnOpenReport.position({nextButtonX, buttonY});
		btnOpenReport.visible(true);
		nextButtonX += btnOpenReport.size().x + 6;
	}
	else
	{
		btnOpenReport.visible(false);
	}

	const bool isMaintenance = dynamic_cast<MaintenanceFacility*>(mEditableStructure) != nullptr;
	if (isMaintenance)
	{
		btnRemoveCrew.position({nextButtonX, buttonY});
		btnAddCrew.position({nextButtonX + btnRemoveCrew.size().x + 6, buttonY});
		btnRemoveCrew.visible(true);
		btnAddCrew.visible(true);
		updateCrewButtons();
		nextButtonX += btnRemoveCrew.size().x + 6 + btnAddCrew.size().x + 6;
	}
	else
	{
		btnRemoveCrew.visible(false);
		btnAddCrew.visible(false);
	}

	if (canPinPriority(structure))
	{
		btnPriority.position({nextButtonX, buttonY});
		btnPriority.visible(true);
		updatePriorityButton();
	}
	else
	{
		btnPriority.visible(false);
	}

	btnClose.position(area().endPoint() - btnClose.size() - NAS2D::Vector{constants::Margin, constants::Margin});
}


void StructureInspector::hideStructure(const Structure& structure)
{
	if (mStructure == &structure)
	{
		hide();
		mStructure = nullptr;
		mEditableStructure = nullptr;
	}
}


void StructureInspector::onVisibilityChange(bool visible)
{
	Window::onVisibilityChange(visible);

	if (visible && !mStructure)
	{
		throw std::runtime_error("StructureInspector needs a valid structure");
	}
}


void StructureInspector::onClose()
{
	visible(false);
}


void StructureInspector::onOpenReport()
{
	if (mEditableStructure && mOpenReportHandler)
	{
		auto* target = mEditableStructure;
		visible(false);
		mOpenReportHandler(*target);
	}
}


void StructureInspector::onAddCrew()
{
	if (auto* facility = dynamic_cast<MaintenanceFacility*>(mEditableStructure))
	{
		facility->addPersonnel();
		updateCrewButtons();
	}
}


void StructureInspector::onRemoveCrew()
{
	if (auto* facility = dynamic_cast<MaintenanceFacility*>(mEditableStructure))
	{
		facility->removePersonnel();
		updateCrewButtons();
	}
}


void StructureInspector::updateCrewButtons()
{
	if (auto* facility = dynamic_cast<MaintenanceFacility*>(mEditableStructure))
	{
		btnRemoveCrew.enabled(facility->personnel() > 1);
		btnAddCrew.enabled(facility->personnel() < 10);
	}
}


void StructureInspector::onTogglePriority()
{
	if (mEditableStructure)
	{
		mEditableStructure->highPriority(!mEditableStructure->highPriority());
		updatePriorityButton();
	}
}


void StructureInspector::updatePriorityButton()
{
	if (mEditableStructure)
	{
		const bool high = mEditableStructure->highPriority();
		btnPriority.toggle(high);
		btnPriority.text(high ? "Priority: High" : "Priority: Normal");
	}
}


StringTable StructureInspector::buildGenericStringTable() const
{
	auto stringTable = buildGenericStructureAttributesStringTable(*mStructure);
	stringTable.position(mRect.position + NAS2D::Vector{constants::Margin, sWindowTitleBarHeight + constants::Margin});
	stringTable.setVerticalPadding(5);
	stringTable.computeRelativeCellPositions();
	return stringTable;
}


StringTable StructureInspector::buildSpecificStringTable(NAS2D::Point<int> position) const
{
	auto stringTable = buildingSpecificStringTable(*mStructure, mStructureManager);
	stringTable.computeRelativeCellPositions();
	stringTable.position(position);
	return stringTable;
}


void StructureInspector::drawClientArea(NAS2D::Renderer& renderer) const
{
	const auto genericStructureAttributes = buildGenericStringTable();
	const auto specificAttributeTablePosition = genericStructureAttributes.area().crossYPoint() + NAS2D::Vector{0, 20 + constants::Margin};
	const auto specificStructureAttributes = buildSpecificStringTable(specificAttributeTablePosition);

	genericStructureAttributes.draw(renderer);
	if (specificStructureAttributes.area().size.y > 0)
	{
		const int dividerY = genericStructureAttributes.area().crossYPoint().y + 10;
		renderer.drawLine(
			NAS2D::Point<int>{area().position.x + constants::Margin, dividerY},
			NAS2D::Point<int>{area().endPoint().x - constants::Margin, dividerY},
			NAS2D::Color{44, 58, 76}
		);
	}
	specificStructureAttributes.draw(renderer);
}
