/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/PickaxeItem.h"
#include "world/item/ItemEnums.h"
#include "world/level/block/Block.h"
#include "world/level/material/Material.h"

PickaxeItem::PickaxeItem(const std::string& name, int id, const Tier& tier)
	: DiggerItem(name, id, 2, tier, {
		Block::mCobblestone,
		Block::mDoubleStoneSlab,
		Block::mStoneSlab,
		Block::mStone,
		Block::mSandStone,
		Block::mMossyCobblestone,
		Block::mIronOre,
		Block::mIronBlock,
		Block::mCoalOre,
		Block::mGoldBlock,
		Block::mGoldOre,
		Block::mDiamondOre,
		Block::mDiamondBlock,
		Block::mIce,
		Block::mLapisOre,
		Block::mLapisBlock,
		Block::mRedStoneOre,
		Block::mLitRedStoneOre,
		Block::mRail,
		Block::mDetectorRail,
		Block::mGoldenRail,
		Block::mActivatorRail
	}) {
}

bool PickaxeItem::canDestroySpecial(const Block* block) const {
	if (!block) {
		return false;
	}
	if (block == Block::mObsidian || block == Block::mGlowingObsidian) {
		return mTier.getLevel() >= 3;
	}
	if (block == Block::mDiamondBlock || block == Block::mDiamondOre ||
	    block == Block::mEmeraldBlock || block == Block::mEmeraldOre ||
	    block == Block::mGoldBlock || block == Block::mGoldOre ||
	    block == Block::mRedStoneOre || block == Block::mLitRedStoneOre) {
		return mTier.getLevel() >= 2;
	}
	if (block == Block::mIronBlock || block == Block::mIronOre ||
	    block == Block::mLapisBlock || block == Block::mLapisOre) {
		return mTier.getLevel() >= 1;
	}
	const Material& mat = block->getMaterial();
	return mat.isType(MaterialType::Stone) || mat.isType(MaterialType::Metal);
}

float PickaxeItem::getDestroySpeed(ItemInstance* instance, const Block* block) {
	if (block) {
		const Material& mat = block->getMaterial();
		if (mat.isType(MaterialType::Metal) || mat.isType(MaterialType::Stone)) {
			return mSpeed + destroySpeedBonus(instance);
		}
	}
	return DiggerItem::getDestroySpeed(instance, block);
}

int PickaxeItem::getEnchantSlot() const {
	return EnchantSlot::Pickaxe;
}
