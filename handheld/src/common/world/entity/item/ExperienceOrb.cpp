/********************************************************
*  (c) Mojang.    All rights reserved.                  *
*  (c) Microsoft. All rights reserved.                  *
*********************************************************/
#include "common_header.h"

#include "world/entity/item/ExperienceOrb.h"
#include "nbt/CompoundTag.h"
#include "util/Math.h"
#include "util/Random.h"
#include "world/entity/EntityDamageSource.h"
#include "world/entity/player/Player.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/level/block/Block.h"
#include "world/level/block/LevelEvent.h"
#include "world/level/material/Material.h"

#include <atomic>
#include <cmath>

namespace {
	ExperienceOrb::SpawnOrbCallback gSpawnOrbCallback;
	ExperienceOrb::SoundCallback gPickupSoundCallback;
	ExperienceOrb::SoundCallback gFizzSoundCallback;
	std::atomic<int64_t> gNextOrbUniqueId{ 1 };

	struct OrbTier {
		int minRemainingExclusive; // xp > minRemainingExclusive
		int value;
		int iconIndex;
	};

	constexpr OrbTier kOrbTiers[] = {
		{ 2476, 2477, 10 },
		{ 1236, 1237,  9 },
		{  616,  617,  8 },
		{  306,  307,  7 },
		{  148,  149,  6 },
		{   72,   73,  5 },
		{   36,   37,  4 },
		{   16,   17,  3 },
		{    6,    7,  2 },
		{    2,    3,  1 },
	};
}

void ExperienceOrb::setSpawnOrbCallback(SpawnOrbCallback cb) {
	gSpawnOrbCallback = std::move(cb);
}

void ExperienceOrb::setPickupSoundCallback(SoundCallback cb) {
	gPickupSoundCallback = std::move(cb);
}

void ExperienceOrb::setFizzSoundCallback(SoundCallback cb) {
	gFizzSoundCallback = std::move(cb);
}

ExperienceOrb::ExperienceOrb(Level& level)
	: Entity(level) {
	setUniqueID(EntityUniqueID(gNextOrbUniqueId.fetch_add(1)));
	mHealth = 5;
	mLastTargetCheckTime = 0;
	mAge = 0;
	mHeightOffset = 0.0f;
	setSize(0.25f, 0.25f);
}

ExperienceOrb::ExperienceOrb(Level& level, BlockSource& region, const Vec3& pos, int value, Player* targetPlayer)
	: ExperienceOrb(level) {
	setRegion(region);
	setPos(pos);
	mPosPrev = pos;
	mValue = value;
	mRot.y = mRandom.nextFloat() * 360.0f;
	mPosDelta.x = mRandom.nextFloat() * 0.4f - 0.2f;
	mPosDelta.y = mRandom.nextFloat() * 0.4f;
	mPosDelta.z = mRandom.nextFloat() * 0.4f - 0.2f;
	if (targetPlayer != nullptr) {
		mTargetPlayerID = targetPlayer->getUniqueID();
	}
}

EntityType ExperienceOrb::getEntityTypeId() const {
	return EntityType::Experience;
}

float ExperienceOrb::getShadowRadius() const {
	return 0.0f;
}

void ExperienceOrb::setValue(int value) {
	mValue = value;
}

int ExperienceOrb::getValue() const {
	return mValue;
}

int ExperienceOrb::truncateExperienceAmount(int amount) {
	for (const auto& tier : kOrbTiers) {
		if (amount > tier.minRemainingExclusive) {
			return tier.value;
		}
	}
	return 1;
}

int ExperienceOrb::getIconIndex() const {
	int val = getValue();
	for (const auto& tier : kOrbTiers) {
		if (val > tier.minRemainingExclusive) {
			return tier.iconIndex;
		}
	}
	return 0;
}

void ExperienceOrb::spawnOrbs(BlockSource& region, const Vec3& pos, int amount, Player* player) {
	if (amount <= 0) {
		return;
	}
	while (amount > 0) {
		int orbValue = truncateExperienceAmount(amount);
		if (region.getLevel().isClientSide()) {
			if (player != nullptr) {
				player->spawnExperienceOrb(pos, orbValue);
			}
		} else if (gSpawnOrbCallback) {
			gSpawnOrbCallback(region, pos, orbValue, player);
		}
		amount -= orbValue;
	}
}

void ExperienceOrb::spawnOrbs(BlockSource& region, const Vec3& pos, int minAmount, int maxAmount, Player* player) {
	int amount = minAmount;
	if (maxAmount != minAmount) {
		int span = maxAmount - minAmount;
		if (span > 0) {
			amount += static_cast<int>(region.getLevel().getRandom().nextUnsignedInt(static_cast<unsigned int>(span)));
		}
	}
	spawnOrbs(region, pos, amount, player);
}

void ExperienceOrb::normalTick() {
	tickWithTarget(nullptr);
}

void ExperienceOrb::tickWithTarget(Player* candidatePlayer) {
	if (isRemoved()) {
		return;
	}

	mPosPrev = mPos;
	Entity::normalTick(); // increments mTickCount

	if (mAge++ >= LIFETIME - 1) {
		remove();
		return;
	}

	// Gravity
	mPosDelta.y += -0.04f;

	// Lava bounce & fizz sound
	if (mRegion != nullptr &&
	    mRegion->getMaterial(Math::floor(mPos.x), Math::floor(mPos.y), Math::floor(mPos.z)).isType(MaterialType::Lava)) {
		mPosDelta.y = 0.2f;
		mPosDelta.x = (mRandom.nextFloat() - mRandom.nextFloat()) * 0.2f;
		mPosDelta.z = (mRandom.nextFloat() - mRandom.nextFloat()) * 0.2f;
		if (gFizzSoundCallback) {
			gFizzSoundCallback(mPos, 0.4f, 2.0f + mRandom.nextFloat() * 0.4f);
		}
	}

	_pushOutOfBlocks(mPos);

	float oldDeltaY = mPosDelta.y;
	_moveWithCollision(mPosDelta);

	// Friction
	float friction = 0.98f;
	if (mOnGround && mRegion != nullptr) {
		BlockID below = mRegion->getBlockID(Math::floor(mPos.x), Math::floor(mBB.min.y) - 1, Math::floor(mPos.z));
		friction = (below != 0 && Block::mBlocks[below] != nullptr)
			? (Block::mBlocks[below]->getFriction() * 0.98f)
			: 0.588f;
	}
	mPosDelta.x *= friction;
	mPosDelta.y *= 0.98f;
	mPosDelta.z *= friction;
	if (mOnGround) {
		mPosDelta.y = oldDeltaY * -0.49f;
	}

	// Target player acquisition (radius 8.0 blocks)
	Player* target = nullptr;
	if (candidatePlayer != nullptr && candidatePlayer->isAlive()) {
		if (mTargetPlayerID && candidatePlayer->getUniqueID() == mTargetPlayerID) {
			target = candidatePlayer;
		}
	}

	const int idJitter = static_cast<int>(static_cast<uint64_t>(getUniqueID().rawID) % 100);
	if (mLastTargetCheckTime < mTickCount - 20 - idJitter) {
		if (target == nullptr || target->distanceToSqr(mPos) > 64.0f) {
			if (candidatePlayer != nullptr && candidatePlayer->isAlive() && candidatePlayer->distanceToSqr(mPos) <= 64.0f) {
				mTargetPlayerID = candidatePlayer->getUniqueID();
				target = candidatePlayer;
			} else {
				mTargetPlayerID = EntityUniqueID();
				target = nullptr;
			}
		}
		mLastTargetCheckTime = mTickCount;
	}

	// Attraction pull
	if (target != nullptr) {
		Vec3 targetPos = target->getPos();
		float dx = targetPos.x - mPos.x;
		float dy = (targetPos.y + target->getHeadHeight()) - mPos.y;
		float dz = targetPos.z - mPos.z;
		float sx = dx * 0.125f;
		float sy = dy * 0.125f;
		float sz = dz * 0.125f;
		float scaledDist = std::sqrt(sx * sx + sy * sy + sz * sz); // dist / 8.0f
		float factor = 1.0f - scaledDist;
		if (factor > 0.0f && scaledDist > 1e-5f) {
			float strength = (factor * factor) * (0.0125f / scaledDist); // (1 - dist/8)^2 * 0.1f / dist
			mPosDelta.x += dx * strength;
			mPosDelta.y += dy * strength;
			mPosDelta.z += dz * strength;
		}
	}
}

void ExperienceOrb::playerTouch(Player& player) {
	if (player.getLevel().isClientSide() || !player.isAlive() || isRemoved()) {
		return;
	}
	if (player.getLevel().getRandom().nextUnsignedInt(6) == 0) {
		getLevel().broadcastDimensionEvent(
			getRegion(),
			LevelEvent::SoundExperienceOrbPickup,
			getPos(),
			0,
			nullptr
		);
		if (gPickupSoundCallback) {
			Random& rng = player.getLevel().getRandom();
			float pitch = (rng.nextFloat() - rng.nextFloat()) * 0.35f + 0.9f;
			gPickupSoundCallback(getPos(), 0.1f, pitch);
		}
		player.addExperience(getValue());
		remove();
	}
}

bool ExperienceOrb::isInvulnerableTo(const EntityDamageSource& source) const {
	EntityDamageCause cause = source.getCause();
	if (cause == EntityDamageCause::Fire ||
	    cause == EntityDamageCause::FireTick ||
	    cause == EntityDamageCause::Lava ||
	    cause == EntityDamageCause::Void) {
		return Entity::isInvulnerableTo(source);
	}
	return true;
}

bool ExperienceOrb::_hurt(const EntityDamageSource& /*source*/, int damage, bool /*knock*/, bool /*ignite*/) {
	mHurtMarked = true;
	mHealth -= damage;
	if (mHealth <= 0) {
		remove();
	}
	return false;
}

void ExperienceOrb::addAdditionalSaveData(CompoundTag& tag) {
	tag.putShort("Age", static_cast<short>(mAge));
	tag.putInt("experience value", getValue());
}

void ExperienceOrb::readAdditionalSaveData(const CompoundTag& tag) {
	if (tag.contains("Age")) {
		mAge = tag.getShort("Age");
	}
	if (tag.contains("experience value")) {
		setValue(tag.getInt("experience value"));
	}
}

void ExperienceOrb::_pushOutOfBlocks(const Vec3& vec) {
	if (mRegion == nullptr) {
		return;
	}
	BlockPos pos(Math::floor(vec.x), Math::floor(vec.y), Math::floor(vec.z));
	Vec3 delta = vec - Vec3(static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z));
	BlockID withinId = mRegion->getBlockID(pos);

	if (!Block::mPushesOutItems[withinId]) {
		return;
	}

	bool west  = !Block::mPushesOutItems[mRegion->getBlockID(pos.west())];
	bool east  = !Block::mPushesOutItems[mRegion->getBlockID(pos.east())];
	bool down  = !Block::mPushesOutItems[mRegion->getBlockID(pos.below())];
	bool up    = !Block::mPushesOutItems[mRegion->getBlockID(pos.above())];
	bool north = !Block::mPushesOutItems[mRegion->getBlockID(pos.north())];
	bool south = !Block::mPushesOutItems[mRegion->getBlockID(pos.south())];

	int dir = -1;
	float closest = 9999.0f;
	if (west && delta.x < closest) { closest = delta.x; dir = 0; }
	if (east && 1.0f - delta.x < closest) { closest = 1.0f - delta.x; dir = 1; }
	if (down && delta.y < closest) { closest = delta.y; dir = 2; }
	if (up && 1.0f - delta.y < closest) { closest = 1.0f - delta.y; dir = 3; }
	if (north && delta.z < closest) { closest = delta.z; dir = 4; }
	if (south && 1.0f - delta.z < closest) { dir = 5; }

	float speed = getLevel().getRandom().nextFloat() * 0.2f + 0.1f;
	if (dir == 3 && Block::mBlocks[withinId] != nullptr) {
		AABB box;
		if (Block::mBlocks[withinId]->getCollisionShape(box, *mRegion, pos, nullptr)) {
			Vec3 bounds = box.getBounds();
			float dy = bounds.y - (vec.y - static_cast<float>(Math::floor(vec.y)));
			if (bounds.y > 0.0f) {
				speed *= dy;
			}
		}
	}

	switch (dir) {
	case 0: mPosDelta.x = -speed; break;
	case 1: mPosDelta.x = speed; break;
	case 2: mPosDelta.y = -speed; break;
	case 3: mPosDelta.y = speed; break;
	case 4: mPosDelta.z = -speed; break;
	case 5: mPosDelta.z = speed; break;
	default: break;
	}
}

void ExperienceOrb::_moveWithCollision(const Vec3& delta) {
	if (mRegion == nullptr) {
		setPos(mPos + delta);
		mOnGround = false;
		return;
	}

	AABB bb = mBB;
	std::vector<AABB>& shapes = mRegion->fetchCollisionShapes(*mRegion, bb.expanded(delta), nullptr, false, nullptr);

	float xaOrg = delta.x;
	float yaOrg = delta.y;
	float zaOrg = delta.z;

	Vec3 steps[3] = {
		Vec3(0.0f, delta.y, 0.0f),
		Vec3(delta.x, 0.0f, 0.0f),
		Vec3(0.0f, 0.0f, delta.z)
	};
	for (int axis = 0; axis < 3; ++axis) {
		for (const auto& s : shapes) {
			steps[axis] = s.clipCollide(bb, steps[axis], false);
		}
		bb.move(steps[axis]);
	}

	mBB = bb;
	mPos.x = (bb.min.x + bb.max.x) * 0.5f;
	mPos.y = bb.min.y;
	mPos.z = (bb.min.z + bb.max.z) * 0.5f;

	if (steps[1].x != xaOrg) mPosDelta.x = 0.0f;
	if (steps[2].z != zaOrg) mPosDelta.z = 0.0f;
	if (steps[0].y != yaOrg) {
		mOnGround = (yaOrg < 0.0f);
		if (!mOnGround) {
			mPosDelta.y = 0.0f;
		}
	} else {
		mOnGround = false;
	}
}
