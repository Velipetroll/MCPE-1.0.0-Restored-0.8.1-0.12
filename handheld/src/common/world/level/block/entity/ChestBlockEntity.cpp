#include "common_header.h"
#include "world/level/block/entity/ChestBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/LevelEvent.h"
#include "world/level/Level.h"
#include "world/Facing.h"
#include "world/entity/player/Player.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"

ChestBlockEntity::ChestBlockEntity(BlockEntityType type, const std::string& id, BlockEntityRendererId rendererId, const BlockPos& pos)
	: BlockEntity(type, pos, id)
	, Container(ContainerType::CONTAINER, id, false) {
	mRendererId = rendererId;
}

void ChestBlockEntity::load(const CompoundTag& tag) {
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
	if (tag.contains("pairx") && tag.contains("pairz")) {
		mHasPair = true;
		mPairX = tag.getInt("pairx");
		mPairZ = tag.getInt("pairz");
		mIsMainSubchest = tag.contains("pairlead") ? tag.getBoolean("pairlead")
		                                          : (mPairX > mPosition.x || mPairZ > mPosition.z);
	} else {
		mHasPair = false;
		mIsMainSubchest = false;
	}
	mPairedChest = nullptr;
	mCheckedPair = false;
}

bool ChestBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	if (hasCustomName()) {
		tag.putString("CustomName", mName);
	}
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
	if (mHasPair) {
		tag.putInt("pairx", mPairX);
		tag.putInt("pairz", mPairZ);
		tag.putBoolean("pairlead", mIsMainSubchest);
	}
	return true;
}

void ChestBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	mOldOpenness = mOpenness;
	const float speed = 0.1f;

	if (mHasPair) {
		BlockPos pairPos = getPairedChestPosition();
		BlockID selfId = region.getBlockID(mPosition);
		if (region.getBlockID(pairPos) != selfId) {
			unpair(region);
		} else if (!mPairedChest) {
			if (BlockEntity* be = region.getBlockEntity(pairPos)) {
				if (be->getType() == mType) {
					mPairedChest = static_cast<ChestBlockEntity*>(be);
				}
			}
		}
	} else if (!isEnderChest() && !mCheckedPair) {
		mCheckedPair = true;
		tryPairWithNeighbors(region);
	}

	if ((mOpenCount == 0 && mOpenness > 0.0f) || (mOpenCount > 0 && mOpenness < 1.0f)) {
		if (mOpenCount > 0) {
			mOpenness = std::min(1.0f, mOpenness + speed);
		} else {
			mOpenness = std::max(0.0f, mOpenness - speed);
		}
	}
}

void ChestBlockEntity::onRemoved(BlockSource& region) {
	unpair(region);
	if (!isEnderChest()) {
		for (auto& slot : mItems) {
			if (!slot.isNull()) {
				if (Block::mChest) {
					Block::mChest->popResource(region, mPosition, slot);
				}
				slot.setNull();
			}
		}
	}
	BlockEntity::onRemoved(region);
}

void ChestBlockEntity::onMove(BlockSource& region, const BlockPos& from, const BlockPos& to) {
	UNUSED_PARAMETER(from, to);
	unpair(region);
}

void ChestBlockEntity::triggerEvent(int b0, int b1) {
	if (b0 == 1) {
		mOpenCount = b1;
	}
}

void ChestBlockEntity::clearCache() {
	BlockEntity::clearCache();
	mPairedChest = nullptr;
	mCheckedPair = false;
}

ItemInstance* ChestBlockEntity::getItem(int slot) const {
	if (slot < 0 || slot >= CONTAINER_SIZE) return nullptr;
	return const_cast<ItemInstance*>(&mItems[slot]);
}

void ChestBlockEntity::setItem(int slot, const ItemInstance* item) {
	if (slot < 0 || slot >= CONTAINER_SIZE) return;
	if (item && !item->isNull()) {
		mItems[slot] = *item;
	} else {
		mItems[slot].setNull();
	}
	setChanged();
}

void ChestBlockEntity::setItem(int slot, const ItemInstance& item) {
	setItem(slot, &item);
}

void ChestBlockEntity::removeItem(int slot, int count) {
	if (slot < 0 || slot >= CONTAINER_SIZE || mItems[slot].isNull()) return;
	mItems[slot].remove(count);
	if (mItems[slot].isEmptyStack()) {
		mItems[slot].setNull();
	}
	setChanged();
}

std::string ChestBlockEntity::getName() const {
	if (hasCustomName()) return mName;
	if (isEnderChest()) return "container.enderchest";
	return isLargeChest() ? "container.chestDouble" : "container.chest";
}

void ChestBlockEntity::startOpen(Player& player) {
	UNUSED_PARAMETER(player);
	++mOpenCount;
}

void ChestBlockEntity::stopOpen(Player& player) {
	UNUSED_PARAMETER(player);
	if (mOpenCount > 0) --mOpenCount;
}

void ChestBlockEntity::pairWith(ChestBlockEntity* chest, bool lead) {
	if (!chest || chest == this) return;
	mHasPair = true;
	mPairX = chest->mPosition.x;
	mPairZ = chest->mPosition.z;
	mIsMainSubchest = lead;
	mPairedChest = chest;
	chest->mHasPair = true;
	chest->mPairX = mPosition.x;
	chest->mPairZ = mPosition.z;
	chest->mIsMainSubchest = !lead;
	chest->mPairedChest = this;
	mCheckedPair = true;
	chest->mCheckedPair = true;
	setChanged();
	chest->setChanged();
}

void ChestBlockEntity::tryPairWithNeighbors(BlockSource& region) {
	if (mHasPair || isEnderChest()) return;

	const FullBlock selfFb = region.getBlockAndData(mPosition);
	if (selfFb.id == 0) return;

	static constexpr FacingID kHoriz[4] = { Facing::NORTH, Facing::SOUTH, Facing::WEST, Facing::EAST };
	for (FacingID f : kHoriz) {
		const BlockPos np = mPosition + Facing::DIRECTION[f];
		const FullBlock neighborFb = region.getBlockAndData(np);
		if (neighborFb.id != selfFb.id) continue;

		BlockEntity* otherBe = region.getBlockEntity(np);
		if (!otherBe || otherBe->getType() != mType) continue;

		auto* other = static_cast<ChestBlockEntity*>(otherBe);
		if (!canPairWith(other)) continue;

		// Align both chests to face perpendicular to the pair axis
		DataID alignedFacing = selfFb.data & 0x07;
		const DataID neighborFacing = neighborFb.data & 0x07;
		if (np.x != mPosition.x) {
			if (neighborFacing == Facing::NORTH || neighborFacing == Facing::SOUTH) {
				alignedFacing = neighborFacing;
			} else if (alignedFacing != Facing::NORTH && alignedFacing != Facing::SOUTH) {
				alignedFacing = Facing::SOUTH;
			}
		} else if (np.z != mPosition.z) {
			if (neighborFacing == Facing::WEST || neighborFacing == Facing::EAST) {
				alignedFacing = neighborFacing;
			} else if (alignedFacing != Facing::WEST && alignedFacing != Facing::EAST) {
				alignedFacing = Facing::EAST;
			}
		}

		if ((selfFb.data & 0x07) != alignedFacing) {
			region.setBlockAndData(mPosition, FullBlock(selfFb.id, alignedFacing), Block::UPDATE_CLIENTS);
		}
		if ((neighborFb.data & 0x07) != alignedFacing) {
			region.setBlockAndData(np, FullBlock(neighborFb.id, alignedFacing), Block::UPDATE_CLIENTS);
		}

		const bool selfIsLead = (mPosition.x < np.x) || (mPosition.x == np.x && mPosition.z < np.z);
		pairWith(other, selfIsLead);
		return;
	}
}

void ChestBlockEntity::unpair(BlockSource& region) {
	if (mHasPair) {
		if (!mPairedChest) {
			if (BlockEntity* be = region.getBlockEntity(getPairedChestPosition())) {
				if (be->getType() == mType) {
					mPairedChest = static_cast<ChestBlockEntity*>(be);
				}
			}
		}
		if (mPairedChest) {
			mPairedChest->mHasPair = false;
			mPairedChest->mIsMainSubchest = false;
			mPairedChest->mPairedChest = nullptr;
			mPairedChest->setChanged();
		}
	}
	unpair();
}

void ChestBlockEntity::unpair() {
	if (mPairedChest) {
		mPairedChest->mHasPair = false;
		mPairedChest->mIsMainSubchest = false;
		mPairedChest->mPairedChest = nullptr;
	}
	mHasPair = false;
	mIsMainSubchest = false;
	mPairX = 0;
	mPairZ = 0;
	mPairedChest = nullptr;
	setChanged();
}

BlockPos ChestBlockEntity::getPairedChestPosition() const {
	return BlockPos(mPairX, mPosition.y, mPairZ);
}

bool ChestBlockEntity::canPairWith(ChestBlockEntity* other) const {
	return other && other != this && !isEnderChest() && !other->isEnderChest() && !mHasPair && !other->mHasPair;
}

bool ChestBlockEntity::canOpen(BlockSource& region) const {
	auto isBlockedAt = [&](const BlockPos& bp) -> bool {
		const BlockPos above = bp.above();
		return region.isSolidBlockingBlock(above) && !region.getBlock(above).isType(Block::mChest);
	};
	if (isBlockedAt(mPosition)) return false;
	if (mHasPair && isBlockedAt(getPairedChestPosition())) return false;
	return true;
}

void ChestBlockEntity::openBy(Player& player) {
	startOpen(player);
}
