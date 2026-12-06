#include "common_header.h"
#include "world/level/block/entity/FurnaceBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/level/block/Block.h"
#include "world/level/block/FurnaceBlock.h"
#include "world/level/chunk/LevelChunk.h"
#include "world/level/material/Material.h"
#include "world/Facing.h"
#include "world/item/Item.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"

FurnaceBlockEntity::FurnaceBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::Furnace, pos, "Furnace")
	, Container(ContainerType::FURNACE, "container.furnace", false) {
}

int FurnaceBlockEntity::getBurnDuration(const ItemInstance& item) {
	if (item.isNull()) {
		return 0;
	}
	int id = item.getId();
	if (id > 0 && id <= 255 && Block::mBlocks[id] && Block::mBlocks[id]->getMaterial().isType(MaterialType::Wood)) {
		return 300;
	}
	if (Item::mStick && id == Item::mStick->getId()) {
		return 100;
	}
	if (Item::mCoal && id == Item::mCoal->getId()) {
		return 1600;
	}
	if (Item::mBucket && id == Item::mBucket->getId() &&
	    (item.getAuxValue() == Block::mFlowingLava->mID || item.getAuxValue() == Block::mStillLava->mID)) {
		return 20000;
	}
	if (Block::mSapling && id == Block::mSapling->mID) {
		return 100;
	}
	if (Block::mCoalBlock && id == Block::mCoalBlock->mID) {
		return 16000;
	}
	if ((Item::mBow && id == Item::mBow->getId()) ||
	    (Item::mBowl && id == Item::mBowl->getId()) ||
	    (Item::mShovel_wood && id == Item::mShovel_wood->getId()) ||
	    (Item::mHoe_wood && id == Item::mHoe_wood->getId()) ||
	    (Item::mPickAxe_wood && id == Item::mPickAxe_wood->getId()) ||
	    (Item::mHatchet_wood && id == Item::mHatchet_wood->getId()) ||
	    (Item::mSword_wood && id == Item::mSword_wood->getId())) {
		return 200;
	}
	if (Item::mBlazeRod && id == Item::mBlazeRod->getId()) {
		return 2400;
	}
	if (Item::mBoat && id == Item::mBoat->getId()) {
		return 1200;
	}
	return 0;
}

bool FurnaceBlockEntity::isFuel(const ItemInstance& item) {
	return getBurnDuration(item) > 0;
}

ItemInstance FurnaceBlockEntity::getSmeltingResult(const ItemInstance& input) {
	if (input.isNull() || input.getStackSize() <= 0) return ItemInstance();
	int id = input.getId();
	if (Block::mCobblestone && id == Block::mCobblestone->mID && Block::mStone) {
		return ItemInstance(Block::mStone, 1, 0);
	}
	if (Block::mSand && id == Block::mSand->mID && Block::mGlass) {
		return ItemInstance(Block::mGlass, 1, 0);
	}
	if (Block::mIronOre && id == Block::mIronOre->mID && Item::mIronIngot) {
		return ItemInstance(Item::mIronIngot, 1, 0);
	}
	if (Block::mGoldOre && id == Block::mGoldOre->mID && Item::mGoldIngot) {
		return ItemInstance(Item::mGoldIngot, 1, 0);
	}
	if (Block::mCoalOre && id == Block::mCoalOre->mID && Item::mCoal) {
		return ItemInstance(Item::mCoal, 1, 0);
	}
	if (Block::mDiamondOre && id == Block::mDiamondOre->mID && Item::mDiamond) {
		return ItemInstance(Item::mDiamond, 1, 0);
	}
	if (Block::mEmeraldOre && id == Block::mEmeraldOre->mID && Item::mEmerald) {
		return ItemInstance(Item::mEmerald, 1, 0);
	}
	if (Block::mRedStoneOre && id == Block::mRedStoneOre->mID && Item::mRedStone) {
		return ItemInstance(Item::mRedStone, 1, 0);
	}
	if (Block::mLapisOre && id == Block::mLapisOre->mID && Item::mDye_powder) {
		return ItemInstance(Item::mDye_powder, 1, 4);
	}
	if (Block::mQuartzOre && id == Block::mQuartzOre->mID && Item::mNetherQuartz) {
		return ItemInstance(Item::mNetherQuartz, 1, 0);
	}
	if (Block::mClay && id == Block::mClay->mID && Block::mHardenedClay) {
		return ItemInstance(Block::mHardenedClay, 1, 0);
	}
	if (Item::mClay && id == Item::mClay->getId() && Item::mBrick) {
		return ItemInstance(Item::mBrick, 1, 0);
	}
	if (Block::mNetherrack && id == Block::mNetherrack->mID && Item::mNetherbrick) {
		return ItemInstance(Item::mNetherbrick, 1, 0);
	}
	if (((Block::mLog && id == Block::mLog->mID) || (Block::mLog2 && id == Block::mLog2->mID)) && Item::mCoal) {
		return ItemInstance(Item::mCoal, 1, 1); // Charcoal
	}
	if (Block::mStoneBrick && id == Block::mStoneBrick->mID && input.getAuxValue() == 0) {
		return ItemInstance(Block::mStoneBrick, 1, 2); // Cracked Stone Brick
	}
	if (Block::mSponge && id == Block::mSponge->mID && input.getAuxValue() == 1) {
		return ItemInstance(Block::mSponge, 1, 0); // Dry Sponge
	}
	if (Item::mChorusFruit && id == Item::mChorusFruit->getId() && Item::mChorusFruitPopped) {
		return ItemInstance(Item::mChorusFruitPopped, 1, 0);
	}
	if (Item::mPorkChop_raw && id == Item::mPorkChop_raw->getId() && Item::mPorkChop_cooked) {
		return ItemInstance(Item::mPorkChop_cooked, 1, 0);
	}
	if (Item::mBeef_raw && id == Item::mBeef_raw->getId() && Item::mBeef_cooked) {
		return ItemInstance(Item::mBeef_cooked, 1, 0);
	}
	if (Item::mChicken_raw && id == Item::mChicken_raw->getId() && Item::mChicken_cooked) {
		return ItemInstance(Item::mChicken_cooked, 1, 0);
	}
	if (Item::mMutton_raw && id == Item::mMutton_raw->getId() && Item::mMutton_cooked) {
		return ItemInstance(Item::mMutton_cooked, 1, 0);
	}
	if (Item::mRabbitRaw && id == Item::mRabbitRaw->getId() && Item::mRabbitCooked) {
		return ItemInstance(Item::mRabbitCooked, 1, 0);
	}
	if (Item::mPotato && id == Item::mPotato->getId() && Item::mPotatoBaked) {
		return ItemInstance(Item::mPotatoBaked, 1, 0);
	}
	if (Item::mFish_raw_cod && id == Item::mFish_raw_cod->getId() && Item::mFish_cooked_cod) {
		return ItemInstance(Item::mFish_cooked_cod, 1, 0);
	}
	if (Item::mFish_raw_salmon && id == Item::mFish_raw_salmon->getId() && Item::mFish_cooked_salmon) {
		return ItemInstance(Item::mFish_cooked_salmon, 1, 0);
	}
	if (Block::mCactus && id == Block::mCactus->mID && Item::mDye_powder) {
		return ItemInstance(Item::mDye_powder, 1, 2); // Green dye
	}
	return ItemInstance();
}

int FurnaceBlockEntity::getLitProgress(int maxHeight) const {
	int dur = mLitDuration > 0 ? mLitDuration : BURN_INTERVAL;
	int r = mLitTime * maxHeight / dur;
	return (r >= maxHeight) ? maxHeight : r;
}

void FurnaceBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	for (auto& slot : mItems) {
		slot.setNull();
	}
	if (tag.contains("CustomName")) {
		setCustomName(tag.getString("CustomName"));
	}
	if (const ListTag* items = tag.getList("Items")) {
		for (int i = 0; i < items->size(); ++i) {
			const Tag* entry = items->get(i);
			if (!entry || entry->getId() != Tag::Type::Compound) continue;
			const auto* itemTag = static_cast<const CompoundTag*>(entry);
			int slot = itemTag->getByte("Slot") & 0xFF;
			if (slot >= 0 && slot < CONTAINER_SIZE) {
				mItems[slot].load(*itemTag);
			}
		}
	}
	mLitTime = tag.getShort("BurnTime");
	mCookingProgress = tag.getShort("CookTime");
	mLitDuration = tag.contains("BurnDuration") ? tag.getShort("BurnDuration") : getBurnDuration(mItems[SLOT_FUEL]);
}

bool FurnaceBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	if (hasCustomName()) {
		tag.putString("CustomName", mName);
	}
	tag.putShort("BurnTime", static_cast<short>(mLitTime));
	tag.putShort("CookTime", static_cast<short>(mCookingProgress));
	tag.putShort("BurnDuration", static_cast<short>(mLitDuration));
	auto itemsList = make_unique<ListTag>();
	for (int i = 0; i < CONTAINER_SIZE; ++i) {
		if (!mItems[i].isNull()) {
			if (auto itemTag = mItems[i].save()) {
				itemTag->putByte("Slot", static_cast<char>(i));
				itemsList->add(std::move(itemTag));
			}
		}
	}
	tag.put("Items", std::move(itemsList));
	return true;
}

void FurnaceBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	const bool wasLit = isLit();
	bool changed = false;

	if (mLitTime > 0) {
		--mLitTime;
	}

	if (!region.getLevel().isClientSide()) {
		ItemInstance result = getSmeltingResult(mItems[SLOT_INPUT]);
		const bool canSmelt = !result.isNull() &&
			(mItems[SLOT_RESULT].isNull() ||
			 (mItems[SLOT_RESULT].sameItemAndAux(&result) &&
			  mItems[SLOT_RESULT].hasSameUserData(result) &&
			  static_cast<int>(mItems[SLOT_RESULT].getStackSize()) + static_cast<int>(result.getStackSize()) <= static_cast<int>(mItems[SLOT_RESULT].getMaxStackSize())));

		if (canSmelt) {
			if (!isLit()) {
				int burnDur = getBurnDuration(mItems[SLOT_FUEL]);
				if (burnDur > 0) {
					mLitTime = burnDur;
					mLitDuration = burnDur;
					const bool isLavaBucket = (Item::mBucket && mItems[SLOT_FUEL].getId() == Item::mBucket->getId() &&
					    ((Block::mFlowingLava && mItems[SLOT_FUEL].getAuxValue() == Block::mFlowingLava->mID) ||
					     (Block::mStillLava && mItems[SLOT_FUEL].getAuxValue() == Block::mStillLava->mID)));
					mItems[SLOT_FUEL].remove(1);
					if (mItems[SLOT_FUEL].getStackSize() <= 0) {
						if (isLavaBucket) {
							mItems[SLOT_FUEL] = ItemInstance(Item::mBucket, 1, 0);
						} else {
							mItems[SLOT_FUEL].setNull();
						}
					}
					changed = true;
				}
			}
			if (isLit()) {
				++mCookingProgress;
				if (mCookingProgress >= BURN_INTERVAL) {
					mCookingProgress = 0;
					const bool wasWetSponge = (Block::mSponge && mItems[SLOT_INPUT].getId() == Block::mSponge->mID && mItems[SLOT_INPUT].getAuxValue() == 1);
					mItems[SLOT_INPUT].remove(1);
					if (mItems[SLOT_INPUT].getStackSize() <= 0) {
						mItems[SLOT_INPUT].setNull();
					}
					if (mItems[SLOT_RESULT].isNull()) {
						mItems[SLOT_RESULT] = result;
					} else {
						mItems[SLOT_RESULT].add(static_cast<int>(result.getStackSize()));
					}
					if (wasWetSponge && Item::mBucket && Block::mFlowingWater &&
					    mItems[SLOT_FUEL].getId() == Item::mBucket->getId() && mItems[SLOT_FUEL].getAuxValue() == 0) {
						mItems[SLOT_FUEL] = ItemInstance(Item::mBucket, 1, Block::mFlowingWater->mID);
					}
					changed = true;
				}
			} else if (mCookingProgress > 0) {
				mCookingProgress = std::max(0, mCookingProgress - 2);
			}
		} else {
			if (mCookingProgress > 0) {
				mCookingProgress = 0;
				changed = true;
			}
		}

		if (wasLit != isLit()) {
			FurnaceBlock::setLit(isLit(), region, mPosition);
			changed = true;
		}
		if (changed) {
			setChanged();
			if (LevelChunk* lc = region.getChunk(ChunkPos(mPosition))) {
				lc->onBlockEntityChanged();
			}
		}
	}
}

void FurnaceBlockEntity::onRemoved(BlockSource& region) {
	for (auto& slot : mItems) {
		if (!slot.isNull()) {
			if (Block::mFurnace) {
				Block::mFurnace->popResource(region, mPosition, slot);
			}
			slot.setNull();
		}
	}
	BlockEntity::onRemoved(region);
}

ItemInstance* FurnaceBlockEntity::getItem(int slot) const {
	if (slot < 0 || slot >= CONTAINER_SIZE) return nullptr;
	return const_cast<ItemInstance*>(&mItems[slot]);
}

void FurnaceBlockEntity::setItem(int slot, const ItemInstance* item) {
	if (slot < 0 || slot >= CONTAINER_SIZE) return;
	if (item && !item->isNull()) {
		mItems[slot] = *item;
	} else {
		mItems[slot].setNull();
	}
	setChanged();
}

void FurnaceBlockEntity::setItem(int slot, const ItemInstance& item) {
	setItem(slot, &item);
}

void FurnaceBlockEntity::removeItem(int slot, int count) {
	if (slot < 0 || slot >= CONTAINER_SIZE || mItems[slot].isNull()) return;
	mItems[slot].remove(count);
	if (mItems[slot].isEmptyStack()) {
		mItems[slot].setNull();
	}
	setChanged();
}

std::string FurnaceBlockEntity::getName() const {
	return hasCustomName() ? mName : "container.furnace";
}

bool FurnaceBlockEntity::canPushInItem(BlockSource& region, int slot, int face, ItemInstance* item) {
	UNUSED_PARAMETER(region);
	if (!item || item->isNull()) return false;
	if (face == Facing::UP) {
		return slot == SLOT_INPUT;
	}
	if (face != Facing::DOWN) {
		return slot == SLOT_FUEL && isFuel(*item);
	}
	return false;
}

bool FurnaceBlockEntity::canPullOutItem(BlockSource& region, int slot, int face, ItemInstance* item) {
	UNUSED_PARAMETER(region);
	if (face == Facing::DOWN) {
		if (slot == SLOT_RESULT) return true;
		if (slot == SLOT_FUEL && item && Item::mBucket && item->getItem() == Item::mBucket && item->getAuxValue() == 0) {
			return true;
		}
	}
	return false;
}
