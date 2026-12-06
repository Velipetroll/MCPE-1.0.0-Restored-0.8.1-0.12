/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/MusicBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/material/Material.h"
#include "nbt/CompoundTag.h"

MusicBlockEntity::MusicBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::Music, pos, "Music") {
	mRendererId = TR_DEFAULT_RENDERER;
}

void MusicBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	int note = tag.getByte("note");
	if (note < 0) note = 0;
	if (note > 24) note = 24;
	mNote = static_cast<char>(note);
}

bool MusicBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	tag.putByte("note", mNote);
	return true;
}

void MusicBlockEntity::tune() {
	mNote = static_cast<char>((mNote + 1) % 25);
	setChanged();
}

void MusicBlockEntity::playNote(BlockSource& region, const BlockPos& pos) {
	if (!region.isEmptyBlock(pos.above())) {
		return;
	}

	const Material& belowMat = region.getMaterial(pos.below());
	int instrument = 0; // harp
	if (belowMat.isType(MaterialType::Stone)) {
		instrument = 1; // bd
	} else if (belowMat.isType(MaterialType::Sand)) {
		instrument = 2; // snare
	} else if (belowMat.isType(MaterialType::Glass)) {
		instrument = 3; // hat
	} else if (belowMat.isType(MaterialType::Wood)) {
		instrument = 4; // bassattack
	}

	region.blockEvent(pos, instrument, static_cast<int>(mNote));
}
