/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/alchemy/PotionBrewing.h"
#include "world/item/Item.h"

std::vector<const Item*> PotionBrewing::mValidContainers;
std::vector<PotionBrewing::Mix<const Item*>> PotionBrewing::mContainerMixes;
std::vector<PotionBrewing::Mix<std::shared_ptr<const Potion>>> PotionBrewing::mPotionMixes;
bool PotionBrewing::mInitialized = false;

void PotionBrewing::addPotionMix(const std::shared_ptr<const Potion>& from, const Item* ingredient, const std::shared_ptr<const Potion>& to) {
	if (from && ingredient && to) {
		mPotionMixes.push_back({ from, ingredient, to });
	}
}

void PotionBrewing::addContainerRecipe(const Item* from, const Item* ingredient, const Item* to) {
	if (from && ingredient && to) {
		mContainerMixes.push_back({ from, ingredient, to });
	}
}

void PotionBrewing::initPotionBrewing() {
	if (mInitialized) {
		return;
	}
	mInitialized = true;

	Potion::initPotions();

	mValidContainers.clear();
	if (Item::mPotion) mValidContainers.push_back(Item::mPotion);
	if (Item::mSplash_potion) mValidContainers.push_back(Item::mSplash_potion);
	if (Item::mLingering_potion) mValidContainers.push_back(Item::mLingering_potion);

	mContainerMixes.clear();
	addContainerRecipe(Item::mPotion, Item::mSulphur, Item::mSplash_potion);
	addContainerRecipe(Item::mSplash_potion, Item::mDragon_breath, Item::mLingering_potion);

	mPotionMixes.clear();
	// Water base mixes
	addPotionMix(Potion::Water, Item::mNether_wart, Potion::Awkward);
	addPotionMix(Potion::Water, Item::mRedStone, Potion::LongMundane);
	addPotionMix(Potion::Water, Item::mYellowDust, Potion::Thick);
	addPotionMix(Potion::Water, Item::mFermented_spider_eye, Potion::Weakness);
	addPotionMix(Potion::Mundane, Item::mFermented_spider_eye, Potion::Weakness);
	addPotionMix(Potion::LongMundane, Item::mFermented_spider_eye, Potion::Weakness);
	addPotionMix(Potion::Thick, Item::mFermented_spider_eye, Potion::Weakness);
	addPotionMix(Potion::Mundane, Item::mNether_wart, Potion::Awkward);
	addPotionMix(Potion::LongMundane, Item::mNether_wart, Potion::Awkward);
	addPotionMix(Potion::Thick, Item::mNether_wart, Potion::Awkward);
	addPotionMix(Potion::Water, Item::mSugar, Potion::Mundane);
	addPotionMix(Potion::Water, Item::mRabbitFoot, Potion::Mundane);
	addPotionMix(Potion::Water, Item::mMagma_cream, Potion::Mundane);
	addPotionMix(Potion::Water, Item::mSpeckled_melon, Potion::Mundane);
	addPotionMix(Potion::Water, Item::mSpider_eye, Potion::Mundane);
	addPotionMix(Potion::Water, Item::mGhast_tear, Potion::Mundane);
	addPotionMix(Potion::Water, Item::mBlazePowder, Potion::Mundane);

	// Night Vision & Invisibility
	addPotionMix(Potion::Awkward, Item::mGoldenCarrot, Potion::Nightvision);
	addPotionMix(Potion::Nightvision, Item::mRedStone, Potion::LongNightvision);
	addPotionMix(Potion::Nightvision, Item::mFermented_spider_eye, Potion::Invisibility);
	addPotionMix(Potion::LongNightvision, Item::mFermented_spider_eye, Potion::LongInvisibility);
	addPotionMix(Potion::Invisibility, Item::mRedStone, Potion::LongInvisibility);

	// Leaping
	addPotionMix(Potion::Awkward, Item::mRabbitFoot, Potion::Leaping);
	addPotionMix(Potion::Leaping, Item::mRedStone, Potion::LongLeaping);
	addPotionMix(Potion::Leaping, Item::mYellowDust, Potion::StrongLeaping);
	addPotionMix(Potion::Leaping, Item::mFermented_spider_eye, Potion::Slowness);
	addPotionMix(Potion::LongLeaping, Item::mFermented_spider_eye, Potion::LongSlowness);
	addPotionMix(Potion::StrongLeaping, Item::mFermented_spider_eye, Potion::Slowness);

	// Fire Resistance
	addPotionMix(Potion::Awkward, Item::mMagma_cream, Potion::FireResistance);
	addPotionMix(Potion::FireResistance, Item::mRedStone, Potion::LongFireResistance);

	// Swiftness & Slowness
	addPotionMix(Potion::Awkward, Item::mSugar, Potion::Swiftness);
	addPotionMix(Potion::Swiftness, Item::mRedStone, Potion::LongSwiftness);
	addPotionMix(Potion::Swiftness, Item::mYellowDust, Potion::StrongSwiftness);
	addPotionMix(Potion::Swiftness, Item::mFermented_spider_eye, Potion::Slowness);
	addPotionMix(Potion::LongSwiftness, Item::mFermented_spider_eye, Potion::LongSlowness);
	addPotionMix(Potion::StrongSwiftness, Item::mFermented_spider_eye, Potion::Slowness);
	addPotionMix(Potion::Slowness, Item::mRedStone, Potion::LongSlowness);

	// Water Breathing
	addPotionMix(Potion::Awkward, Item::mFish_raw_pufferfish, Potion::WaterBreathing);
	addPotionMix(Potion::WaterBreathing, Item::mRedStone, Potion::LongWaterBreathing);

	// Healing & Harming
	addPotionMix(Potion::Awkward, Item::mSpeckled_melon, Potion::Healing);
	addPotionMix(Potion::Healing, Item::mYellowDust, Potion::StrongHealing);
	addPotionMix(Potion::Healing, Item::mFermented_spider_eye, Potion::Harming);
	addPotionMix(Potion::StrongHealing, Item::mFermented_spider_eye, Potion::StrongHarming);
	addPotionMix(Potion::Harming, Item::mYellowDust, Potion::StrongHarming);

	// Poison
	addPotionMix(Potion::Awkward, Item::mSpider_eye, Potion::Poison);
	addPotionMix(Potion::Poison, Item::mRedStone, Potion::LongPoison);
	addPotionMix(Potion::Poison, Item::mYellowDust, Potion::StrongPoison);
	addPotionMix(Potion::Poison, Item::mFermented_spider_eye, Potion::Harming);
	addPotionMix(Potion::LongPoison, Item::mFermented_spider_eye, Potion::Harming);
	addPotionMix(Potion::StrongPoison, Item::mFermented_spider_eye, Potion::StrongHarming);

	// Regeneration
	addPotionMix(Potion::Awkward, Item::mGhast_tear, Potion::Regeneration);
	addPotionMix(Potion::Regeneration, Item::mRedStone, Potion::LongRegeneration);
	addPotionMix(Potion::Regeneration, Item::mYellowDust, Potion::StrongRegeneration);

	// Strength
	addPotionMix(Potion::Awkward, Item::mBlazePowder, Potion::Strength);
	addPotionMix(Potion::Strength, Item::mRedStone, Potion::LongStrength);
	addPotionMix(Potion::Strength, Item::mYellowDust, Potion::StrongStrength);

	// Weakness
	addPotionMix(Potion::Weakness, Item::mRedStone, Potion::LongWeakness);
}

void PotionBrewing::shutdown() {
	mValidContainers.clear();
	mContainerMixes.clear();
	mPotionMixes.clear();
	mInitialized = false;
}

bool PotionBrewing::isContainer(const ItemInstance& item) {
	if (item.isNull()) {
		return false;
	}
	const Item* ptr = item.getItem();
	for (const Item* valid : mValidContainers) {
		if (valid && ptr == valid) {
			return true;
		}
	}
	return false;
}

bool PotionBrewing::isIngredient(const ItemInstance& item) {
	if (item.isNull()) {
		return false;
	}
	const Item* ptr = item.getItem();
	for (const auto& m : mContainerMixes) {
		if (m.mIngredient == ptr) return true;
	}
	for (const auto& m : mPotionMixes) {
		if (m.mIngredient == ptr) return true;
	}
	return false;
}

bool PotionBrewing::isFuel(const ItemInstance& item) {
	return !item.isNull() && Item::mBlazePowder && item.getItem() == Item::mBlazePowder;
}

bool PotionBrewing::hasContainerMix(const ItemInstance& source, const ItemInstance& ingredient) {
	if (source.isNull() || ingredient.isNull()) {
		return false;
	}
	const Item* srcItem = source.getItem();
	const Item* ingItem = ingredient.getItem();
	for (const auto& m : mContainerMixes) {
		if (m.mFrom == srcItem && m.mIngredient == ingItem) {
			return true;
		}
	}
	return false;
}

bool PotionBrewing::hasPotionMix(const ItemInstance& source, const ItemInstance& ingredient) {
	if (source.isNull() || ingredient.isNull()) {
		return false;
	}
	const int srcId = source.getAuxValue();
	const Item* ingItem = ingredient.getItem();
	for (const auto& m : mPotionMixes) {
		if (m.mFrom && m.mFrom->getPotionId() == srcId && m.mIngredient == ingItem) {
			return true;
		}
	}
	return false;
}

bool PotionBrewing::hasMix(const ItemInstance& source, const ItemInstance& ingredient) {
	if (!isContainer(source) || ingredient.isNull()) {
		return false;
	}
	return hasContainerMix(source, ingredient) || hasPotionMix(source, ingredient);
}

ItemInstance PotionBrewing::mix(const ItemInstance& ingredient, const ItemInstance& source) {
	if (!isContainer(source) || ingredient.isNull()) {
		return source;
	}
	const Item* srcItem = source.getItem();
	const Item* ingItem = ingredient.getItem();
	for (const auto& m : mContainerMixes) {
		if (m.mFrom == srcItem && m.mIngredient == ingItem) {
			return ItemInstance(m.mTo, 1, source.getAuxValue());
		}
	}
	const int srcId = source.getAuxValue();
	for (const auto& m : mPotionMixes) {
		if (m.mFrom && m.mFrom->getPotionId() == srcId && m.mIngredient == ingItem && m.mTo) {
			return ItemInstance(srcItem, 1, static_cast<short>(m.mTo->getPotionId()));
		}
	}
	return source;
}
