/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/HatchetItem.h"
#include "world/item/ItemEnums.h"
#include "world/level/block/Block.h"
#include "world/level/material/Material.h"

HatchetItem::HatchetItem(const std::string& name, int id, const Tier& tier)
	: DiggerItem(name, id, 3, tier, {
		Block::mWoodPlanks,
		Block::mBookshelf,
		Block::mLog,
		Block::mLog2,
		Block::mChest,
		Block::mDoubleWoodenSlab,
		Block::mWoodenSlab,
		Block::mPumpkin,
		Block::mLitPumpkin,
		Block::mMelon,
		Block::mLadder,
		Block::mWoodButton,
		Block::mWoodPressurePlate
	}) {
}

float HatchetItem::getDestroySpeed(ItemInstance* instance, const Block* block) {
	if (block) {
		const Material& mat = block->getMaterial();
		if (mat.isType(MaterialType::Wood) || mat.isType(MaterialType::Plant) || mat.isType(MaterialType::ReplaceablePlant)) {
			return mSpeed + destroySpeedBonus(instance);
		}
	}
	return DiggerItem::getDestroySpeed(instance, block);
}

int HatchetItem::getEnchantSlot() const {
	return EnchantSlot::Axe;
}
