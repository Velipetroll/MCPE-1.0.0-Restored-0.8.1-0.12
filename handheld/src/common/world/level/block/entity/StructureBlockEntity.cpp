/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/StructureBlockEntity.h"
#include "nbt/CompoundTag.h"

StructureBlockEntity::StructureBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::StructureBlock, pos, "StructureBlock") {
	mRendererId = TR_STRUCTUREBLOCK_RENDERER;
}

void StructureBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	int dataVal = tag.getInt("data");
	if (dataVal < 0 || dataVal > CORNER) dataVal = DATA;
	mStructureType = static_cast<StructureBlockType>(dataVal);

	mStructureOffset.x = tag.getInt("xStructureOffset");
	mStructureOffset.y = tag.getInt("yStructureOffset");
	mStructureOffset.z = tag.getInt("zStructureOffset");

	mStructureSize.x = tag.getInt("xStructureSize");
	mStructureSize.y = tag.getInt("yStructureSize");
	mStructureSize.z = tag.getInt("zStructureSize");

	mStructureName = tag.getString("structureName");
	mMetadata = tag.getString("metadata");
	mIgnoreEntities = tag.getBoolean("ignoreEntities");
	mShowAir = tag.getBoolean("showAir");
	mIntegrity = tag.contains("settingsIntegrity") ? tag.getFloat("settingsIntegrity") : 100.0f;
	mMirror = tag.getInt("settingsMirror");
	mRotation = tag.getInt("settingsRotation");
	mSeed = tag.getInt64("settingsSeed");
	mShowBoundingBox = tag.contains("showBoundingBox") ? tag.getBoolean("showBoundingBox") : true;
	mIsPowered = tag.getBoolean("isPowered");
}

bool StructureBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	tag.putInt("data", static_cast<int>(mStructureType));
	tag.putInt("xStructureOffset", mStructureOffset.x);
	tag.putInt("yStructureOffset", mStructureOffset.y);
	tag.putInt("zStructureOffset", mStructureOffset.z);
	tag.putInt("xStructureSize", mStructureSize.x);
	tag.putInt("yStructureSize", mStructureSize.y);
	tag.putInt("zStructureSize", mStructureSize.z);
	tag.putString("structureName", mStructureName);
	tag.putString("metadata", mMetadata);
	tag.putBoolean("ignoreEntities", mIgnoreEntities);
	tag.putBoolean("showAir", mShowAir);
	tag.putFloat("settingsIntegrity", mIntegrity);
	tag.putInt("settingsMirror", mMirror);
	tag.putInt("settingsRotation", mRotation);
	tag.putInt64("settingsSeed", mSeed);
	tag.putBoolean("showBoundingBox", mShowBoundingBox);
	tag.putBoolean("isPowered", mIsPowered);
	return true;
}

void StructureBlockEntity::setPowered(BlockSource& region, const BlockPos& pos, bool powered) {
	UNUSED_PARAMETER(region);
	UNUSED_PARAMETER(pos);
	if (mIsPowered != powered) {
		mIsPowered = powered;
		setChanged();
	}
}

void StructureBlockEntity::setStructureBlockType(StructureBlockType type) {
	mStructureType = type;
	setChanged();
}

void StructureBlockEntity::setStructureName(const std::string& name) {
	mStructureName = name;
	setChanged();
}

void StructureBlockEntity::setStructureSize(const BlockPos& size) {
	mStructureSize = size;
	setChanged();
}

void StructureBlockEntity::setStructureOffset(const BlockPos& offset) {
	mStructureOffset = offset;
	setChanged();
}

void StructureBlockEntity::setShowBoundingBox(bool show) {
	mShowBoundingBox = show;
	setChanged();
}
