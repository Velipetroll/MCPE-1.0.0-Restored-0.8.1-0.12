/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"

class Entity;

class EndGatewayBlockEntity : public BlockEntity {
public:
	explicit EndGatewayBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;
	void triggerEvent(int b0, int b1) override;
	bool hasAlphaLayer() const override { return true; }

	bool isSpawning() const { return mAge < 200; }
	bool isCoolingDown() const { return mTeleportCooldown > 0; }
	float getSpawnPercent() const;
	float getCooldownPercent() const;
	int getParticleAmount(BlockSource& region, const BlockPos& pos) const;

	bool canTeleport(const Entity* entity, BlockSource& region) const;
	void teleportEntity(Entity& entity, BlockSource& region);
	void triggerCooldown(BlockSource& region);

	void setExitPosition(const BlockPos& exitPortal, bool exactTeleport);
	const BlockPos& getExitPosition() const { return mExitPortal; }

private:
	int mAge = 0;
	int mTeleportCooldown = 0;
	BlockPos mExitPortal = BlockPos::ZERO;
	bool mExactTeleport = false;
};
