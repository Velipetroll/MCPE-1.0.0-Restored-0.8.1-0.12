/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"

class EndPortalBlockEntity : public BlockEntity {
public:
	explicit EndPortalBlockEntity(const BlockPos& pos);
};
