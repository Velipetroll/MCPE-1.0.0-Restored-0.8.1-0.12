/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/MovingBlockEntity.h"
#include "world/level/block/entity/PistonBlockEntity.h"
#include "world/level/block/PistonBlock.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/entity/Entity.h"
#include "world/Facing.h"
#include "world/phys/AABB.h"
#include "nbt/CompoundTag.h"

MovingBlockEntity::MovingBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::MovingBlock, pos, "MovingBlock") {
	mRendererId = TR_MOVINGBLOCK_RENDERER;
}

void MovingBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	mBlock.id = static_cast<BlockID>(tag.getByte("movingBlockId") & 0xFF);
	mBlock.data = static_cast<DataID>(tag.getByte("movingBlockData") & 0x0F);
	mPistonPos.x = tag.getInt("pistonPosX");
	mPistonPos.y = tag.getInt("pistonPosY");
	mPistonPos.z = tag.getInt("pistonPosZ");
	if (const CompoundTag* entityTag = tag.getCompound("movingEntity")) {
		mMovingEntity = entityTag->clone();
	} else {
		mMovingEntity.reset();
	}
}

bool MovingBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	tag.putByte("movingBlockId", static_cast<char>(mBlock.id));
	tag.putByte("movingBlockData", static_cast<char>(mBlock.data));
	tag.putInt("pistonPosX", mPistonPos.x);
	tag.putInt("pistonPosY", mPistonPos.y);
	tag.putInt("pistonPosZ", mPistonPos.z);
	if (mMovingEntity) {
		tag.putCompound("movingEntity", mMovingEntity->clone());
	}
	return true;
}

void MovingBlockEntity::setBlock(FullBlock block) {
	mBlock = block;
	setChanged();
}

void MovingBlockEntity::setPistonPos(const BlockPos& pos) {
	mPistonPos = pos;
	setChanged();
}

void MovingBlockEntity::setMovingEntity(Unique<CompoundTag> tag) {
	mMovingEntity = std::move(tag);
	setChanged();
}

Vec3 MovingBlockEntity::getDrawPos(BlockSource& region, float alpha) const {
	BlockEntity* be = region.getBlockEntity(mPistonPos);
	if (!be || be->getType() != BlockEntityType::PistonArm) {
		return Vec3(mPosition);
	}
	auto* piston = static_cast<PistonBlockEntity*>(be);
	float progress = piston->getProgress(alpha);
	FacingID facing = PistonBlock::getFacing(region.getData(mPistonPos));
	FacingID pushFacing = Facing::isHorizontal(facing) ? Facing::OPPOSITE_FACING[facing] : facing;
	float offset = piston->isRetracting() ? progress : (progress - 1.0f);
	Vec3 dir(static_cast<float>(Facing::STEP_X[pushFacing]), static_cast<float>(Facing::STEP_Y[pushFacing]), static_cast<float>(Facing::STEP_Z[pushFacing]));
	return Vec3(mPosition) + dir * offset;
}

void MovingBlockEntity::moveCollidedEntities(PistonBlockEntity& piston, BlockSource& region) {
	FacingID facing = PistonBlock::getFacing(region.getData(mPistonPos));
	FacingID pushFacing = Facing::isHorizontal(facing) ? Facing::OPPOSITE_FACING[facing] : facing;
	FacingID pushDir = piston.isRetracting() ? Facing::OPPOSITE_FACING[pushFacing] : pushFacing;
	Vec3 drawPos = getDrawPos(region, 1.0f);
	AABB box(drawPos, drawPos + Vec3::ONE);

	Vec3 step(
		static_cast<float>(Facing::STEP_X[pushDir]) * 0.5f,
		static_cast<float>(Facing::STEP_Y[pushDir]) * 0.5f,
		static_cast<float>(Facing::STEP_Z[pushDir]) * 0.5f
	);

	bool isSlime = (Block::mSlimeBlock && mBlock.id == Block::mSlimeBlock->mID);
	const EntityList& entities = region.getEntities(nullptr, box.grow(Vec3(0.1f)));
	for (Entity* entity : entities) {
		if (!entity || entity->isRemoved()) continue;
		entity->setPos(entity->mPos + step);
		if (isSlime) {
			if (Facing::STEP_X[pushDir] != 0) entity->mPosDelta.x = static_cast<float>(Facing::STEP_X[pushDir]);
			if (Facing::STEP_Y[pushDir] != 0) entity->mPosDelta.y = static_cast<float>(Facing::STEP_Y[pushDir]);
			if (Facing::STEP_Z[pushDir] != 0) entity->mPosDelta.z = static_cast<float>(Facing::STEP_Z[pushDir]);
		}
	}
}

void MovingBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	BlockEntity* be = region.getBlockEntity(mPistonPos);
	if (be && be->getType() == BlockEntityType::PistonArm) {
		moveCollidedEntities(*static_cast<PistonBlockEntity*>(be), region);
	}
}
