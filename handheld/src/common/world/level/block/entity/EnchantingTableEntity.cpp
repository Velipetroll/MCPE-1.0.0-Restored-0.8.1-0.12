/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/EnchantingTableEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/entity/Entity.h"
#include "nbt/CompoundTag.h"
#include "util/Random.h"
#include <cmath>

EnchantingTableEntity::EnchantingTableEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::EnchantingTable, pos, "EnchantTable") {
	mRendererId = TR_ENCHANTER_RENDERER;
}

void EnchantingTableEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	if (tag.contains("CustomName")) {
		mName = tag.getString("CustomName");
	} else {
		mName.clear();
	}
}

bool EnchantingTableEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	if (hasCustomName()) {
		tag.putString("CustomName", mName);
	}
	return true;
}

void EnchantingTableEntity::setCustomName(const std::string& name) {
	mName = name;
	setChanged();
}

void EnchantingTableEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	mOOpen = mOpen;
	mORot = mRot;

	Vec3 center(static_cast<float>(mPosition.x) + 0.5f, static_cast<float>(mPosition.y) + 0.5f, static_cast<float>(mPosition.z) + 0.5f);
	Entity* player = region.getNearestEntityOfType(nullptr, center, 3.0f, EntityType::Player);
	if (player != nullptr) {
		double dx = static_cast<double>(player->mPos.x) - static_cast<double>(center.x);
		double dz = static_cast<double>(player->mPos.z) - static_cast<double>(center.z);
		mTRot = static_cast<float>(std::atan2(dz, dx));
		mOpen += 0.1f;

		Random& rand = region.getLevel().getRandom();
		if (mOpen < 0.5f || rand.nextInt(40) == 0) {
			float oldFlipT = mFlipT;
			do {
				mFlipT += static_cast<float>(rand.nextInt(4) - rand.nextInt(4));
			} while (oldFlipT == mFlipT);
		}
	} else {
		mTRot += 0.02f;
		mOpen -= 0.1f;
	}

	while (mRot >= 3.14159265f) {
		mRot -= 3.14159265f * 2.0f;
	}
	while (mRot < -3.14159265f) {
		mRot += 3.14159265f * 2.0f;
	}
	while (mTRot >= 3.14159265f) {
		mTRot -= 3.14159265f * 2.0f;
	}
	while (mTRot < -3.14159265f) {
		mTRot += 3.14159265f * 2.0f;
	}

	float rotDiff = mTRot - mRot;
	while (rotDiff >= 3.14159265f) {
		rotDiff -= 3.14159265f * 2.0f;
	}
	while (rotDiff < -3.14159265f) {
		rotDiff += 3.14159265f * 2.0f;
	}
	mRot += rotDiff * 0.4f;

	if (mOpen < 0.0f) {
		mOpen = 0.0f;
	} else if (mOpen > 1.0f) {
		mOpen = 1.0f;
	}

	++mTime;
	mOFlip = mFlip;

	float flipDiff = (mFlipT - mFlip) * 0.4f;
	const float maxFlip = 0.2f;
	if (flipDiff < -maxFlip) {
		flipDiff = -maxFlip;
	}
	if (flipDiff > maxFlip) {
		flipDiff = maxFlip;
	}
	mFlipA += (flipDiff - mFlipA) * 0.9f;
	mFlip += mFlipA;
}
