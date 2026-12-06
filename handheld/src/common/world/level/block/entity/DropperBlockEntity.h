/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/DispenserBlockEntity.h"

class DropperBlockEntity : public DispenserBlockEntity {
public:
	explicit DropperBlockEntity(const BlockPos& pos);

	std::string getName() const override;

	Container* getAttachedContainer(BlockSource& region);
	bool pushOutItems(BlockSource& region, Container* container);
	bool pushOutItems(BlockSource& region, const BlockPos& pos, FacingID face);
};
