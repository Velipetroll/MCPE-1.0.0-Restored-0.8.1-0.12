/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/MobSpawnerBlockEntity.h"
#include "nbt/CompoundTag.h"

MobSpawnerBlockEntity::MobSpawnerBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::MobSpawner, pos, "MobSpawner")
	, mSpawner(*this) {
	mRendererId = TR_MOBSPAWNER_RENDERER;
}

void MobSpawnerBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	mSpawner.load(tag);
}

bool MobSpawnerBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	mSpawner.save(tag);
	return true;
}

void MobSpawnerBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	mSpawner.tick(region);
}
