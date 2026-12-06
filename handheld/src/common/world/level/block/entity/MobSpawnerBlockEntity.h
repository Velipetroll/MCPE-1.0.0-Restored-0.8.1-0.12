/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include "world/level/block/entity/BaseMobSpawner.h"

class MobSpawnerBlockEntity : public BlockEntity {
public:
	explicit MobSpawnerBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;

	BaseMobSpawner& getSpawner() { return mSpawner; }
	const BaseMobSpawner& getSpawner() const { return mSpawner; }

private:
	class Spawner : public BaseMobSpawner {
	public:
		explicit Spawner(MobSpawnerBlockEntity& owner) : mOwner(owner) {}
		const BlockPos& getPos() override { return mOwner.getPosition(); }
	private:
		MobSpawnerBlockEntity& mOwner;
	};

	Spawner mSpawner;
};
