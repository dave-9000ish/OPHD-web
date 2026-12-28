#include "ResearchTracker.h"

#include <algorithm>
#include <stdexcept>


bool ResearchTracker::isCompleted(int techId) const
{
	return std::find(mCompleted.begin(), mCompleted.end(), techId) != mCompleted.end();
}


bool ResearchTracker::isInProgress(int techId) const
{
	return mTechnologiesBeingResearched.contains(techId);
}


bool ResearchTracker::prerequisitesMet(const Technology& technology) const
{
	return std::ranges::all_of(technology.requiredTechnologies, [this](int techId) { return isCompleted(techId); });
}


void ResearchTracker::startResearch(int techId, int progress, int assigned)
{
	if (isCompleted(techId))
	{
		throw std::runtime_error("Can't update a technology that's already researched.");
	}

	mTechnologiesBeingResearched.insert_or_assign(techId, ResearchProgress{progress, assigned});
}


void ResearchTracker::updateResearch(int techId, int progress, int assigned)
{
	if (isCompleted(techId))
	{
		throw std::runtime_error("Can't update a technology that's already researched.");
	}

	mTechnologiesBeingResearched.at(techId) = {progress, assigned};
}


bool ResearchTracker::addProgress(const Technology& technology, int points)
{
	if (isCompleted(technology.id))
	{
		throw std::runtime_error("Can't add progress to a technology that's already researched.");
	}

	auto& researchProgress = mTechnologiesBeingResearched[technology.id];
	researchProgress.progress += points;

	if (researchProgress.progress < technology.cost)
	{
		return false;
	}

	mTechnologiesBeingResearched.erase(technology.id);
	mCompleted.push_back(technology.id);
	unqueueResearch(technology.id);
	clearActiveResearch(technology);
	return true;
}


const ResearchTracker::ResearchProgress& ResearchTracker::researchProgress(int techId) const
{
	return mTechnologiesBeingResearched.at(techId);
}


std::optional<int> ResearchTracker::activeResearch(LabType labType) const
{
	const auto it = mActiveResearch.find(labType);
	if (it == mActiveResearch.end())
	{
		return std::nullopt;
	}

	return it->second;
}


void ResearchTracker::setActiveResearch(const Technology& technology)
{
	if (isCompleted(technology.id))
	{
		throw std::runtime_error("Can't research a technology that's already researched.");
	}

	if (!prerequisitesMet(technology))
	{
		throw std::runtime_error("Can't research a technology with unmet prerequisites.");
	}

	unqueueResearch(technology.id);
	mActiveResearch.insert_or_assign(technology.labType, technology.id);
}


const std::vector<int>& ResearchTracker::queuedResearch(LabType labType) const
{
	static const std::vector<int> emptyQueue;
	const auto it = mQueuedResearch.find(labType);
	return (it == mQueuedResearch.end()) ? emptyQueue : it->second;
}


bool ResearchTracker::isQueued(int techId) const
{
	return queuePosition(techId) > 0;
}


int ResearchTracker::queuePosition(int techId) const
{
	for (const auto& [labType, queue] : mQueuedResearch)
	{
		const auto it = std::find(queue.begin(), queue.end(), techId);
		if (it != queue.end())
		{
			return static_cast<int>(it - queue.begin()) + 1;
		}
	}
	return 0;
}


void ResearchTracker::queueResearch(const Technology& technology)
{
	if (isCompleted(technology.id))
	{
		throw std::runtime_error("Can't queue a technology that's already researched.");
	}

	if (!prerequisitesMet(technology))
	{
		throw std::runtime_error("Can't queue a technology with unmet prerequisites.");
	}

	if (activeResearch(technology.labType) == technology.id || isQueued(technology.id))
	{
		return;
	}

	mQueuedResearch[technology.labType].push_back(technology.id);
}


void ResearchTracker::unqueueResearch(int techId)
{
	for (auto& [labType, queue] : mQueuedResearch)
	{
		const auto it = std::find(queue.begin(), queue.end(), techId);
		if (it != queue.end())
		{
			queue.erase(it);
			return;
		}
	}
}


std::optional<int> ResearchTracker::popNextQueuedResearch(LabType labType)
{
	const auto it = mQueuedResearch.find(labType);
	if (it == mQueuedResearch.end() || it->second.empty())
	{
		return std::nullopt;
	}

	const int nextId = it->second.front();
	it->second.erase(it->second.begin());
	return nextId;
}


int ResearchTracker::basicScienceProgress(LabType labType) const
{
	const auto it = mBasicScienceProgress.find(labType);
	return (it == mBasicScienceProgress.end()) ? 0 : it->second;
}


int ResearchTracker::basicScienceCycles(LabType labType) const
{
	const auto it = mBasicScienceCycles.find(labType);
	return (it == mBasicScienceCycles.end()) ? 0 : it->second;
}


void ResearchTracker::setBasicScienceState(LabType labType, int progress, int cycles)
{
	mBasicScienceProgress[labType] = std::max(0, progress);
	mBasicScienceCycles[labType] = std::max(0, cycles);
}


int ResearchTracker::basicScienceCycleCost(LabType labType) const
{
	return std::min(BasicScienceCycleMaxCost, BasicScienceCycleCost + basicScienceCycles(labType) * BasicScienceCycleIncrement);
}


bool ResearchTracker::addBasicScienceProgress(LabType labType, int points)
{
	if (points <= 0)
	{
		return false;
	}

	const int cost = basicScienceCycleCost(labType);
	auto& progress = mBasicScienceProgress[labType];
	progress += points;
	if (progress < cost)
	{
		return false;
	}

	progress -= cost;
	mBasicScienceCycles[labType] += 1;
	return true;
}


void ResearchTracker::clearActiveResearch(const Technology& technology)
{
	if (activeResearch(technology.labType) == technology.id)
	{
		mActiveResearch.erase(technology.labType);
	}
}
