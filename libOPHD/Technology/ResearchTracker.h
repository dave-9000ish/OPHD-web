#pragma once

#include "Technology.h"

#include <map>
#include <optional>
#include <vector>


class ResearchTracker
{
public:
	struct ResearchProgress
	{
		int progress;
		int scientistsAssigned;
	};


	const std::vector<int>& completedResearch() const
	{
		return mCompleted;
	}


	const std::map<int, ResearchProgress>& currentResearch() const
	{
		return mTechnologiesBeingResearched;
	}


	void addCompletedResearch(int techId)
	{
		mCompleted.push_back(techId);
	}


	bool isCompleted(int techId) const;
	bool isInProgress(int techId) const;
	bool prerequisitesMet(const Technology& technology) const;

	void startResearch(int techId, int progress, int assigned);
	void updateResearch(int techId, int progress, int assigned);
	bool addProgress(const Technology& technology, int points);
	const ResearchProgress& researchProgress(int techId) const;

	std::optional<int> activeResearch(LabType labType) const;
	void setActiveResearch(const Technology& technology);

	const std::vector<int>& queuedResearch(LabType labType) const;
	bool isQueued(int techId) const;
	int queuePosition(int techId) const;
	void queueResearch(const Technology& technology);
	void unqueueResearch(int techId);
	std::optional<int> popNextQueuedResearch(LabType labType);

	static constexpr int BasicScienceCycleCost{100};
	static constexpr int BasicScienceCycleIncrement{50};
	static constexpr int BasicScienceCycleMaxCost{400};
	int basicScienceCycleCost(LabType labType) const;
	int basicScienceProgress(LabType labType) const;
	int basicScienceCycles(LabType labType) const;
	void setBasicScienceState(LabType labType, int progress, int cycles);
	bool addBasicScienceProgress(LabType labType, int points);


private:
	void clearActiveResearch(const Technology& technology);

	std::vector<int> mCompleted;
	std::map<int, ResearchProgress> mTechnologiesBeingResearched;
	std::map<LabType, int> mActiveResearch;
	std::map<LabType, std::vector<int>> mQueuedResearch;
	std::map<LabType, int> mBasicScienceProgress;
	std::map<LabType, int> mBasicScienceCycles;
};
