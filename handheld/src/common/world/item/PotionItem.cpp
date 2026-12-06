/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/PotionItem.h"
#include "world/item/ItemInstance.h"
#include "world/item/UseAnim.h"
#include "world/entity/EntityDamageSource.h"
#include "world/entity/player/Player.h"
#include "world/effect/MobEffect.h"

PotionItem::PotionItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(1);
	setStackedByData(true);
	setUseAnimation(UseAnimation::Drink);
	setMaxUseDuration(32);
}

bool PotionItem::isValidAuxValue(int auxValue) const {
	return Potion::getPotion(auxValue) != nullptr;
}

bool PotionItem::isGlint(const ItemInstance* instance) const {
	if (instance) {
		auto pot = Potion::getPotion(instance->getAuxValue());
		if (pot && pot->getMobEffectId() != 0) {
			return true;
		}
	}
	return Item::isGlint(instance);
}

ItemInstance& PotionItem::use(ItemInstance& instance, Player& player) {
	player.startUsingItem(instance, getMaxUseDuration());
	return instance;
}

void PotionItem::useTimeDepleted(ItemInstance* inoutInstance, Level* level, Player* player) {
	UNUSED_PARAMETER(level);
	if (!inoutInstance || !player) {
		return;
	}

	auto pot = Potion::getPotion(inoutInstance->getAuxValue());
	if (pot && pot->getMobEffectId() != 0) {
		const MobEffectInstance& eff = pot->getMobEffect();
		if (eff.getId() == 6) { // HEAL
			player->heal(4 << eff.getAmplifier());
		} else if (eff.getId() == 7) { // HARM
			EntityDamageSource src(EntityDamageCause::Magic);
			player->hurt(src, 6 << eff.getAmplifier(), false, false);
		} else {
			player->addEffect(eff);
		}
	}

	if (!player->isCreative() && Item::mGlass_bottle) {
		*inoutInstance = ItemInstance(Item::mGlass_bottle, 1, 0);
	}
}

std::string PotionItem::buildDescriptionName(const ItemInstance& instance) const {
	if (auto pot = Potion::getPotion(instance.getAuxValue())) {
		return pot->getName(getPotionType());
	}
	return Item::buildDescriptionName(instance);
}

void PotionItem::appendFormattedHovertext(const ItemInstance& item, Level& level, std::string& hovertext, const bool advancedToolTops) const {
	Item::appendFormattedHovertext(item, level, hovertext, advancedToolTops);
	if (auto pot = Potion::getPotion(item.getAuxValue())) {
		pot->appendFormattedPotionText(hovertext, getPotionType(), 1.0f);
	}
}
