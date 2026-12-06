/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/entity/ai/goal/GoalSelector.h"

void GoalSelector::addGoal(int priority, Unique<Goal> goal) {
	if (!goal) return;
	InternalGoal entry;
	entry.mGoal = std::move(goal);
	entry.mPriority = priority;
	mGoals.push_back(std::move(entry));
}

bool GoalSelector::_canCoExist(const InternalGoal& a, const InternalGoal& b) {
	return (a.mGoal->getRequiredControlFlags() & b.mGoal->getRequiredControlFlags()) == 0;
}

bool GoalSelector::_canUseInSystem(const InternalGoal& goal) const {
	for (const InternalGoal& other : mGoals) {
		if (&other == &goal || !other.mUsed) {
			continue;
		}
		if (_canCoExist(goal, other)) {
			continue;
		}
		if (goal.mPriority < other.mPriority) {
			if (!other.mGoal->canInterrupt()) {
				return false;
			}
		} else {
			return false;
		}
	}
	return true;
}

void GoalSelector::tick() {
	// Pass 1: validate active goals and activate new eligible goals (0x00adbe76)
	for (InternalGoal& g : mGoals) {
		if (g.mUsed) {
			if (!_canUseInSystem(g) || !g.mGoal->canContinueToUse()) {
				g.mGoal->stop();
				g.mUsed = false;
				g.mToStart = false;
			}
		}
		if (!g.mUsed) {
			if (_canUseInSystem(g) && g.mGoal->canUse()) {
				for (InternalGoal& other : mGoals) {
					if (&other != &g && other.mUsed && !_canCoExist(g, other) && g.mPriority < other.mPriority) {
						other.mGoal->stop();
						other.mUsed = false;
						other.mToStart = false;
					}
				}
				g.mUsed = true;
				g.mToStart = true;
			}
		}
	}

	// Pass 2: start newly activated goals and tick all active goals
	for (InternalGoal& g : mGoals) {
		if (g.mToStart) {
			g.mGoal->start();
			g.mToStart = false;
		}
		if (g.mUsed) {
			g.mGoal->tick();
		}
	}
}

void GoalSelector::stopGoals() {
	for (InternalGoal& g : mGoals) {
		if (g.mUsed) {
			g.mGoal->stop();
			g.mUsed = false;
		}
		g.mToStart = false;
	}
}

void GoalSelector::clearGoals() {
	stopGoals();
	mGoals.clear();
}
