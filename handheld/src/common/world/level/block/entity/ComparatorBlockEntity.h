/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"

class ComparatorBlockEntity : public BlockEntity {
public:
	explicit ComparatorBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;

	int getOutputSignal() const { return mOutputSignal; }
	void setOutputSignal(int signal);

private:
	int mOutputSignal = 0;
};
