/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"

class DaylightDetectorBlockEntity : public BlockEntity {
public:
	explicit DaylightDetectorBlockEntity(const BlockPos& pos);

	void tick(BlockSource& region) override;
};
