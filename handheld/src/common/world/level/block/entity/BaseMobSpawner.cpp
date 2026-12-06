/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/BaseMobSpawner.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/entity/Entity.h"
#include "nbt/ListTag.h"
#include "util/Random.h"
#include <cmath>

BaseMobSpawner::BaseMobSpawner(EntityType entityId)
	: mEntityId(entityId) {
}

void BaseMobSpawner::setEntityId(EntityType entityId) {
	mEntityId = entityId;
}

bool BaseMobSpawner::isNearPlayer(BlockSource& region) {
	const BlockPos& pos = getPos();
	Vec3 center(static_cast<float>(pos.x) + 0.5f, static_cast<float>(pos.y) + 0.5f, static_cast<float>(pos.z) + 0.5f);
	return region.getNearestEntityOfType(nullptr, center, static_cast<float>(mRequiredPlayerRange), EntityType::Player) != nullptr;
}

void BaseMobSpawner::_delay(BlockSource& region) {
	if (mMaxSpawnDelay <= mMinSpawnDelay) {
		mSpawnDelay = mMinSpawnDelay;
	} else {
		mSpawnDelay = mMinSpawnDelay + region.getLevel().getRandom().nextInt(mMaxSpawnDelay - mMinSpawnDelay);
	}
}

void BaseMobSpawner::tick(BlockSource& region) {
	mOSpin = mSpin;
	if (!isNearPlayer(region)) {
		return;
	}

	if (region.getLevel().isClientSide()) {
		mSpin = std::fmod(mSpin + 1000.0f / (static_cast<float>(mSpawnDelay) + 200.0f), 360.0f);
		if (mSpawnDelay > 0) {
			--mSpawnDelay;
		}
		return;
	}

	mSpin = std::fmod(mSpin + 1000.0f / (static_cast<float>(mSpawnDelay) + 200.0f), 360.0f);

	if (mSpawnDelay == -1) {
		_delay(region);
	}
	if (mSpawnDelay > 0) {
		--mSpawnDelay;
		return;
	}

	_delay(region);
}

void BaseMobSpawner::load(const CompoundTag& tag) {
	mEntityId = static_cast<EntityType>(tag.getInt("EntityId"));
	mSpawnDelay = tag.contains("Delay") ? tag.getShort("Delay") : 20;

	if (tag.contains("MinSpawnDelay")) {
		mMinSpawnDelay = tag.getShort("MinSpawnDelay");
		mMaxSpawnDelay = tag.getShort("MaxSpawnDelay");
		mSpawnCount = tag.getShort("SpawnCount");
	}
	if (tag.contains("MaxNearbyEntities")) {
		mMaxNearbyEntities = tag.getShort("MaxNearbyEntities");
		mRequiredPlayerRange = tag.getShort("RequiredPlayerRange");
	}
	if (tag.contains("SpawnRange")) {
		mSpawnRange = tag.getShort("SpawnRange");
	}
	if (const CompoundTag* spawnData = tag.getCompound("SpawnData")) {
		mSpawnData = spawnData->clone();
	} else {
		mSpawnData.reset();
	}
}

void BaseMobSpawner::save(CompoundTag& tag) {
	tag.putInt("EntityId", enum_cast(mEntityId));
	tag.putShort("Delay", static_cast<short>(mSpawnDelay));
	tag.putShort("MinSpawnDelay", static_cast<short>(mMinSpawnDelay));
	tag.putShort("MaxSpawnDelay", static_cast<short>(mMaxSpawnDelay));
	tag.putShort("SpawnCount", static_cast<short>(mSpawnCount));
	tag.putShort("MaxNearbyEntities", static_cast<short>(mMaxNearbyEntities));
	tag.putShort("RequiredPlayerRange", static_cast<short>(mRequiredPlayerRange));
	tag.putShort("SpawnRange", static_cast<short>(mSpawnRange));
	if (mSpawnData) {
		tag.putCompound("SpawnData", mSpawnData->clone());
	}
	auto potentials = make_unique<ListTag>();
	tag.put("SpawnPotentials", std::move(potentials));
}
