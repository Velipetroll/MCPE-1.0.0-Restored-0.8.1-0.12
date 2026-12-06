/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/ChalkboardBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/Direction.h"
#include "nbt/CompoundTag.h"

ChalkboardBlockEntity::ChalkboardBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::Chalkboard, pos, "ChalkboardBlock")
	, mBasePos(pos) {
	mRendererId = TR_CHALKBOARD_RENDERER;
}

void ChalkboardBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	mBasePos.x = tag.contains("BaseX") ? tag.getInt("BaseX") : mPosition.x;
	mBasePos.y = tag.contains("BaseY") ? tag.getInt("BaseY") : mPosition.y;
	mBasePos.z = tag.contains("BaseZ") ? tag.getInt("BaseZ") : mPosition.z;
	mText = tag.getString("Text");
	int size = tag.getInt("Size");
	if (size < 0 || size > 2) size = 0;
	mSize = static_cast<ChalkboardSize>(size);
	mOnGround = tag.getBoolean("OnGround");
}

bool ChalkboardBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	tag.putInt("BaseX", mBasePos.x);
	tag.putInt("BaseY", mBasePos.y);
	tag.putInt("BaseZ", mBasePos.z);
	tag.putString("Text", mText);
	tag.putInt("Size", static_cast<int>(mSize));
	tag.putBoolean("OnGround", mOnGround);
	return true;
}

void ChalkboardBlockEntity::setChalkboardSize(ChalkboardSize size) {
	mSize = size;
	setChanged();
}

void ChalkboardBlockEntity::setOnGround(bool onGround) {
	mOnGround = onGround;
	setChanged();
}

void ChalkboardBlockEntity::setBasePos(const BlockPos& basePos) {
	mBasePos = basePos;
	setChanged();
}

ChalkboardBlockEntity* ChalkboardBlockEntity::getBaseChalkboard(BlockSource& region) {
	if (isBaseChalkboard()) {
		return this;
	}
	BlockEntity* be = region.getBlockEntity(mBasePos);
	if (be && be->getType() == BlockEntityType::Chalkboard) {
		return static_cast<ChalkboardBlockEntity*>(be);
	}
	return nullptr;
}

void ChalkboardBlockEntity::setText(const std::string& text) {
	mText = text;
	setChanged();
}

int ChalkboardBlockEntity::getRotation(BlockSource& region) const {
	DataID data = region.getData(mPosition);
	if (mOnGround) {
		return data & 0x0F;
	}
	int dir = data & 0x03;
	switch (dir) {
	case Direction::SOUTH: return 0;
	case Direction::WEST: return 4;
	case Direction::NORTH: return 8;
	case Direction::EAST: return 12;
	default: return 0;
	}
}

std::vector<BlockPos> ChalkboardBlockEntity::calculateAllBlocks(const BlockPos& basePos, ChalkboardSize size, int dir) {
	std::vector<BlockPos> blocks;
	int width = 1;
	int height = 1;
	if (size == ChalkboardSize::TwobyOne) {
		width = 2;
		height = 1;
	} else if (size == ChalkboardSize::ThreebyTwo) {
		width = 3;
		height = 2;
	}

	int rightDir = Direction::DIRECTION_CLOCKWISE[dir & 3];
	int stepX = Direction::STEP_X[rightDir];
	int stepZ = Direction::STEP_Z[rightDir];

	for (int dy = 0; dy < height; ++dy) {
		for (int dx = 0; dx < width; ++dx) {
			blocks.emplace_back(basePos.x + stepX * dx, basePos.y + dy, basePos.z + stepZ * dx);
		}
	}
	return blocks;
}
