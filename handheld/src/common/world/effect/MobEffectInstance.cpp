/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/effect/MobEffectInstance.h"
#include "world/effect/MobEffect.h"

const MobEffectInstance MobEffectInstance::NO_EFFECT = MobEffectInstance(0, 0, 0, false, false);

MobEffectInstance::MobEffectInstance(int id, int duration, int amplifier, bool ambient, bool visible)
	: mId(id)
	, mDuration(duration)
	, mAmplifier(amplifier)
	, mAmbient(ambient)
	, mEffectVisible(visible) {}

void MobEffectInstance::update(const MobEffectInstance& takeOver) {
	if (mId != takeOver.mId) {
		return;
	}
	if (takeOver.mAmplifier > mAmplifier) {
		mAmplifier = takeOver.mAmplifier;
		mDuration = takeOver.mDuration;
	} else if (takeOver.mAmplifier == mAmplifier && mDuration < takeOver.mDuration) {
		mDuration = takeOver.mDuration;
	} else if (!takeOver.mAmbient && mAmbient) {
		mAmbient = takeOver.mAmbient;
	}
}

bool MobEffectInstance::tick(Mob* mob) {
	if (mId == 0 || mDuration <= 0) {
		return false;
	}
	if (MobEffect* effect = MobEffect::getById(mId)) {
		effect->applyEffects(mob, mDuration, mAmplifier);
	}
	--mDuration;
	return mDuration > 0;
}

int MobEffectInstance::getSplashDuration() const {
	return static_cast<int>(static_cast<float>(mDuration) * 0.75f);
}

int MobEffectInstance::getLingerDuration() const {
	return static_cast<int>(static_cast<double>(mDuration) * 0.25);
}

int MobEffectInstance::getArrowDuration() const {
	return static_cast<int>(static_cast<float>(mDuration) * 0.125f);
}

MobEffectInstance MobEffectInstance::getSplashEffect() const {
	int dur = (mId == 6 || mId == 7) ? mDuration : getSplashDuration();
	return MobEffectInstance(mId, dur, mAmplifier, mAmbient, mEffectVisible);
}

MobEffectInstance MobEffectInstance::getLingerEffect() const {
	int dur = (mId == 6 || mId == 7) ? mDuration : getLingerDuration();
	return MobEffectInstance(mId, dur, mAmplifier, mAmbient, mEffectVisible);
}

MobEffectInstance MobEffectInstance::getArrowEffect() const {
	int dur = (mId == 6 || mId == 7) ? mDuration : getArrowDuration();
	return MobEffectInstance(mId, dur, mAmplifier, mAmbient, mEffectVisible);
}
