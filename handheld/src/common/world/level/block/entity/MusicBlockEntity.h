/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"

class MusicBlockEntity : public BlockEntity {
public:
	explicit MusicBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;

	void tune();
	void playNote(BlockSource& region, const BlockPos& pos);

	bool mOn = false;
	char mNote = 0;
};
