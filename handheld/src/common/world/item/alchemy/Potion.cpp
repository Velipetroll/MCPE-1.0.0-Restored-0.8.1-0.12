/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/alchemy/Potion.h"
#include "world/effect/MobEffect.h"
#include "locale/I18n.h"
#include <cstdio>

std::shared_ptr<const Potion> Potion::Water;
std::shared_ptr<const Potion> Potion::Mundane;
std::shared_ptr<const Potion> Potion::LongMundane;
std::shared_ptr<const Potion> Potion::Thick;
std::shared_ptr<const Potion> Potion::Awkward;
std::shared_ptr<const Potion> Potion::Nightvision;
std::shared_ptr<const Potion> Potion::LongNightvision;
std::shared_ptr<const Potion> Potion::Invisibility;
std::shared_ptr<const Potion> Potion::LongInvisibility;
std::shared_ptr<const Potion> Potion::Leaping;
std::shared_ptr<const Potion> Potion::LongLeaping;
std::shared_ptr<const Potion> Potion::StrongLeaping;
std::shared_ptr<const Potion> Potion::FireResistance;
std::shared_ptr<const Potion> Potion::LongFireResistance;
std::shared_ptr<const Potion> Potion::Swiftness;
std::shared_ptr<const Potion> Potion::LongSwiftness;
std::shared_ptr<const Potion> Potion::StrongSwiftness;
std::shared_ptr<const Potion> Potion::Slowness;
std::shared_ptr<const Potion> Potion::LongSlowness;
std::shared_ptr<const Potion> Potion::WaterBreathing;
std::shared_ptr<const Potion> Potion::LongWaterBreathing;
std::shared_ptr<const Potion> Potion::Healing;
std::shared_ptr<const Potion> Potion::StrongHealing;
std::shared_ptr<const Potion> Potion::Harming;
std::shared_ptr<const Potion> Potion::StrongHarming;
std::shared_ptr<const Potion> Potion::Poison;
std::shared_ptr<const Potion> Potion::LongPoison;
std::shared_ptr<const Potion> Potion::StrongPoison;
std::shared_ptr<const Potion> Potion::Regeneration;
std::shared_ptr<const Potion> Potion::LongRegeneration;
std::shared_ptr<const Potion> Potion::StrongRegeneration;
std::shared_ptr<const Potion> Potion::Strength;
std::shared_ptr<const Potion> Potion::LongStrength;
std::shared_ptr<const Potion> Potion::StrongStrength;
std::shared_ptr<const Potion> Potion::Weakness;
std::shared_ptr<const Potion> Potion::LongWeakness;
std::shared_ptr<const Potion> Potion::Wither;

std::shared_ptr<const Potion> Potion::mPotions[37];
int Potion::mLastId = 0;

Potion::Potion(int id, const std::string& name, const std::string& prefix, const MobEffectInstance& effect)
	: mId(id)
	, mName(name)
	, mPrefix(prefix)
	, mEffect(effect) {
}

void Potion::initPotions() {
	if (mLastId > 0) {
		return;
	}

	MobEffect::initEffects();

	auto make = [](int id, const char* name, int effectId, int duration, int amplifier) {
		std::string prefix = (effectId == 0) ? (std::string("potion.prefix.") + name) : "";
		auto p = std::make_shared<Potion>(
			id,
			std::string(name),
			prefix,
			effectId == 0 ? MobEffectInstance::NO_EFFECT : MobEffectInstance(effectId, duration, amplifier));
		addPotion(p);
		return p;
	};

	Water              = make(0,  "water",            0, 0, 0);
	Mundane            = make(1,  "mundane",          0, 0, 0);
	LongMundane        = make(2,  "mundane.extended", 0, 0, 0);
	Thick              = make(3,  "thick",            0, 0, 0);
	Awkward            = make(4,  "awkward",          0, 0, 0);
	Nightvision        = make(5,  "nightVision",      16, 3600, 0);
	LongNightvision    = make(6,  "nightVision",      16, 9600, 0);
	Invisibility       = make(7,  "invisibility",     14, 3600, 0);
	LongInvisibility   = make(8,  "invisibility",     14, 9600, 0);
	Leaping            = make(9,  "jump",             8,  3600, 0);
	LongLeaping        = make(10, "jump",             8,  9600, 0);
	StrongLeaping      = make(11, "jump",             8,  1800, 1);
	FireResistance     = make(12, "fireResistance",   12, 3600, 0);
	LongFireResistance = make(13, "fireResistance",   12, 9600, 0);
	Swiftness          = make(14, "moveSpeed",        1,  3600, 0);
	LongSwiftness      = make(15, "moveSpeed",        1,  9600, 0);
	StrongSwiftness    = make(16, "moveSpeed",        1,  1800, 1);
	Slowness           = make(17, "moveSlowdown",     2,  1800, 0);
	LongSlowness       = make(18, "moveSlowdown",     2,  4800, 0);
	WaterBreathing     = make(19, "waterBreathing",   13, 3600, 0);
	LongWaterBreathing = make(20, "waterBreathing",   13, 9600, 0);
	Healing            = make(21, "heal",             6,  1,    0);
	StrongHealing      = make(22, "heal",             6,  1,    1);
	Harming            = make(23, "harm",             7,  1,    0);
	StrongHarming      = make(24, "harm",             7,  1,    1);
	Poison             = make(25, "poison",           19, 900,  0);
	LongPoison         = make(26, "poison",           19, 2400, 0);
	StrongPoison       = make(27, "poison",           19, 450,  1);
	Regeneration       = make(28, "regeneration",     10, 900,  0);
	LongRegeneration   = make(29, "regeneration",     10, 2400, 0);
	StrongRegeneration = make(30, "regeneration",     10, 450,  1);
	Strength           = make(31, "damageBoost",      5,  3600, 0);
	LongStrength       = make(32, "damageBoost",      5,  9600, 0);
	StrongStrength     = make(33, "damageBoost",      5,  1800, 1);
	Weakness           = make(34, "weakness",         18, 1800, 0);
	LongWeakness       = make(35, "weakness",         18, 4800, 0);
	Wither             = make(36, "wither",           20, 800,  1);
}

void Potion::shutdownPotions() {
	for (int i = 0; i < 37; ++i) {
		mPotions[i].reset();
	}
	mLastId = 0;
	Water.reset();
	Mundane.reset();
	LongMundane.reset();
	Thick.reset();
	Awkward.reset();
	Nightvision.reset();
	LongNightvision.reset();
	Invisibility.reset();
	LongInvisibility.reset();
	Leaping.reset();
	LongLeaping.reset();
	StrongLeaping.reset();
	FireResistance.reset();
	LongFireResistance.reset();
	Swiftness.reset();
	LongSwiftness.reset();
	StrongSwiftness.reset();
	Slowness.reset();
	LongSlowness.reset();
	WaterBreathing.reset();
	LongWaterBreathing.reset();
	Healing.reset();
	StrongHealing.reset();
	Harming.reset();
	StrongHarming.reset();
	Poison.reset();
	LongPoison.reset();
	StrongPoison.reset();
	Regeneration.reset();
	LongRegeneration.reset();
	StrongRegeneration.reset();
	Strength.reset();
	LongStrength.reset();
	StrongStrength.reset();
	Weakness.reset();
	LongWeakness.reset();
	Wither.reset();
}

void Potion::addPotion(std::shared_ptr<const Potion> potion) {
	if (!potion) {
		return;
	}
	int id = potion->getPotionId();
	if (id >= 0 && id < 37) {
		mPotions[id] = potion;
		if (id + 1 > mLastId) {
			mLastId = id + 1;
		}
	}
}

std::shared_ptr<const Potion> Potion::getPotion(int id) {
	if (id < 0 || id >= mLastId) {
		return nullptr;
	}
	return mPotions[id];
}

std::shared_ptr<const Potion> Potion::getBasePotion(int id) {
	auto p = getPotion(id);
	if (!p) {
		return Water;
	}
	for (int i = 0; i < mLastId; ++i) {
		if (mPotions[i] && mPotions[i]->getMobEffectId() == p->getMobEffectId()) {
			return mPotions[i];
		}
	}
	return p;
}

int Potion::getPotionCount() {
	return mLastId;
}

std::string Potion::getName(PotionType type) const {
	const std::string base = (type == PotionType::Splash) ? "splash_potion"
	                       : (type == PotionType::Lingering) ? "lingering_potion"
	                       : "potion";
	if (mEffect.getId() == 0) {
		if (mId == 0) {
			return I18n::get(base + ".water.name");
		}
		std::string prefix = I18n::get(mPrefix);
		if (type == PotionType::Splash) {
			return I18n::get("potion.prefix.grenade") + " " + prefix + " " + I18n::get("potion.empty");
		}
		if (type == PotionType::Lingering) {
			return I18n::get("potion.prefix.linger") + " " + prefix + " " + I18n::get("potion.empty");
		}
		return prefix + " " + I18n::get("potion.empty");
	}
	return I18n::get(base + "." + mName + ".postfix");
}

std::string Potion::effectPotencyToString(const MobEffectInstance& inst) {
	int amp = inst.getAmplifier();
	if (amp <= 0) {
		return "";
	}
	return I18n::get("potion.potency." + std::to_string(amp));
}

std::string Potion::effectDurationToString(PotionType type, float scale, const MobEffectInstance& inst) {
	float typeScale = (type == PotionType::Splash) ? 0.75f : (type == PotionType::Lingering ? 0.25f : 1.0f);
	int totalTicks = static_cast<int>(static_cast<float>(inst.getDuration()) * typeScale * scale);
	int totalSec = totalTicks / 20;
	int mins = totalSec / 60;
	int secs = totalSec % 60;
	char buf[32];
	std::snprintf(buf, sizeof(buf), "%d:%02d", mins, secs);
	return std::string(buf);
}

void Potion::appendFormattedPotionText(std::string& out, PotionType type, float durationScale) const {
	if (mEffect.getId() == 0) {
		return;
	}
	MobEffect* eff = MobEffect::getById(mEffect.getId());
	if (!eff) {
		return;
	}
	if (!out.empty()) {
		out += '\n';
	}
	out += I18n::get(eff->getDescriptionId());
	std::string potency = effectPotencyToString(mEffect);
	if (!potency.empty()) {
		out += " " + potency;
	}
	if (!eff->isInstantaneous() && mEffect.getDuration() > 1) {
		out += " (" + effectDurationToString(type, durationScale, mEffect) + ")";
	}
}
