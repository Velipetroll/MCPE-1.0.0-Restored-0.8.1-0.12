/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/entity/ai/goal/CoreGoals.h"
#include "world/entity/ai/navigation/PathNavigation.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/DoorBlock.h"
#include "world/level/material/Material.h"
#include "util/Math.h"
#include "util/Random.h"
#include "util/StringUtils.h"
#include <cmath>

namespace {
constexpr float kTwoPi = 6.283185307f;

bool pickRandomPos(MobAIContext& ctx, int xzRange, int yRange, Vec3& outPos, bool preferGrass = true) {
	if (!ctx.region || !ctx.rng) return false;
	float bestScore = -1e9f;
	bool found = false;
	for (int i = 0; i < 10; ++i) {
		float a = ctx.rng->nextFloat() * kTwoPi;
		float r = 1.5f + ctx.rng->nextFloat() * static_cast<float>(std::max(2, xzRange));
		int px = Math::floor(ctx.pos.x + std::cos(a) * r);
		int pz = Math::floor(ctx.pos.z + std::sin(a) * r);
		int py = Math::floor(ctx.pos.y + 0.5f) + (yRange > 0 ? (ctx.rng->nextInt(yRange * 2 + 1) - yRange) : 0);
		py = std::clamp(py, 2, ctx.region->getMaxHeight() - 3);
		for (int dy = 2; dy >= -3; --dy) {
			int cy = py + dy;
			if (cy <= 1 || cy >= ctx.region->getMaxHeight() - 2) continue;
			BlockPos bp(px, cy, pz);
			const Block& floorBlk = ctx.region->getBlock(bp.below());
			if (!floorBlk.getMaterial().isSolidBlocking()) continue;
			if (ctx.region->getBlock(bp).getMaterial().getBlocksMotion()) continue;
			if (ctx.region->getBlock(bp.above()).getMaterial().getBlocksMotion()) continue;
			float score = 2.0f + ctx.rng->nextFloat() * 0.8f;
			if (ctx.region->getMaterial(bp).isLiquid()) score -= 10.0f;
			if (preferGrass && Block::mGrass && floorBlk.mID == Block::mGrass->mID) score += 10.0f;
			if (score > bestScore) {
				bestScore = score;
				outPos = Vec3(static_cast<float>(px) + 0.5f, static_cast<float>(cy), static_cast<float>(pz) + 0.5f);
				found = true;
			}
			break;
		}
	}
	return found;
}

void stepNavOrDirect(MobAIContext& ctx, const Vec3& target, float speedMult) {
	if (!ctx.region) return;
	Vec3 dir = Vec3::ZERO;
	bool jump = false;
	float mult = speedMult;
	if (ctx.nav) {
		ctx.nav->moveTo(*ctx.region, ctx.pos, target, ctx.height, speedMult);
		ctx.nav->tick(*ctx.region, dir, jump, mult, ctx.pos, ctx.height, ctx.dt);
		ctx.isClimbing = ctx.nav->isClimbing();
	}
	if (dir.x == 0.0f && dir.z == 0.0f && dir.y == 0.0f) {
		float dx = target.x - ctx.pos.x;
		float dz = target.z - ctx.pos.z;
		float len = std::sqrt(dx * dx + dz * dz);
		if (len > 0.1f) {
			dir.x = dx / len;
			dir.z = dz / len;
		}
	}
	ctx.moveDirX = dir.x;
	ctx.moveDirY = dir.y;
	ctx.moveDirZ = dir.z;
	ctx.wantsJump = ctx.wantsJump || jump;
	if (std::abs(dir.x) > 0.01f || std::abs(dir.z) > 0.01f) {
		ctx.desiredSpeed = ctx.calcMcpeSpeed(mult);
		ctx.targetBodyYaw = MobAIContext::dirToMcpeYaw(dir.x, dir.z);
		ctx.targetHeadYaw = ctx.targetBodyYaw;
	}
}
} // namespace

// FloatGoal (0x4)
FloatGoal::FloatGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(JUMP_CONTROL);
	if (mCtx.nav) mCtx.nav->setCanFloat(true);
}
bool FloatGoal::canUse() { return mCtx.inWater || mCtx.inLava; }
void FloatGoal::start() {
	if (mCtx.nav) mCtx.nav->setCanFloat(true);
}
void FloatGoal::tick() {
	if (!mCtx.rng || mCtx.rng->nextFloat() < 0.8f) {
		mCtx.wantsJump = true;
	}
}

// PanicGoal (0x1)
PanicGoal::PanicGoal(MobAIContext& ctx, float speedMultiplier)
	: mCtx(ctx), mSpeedMult(speedMultiplier) {
	setRequiredControlFlags(MOVE_CONTROL);
}
bool PanicGoal::canUse() {
	return mCtx.panicTimer > 0.0f || mCtx.onFire;
}
bool PanicGoal::canContinueToUse() {
	return canUse() && mTicksLeft > 0;
}
void PanicGoal::start() {
	mTicksLeft = 40;
	if (!pickRandomPos(mCtx, 5, 4, mTarget, false)) {
		mTarget = mCtx.pos + Vec3(3.0f, 0.0f, 0.0f);
	}
}
void PanicGoal::tick() {
	--mTicksLeft;
	stepNavOrDirect(mCtx, mTarget, mSpeedMult);
	if (mTicksLeft <= 0 || (mTarget - mCtx.pos).lengthSquared() < 1.2f) {
		if (!pickRandomPos(mCtx, 5, 4, mTarget, false)) {
			mTicksLeft = 0;
		} else {
			mTicksLeft = 20;
		}
	}
}

// RandomStrollGoal (0x3)
RandomStrollGoal::RandomStrollGoal(MobAIContext& ctx, float speedMultiplier, int interval, int xzDist, int yDist)
	: mCtx(ctx), mSpeedMult(speedMultiplier), mInterval(std::max(1, interval)), mXzDist(xzDist), mYDist(yDist) {
	setRequiredControlFlags(MOVE_CONTROL | LOOK_CONTROL);
}
bool RandomStrollGoal::canUse() {
	if (mCtx.isSitting || !mCtx.rng) return false;
	if (mCtx.rng->nextInt(std::min(mInterval, 80)) != 0) return false;
	return pickRandomPos(mCtx, mXzDist, mYDist, mWanted, true);
}
bool RandomStrollGoal::canContinueToUse() {
	return !mCtx.isSitting && mIdleTicks > 0 && (mWanted - mCtx.pos).lengthSquared() > 0.6f;
}
void RandomStrollGoal::start() {
	mIdleTicks = 80;
}
void RandomStrollGoal::stop() {
	if (mCtx.nav) mCtx.nav->stop();
}
void RandomStrollGoal::tick() {
	--mIdleTicks;
	stepNavOrDirect(mCtx, mWanted, mSpeedMult);
}

// FleeSunGoal (0x1)
FleeSunGoal::FleeSunGoal(MobAIContext& ctx, float speedMultiplier)
	: mCtx(ctx), mSpeedMult(speedMultiplier) {
	setRequiredControlFlags(MOVE_CONTROL);
}
bool FleeSunGoal::canUse() {
	if (!mCtx.region || !mCtx.burnsInDaylight || mCtx.sunFactor <= 0.68f || mCtx.inWater) return false;
	BlockPos head(Math::floor(mCtx.pos.x), Math::floor(mCtx.pos.y + 1.5f), Math::floor(mCtx.pos.z));
	if (!mCtx.region->canSeeSky(head)) return false;
	if (!mCtx.rng) return false;
	for (int i = 0; i < 10; ++i) {
		int sx = Math::floor(mCtx.pos.x) + mCtx.rng->nextInt(21) - 10;
		int sy = Math::floor(mCtx.pos.y) + mCtx.rng->nextInt(7) - 3;
		int sz = Math::floor(mCtx.pos.z) + mCtx.rng->nextInt(21) - 10;
		BlockPos bp(sx, sy, sz);
		if (!mCtx.region->canSeeSky(bp) && !mCtx.region->isSolidBlockingBlock(bp) && mCtx.region->isSolidBlockingBlock(bp.below())) {
			mShadePos = Vec3(static_cast<float>(sx) + 0.5f, static_cast<float>(sy), static_cast<float>(sz) + 0.5f);
			return true;
		}
	}
	return false;
}
bool FleeSunGoal::canContinueToUse() {
	return mCtx.region && !mCtx.inWater && (mShadePos - mCtx.pos).lengthSquared() > 1.0f;
}
void FleeSunGoal::start() {
	if (mCtx.nav) mCtx.nav->moveTo(*mCtx.region, mCtx.pos, mShadePos, mCtx.height, mSpeedMult);
}
void FleeSunGoal::tick() {
	stepNavOrDirect(mCtx, mShadePos, mSpeedMult);
}

// RestrictSunGoal (0x0)
RestrictSunGoal::RestrictSunGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(0);
}
bool RestrictSunGoal::canUse() {
	return mCtx.sunFactor > 0.68f && mCtx.burnsInDaylight;
}
void RestrictSunGoal::start() {
	if (mCtx.nav) mCtx.nav->setAvoidSun(true);
}
void RestrictSunGoal::stop() {
	if (mCtx.nav) mCtx.nav->setAvoidSun(false);
}

// LookAtEntityGoal (0x2)
LookAtEntityGoal::LookAtEntityGoal(MobAIContext& ctx, float lookDistance, float probability)
	: mCtx(ctx), mLookDistance(lookDistance), mProbability(probability) {
	setRequiredControlFlags(LOOK_CONTROL);
}
bool LookAtEntityGoal::canUse() {
	if (!mCtx.rng || mCtx.rng->nextFloat() >= mProbability) return false;
	Vec3 delta = mCtx.playerFeet - mCtx.pos;
	return delta.lengthSquared() <= mLookDistance * mLookDistance;
}
bool LookAtEntityGoal::canContinueToUse() {
	Vec3 delta = mCtx.playerFeet - mCtx.pos;
	return mLookTime > 0 && delta.lengthSquared() <= mLookDistance * mLookDistance;
}
void LookAtEntityGoal::start() {
	mLookTime = 40 + (mCtx.rng ? mCtx.rng->nextInt(40) : 20);
}
void LookAtEntityGoal::tick() {
	--mLookTime;
	float dx = mCtx.playerFeet.x - mCtx.pos.x;
	float dz = mCtx.playerFeet.z - mCtx.pos.z;
	float dy = mCtx.playerEyePos.y - (mCtx.pos.y + mCtx.height * 0.85f);
	float hDist = std::sqrt(dx * dx + dz * dz);
	mCtx.targetHeadYaw = MobAIContext::dirToMcpeYaw(dx, dz);
	mCtx.targetHeadPitch = std::clamp(std::atan2(-dy, std::max(0.5f, hDist)) * 57.29578f, -35.0f, 35.0f);
}

// RandomLookAroundGoal (0x3)
RandomLookAroundGoal::RandomLookAroundGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(MOVE_CONTROL | LOOK_CONTROL);
}
bool RandomLookAroundGoal::canUse() {
	return mCtx.rng && mCtx.rng->nextFloat() < 0.02f;
}
bool RandomLookAroundGoal::canContinueToUse() {
	return mLookTime >= 0;
}
void RandomLookAroundGoal::start() {
	float angle = mCtx.rng ? mCtx.rng->nextFloat() * kTwoPi : 0.0f;
	mRelYaw = MobAIContext::dirToMcpeYaw(std::cos(angle), std::sin(angle));
	mLookTime = 20 + (mCtx.rng ? mCtx.rng->nextInt(20) : 0);
}
void RandomLookAroundGoal::tick() {
	--mLookTime;
	mCtx.targetHeadYaw = mRelYaw;
}

// TemptGoal (0x3)
TemptGoal::TemptGoal(MobAIContext& ctx, float speedMultiplier, const std::vector<std::string>& items, float withinRadius)
	: mCtx(ctx), mSpeedMult(speedMultiplier), mItems(items), mWithinRadius(withinRadius) {
	setRequiredControlFlags(MOVE_CONTROL | LOOK_CONTROL);
}
bool TemptGoal::_playerHoldingTemptItem() const {
	if (!mCtx.playerHeld || mCtx.playerHeld->isNull() || !mCtx.playerHeld->getItem()) return false;
	for (const std::string& itemName : mItems) {
		if (Item* expected = Item::lookupByName(itemName, true)) {
			if (mCtx.playerHeld->getId() == expected->getId()) {
				return true;
			}
		}
	}
	return false;
}
bool TemptGoal::canUse() {
	if (mCtx.panicTimer > 0.0f) return false;
	Vec3 d = mCtx.playerFeet - mCtx.pos;
	return d.lengthSquared() <= mWithinRadius * mWithinRadius && std::abs(d.y) < 4.0f && _playerHoldingTemptItem();
}
bool TemptGoal::canContinueToUse() { return canUse(); }
void TemptGoal::start() {
	if (mCtx.nav) {
		mSavedAvoidWater = mCtx.nav->getAvoidWater();
		mCtx.nav->setAvoidWater(false);
	}
}
void TemptGoal::stop() {
	if (mCtx.nav) {
		mCtx.nav->setAvoidWater(mSavedAvoidWater);
		mCtx.nav->stop();
	}
}
void TemptGoal::tick() {
	float dx = mCtx.playerFeet.x - mCtx.pos.x;
	float dz = mCtx.playerFeet.z - mCtx.pos.z;
	float dy = mCtx.playerEyePos.y - (mCtx.pos.y + mCtx.height * 0.85f);
	float d2 = dx * dx + dz * dz;
	float yaw = MobAIContext::dirToMcpeYaw(dx, dz);
	mCtx.targetHeadYaw = yaw;
	mCtx.targetBodyYaw = yaw;
	mCtx.targetHeadPitch = std::clamp(std::atan2(-dy, std::max(0.5f, std::sqrt(d2))) * 57.29578f, -35.0f, 35.0f);
	if (d2 >= 6.25f) {
		stepNavOrDirect(mCtx, mCtx.playerFeet, mSpeedMult);
	} else {
		mCtx.desiredSpeed = 0.0f;
	}
}

// BreedGoal (0x3)
BreedGoal::BreedGoal(MobAIContext& ctx, float speedMultiplier)
	: mCtx(ctx), mSpeedMult(speedMultiplier) {
	setRequiredControlFlags(MOVE_CONTROL | LOOK_CONTROL);
}
int BreedGoal::_findPartnerIndex() const {
	float bestD2 = 64.0f;
	int best = -1;
	for (size_t j = 0; j < mCtx.peers.size(); ++j) {
		const MobPeerSnapshot& peer = mCtx.peers[j];
		const bool compatibleType = (peer.entityType == mCtx.entityType) ||
		                            (mCtx.entityType == EntityType::Horse && peer.entityType == EntityType::Donkey) ||
		                            (mCtx.entityType == EntityType::Donkey && peer.entityType == EntityType::Horse);
		if (static_cast<int>(j) == mCtx.selfIndex || peer.isDying || peer.isBaby || !peer.inLove || !compatibleType) {
			continue;
		}
		float dx = peer.pos.x - mCtx.pos.x;
		float dz = peer.pos.z - mCtx.pos.z;
		float d2 = dx * dx + dz * dz;
		if (d2 < bestD2) {
			bestD2 = d2;
			best = static_cast<int>(j);
		}
	}
	return best;
}
bool BreedGoal::canUse() {
	if (mCtx.isBaby || mCtx.inLoveTimer <= 0.0f) return false;
	mPartnerIdx = _findPartnerIndex();
	return mPartnerIdx >= 0;
}
bool BreedGoal::canContinueToUse() {
	if (mCtx.isBaby || mCtx.inLoveTimer <= 0.0f || mPartnerIdx < 0 || mPartnerIdx >= static_cast<int>(mCtx.peers.size())) return false;
	const MobPeerSnapshot& p = mCtx.peers[static_cast<size_t>(mPartnerIdx)];
	return !p.isDying && p.inLove && mLoveTicks < 60;
}
void BreedGoal::start() { mLoveTicks = 0; }
void BreedGoal::stop() {
	mPartnerIdx = -1;
	mLoveTicks = 0;
}
void BreedGoal::tick() {
	if (mPartnerIdx < 0 || mPartnerIdx >= static_cast<int>(mCtx.peers.size())) return;
	const MobPeerSnapshot& partner = mCtx.peers[static_cast<size_t>(mPartnerIdx)];
	float dx = partner.pos.x - mCtx.pos.x;
	float dz = partner.pos.z - mCtx.pos.z;
	float d = std::sqrt(dx * dx + dz * dz);
	if (d > 1.2f) {
		stepNavOrDirect(mCtx, partner.pos, mSpeedMult);
	} else {
		mCtx.targetBodyYaw = MobAIContext::dirToMcpeYaw(dx, dz);
		mCtx.targetHeadYaw = mCtx.targetBodyYaw;
	}
	if (d < 1.8f) {
		++mLoveTicks;
		if (mLoveTicks >= 60 && mCtx.selfId < partner.id) {
			mCtx.breedPartnerIndex = mPartnerIdx;
		}
	}
}

// FollowParentGoal (0x0)
FollowParentGoal::FollowParentGoal(MobAIContext& ctx, float speedMultiplier)
	: mCtx(ctx), mSpeedMult(speedMultiplier) {
	setRequiredControlFlags(0);
}
int FollowParentGoal::_findParentIndex() const {
	float bestD2 = 256.0f;
	int best = -1;
	for (size_t j = 0; j < mCtx.peers.size(); ++j) {
		const MobPeerSnapshot& peer = mCtx.peers[j];
		if (static_cast<int>(j) == mCtx.selfIndex || peer.isDying || peer.isBaby || peer.entityType != mCtx.entityType) {
			continue;
		}
		float d2 = (peer.pos - mCtx.pos).lengthSquared();
		if (d2 < bestD2) {
			bestD2 = d2;
			best = static_cast<int>(j);
		}
	}
	if (best >= 0 && bestD2 < 9.0f) return -1;
	return best;
}
bool FollowParentGoal::canUse() {
	if (!mCtx.isBaby) return false;
	mParentIdx = _findParentIndex();
	return mParentIdx >= 0;
}
bool FollowParentGoal::canContinueToUse() {
	if (!mCtx.isBaby || mParentIdx < 0 || mParentIdx >= static_cast<int>(mCtx.peers.size())) return false;
	const MobPeerSnapshot& p = mCtx.peers[static_cast<size_t>(mParentIdx)];
	float d2 = (p.pos - mCtx.pos).lengthSquared();
	return !p.isDying && d2 >= 9.0f && d2 <= 256.0f;
}
void FollowParentGoal::start() { mTimeToRecalc = 0; }
void FollowParentGoal::stop() { mParentIdx = -1; }
void FollowParentGoal::tick() {
	if (mParentIdx >= 0 && mParentIdx < static_cast<int>(mCtx.peers.size())) {
		stepNavOrDirect(mCtx, mCtx.peers[static_cast<size_t>(mParentIdx)].pos, mSpeedMult);
	}
}

// EatBlockGoal (0x7)
EatBlockGoal::EatBlockGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(MOVE_CONTROL | LOOK_CONTROL | JUMP_CONTROL);
}
bool EatBlockGoal::canUse() {
	if (!mCtx.region || !mCtx.rng || !mCtx.onGround) return false;
	if (mCtx.rng->nextInt(mCtx.isBaby ? 50 : 1000) != 0) return false;
	BlockPos feet(Math::floor(mCtx.pos.x), Math::floor(mCtx.pos.y), Math::floor(mCtx.pos.z));
	if (Block::mTallgrass && mCtx.region->getBlockID(feet) == Block::mTallgrass->mID) return true;
	return Block::mGrass && mCtx.region->getBlockID(feet.below()) == Block::mGrass->mID;
}
bool EatBlockGoal::canContinueToUse() { return mEatTick > 0; }
void EatBlockGoal::start() {
	mEatTick = 40;
	if (mCtx.nav) mCtx.nav->stop();
}
void EatBlockGoal::tick() {
	mEatTick = std::max(0, mEatTick - 1);
	if (mEatTick == 4 && mCtx.region) {
		BlockPos feet(Math::floor(mCtx.pos.x), Math::floor(mCtx.pos.y), Math::floor(mCtx.pos.z));
		if (Block::mTallgrass && mCtx.region->getBlockID(feet) == Block::mTallgrass->mID) {
			mCtx.hasAteGrass = true;
			mCtx.ateGrassBlockPos = feet;
		} else if (Block::mGrass && mCtx.region->getBlockID(feet.below()) == Block::mGrass->mID) {
			mCtx.hasAteGrass = true;
			mCtx.ateGrassBlockPos = feet.below();
		}
	}
}

// DoorInteractGoal (0x1)
DoorInteractGoal::DoorInteractGoal(MobAIContext& ctx, bool openDoor, bool breakDoor, int flags)
	: mCtx(ctx), mOpenDoor(openDoor), mBreakDoor(breakDoor) {
	setRequiredControlFlags(flags);
}
bool DoorInteractGoal::canUse() {
	if (!mCtx.region) return false;
	if (mBreakDoor && mCtx.difficulty < 3) return false;
	BlockPos front(Math::floor(mCtx.pos.x + mCtx.moveDirX * 0.9f), Math::floor(mCtx.pos.y + 0.5f), Math::floor(mCtx.pos.z + mCtx.moveDirZ * 0.9f));
	const Block& blk = mCtx.region->getBlock(front);
	if (&blk == Block::mWoodenDoor || &blk == Block::mWoodenDoorSpruce || &blk == Block::mWoodenDoorBirch ||
	    &blk == Block::mWoodenDoorJungle || &blk == Block::mWoodenDoorAcacia || &blk == Block::mWoodenDoorDarkOak) {
		mDoorPos = front;
		return true;
	}
	return false;
}
bool DoorInteractGoal::canContinueToUse() {
	return mTicks < 20 && canUse();
}
void DoorInteractGoal::start() {
	mTicks = 0;
	if (mOpenDoor && mCtx.region) {
		const Block& blk = mCtx.region->getBlock(mDoorPos);
		if (&blk != Block::mAir && &blk != Block::mIronDoor) {
			if (const auto* door = dynamic_cast<const DoorBlock*>(&blk)) {
				door->setOpen(*mCtx.region, mDoorPos, true, nullptr);
			}
		}
	}
}
void DoorInteractGoal::tick() {
	++mTicks;
	if (mBreakDoor && mTicks >= 20 && mCtx.region) {
		mCtx.region->setBlock(mDoorPos, BlockID::AIR, Block::UPDATE_ALL);
	}
}

RestrictOpenDoorGoal::RestrictOpenDoorGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(0);
}
void RestrictOpenDoorGoal::start() {
	if (mCtx.nav) mCtx.nav->setCanOpenDoors(false);
}
void RestrictOpenDoorGoal::stop() {
	if (mCtx.nav) mCtx.nav->setCanOpenDoors(true);
}

// MoveTowardsTargetGoal (0x1)
MoveTowardsTargetGoal::MoveTowardsTargetGoal(MobAIContext& ctx, float speedMultiplier, float withinRadius, bool restrictionOnly)
	: mCtx(ctx), mSpeedMult(speedMultiplier), mWithinRadius(withinRadius), mRestrictionOnly(restrictionOnly) {
	setRequiredControlFlags(MOVE_CONTROL);
}
bool MoveTowardsTargetGoal::canUse() {
	if (mRestrictionOnly) {
		return (mCtx.spawnOrigin - mCtx.pos).lengthSquared() > 256.0f;
	}
	return mCtx.hasTargetPlayer && (mCtx.playerFeet - mCtx.pos).lengthSquared() <= mWithinRadius * mWithinRadius;
}
bool MoveTowardsTargetGoal::canContinueToUse() { return canUse(); }
void MoveTowardsTargetGoal::tick() {
	const Vec3& dst = mRestrictionOnly ? mCtx.spawnOrigin : mCtx.playerFeet;
	stepNavOrDirect(mCtx, dst, mSpeedMult);
}

// AvoidMobTypeGoal (0x1)
AvoidMobTypeGoal::AvoidMobTypeGoal(MobAIContext& ctx, const std::vector<std::string>& families, float maxDist, float walkMult, float sprintMult)
	: mCtx(ctx), mActiveWalkMult(walkMult), mActiveSprintMult(sprintMult) {
	AvoidMobRule rule;
	rule.families = families;
	rule.maxDist = maxDist;
	rule.walkMult = walkMult;
	rule.sprintMult = sprintMult;
	mRules.push_back(std::move(rule));
	setRequiredControlFlags(MOVE_CONTROL);
}
AvoidMobTypeGoal::AvoidMobTypeGoal(MobAIContext& ctx, const std::vector<AvoidMobRule>& rules)
	: mCtx(ctx), mRules(rules) {
	setRequiredControlFlags(MOVE_CONTROL);
}
bool AvoidMobTypeGoal::_findThreat(Vec3& outThreatPos, float& outWalkMult, float& outSprintMult) const {
	bool found = false;
	float bestD2 = 1e9f;
	for (const AvoidMobRule& rule : mRules) {
		float maxD2 = rule.maxDist * rule.maxDist;
		for (const std::string& fam : rule.families) {
			std::string low = Util::toLower(fam);
			if (low == "player" && !mCtx.isCreative) {
				bool ocelotTempted = (mCtx.entityType == EntityType::Ocelot && mCtx.playerHeld && !mCtx.playerHeld->isNull() &&
				                      ((Item::mFish_raw_cod && mCtx.playerHeld->getItem() == Item::mFish_raw_cod) ||
				                       (Item::mFish_raw_salmon && mCtx.playerHeld->getItem() == Item::mFish_raw_salmon)));
				float d2 = (mCtx.playerFeet - mCtx.pos).lengthSquared();
				if (!ocelotTempted && d2 <= maxD2 && d2 < bestD2) {
					bestD2 = d2;
					outThreatPos = mCtx.playerFeet;
					outWalkMult = rule.walkMult;
					outSprintMult = rule.sprintMult;
					found = true;
				}
			}
			for (const MobPeerSnapshot& peer : mCtx.peers) {
				if (peer.isDying) continue;
				float d2 = (peer.pos - mCtx.pos).lengthSquared();
				if (d2 > maxD2 || d2 >= bestD2) continue;
				bool match = (low == "monster" && peer.isHostile);
				if (!match) {
					for (const std::string& pf : peer.families) {
						if (Util::toLower(pf) == low) {
							match = true;
							break;
						}
					}
				}
				if (match) {
					bestD2 = d2;
					outThreatPos = peer.pos;
					outWalkMult = rule.walkMult;
					outSprintMult = rule.sprintMult;
					found = true;
				}
			}
		}
	}
	return found;
}
bool AvoidMobTypeGoal::canUse() {
	Vec3 threat;
	float walkM = 1.0f;
	float sprintM = 1.2f;
	if (!_findThreat(threat, walkM, sprintM)) return false;
	mActiveWalkMult = walkM;
	mActiveSprintMult = sprintM;
	Vec3 away = mCtx.pos - threat;
	away.y = 0.0f;
	float len = away.length();
	if (len < 0.01f) away = Vec3(1.0f, 0.0f, 0.0f);
	else away = away / len;
	mFleePos = mCtx.pos + away * 8.0f;
	return true;
}
bool AvoidMobTypeGoal::canContinueToUse() {
	return mTicksLeft > 0 && (mFleePos - mCtx.pos).lengthSquared() > 1.0f;
}
void AvoidMobTypeGoal::start() { mTicksLeft = 30; }
void AvoidMobTypeGoal::tick() {
	--mTicksLeft;
	float distSq = (mFleePos - mCtx.pos).lengthSquared();
	stepNavOrDirect(mCtx, mFleePos, (distSq < 49.0f) ? mActiveSprintMult : mActiveWalkMult);
}

// RaidGardenGoal (0x3) — Rabbit raids carrot crops within searchRange and resets age to 0
RaidGardenGoal::RaidGardenGoal(MobAIContext& ctx, float speedMult, int searchRange, float goalRadius, const std::vector<std::string>& blockNames)
	: mCtx(ctx), mSpeedMult(speedMult), mSearchRange(std::max(1, searchRange)), mGoalRadius(std::max(0.5f, goalRadius)), mBlockNames(blockNames) {
	setRequiredControlFlags(MOVE_CONTROL | LOOK_CONTROL);
}
bool RaidGardenGoal::_isValidTarget(const BlockPos& bp) const {
	if (!mCtx.region || !Block::mCarrotCrop) return false;
	if (mCtx.region->getBlockID(bp) != Block::mCarrotCrop->mID) return false;
	return mCtx.region->getData(bp) > 0;
}
bool RaidGardenGoal::_findGardenBlock(BlockPos& outPos) const {
	if (!mCtx.region || !Block::mCarrotCrop) return false;
	int cx = Math::floor(mCtx.pos.x);
	int cy = Math::floor(mCtx.pos.y);
	int cz = Math::floor(mCtx.pos.z);
	int bestD2 = mSearchRange * mSearchRange + 1;
	bool found = false;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -mSearchRange; dx <= mSearchRange; ++dx) {
			for (int dz = -mSearchRange; dz <= mSearchRange; ++dz) {
				int d2 = dx * dx + dz * dz;
				if (d2 >= bestD2) continue;
				BlockPos bp(cx + dx, cy + dy, cz + dz);
				if (_isValidTarget(bp)) {
					bestD2 = d2;
					outPos = bp;
					found = true;
				}
			}
		}
	}
	return found;
}
bool RaidGardenGoal::canUse() {
	if (mCooldown > 0) {
		--mCooldown;
		return false;
	}
	if (!mCtx.region || mCtx.panicTimer > 0.0f) return false;
	mCooldown = 40 + (mCtx.rng ? mCtx.rng->nextInt(40) : 20);
	return _findGardenBlock(mTargetPos);
}
bool RaidGardenGoal::canContinueToUse() {
	return mTryTicks < 240 && _isValidTarget(mTargetPos) && mCtx.panicTimer <= 0.0f;
}
void RaidGardenGoal::start() {
	mTryTicks = 0;
}
void RaidGardenGoal::stop() {
	if (mCtx.nav) mCtx.nav->stop();
}
void RaidGardenGoal::tick() {
	++mTryTicks;
	Vec3 targetCenter(mTargetPos.x + 0.5f, static_cast<float>(mTargetPos.y), mTargetPos.z + 0.5f);
	float dx = targetCenter.x - mCtx.pos.x;
	float dz = targetCenter.z - mCtx.pos.z;
	float d2 = dx * dx + dz * dz;
	float reach = std::max(mGoalRadius, 1.0f);
	mCtx.targetHeadYaw = MobAIContext::dirToMcpeYaw(dx, dz);
	if (d2 <= reach * reach && std::abs(targetCenter.y - mCtx.pos.y) <= 1.5f) {
		if (mCtx.region && Block::mCarrotCrop && _isValidTarget(mTargetPos)) {
			mCtx.region->setBlockAndData(mTargetPos, Block::mCarrotCrop->mID, 0, Block::UPDATE_ALL);
		}
		mTryTicks = 240; // done raiding this crop
		mCooldown = 100 + (mCtx.rng ? mCtx.rng->nextInt(100) : 40);
		return;
	}
	stepNavOrDirect(mCtx, targetCenter, mSpeedMult);
}
