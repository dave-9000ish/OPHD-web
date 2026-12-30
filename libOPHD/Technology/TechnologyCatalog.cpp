#include "TechnologyCatalog.h"

#include "Technology.h"

#include "../XmlSerializer.h"

#include <NAS2D/ParserHelper.h>
#include <NAS2D/ContainerUtils.h>
#include <NAS2D/StringUtils.h>
#include <NAS2D/Dictionary.h>
#include <NAS2D/Xml/XmlNode.h>
#include <NAS2D/Xml/XmlDocument.h>
#include <NAS2D/Xml/XmlElement.h>

#include <algorithm>
#include <stdexcept>


namespace
{
	std::map<std::string, Technology::Modifier::Modifies> StringToModifier =
	{
		{"agriculture", Technology::Modifier::Modifies::AgricultureEfficiency},
		{"breakdown", Technology::Modifier::Modifies::BreakdownRate},
		{"education", Technology::Modifier::Modifies::EducationEfficiency},
		{"maintenance_cost", Technology::Modifier::Modifies::MaintenanceCost},
		{"pop_fertility", Technology::Modifier::Modifies::PopulationFertility},
		{"pop_morale", Technology::Modifier::Modifies::PopulationMorale},
		{"pop_mortality", Technology::Modifier::Modifies::PopulationMortality},
		{"recycling", Technology::Modifier::Modifies::RecyclingEfficiency},
		{"smelter", Technology::Modifier::Modifies::SmelterEfficiency},
		{"structure_cost", Technology::Modifier::Modifies::StructureCost},
		{"structure_decay", Technology::Modifier::Modifies::StructureDecay}
	};


	std::map<std::string, Technology::Unlock::Unlocks> StringToUnlock =
	{
		{"disaster_prediction", Technology::Unlock::Unlocks::DisasterPrediction},
		{"robot", Technology::Unlock::Unlocks::Robot},
		{"satellite", Technology::Unlock::Unlocks::Satellite},
		{"structure", Technology::Unlock::Unlocks::Structure},
		{"vehicle", Technology::Unlock::Unlocks::Vehicle}
	};


	std::string nodeAtString(const NAS2D::Xml::XmlNode& node)
	{
		return " at (line " + std::to_string(node.row()) + ", column " + std::to_string(node.column()) + ")";
	}


	LabType toLabType(int value, const NAS2D::Xml::XmlNode& node)
	{
		if (value < static_cast<int>(LabType::Standard) || value > static_cast<int>(LabType::Hot))
		{
			throw std::runtime_error("TechnologyReader: Invalid lab_type '" + std::to_string(value) + "'" + nodeAtString(node));
		}

		return static_cast<LabType>(value);
	}


	void verifySubElementTypes(const NAS2D::Xml::XmlElement& parentElement, const std::vector<std::string>& allowedNames, const std::string& errorMessagePrefix)
	{
		for (auto subElement = parentElement.firstChildElement(); subElement; subElement = subElement->nextSiblingElement())
		{
			const auto& elementName = subElement->value();
			if (std::find(allowedNames.begin(), allowedNames.end(), elementName) == allowedNames.end())
			{
				throw std::runtime_error(errorMessagePrefix + "Unknown element '" + elementName + "'" + nodeAtString(*subElement));
			}
		}
	}


	template <typename UnaryOperation>
	auto readSubElementArray(const NAS2D::Xml::XmlElement& parentElement, const std::string& subElementName, UnaryOperation mapFunction)
		-> std::vector<std::remove_cvref_t<decltype(mapFunction(std::declval<NAS2D::Xml::XmlElement&>()))>>
	{
		using ElementType = std::remove_cvref_t<decltype(mapFunction(std::declval<NAS2D::Xml::XmlElement&>()))>;

		std::vector<ElementType> results;
		for (auto subElement = parentElement.firstChildElement(subElementName); subElement; subElement = subElement->nextSiblingElement(subElementName))
		{
			results.push_back(mapFunction(*subElement));
		}
		return results;
	}


	NAS2D::Dictionary readAttributesAndSubValues(NAS2D::Xml::XmlElement& element)
	{
		auto attributes = NAS2D::attributesToDictionary(element);
		for (auto subElement = element.firstChildElement(); subElement; subElement = subElement->nextSiblingElement())
		{
			const auto& elementName = subElement->value();
			const auto& elementValue = subElement->getText();
			if (!elementValue.empty())
			{
				attributes.set(elementName, elementValue);
			}
		}
		return attributes;
	}


	Technology::Modifier elementToModifier(const NAS2D::Xml::XmlElement& element)
	{
		return Technology::Modifier{
			StringToModifier.at(element.attribute("type")),
			std::stof(element.getText())
		};
	}


	Technology::Unlock elementToUnlock(const NAS2D::Xml::XmlElement& element) {
		return Technology::Unlock{
			StringToUnlock.at(element.attribute("type")),
			element.getText()
		};
	}


	Technology readTechnology(NAS2D::Xml::XmlElement& technology)
	{
		const auto dictionary = readAttributesAndSubValues(technology);

		try
		{
			NAS2D::reportMissingOrUnexpected(dictionary.keys(), {"id", "lab_type", "cost", "name", "icon_index"}, {"description", "requires", "effects", "icon_index"});
		}
		catch(std::exception& error)
		{
			throw std::runtime_error("TechnologyReader: " + std::string{error.what()} + nodeAtString(technology));
		}

		const auto stoi = [](const auto& string) { return std::stoi(string); };

		Technology tech = {
			dictionary.get("name"),
			dictionary.get("description", std::string{""}),
			dictionary.get<int>("id"),
			toLabType(dictionary.get<int>("lab_type"), technology),
			dictionary.get<int>("cost"),
			dictionary.get<int>("icon_index"),
			NAS2D::mapToVector(NAS2D::split(dictionary.get("requires", std::string{""})), stoi),
			{},
			{}
		};

		if (const auto* techElement = technology.firstChildElement("effects"))
		{
			verifySubElementTypes(*techElement, {"modifier", "unlock"}, "TechnologyReader: ");

			tech.modifiers = readSubElementArray(*techElement, "modifier", elementToModifier);
			tech.unlocks = readSubElementArray(*techElement, "unlock", elementToUnlock);
		}

		return tech;
	}


	std::vector<Technology> readTechnologiesInCategory(NAS2D::Xml::XmlElement& category)
	{
		std::vector<Technology> technologies;
		for (auto technologyNode = category.firstChildElement(); technologyNode; technologyNode = technologyNode->nextSiblingElement())
		{
			const auto tech = readTechnology(*technologyNode);

			const auto it = std::find_if(technologies.begin(), technologies.end(), [tech](const Technology& technology) { return technology.id == tech.id; });
			if (it != technologies.end())
			{
				throw std::runtime_error("TechnologyReader: Technology ID redefinition '" + std::to_string(tech.id) + "'" + nodeAtString(*technologyNode));
			}

			technologies.push_back(tech);
		}
		return technologies;
	}


	std::vector<TechnologyCatalog::Category> readCategories(NAS2D::Xml::XmlElement& node)
	{
		std::vector<TechnologyCatalog::Category> categories;
		for (auto category = &node; category; category = category->nextSiblingElement())
		{
			const auto attributes = NAS2D::attributesToDictionary(*category);
			const std::string name = attributes.get("name");

			for (const auto& cat : categories)
			{
				if (cat.name == name)
				{
					throw std::runtime_error("TechnologyReader: Category redefinition '" + name + "'" + nodeAtString(*category));
				}
			}
			
			const TechnologyCatalog::Category newCategory{attributes.get<int>("icon_index"), name, readTechnologiesInCategory(*category)};
			categories.push_back(newCategory);
		}

		return categories;
	}


	Technology* findTech(std::vector<TechnologyCatalog::Category>& categories, int id)
	{
		for (auto& category : categories)
		{
			for (auto& tech : category.technologies)
			{
				if (tech.id == id)
				{
					return &tech;
				}
			}
		}
		return nullptr;
	}


	TechnologyCatalog::Category* findCategory(std::vector<TechnologyCatalog::Category>& categories, const std::string& name)
	{
		for (auto& category : categories)
		{
			if (category.name == name)
			{
				return &category;
			}
		}
		return nullptr;
	}


	void replaceAll(std::string& text, const std::string& from, const std::string& to)
	{
		if (from.empty()) { return; }
		std::size_t pos = 0;
		while ((pos = text.find(from, pos)) != std::string::npos)
		{
			text.replace(pos, from.size(), to);
			pos += to.size();
		}
	}


	void patchTech(
		std::vector<TechnologyCatalog::Category>& categories,
		int id,
		LabType labType,
		int cost,
		std::vector<int> requiresIds,
		std::vector<Technology::Modifier> modifiers,
		std::vector<Technology::Unlock> unlocks,
		const std::string& nameOverride = "",
		const std::string& descriptionOverride = ""
	)
	{
		auto* tech = findTech(categories, id);
		if (!tech)
		{
			return;
		}
		tech->labType = labType;
		tech->cost = cost;
		tech->requiredTechnologies = std::move(requiresIds);
		tech->modifiers = std::move(modifiers);
		tech->unlocks = std::move(unlocks);
		if (!nameOverride.empty())
		{
			tech->name = nameOverride;
		}
		if (!descriptionOverride.empty())
		{
			tech->description = descriptionOverride;
		}
	}


	void applyTechTreeOverhaul(std::vector<TechnologyCatalog::Category>& categories)
	{
		using Mod = Technology::Modifier;
		using ModType = Technology::Modifier::Modifies;
		using Unl = Technology::Unlock;
		using UnlType = Technology::Unlock::Unlocks;

		// Physics
		patchTech(categories, 1000, LabType::Standard, 60, {},
			{},
			{Unl{UnlType::Structure, "CommTower2"}});
		patchTech(categories, 1010, LabType::Hot, 110, {1000, 5030},
			{},
			{Unl{UnlType::Structure, "CommTower3"}});
		patchTech(categories, 1020, LabType::Standard, 90, {1010},
			{},
			{Unl{UnlType::Structure, "OrbitalCommsLink"}});
		patchTech(categories, 1030, LabType::Standard, 120, {1020, 5030},
			{},
			{Unl{UnlType::Satellite, "Commsat"}},
			"",
			"By synchronizing surface relay transponders with precision orbital beacons, our engineers can maintain uninterrupted telemetry links with satellites circling the planet. This breakthrough enables deployment of dedicated Commsats for global planetary coverage.");
		patchTech(categories, 1100, LabType::Standard, 80, {5000},
			{},
			{Unl{UnlType::Structure, "HotLaboratory"}},
			"",
			"Foundational studies in high-energy physics, radiation shielding, and thermal containment lay the groundwork for dedicated surface Hot Laboratories capable of conducting hazardous experimental research.");
		patchTech(categories, 1110, LabType::Hot, 140, {1100, 3210},
			{Mod{ModType::StructureCost, 0.05f}},
			{});
		patchTech(categories, 1120, LabType::Hot, 150, {1110, 3000},
			{Mod{ModType::BreakdownRate, 0.05f}},
			{},
			"",
			"Magnetic confinement chambers and adaptive field coils allow superheated plasma to be held stably away from structural walls. This milestone is essential for sustained fusion power and high-energy launch systems.");
		patchTech(categories, 1130, LabType::Hot, 200, {1120, 3020},
			{},
			{Unl{UnlType::Structure, "FusionReactor"}});

		// Material Science
		patchTech(categories, 3000, LabType::Hot, 75, {1100},
			{Mod{ModType::SmelterEfficiency, 0.05f}},
			{},
			"",
			"Investigating ionized gas behavior under low-pressure atmospheric conditions unlocks new thermal techniques for ore refinement, surface treatment, and high-energy containment.");
		patchTech(categories, 3010, LabType::Hot, 90, {3000},
			{Mod{ModType::StructureCost, 0.03f}},
			{},
			"",
			"Applying plasma arcs directly to colony fabrication allows cleaner cuts, denser welds, and lower structural waste across surface and underground construction.");
		patchTech(categories, 3020, LabType::Hot, 110, {3010},
			{Mod{ModType::SmelterEfficiency, 0.05f}},
			{},
			"",
			"Controlled plasma torches accelerate ore separation and alloy purification, giving smelters higher yield per raw batch while reducing thermal wear.");
		patchTech(categories, 3030, LabType::Hot, 110, {3020},
			{Mod{ModType::StructureCost, 0.04f}},
			{},
			"",
			"Precision plasma etching enables micro-patterned structural panels and radiation-tolerant coatings that reduce material consumption in advanced facilities.");
		patchTech(categories, 3040, LabType::Hot, 95, {3010},
			{Mod{ModType::MaintenanceCost, 0.05f}},
			{});
		patchTech(categories, 3050, LabType::Hot, 95, {3000},
			{Mod{ModType::RecyclingEfficiency, 0.08f}},
			{});
		patchTech(categories, 3060, LabType::Hot, 120, {3010},
			{Mod{ModType::MaintenanceCost, 0.05f}},
			{});
		patchTech(categories, 3070, LabType::Hot, 120, {3020},
			{Mod{ModType::StructureDecay, 0.10f}},
			{});
		patchTech(categories, 3200, LabType::Standard, 80, {4010},
			{Mod{ModType::SmelterEfficiency, 0.05f}},
			{},
			"",
			"Adapting classical metallurgy to alien ore compositions yields stronger local alloys and improves recovery rates across colony smelting operations.");
		patchTech(categories, 3210, LabType::Standard, 110, {3200},
			{Mod{ModType::StructureDecay, 0.08f}},
			{},
			"",
			"Engineered composite alloys resist micrometeorite pitting, dust abrasion, and extreme thermal cycling, extending structural longevity across the colony.");
		patchTech(categories, 3220, LabType::Standard, 100, {3200},
			{Mod{ModType::SmelterEfficiency, 0.08f}},
			{},
			"",
			"Multi-stage chemical and mechanical ore separation extracts significantly more refined metals and minerals from every truckload hauled from the mines.");
		patchTech(categories, 3230, LabType::Standard, 140, {3210, 3220},
			{},
			{Unl{UnlType::Structure, "Smelter2"}});
		patchTech(categories, 3300, LabType::Standard, 110, {5010, 6010},
			{},
			{Unl{UnlType::Structure, "SolarPanel2"}});

		// Planetary Science
		patchTech(categories, 4000, LabType::Standard, 50, {},
			{Mod{ModType::SmelterEfficiency, 0.05f}},
			{});
		patchTech(categories, 4010, LabType::Standard, 80, {4000},
			{Mod{ModType::SmelterEfficiency, 0.05f}, Mod{ModType::RecyclingEfficiency, 0.05f}},
			{});

		if (auto* materialScience = findCategory(categories, "Material Science"))
		{
			if (!findTech(categories, 3055))
			{
				materialScience->technologies.push_back(Technology{
					"Closed-Loop Waste Reclamation",
					"Closed-loop plasma separation and slag refining allow Recycling Facilities to recover usable metals and minerals directly from colony biowaste streams. Each active Recycling Facility processing residential biowaste reclaims +1 Common Metals and +1 Common Minerals per turn.",
					3055,
					LabType::Standard,
					110,
					2,
					{3050, 4010},
					{Mod{ModType::RecyclingEfficiency, 0.05f}},
					{Unl{UnlType::Structure, "RecyclingReclamation"}}
				});
			}
		}

		if (auto* planetaryScience = findCategory(categories, "Planetary Science"))
		{
			if (!findTech(categories, 4020))
			{
				planetaryScience->technologies.push_back(Technology{
					"Deep Core Mining",
					"Superconducting thermal-bore shafts let Mine Facilities drill past planetary max depth into an inexhaustible core ore seam (still hauled and smelted).",
					4020,
					LabType::Hot,
					210,
					2,
					{4010, 3220, 3020, 1110, 5084},
					{},
					{Unl{UnlType::Structure, "DeepCoreMining"}}
				});
			}

			if (!findTech(categories, 4030))
			{
				planetaryScience->technologies.push_back(Technology{
					"Atmospheric Engineering",
					"Industrial gas processors extract subsurface volatiles and emit controlled greenhouse compounds to thicken planetary atmospheric pressure over time.",
					4030,
					LabType::Hot,
					150,
					2,
					{4010, 3050},
					{},
					{Unl{UnlType::Structure, "AtmosphereProcessor"}}
				});
			}

			if (!findTech(categories, 4040))
			{
				planetaryScience->technologies.push_back(Technology{
					"Orbital Climate Control",
					"Uses the Mass Driver to deploy Orbital Solar Mirrors or Sunshades and redirect icy comets to raise temperature and stabilize liquid water.",
					4040,
					LabType::Hot,
					190,
					2,
					{4030, 6130},
					{},
					{Unl{UnlType::Satellite, "OrbitalClimateMissions"}}
				});
			}

			if (!findTech(categories, 4050))
			{
				planetaryScience->technologies.push_back(Technology{
					"Planetary Eco-Seeding",
					"Engineered extremophile cyanobacteria and pioneer flora turn warmed wet basins into an oxygen-rich living biosphere, enabling a breathable world.",
					4050,
					LabType::Hot,
					210,
					2,
					{4030, 3055, 7020},
					{},
					{Unl{UnlType::Structure, "PlanetaryEcoSeeding"}}
				});
			}
		}

		// Computer Science & Engineering
		patchTech(categories, 5000, LabType::Standard, 55, {},
			{Mod{ModType::StructureCost, 0.02f}},
			{});
		patchTech(categories, 5010, LabType::Standard, 80, {5000},
			{Mod{ModType::MaintenanceCost, 0.03f}},
			{});
		patchTech(categories, 5020, LabType::Standard, 100, {5010},
			{Mod{ModType::StructureCost, 0.03f}},
			{});
		patchTech(categories, 5030, LabType::Hot, 130, {5020},
			{Mod{ModType::MaintenanceCost, 0.04f}},
			{});
		patchTech(categories, 5040, LabType::Hot, 180, {5030},
			{Mod{ModType::BreakdownRate, 0.20f}},
			{});
		patchTech(categories, 5050, LabType::Standard, 75, {5020},
			{},
			{Unl{UnlType::Robot, "placeholder_faster_robots"}});
		patchTech(categories, 5060, LabType::Hot, 110, {5050, 5030},
			{Mod{ModType::StructureCost, 0.03f}},
			{Unl{UnlType::Robot, "placeholder_robots_work_faster"}});
		patchTech(categories, 5070, LabType::Hot, 160, {5069},
			{Mod{ModType::MaintenanceCost, 0.05f}},
			{Unl{UnlType::Structure, "HumanoidAutomation"}});
		patchTech(categories, 5080, LabType::Standard, 70, {},
			{Mod{ModType::PopulationMorale, 0.02f}},
			{});
		patchTech(categories, 5081, LabType::Standard, 80, {5080},
			{Mod{ModType::EducationEfficiency, 0.10f}},
			{Unl{UnlType::Structure, "ExpertSystemsResearch"}});
		patchTech(categories, 5082, LabType::Standard, 85, {5080},
			{},
			{Unl{UnlType::Structure, "RobotCommand1Boost"}});
		patchTech(categories, 5055, LabType::Standard, 110, {5081, 5082},
			{},
			{Unl{UnlType::Structure, "RobotCommand2"}});
		patchTech(categories, 5083, LabType::Standard, 90, {5081, 5050},
			{},
			{Unl{UnlType::Robot, "placeholder_robots_work_faster"}});
		patchTech(categories, 5069, LabType::Hot, 180, {5060, 5083},
			{},
			{Unl{UnlType::Structure, "AgiColonyOptimization"}});
		patchTech(categories, 5001, LabType::Standard, 55, {},
			{Mod{ModType::MaintenanceCost, 0.02f}},
			{Unl{UnlType::Structure, "University"}});
		patchTech(categories, 5084, LabType::Standard, 120, {5083, 4010},
			{Mod{ModType::SmelterEfficiency, 0.05f}},
			{Unl{UnlType::Satellite, "SurveySat"}});
		patchTech(categories, 5002, LabType::Standard, 75, {5001},
			{Mod{ModType::BreakdownRate, 0.08f}},
			{});
		patchTech(categories, 5003, LabType::Standard, 85, {5001},
			{},
			{Unl{UnlType::Structure, "placeholder_factory_production_upgrade"}});
		patchTech(categories, 5004, LabType::Standard, 85, {5001},
			{},
			{Unl{UnlType::Structure, "placeholder_research_speed_upgrade"}});
		patchTech(categories, 5005, LabType::Standard, 140, {5003, 5004, 5002},
			{},
			{Unl{UnlType::Structure, "Commercial"}});

		// Astronomy
		patchTech(categories, 6000, LabType::Standard, 65, {},
			{},
			{Unl{UnlType::Structure, "AstrophysicsResearch"}});
		patchTech(categories, 6010, LabType::Standard, 85, {6000},
			{},
			{Unl{UnlType::Structure, "SolarPhysicsBoost"}});
		patchTech(categories, 6020, LabType::Standard, 100, {6010},
			{},
			{Unl{UnlType::DisasterPrediction, "solar_storm"}});
		patchTech(categories, 6100, LabType::Standard, 50, {},
			{Mod{ModType::PopulationMorale, 0.02f}},
			{});
		patchTech(categories, 6110, LabType::Standard, 95, {6100, 6000},
			{},
			{Unl{UnlType::DisasterPrediction, "meteors"}});
		patchTech(categories, 6120, LabType::Standard, 140, {6110, 6020, 5055, 3300},
			{},
			{
				Unl{UnlType::Structure, "SolarPlant"},
				Unl{UnlType::Satellite, "SolarPowerSat"}
			},
			"Orbital Mechanics");

		if (auto* astronomy = findCategory(categories, "Astronomy"))
		{
			if (!findTech(categories, 6130))
			{
				astronomy->technologies.push_back(Technology{
					"Electromagnetic Mass Driver",
					"Superconducting induction rails and synchronized guidance systems allow payloads to be accelerated directly off the planetary surface into orbit. Constructing a Mass Driver unlocks orbital satellite launches and brings the colony within reach of permanent offworld expansion.",
					6130,
					LabType::Hot,
					220,
					794,
					{6120, 1110, 1030, 3210},
					{},
					{Unl{UnlType::Structure, "MassDriver"}}
				});
			}

			if (!findTech(categories, 6140))
			{
				astronomy->technologies.push_back(Technology{
					"Orbital Colony Architecture",
					"Combining fusion power engineering, radiation-hardened habitats, deep orbital telemetry, and colony-wide immunity protocols enables the construction of the final Orbital Colony Payload. Firing this payload completes the colony's historic mission to humanity's next frontier.",
					6140,
					LabType::Hot,
					260,
					813,
					{6130, 1130, 7020, 5084},
					{},
					{Unl{UnlType::Satellite, "OrbitalColonyPayload"}}
				});
			}
		}

		// Health and Wellness
		patchTech(categories, 7010, LabType::Standard, 50, {},
			{},
			{Unl{UnlType::DisasterPrediction, "plague"}});
		patchTech(categories, 7020, LabType::Hot, 140, {7010, 5020},
			{Mod{ModType::PopulationMorale, 0.10f}},
			{Unl{UnlType::DisasterPrediction, "no_more_plagues_placeholder"}});
		patchTech(categories, 7030, LabType::Standard, 55, {},
			{Mod{ModType::PopulationMorale, 0.05f}},
			{Unl{UnlType::Structure, "RecreationCenter"}});
		patchTech(categories, 7040, LabType::Standard, 65, {7030},
			{},
			{Unl{UnlType::Structure, "Nursery"}});
		patchTech(categories, 7050, LabType::Standard, 75, {7070},
			{Mod{ModType::PopulationFertility, 0.05f}},
			{});
		patchTech(categories, 7060, LabType::Standard, 110, {7050},
			{
				Mod{ModType::PopulationFertility, 0.10f},
				Mod{ModType::PopulationMorale, 0.02f},
				Mod{ModType::PopulationMortality, 0.02f}
			},
			{});
		patchTech(categories, 7070, LabType::Standard, 50, {},
			{Mod{ModType::PopulationMortality, 0.05f}},
			{Unl{UnlType::Structure, "MedicalCenter"}});
		patchTech(categories, 8011, LabType::Standard, 95, {5081, 5050, 7070},
			{Mod{ModType::PopulationMortality, 0.10f}},
			{});

		// Fix upstream XML typos across names and descriptions
		for (auto& category : categories)
		{
			for (auto& tech : category.technologies)
			{
				replaceAll(tech.name, "Oribtal", "Orbital");
				replaceAll(tech.description, "egineers", "engineers");
				replaceAll(tech.description, "Miner Processing", "Mineral Processing");
				replaceAll(tech.description, "ruidmentary", "rudimentary");
				replaceAll(tech.description, "Aritficial", "Artificial");
				replaceAll(tech.description, "Offpsring", "Offspring");
				replaceAll(tech.description, "congential", "congenital");
			}
		}
	}
}


TechnologyCatalog::TechnologyCatalog(const std::string& techFile)
{
	auto xmlDocument = openXmlFile(techFile, "technology");
	auto root = xmlDocument.firstChildElement("technology");
	if (!root) { return; }

	auto firstCategory = root->firstChildElement("category");
	if (!firstCategory) { return; }
	mCategories = readCategories(*firstCategory);
	applyTechTreeOverhaul(mCategories);
}


TechnologyCatalog::TechnologyCatalog(NAS2D::Xml::XmlDocument& xmlDocument)
{
	auto root = xmlDocument.firstChildElement("technology");
	if (!root) { return; }

	auto firstCategory = root->firstChildElement("category");
	if (!firstCategory) { return; }
	mCategories = readCategories(*firstCategory);
	applyTechTreeOverhaul(mCategories);
}


const std::vector<std::string> TechnologyCatalog::categoryNames()
{
	std::vector<std::string> categoryNames;
	for (const auto& category : mCategories)
	{
		categoryNames.push_back(category.name);
	}

	return categoryNames;
}


const Technology& TechnologyCatalog::technologyFromId(int id) const
{
	for (const auto& category : mCategories)
	{
		const auto& techList = category.technologies;
		const auto it = std::find_if(techList.begin(), techList.end(), [id](const Technology& tech) { return tech.id == id; });

		if (it != techList.end())
		{
			return (*it);
		}
	}

	throw std::runtime_error("TechnologyReader: Requested technology id '" + std::to_string(id) + "' not found.");
}


const std::string& TechnologyCatalog::categoryName(int techId) const
{
	for (const auto& category : mCategories)
	{
		if (std::ranges::find(category.technologies, techId, &Technology::id) != category.technologies.end())
		{
			return category.name;
		}
	}

	throw std::runtime_error("TechnologyCatalog: No category found for technology id '" + std::to_string(techId) + "'.");
}


const std::vector<Technology>& TechnologyCatalog::technologiesInCategory(const std::string& categoryName) const
{
	for (const auto& category : mCategories)
	{
		if (category.name == categoryName)
		{
			return category.technologies;
		}
	}
	
	throw std::runtime_error("No category named '" + categoryName + "' found in catalog.");
}
