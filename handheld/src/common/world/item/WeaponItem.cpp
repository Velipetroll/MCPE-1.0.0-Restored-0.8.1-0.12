/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/WeaponItem.h"
#include "world/item/ItemEnums.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/entity/Mob.h"
#include "world/level/block/Block.h"
#include "world/level/material/Material.h"

WeaponItem::WeaponItem(const std::string& name, int id, const Tier& tier)
	: Item(name, static_cast<short>(id))
	, mDamage(4 + tier.getAttackDamageBonus())
	, mTier(tier) {
	setMaxStackSize(1);
	setMaxDamage(tier.getUses());
	setHandEquipped();
	setMaxUseDuration(72000);
}

int WeaponItem::getAttackDamage() {
	return mDamage;
}

float WeaponItem::getDestroySpeed(ItemInstance* instance, const Block* block) {
	UNUSED_PARAMETER(instance);
	if (!block) {
		return 1.0f;
	}
	if (block == Block::mWeb) {
		return 15.0f;
	}
	const Material& mat = block->getMaterial();
	if (mat.isType(MaterialType::Plant) || mat.isType(MaterialType::ReplaceablePlant) ||
	    mat.isType(MaterialType::Leaves) || mat.isType(MaterialType::Vegetable)) {
		return 1.5f;
	}
	return 1.0f;
}

bool WeaponItem::canDestroySpecial(const Block* block) const {
	return block && block == Block::mWeb;
}

bool WeaponItem::canDestroyInCreative() const {
	return false;
}

void WeaponItem::hurtEnemy(ItemInstance* instance, Mob* mob, Mob* attacker) {
	UNUSED_PARAMETER(mob);
	if (instance) {
		instance->hurtAndBreak(1, attacker);
	}
}

bool WeaponItem::mineBlock(ItemInstance* itemInstance, BlockID blockId, int x, int y, int z, Entity* owner) {
	UNUSED_PARAMETER(x, y, z);
	const Block* block = Block::mBlocks[blockId];
	if (itemInstance && block && block->getDestroySpeed() != 0.0f) {
		itemInstance->hurtAndBreak(2, owner);
	}
	return true;
}

int WeaponItem::getEnchantSlot() const {
	return EnchantSlot::Sword;
}

int WeaponItem::getEnchantValue() const {
	return mTier.getEnchantmentValue();
}

bool WeaponItem::isValidRepairItem(const ItemInstance& source, const ItemInstance& repairItem) {
	UNUSED_PARAMETER(source);
	return mTier.getTierItem().getId() == repairItem.getId();
}
