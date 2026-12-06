/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/entity/EntityTypes.h"
#include "world/level/BlockPos.h"
#include "nbt/CompoundTag.h"

class BlockSource;

class BaseMobSpawner {
public:
	explicit BaseMobSpawner(EntityType entityId = EntityType::Undefined);
	virtual ~BaseMobSpawner() = default;

	virtual void tick(BlockSource& region);
	virtual void load(const CompoundTag& tag);
	virtual void save(CompoundTag& tag);

	virtual const BlockPos& getPos() = 0;

	EntityType getEntityId() const { return mEntityId; }
	void setEntityId(EntityType entityId);

	float getSpin() const { return mSpin; }
	float getOSpin() const { return mOSpin; }

	bool isNearPlayer(BlockSource& region);

protected:
	void _delay(BlockSource& region);

	EntityType mEntityId = EntityType::Undefined;
	int mSpawnDelay = 20;
	int mMinSpawnDelay = 200;
	int mMaxSpawnDelay = 800;
	int mSpawnCount = 4;
	int mMaxNearbyEntities = 6;
	int mRequiredPlayerRange = 16;
	int mSpawnRange = 4;

	float mSpin = 0.0f;
	float mOSpin = 0.0f;

	Unique<CompoundTag> mSpawnData;
};
