/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "CommonTypes.h"
#include "world/entity/ai/goal/Goal.h"
#include "world/entity/ai/goal/MobAIContext.h"
#include "world/entity/data/EntityDefinitionRegistry.h"

class GoalFactory {
public:
	static Unique<Goal> createGoal(const GoalDefinition& def, MobAIContext& ctx);
};
