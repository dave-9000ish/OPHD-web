#pragma once

#include <cstddef>
#include <vector>


namespace NAS2D::Xml
{
	class XmlElement;
}


struct ColonySnapshot
{
	int turn{0};
	int population{0};
	int births{0};
	int deaths{0};
	int morale{0};
	int meanCrime{0};
	int maxCrime{0};
	int food{0};
	int foodCapacity{0};
	int powerAvailable{0};
	int powerProduction{0};
	int commonMetals{0};
	int commonMinerals{0};
	int rareMetals{0};
	int rareMinerals{0};
};


class ColonyHistory
{
public:
	static constexpr std::size_t MaxSnapshots = 500;

	void record(const ColonySnapshot& snapshot);
	void clear();

	const std::vector<ColonySnapshot>& snapshots() const { return mSnapshots; }
	bool empty() const { return mSnapshots.empty(); }
	std::size_t size() const { return mSnapshots.size(); }

	int crimeRisingStreak(int minCrimeThreshold) const;
	int foodDeficitStreak() const;
	int estimatedFoodTurnsLeft() const;

	NAS2D::Xml::XmlElement* serialize() const;
	void deserialize(const NAS2D::Xml::XmlElement* element);

private:
	std::vector<ColonySnapshot> mSnapshots;
};
