/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/SkullBlockEntity.h"
#include "nbt/CompoundTag.h"

SkullBlockEntity::SkullBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::Skull, pos, "Skull") {
	mRendererId = TR_SKULL_RENDERER;
}

void SkullBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	int type = tag.getByte("SkullType");
	if (type < 0 || type > static_cast<int>(SkullType::DRAGON)) {
		type = 0;
	}
	mSkullType = static_cast<SkullType>(type);
	mRotation = tag.getByte("Rot") & 0x0F;
	mMouthMoving = tag.getBoolean("MouthMoving");
}

bool SkullBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	tag.putByte("SkullType", static_cast<char>(mSkullType));
	tag.putByte("Rot", static_cast<char>(mRotation & 0x0F));
	tag.putBoolean("MouthMoving", mMouthMoving);
	return true;
}

void SkullBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	if (mMouthMoving && mSkullType == SkullType::DRAGON) {
		++mMouthTickCount;
	}
}

void SkullBlockEntity::setSkullType(SkullType type) {
	mSkullType = type;
	setChanged();
}

void SkullBlockEntity::setRotation(int rot) {
	mRotation = ((rot % 16) + 16) % 16;
	setChanged();
}

void SkullBlockEntity::setMouthMoving(bool moving) {
	mMouthMoving = moving;
	setChanged();
}
