#include "StructureColor.h"

#include "../MapObjects/StructureState.h"

#include <map>


namespace
{
	const std::map<StructureState, NAS2D::Color> structureColorTable
	{
		{StructureState::UnderConstruction, NAS2D::Color{155, 170, 190, 150}},
		{StructureState::Operational, NAS2D::Color{82, 224, 146}},
		{StructureState::Idle, NAS2D::Color{82, 224, 146, 125}},
		{StructureState::Disabled, NAS2D::Color{238, 92, 92}},
		{StructureState::Destroyed, NAS2D::Color{238, 92, 92}}
	};


	const std::map<StructureState, NAS2D::Color> structureTextColorTable
	{
		{StructureState::UnderConstruction, NAS2D::Color{175, 190, 210, 180}},
		{StructureState::Operational, NAS2D::Color{82, 224, 146}},
		{StructureState::Idle, NAS2D::Color{82, 224, 146, 125}},
		{StructureState::Disabled, NAS2D::Color{238, 92, 92}},
		{StructureState::Destroyed, NAS2D::Color{238, 92, 92}}
	};
}


NAS2D::Color structureColorFromIndex(StructureState structureState)
{
	return structureColorTable.at(structureState);
}


NAS2D::Color structureTextColorFromIndex(StructureState structureState)
{
	return structureTextColorTable.at(structureState);
}
