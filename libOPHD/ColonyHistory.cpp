#include "ColonyHistory.h"

#include <NAS2D/Dictionary.h>
#include <NAS2D/ParserHelper.h>
#include <NAS2D/Xml/XmlElement.h>

#include <algorithm>
#include <cmath>


namespace
{
	int readIntAttr(const NAS2D::Dictionary& dict, const char* name, int fallback = 0)
	{
		return dict.get<int>(name, fallback);
	}
}


void ColonyHistory::record(const ColonySnapshot& snapshot)
{
	if (!mSnapshots.empty() && mSnapshots.back().turn == snapshot.turn)
	{
		mSnapshots.back() = snapshot;
		return;
	}

	mSnapshots.push_back(snapshot);
	if (mSnapshots.size() > MaxSnapshots)
	{
		mSnapshots.erase(mSnapshots.begin(), mSnapshots.begin() + static_cast<std::ptrdiff_t>(mSnapshots.size() - MaxSnapshots));
	}
}


void ColonyHistory::clear()
{
	mSnapshots.clear();
}


int ColonyHistory::crimeRisingStreak(int minCrimeThreshold) const
{
	if (mSnapshots.size() < 2 || mSnapshots.back().meanCrime < minCrimeThreshold)
	{
		return 0;
	}

	int streak = 0;
	for (std::size_t i = mSnapshots.size() - 1; i > 0; --i)
	{
		const int curr = mSnapshots[i].meanCrime;
		const int prev = mSnapshots[i - 1].meanCrime;
		if (curr > prev)
		{
			++streak;
		}
		else
		{
			break;
		}
	}
	return streak;
}


int ColonyHistory::foodDeficitStreak() const
{
	if (mSnapshots.size() < 2)
	{
		return 0;
	}

	int streak = 0;
	for (std::size_t i = mSnapshots.size() - 1; i > 0; --i)
	{
		if (mSnapshots[i].food < mSnapshots[i - 1].food)
		{
			++streak;
		}
		else
		{
			break;
		}
	}
	return streak;
}


int ColonyHistory::estimatedFoodTurnsLeft() const
{
	if (mSnapshots.size() < 2)
	{
		return -1;
	}

	const std::size_t window = std::min<std::size_t>(3, mSnapshots.size() - 1);
	const std::size_t endIdx = mSnapshots.size() - 1;
	const std::size_t startIdx = endIdx - window;
	const int delta = mSnapshots[endIdx].food - mSnapshots[startIdx].food;
	if (delta >= 0)
	{
		return -1;
	}

	const double avgDrain = static_cast<double>(-delta) / static_cast<double>(window);
	if (avgDrain <= 0.0)
	{
		return -1;
	}
	return std::max(1, static_cast<int>(std::ceil(static_cast<double>(mSnapshots[endIdx].food) / avgDrain)));
}


NAS2D::Xml::XmlElement* ColonyHistory::serialize() const
{
	auto* root = new NAS2D::Xml::XmlElement("colony_history");
	for (const auto& s : mSnapshots)
	{
		auto* el = new NAS2D::Xml::XmlElement("s");
		el->attribute("t", s.turn);
		el->attribute("pop", s.population);
		el->attribute("b", s.births);
		el->attribute("d", s.deaths);
		el->attribute("m", s.morale);
		el->attribute("cr", s.meanCrime);
		el->attribute("mcr", s.maxCrime);
		el->attribute("f", s.food);
		el->attribute("fc", s.foodCapacity);
		el->attribute("pa", s.powerAvailable);
		el->attribute("pp", s.powerProduction);
		el->attribute("cm", s.commonMetals);
		el->attribute("cn", s.commonMinerals);
		el->attribute("rm", s.rareMetals);
		el->attribute("rn", s.rareMinerals);
		root->linkEndChild(el);
	}
	return root;
}


void ColonyHistory::deserialize(const NAS2D::Xml::XmlElement* element)
{
	mSnapshots.clear();
	if (!element)
	{
		return;
	}

	for (const auto* el = element->firstChildElement("s"); el != nullptr; el = el->nextSiblingElement("s"))
	{
		const auto d = NAS2D::attributesToDictionary(*el);
		ColonySnapshot s{};
		s.turn = readIntAttr(d, "t");
		s.population = readIntAttr(d, "pop");
		s.births = readIntAttr(d, "b");
		s.deaths = readIntAttr(d, "d");
		s.morale = readIntAttr(d, "m");
		s.meanCrime = readIntAttr(d, "cr");
		s.maxCrime = readIntAttr(d, "mcr");
		s.food = readIntAttr(d, "f");
		s.foodCapacity = readIntAttr(d, "fc");
		s.powerAvailable = readIntAttr(d, "pa");
		s.powerProduction = readIntAttr(d, "pp");
		s.commonMetals = readIntAttr(d, "cm");
		s.commonMinerals = readIntAttr(d, "cn");
		s.rareMetals = readIntAttr(d, "rm");
		s.rareMinerals = readIntAttr(d, "rn");
		record(s);
	}
}
