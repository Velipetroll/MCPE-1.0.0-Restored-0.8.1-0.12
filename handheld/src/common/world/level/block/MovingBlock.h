/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/EntityBlock.h"

class MovingBlock : public EntityBlock {
public:
	MovingBlock(const std::string& nameId, int id);

	bool canBeSilkTouched() const override { return false; }
	ItemInstance asItemInstance(BlockSource& region, const BlockPos& pos, int blockData) const override;
	const AABB& getVisualShape(BlockSource& region, const BlockPos& pos, AABB& bufferAABB, bool isClipping = false) const override;
	const AABB& getAABB(BlockSource& region, const BlockPos& pos, AABB& bufferValue, int optionalData = 0, bool isClipping = false, int clipData = 0) const override;
};
