/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/EndGatewayBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/entity/Entity.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "nbt/IntTag.h"

EndGatewayBlockEntity::EndGatewayBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::EndGateway, pos, "EndGateway") {
	mRendererId = TR_ENDGATEWAY_RENDERER;
}

void EndGatewayBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	mAge = tag.getInt("Age");
	if (const ListTag* exitList = tag.getList("ExitPortal")) {
		if (exitList->size() == 3) {
			mExitPortal.x = exitList->getInt(0);
			mExitPortal.y = exitList->getInt(1);
			mExitPortal.z = exitList->getInt(2);
		}
	}
	mExactTeleport = tag.getBoolean("ExactTeleport");
}

bool EndGatewayBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	tag.putInt("Age", mAge);
	auto exitList = make_unique<ListTag>();
	exitList->add(make_unique<IntTag>("", mExitPortal.x));
	exitList->add(make_unique<IntTag>("", mExitPortal.y));
	exitList->add(make_unique<IntTag>("", mExitPortal.z));
	tag.put("ExitPortal", std::move(exitList));
	tag.putBoolean("ExactTeleport", mExactTeleport);
	return true;
}

void EndGatewayBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	++mAge;
	if (mTeleportCooldown > 0) {
		--mTeleportCooldown;
	}
}

void EndGatewayBlockEntity::triggerEvent(int b0, int b1) {
	if (b0 == 1) {
		mTeleportCooldown = 40;
	} else {
		BlockEntity::triggerEvent(b0, b1);
	}
}

float EndGatewayBlockEntity::getSpawnPercent() const {
	return mAge < 200 ? static_cast<float>(mAge) / 200.0f : 1.0f;
}

float EndGatewayBlockEntity::getCooldownPercent() const {
	return mTeleportCooldown > 0 ? static_cast<float>(mTeleportCooldown) / 40.0f : 0.0f;
}

int EndGatewayBlockEntity::getParticleAmount(BlockSource& region, const BlockPos& pos) const {
	return isSpawning() ? 1 : (isCoolingDown() ? 2 : 0);
}

bool EndGatewayBlockEntity::canTeleport(const Entity* entity, BlockSource& region) const {
	return entity != nullptr && !isCoolingDown() && region.getDimensionId() == DimensionId::TheEnd;
}

void EndGatewayBlockEntity::teleportEntity(Entity& entity, BlockSource& region) {
	if (!canTeleport(&entity, region)) {
		return;
	}
	triggerCooldown(region);
	BlockPos dest = mExitPortal == BlockPos::ZERO ? BlockPos(0, 75, 0) : mExitPortal;
	entity.teleportTo(Vec3(static_cast<float>(dest.x) + 0.5f, static_cast<float>(dest.y) + 1.0f, static_cast<float>(dest.z) + 0.5f));
}

void EndGatewayBlockEntity::triggerCooldown(BlockSource& region) {
	mTeleportCooldown = 40;
	region.blockEvent(mPosition, 1, 0);
	setChanged();
}

void EndGatewayBlockEntity::setExitPosition(const BlockPos& exitPortal, bool exactTeleport) {
	mExitPortal = exitPortal;
	mExactTeleport = exactTeleport;
	setChanged();
}
