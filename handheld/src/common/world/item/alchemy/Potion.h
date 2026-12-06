/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/effect/MobEffectInstance.h"
#include <memory>
#include <string>

class Potion {
public:
	enum class PotionType {
		Normal = 0,
		Regular = 0,
		Splash = 1,
		Lingering = 2
	};

	static std::shared_ptr<const Potion> Water;
	static std::shared_ptr<const Potion> Mundane;
	static std::shared_ptr<const Potion> LongMundane;
	static std::shared_ptr<const Potion> Thick;
	static std::shared_ptr<const Potion> Awkward;
	static std::shared_ptr<const Potion> Nightvision;
	static std::shared_ptr<const Potion> LongNightvision;
	static std::shared_ptr<const Potion> Invisibility;
	static std::shared_ptr<const Potion> LongInvisibility;
	static std::shared_ptr<const Potion> Leaping;
	static std::shared_ptr<const Potion> LongLeaping;
	static std::shared_ptr<const Potion> StrongLeaping;
	static std::shared_ptr<const Potion> FireResistance;
	static std::shared_ptr<const Potion> LongFireResistance;
	static std::shared_ptr<const Potion> Swiftness;
	static std::shared_ptr<const Potion> LongSwiftness;
	static std::shared_ptr<const Potion> StrongSwiftness;
	static std::shared_ptr<const Potion> Slowness;
	static std::shared_ptr<const Potion> LongSlowness;
	static std::shared_ptr<const Potion> WaterBreathing;
	static std::shared_ptr<const Potion> LongWaterBreathing;
	static std::shared_ptr<const Potion> Healing;
	static std::shared_ptr<const Potion> StrongHealing;
	static std::shared_ptr<const Potion> Harming;
	static std::shared_ptr<const Potion> StrongHarming;
	static std::shared_ptr<const Potion> Poison;
	static std::shared_ptr<const Potion> LongPoison;
	static std::shared_ptr<const Potion> StrongPoison;
	static std::shared_ptr<const Potion> Regeneration;
	static std::shared_ptr<const Potion> LongRegeneration;
	static std::shared_ptr<const Potion> StrongRegeneration;
	static std::shared_ptr<const Potion> Strength;
	static std::shared_ptr<const Potion> LongStrength;
	static std::shared_ptr<const Potion> StrongStrength;
	static std::shared_ptr<const Potion> Weakness;
	static std::shared_ptr<const Potion> LongWeakness;
	static std::shared_ptr<const Potion> Wither;

	static std::shared_ptr<const Potion> mPotions[37];
	static int mLastId;

	static void initPotions();
	static void shutdownPotions();
	static void addPotion(std::shared_ptr<const Potion> potion);
	static std::shared_ptr<const Potion> getPotion(int id);
	static std::shared_ptr<const Potion> getBasePotion(int id);
	static int getPotionCount();

	Potion(int id, const std::string& name, const std::string& prefix, const MobEffectInstance& effect);

	int getPotionId() const { return mId; }
	const MobEffectInstance& getMobEffect() const { return mEffect; }
	int getMobEffectId() const { return mEffect.getId(); }
	const std::string& getDescriptionId() const { return mName; }
	const std::string& getPrefix() const { return mPrefix; }
	std::string getName(PotionType type = PotionType::Normal) const;
	void appendFormattedPotionText(std::string& out, PotionType type, float durationScale = 1.0f) const;

	static std::string effectDurationToString(PotionType type, float scale, const MobEffectInstance& inst);
	static std::string effectPotencyToString(const MobEffectInstance& inst);

private:
	int mId = 0;
	std::string mName;
	std::string mPrefix;
	MobEffectInstance mEffect;
};
