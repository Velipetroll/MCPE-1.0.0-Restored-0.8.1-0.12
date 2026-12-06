/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/entity/ai/goal/TargetGoals.h"
#include "world/level/BlockSource.h"
#include "world/phys/HitResult.h"
#include "util/StringUtils.h"
#include <cmath>

namespace {
bool peerMatchesFamilyList(const MobPeerSnapshot& peer, const std::vector<std::string>& families) {
	for (const std::string& f : families) {
		std::string lf = Util::toLower(f);
		for (const std::string& pf : peer.families) {
			if (Util::toLower(pf) == lf) return true;
		}
		if (lf == "creeper" && peer.entityType == EntityType::Creeper) return true;
		if (lf == "skeleton" && peer.entityType == EntityType::Skeleton) return true;
		if (lf == "zombie" && (peer.entityType == EntityType::Zombie || peer.entityType == EntityType::ZombieVillager)) return true;
		if (lf == "sheep" && peer.entityType == EntityType::Sheep) return true;
		if (lf == "rabbit" && peer.entityType == EntityType::Rabbit) return true;
		if (lf == "chicken" && peer.entityType == EntityType::Chicken) return true;
		if (lf == "villager" && peer.entityType == EntityType::Villager) return true;
		if (lf == "irongolem" && peer.entityType == EntityType::IronGolem) return true;
		if (lf == "snowgolem" && peer.entityType == EntityType::SnowGolem) return true;
	}
	return false;
}
} // namespace

NearestAttackableTargetGoal::NearestAttackableTargetGoal(MobAIContext& ctx,
                                                         const std::vector<std::string>& targetFamilies,
                                                         float maxDist,
                                                         bool mustSee,
                                                         const std::vector<std::string>& excludedFamilies)
	: mCtx(ctx), mFamilies(targetFamilies), mExcludedFamilies(excludedFamilies), mMaxDist(maxDist), mMustSee(mustSee) {
	setRequiredControlFlags(MOVE_CONTROL);
}

bool NearestAttackableTargetGoal::_canSeePoint(const Vec3& targetEye) const {
	if (!mCtx.region) return false;
	Vec3 eyeFrom(mCtx.pos.x, mCtx.pos.y + mCtx.height * 0.85f, mCtx.pos.z);
	return !mCtx.region->clip(eyeFrom, targetEye, false, true, 36, false).isHit();
}

bool NearestAttackableTargetGoal::_matchesPeer(const MobPeerSnapshot& peer) const {
	if (peer.id == mCtx.selfId || peer.isDying) return false;
	if (!mExcludedFamilies.empty() && peerMatchesFamilyList(peer, mExcludedFamilies)) return false;
	// Tamed wolf should not auto-hunt passive sheep/rabbits unless provoked
	if (mCtx.isTamed && !peer.isHostile && peer.entityType != EntityType::Skeleton) return false;
	if (peer.isTamed && mCtx.isTamed) return false;
	for (const std::string& tf : mFamilies) {
		std::string ltf = Util::toLower(tf);
		if (ltf == "monster" && peer.isHostile) return true;
	}
	return peerMatchesFamilyList(peer, mFamilies);
}

bool NearestAttackableTargetGoal::canUse() {
	if (mCtx.isSitting || mCtx.hasPlayerRider) return false;

	bool targetsPlayer = false;
	for (const std::string& f : mFamilies) {
		if (Util::toLower(f) == "player") {
			targetsPlayer = true;
			break;
		}
	}

	if (targetsPlayer && mCtx.allowCombat && !mCtx.isCreative && mCtx.difficulty > 0) {
		// Spider daytime neutrality
		bool blockedSpider = ((mCtx.entityType == EntityType::Spider || mCtx.entityType == EntityType::CaveSpider) &&
		                      mCtx.sunFactor >= 0.5f && !mCtx.hasTargetPlayer && mCtx.hurtByPlayerTicks <= 0);
		// PolarBear protective aggression when adult near baby and player < 8m
		bool polarProtective = false;
		if (mCtx.entityType == EntityType::PolarBear && !mCtx.isBaby) {
			for (const MobPeerSnapshot& peer : mCtx.peers) {
				if (peer.entityType == EntityType::PolarBear && peer.isBaby &&
				    (peer.pos - mCtx.pos).lengthSquared() <= 64.0f) {
					polarProtective = true;
					break;
				}
			}
			if (!polarProtective && mCtx.hurtByPlayerTicks <= 0 && !mCtx.isAngry) {
				blockedSpider = true;
			}
		}
		if (mCtx.entityType == EntityType::Wolf && !mCtx.isAngry && mCtx.hurtByPlayerTicks <= 0) {
			blockedSpider = true;
		}
		if (!blockedSpider) {
			float effDist = polarProtective ? std::min(mMaxDist, 8.0f) : mMaxDist;
			float dx = mCtx.playerFeet.x - mCtx.pos.x;
			float dz = mCtx.playerFeet.z - mCtx.pos.z;
			if (dx * dx + dz * dz <= effDist * effDist) {
				if (!mMustSee || _canSeePoint(mCtx.playerEyePos)) {
					mCtx.targetMobIndex = -1;
					return true;
				}
			}
		}
	}

	// Peer mob targeting (IronGolem vs monster, SnowGolem vs monster, Wolf vs sheep/rabbit/skeleton, Ocelot vs chicken/rabbit, Zombie vs villager)
	float bestD2 = mMaxDist * mMaxDist;
	int bestIdx = -1;
	for (size_t i = 0; i < mCtx.peers.size(); ++i) {
		const MobPeerSnapshot& peer = mCtx.peers[i];
		if (!_matchesPeer(peer)) continue;
		float d2 = (peer.pos - mCtx.pos).lengthSquared();
		if (d2 <= bestD2) {
			Vec3 pEye(peer.pos.x, peer.pos.y + peer.height * 0.8f, peer.pos.z);
			if (!mMustSee || _canSeePoint(pEye)) {
				bestD2 = d2;
				bestIdx = static_cast<int>(i);
			}
		}
	}
	if (bestIdx >= 0) {
		mCtx.targetMobIndex = bestIdx;
		return true;
	}
	return false;
}

bool NearestAttackableTargetGoal::canContinueToUse() {
	if (mCtx.isSitting || mCtx.hasPlayerRider) return false;
	if (mCtx.targetMobIndex >= 0) {
		if (mCtx.targetMobIndex >= static_cast<int>(mCtx.peers.size())) return false;
		const MobPeerSnapshot& peer = mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)];
		if (peer.isDying) return false;
		float d2 = (peer.pos - mCtx.pos).lengthSquared();
		if (d2 > 32.0f * 32.0f) return false;
		if (mMustSee) {
			Vec3 pEye(peer.pos.x, peer.pos.y + peer.height * 0.8f, peer.pos.z);
			if (_canSeePoint(pEye)) {
				mUnseenTicks = 0;
				mCtx.canSeeTargetPlayer = true;
			} else {
				mCtx.canSeeTargetPlayer = false;
				if (++mUnseenTicks > 60) return false;
			}
		}
		return true;
	}

	if (!mCtx.allowCombat || mCtx.isCreative || mCtx.difficulty <= 0) {
		return false;
	}
	float dx = mCtx.playerFeet.x - mCtx.pos.x;
	float dz = mCtx.playerFeet.z - mCtx.pos.z;
	if (dx * dx + dz * dz > 32.0f * 32.0f) {
		return false;
	}
	if (mMustSee) {
		if (_canSeePoint(mCtx.playerEyePos)) {
			mUnseenTicks = 0;
			mCtx.canSeeTargetPlayer = true;
		} else {
			mCtx.canSeeTargetPlayer = false;
			if (++mUnseenTicks > 60) {
				return false;
			}
		}
	}
	return true;
}

void NearestAttackableTargetGoal::start() {
	mUnseenTicks = 0;
	if (mCtx.targetMobIndex >= 0 && mCtx.targetMobIndex < static_cast<int>(mCtx.peers.size())) {
		mCtx.hasTargetPlayer = false;
		Vec3 pEye(mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)].pos.x,
		          mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)].pos.y + mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)].height * 0.8f,
		          mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)].pos.z);
		mCtx.canSeeTargetPlayer = _canSeePoint(pEye);
	} else {
		mCtx.hasTargetPlayer = true;
		mCtx.canSeeTargetPlayer = _canSeePoint(mCtx.playerEyePos);
	}
}

void NearestAttackableTargetGoal::stop() {
	mCtx.hasTargetPlayer = false;
	mCtx.canSeeTargetPlayer = false;
	mCtx.targetMobIndex = -1;
}

void NearestAttackableTargetGoal::tick() {
	if (mCtx.targetMobIndex >= 0 && mCtx.targetMobIndex < static_cast<int>(mCtx.peers.size())) {
		const MobPeerSnapshot& peer = mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)];
		mCtx.canSeeTargetPlayer = _canSeePoint(Vec3(peer.pos.x, peer.pos.y + peer.height * 0.8f, peer.pos.z));
	} else {
		mCtx.canSeeTargetPlayer = _canSeePoint(mCtx.playerEyePos);
	}
}

HurtByTargetGoal::HurtByTargetGoal(MobAIContext& ctx,
                                   bool alertSameType,
                                   const std::vector<std::string>& excludedFamilies)
	: mCtx(ctx), mAlertSameType(alertSameType), mExcludedFamilies(excludedFamilies) {
	setRequiredControlFlags(MOVE_CONTROL);
}

bool HurtByTargetGoal::_isExcludedPeer(const MobPeerSnapshot& peer) const {
	return !mExcludedFamilies.empty() && peerMatchesFamilyList(peer, mExcludedFamilies);
}

bool HurtByTargetGoal::_isPlayerExcluded() const {
	for (const std::string& ef : mExcludedFamilies) {
		if (Util::toLower(ef) == "player") return true;
	}
	return false;
}

bool HurtByTargetGoal::canUse() {
	if (mCtx.isTamed || mCtx.isSitting) return false;
	if (mCtx.lastHurtByMobId > 0) {
		for (size_t i = 0; i < mCtx.peers.size(); ++i) {
			if (mCtx.peers[i].id == mCtx.lastHurtByMobId && !mCtx.peers[i].isDying && !_isExcludedPeer(mCtx.peers[i])) {
				mCtx.targetMobIndex = static_cast<int>(i);
				return true;
			}
		}
	}
	if (mCtx.entityType == EntityType::IronGolem && mCtx.isCreatedByPlayer) return false;
	if (_isPlayerExcluded()) return false;
	if (mCtx.allowCombat && !mCtx.isCreative && mCtx.hurtByPlayerTicks > 0) {
		if (mCtx.difficulty > 0 || mCtx.entityType == EntityType::Wolf || mCtx.entityType == EntityType::PolarBear || mCtx.entityType == EntityType::IronGolem) {
			mCtx.targetMobIndex = -1;
			return true;
		}
	}
	return false;
}

bool HurtByTargetGoal::canContinueToUse() {
	if (mCtx.isTamed || mCtx.isSitting) return false;
	if (mCtx.targetMobIndex >= 0) {
		if (mCtx.targetMobIndex >= static_cast<int>(mCtx.peers.size())) return false;
		const auto& peer = mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)];
		return !peer.isDying && (peer.pos - mCtx.pos).lengthSquared() <= 32.0f * 32.0f;
	}
	float dx = mCtx.playerFeet.x - mCtx.pos.x;
	float dz = mCtx.playerFeet.z - mCtx.pos.z;
	const float maxDist = (mCtx.entityType == EntityType::EnderMan) ? 64.0f : 32.0f;
	return mCtx.allowCombat && !mCtx.isCreative && (dx * dx + dz * dz <= maxDist * maxDist) &&
	       (mCtx.hurtByPlayerTicks > 0 || mCtx.hasTargetPlayer);
}

bool HurtByTargetGoal::_canSeePoint(const Vec3& targetEye) const {
	if (!mCtx.region) return true;
	Vec3 eyeFrom(mCtx.pos.x, mCtx.pos.y + mCtx.height * 0.85f, mCtx.pos.z);
	return !mCtx.region->clip(eyeFrom, targetEye, false, true, 36, false).isHit();
}

void HurtByTargetGoal::start() {
	if (mCtx.targetMobIndex < 0) {
		mCtx.hasTargetPlayer = true;
		mCtx.canSeeTargetPlayer = _canSeePoint(mCtx.playerEyePos);
	} else if (mCtx.targetMobIndex < static_cast<int>(mCtx.peers.size())) {
		const auto& peer = mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)];
		mCtx.hasTargetPlayer = false;
		mCtx.canSeeTargetPlayer = _canSeePoint(Vec3(peer.pos.x, peer.pos.y + peer.height * 0.8f, peer.pos.z));
	}
	if (mAlertSameType) {
		mCtx.alertSameTypeRequested = true;
	}
}

void HurtByTargetGoal::stop() {
	mCtx.hasTargetPlayer = false;
	mCtx.canSeeTargetPlayer = false;
	mCtx.targetMobIndex = -1;
}

void HurtByTargetGoal::tick() {
	if (mCtx.targetMobIndex >= 0 && mCtx.targetMobIndex < static_cast<int>(mCtx.peers.size())) {
		const auto& peer = mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)];
		mCtx.canSeeTargetPlayer = _canSeePoint(Vec3(peer.pos.x, peer.pos.y + peer.height * 0.8f, peer.pos.z));
	} else {
		mCtx.canSeeTargetPlayer = _canSeePoint(mCtx.playerEyePos);
	}
}

OwnerHurtTargetGoal::OwnerHurtTargetGoal(MobAIContext& ctx, bool hurtByOwner)
	: mCtx(ctx), mHurtByOwner(hurtByOwner) {
	setRequiredControlFlags(MOVE_CONTROL);
}

bool OwnerHurtTargetGoal::canUse() {
	if (!mCtx.isTamed || mCtx.isSitting) return false;
	int wantedId = mHurtByOwner ? mCtx.lastMobHurtPlayerId : mCtx.lastPlayerAttackedMobId;
	if (wantedId <= 0 || wantedId == mCtx.selfId) return false;
	for (size_t i = 0; i < mCtx.peers.size(); ++i) {
		const auto& peer = mCtx.peers[i];
		if (peer.id == wantedId && !peer.isDying && !peer.isTamed &&
		    peer.entityType != EntityType::Creeper &&
		    (peer.pos - mCtx.pos).lengthSquared() <= 24.0f * 24.0f) {
			mTrackedPeerId = wantedId;
			mCtx.targetMobIndex = static_cast<int>(i);
			return true;
		}
	}
	return false;
}

bool OwnerHurtTargetGoal::canContinueToUse() {
	if (!mCtx.isTamed || mCtx.isSitting || mTrackedPeerId <= 0) return false;
	for (size_t i = 0; i < mCtx.peers.size(); ++i) {
		if (mCtx.peers[i].id == mTrackedPeerId && !mCtx.peers[i].isDying) {
			if ((mCtx.peers[i].pos - mCtx.pos).lengthSquared() <= 32.0f * 32.0f) {
				mCtx.targetMobIndex = static_cast<int>(i);
				return true;
			}
			return false;
		}
	}
	return false;
}

void OwnerHurtTargetGoal::start() {
	mCtx.hasTargetPlayer = false;
	mCtx.canSeeTargetPlayer = true;
}

void OwnerHurtTargetGoal::stop() {
	mTrackedPeerId = 0;
	mCtx.targetMobIndex = -1;
}
