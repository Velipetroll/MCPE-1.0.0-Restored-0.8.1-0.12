/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "CommonTypes.h"
#include "world/entity/ai/goal/Goal.h"
#include <vector>

class GoalSelector {
public:
	struct InternalGoal {
		Unique<Goal> mGoal;
		int mPriority = 0;
		bool mUsed = false;
		bool mToStart = false;
	};

	void addGoal(int priority, Unique<Goal> goal);
	void tick();
	void stopGoals();
	void clearGoals();

	const std::vector<InternalGoal>& getGoals() const { return mGoals; }

private:
	static bool _canCoExist(const InternalGoal& a, const InternalGoal& b);
	bool _canUseInSystem(const InternalGoal& goal) const;

	std::vector<InternalGoal> mGoals;
};
