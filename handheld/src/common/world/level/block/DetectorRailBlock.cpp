/********************************************************
*  (c) Mojang.    All rights reserved.                  *
*  (c) Microsoft. All rights reserved.                  *
*********************************************************/
#include "common_header.h"

#include "world/level/block/DetectorRailBlock.h"
#include "world/level/Level.h"
#include "world/level/BlockSource.h"
#include "world/level/BlockTickingQueue.h"
#include "world/level/dimension/Dimension.h"
#include "world/redstone/Redstone.h"
#include "world/redstone/circuit/CircuitSystem.h"
#include "world/redstone/circuit/components/ProducerComponent.h"
#include "world/Container.h"
#include "world/entity/Entity.h"
// #include "world/entity/components/ContainerComponent.h"

DetectorRailBlock::MinecartPresenceCallback DetectorRailBlock::sMinecartPresenceCb;
DetectorRailBlock::MinecartComparatorCallback DetectorRailBlock::sMinecartComparatorCb;

void DetectorRailBlock::setMinecartPresenceCallback(MinecartPresenceCallback cb) {
	sMinecartPresenceCb = std::move(cb);
}

void DetectorRailBlock::setMinecartComparatorCallback(MinecartComparatorCallback cb) {
	sMinecartComparatorCb = std::move(cb);
}

DetectorRailBlock::DetectorRailBlock(const std::string& nameId, int id) 
	: BaseRailBlock(nameId, id, true) {
	setTicking(false);
}

int DetectorRailBlock::getTickDelay() const {
	return 20;
}

int DetectorRailBlock::getVariant(int data) const {
	return Block::mDetectorRail->getBlockState(BlockState::RailDataBit).get<int>(data);
}

void DetectorRailBlock::entityInside(BlockSource& region, const BlockPos& pos, Entity& entity) const {
	if (region.getLevel().isClientSide()) {
		return;
	}

	int data = region.getData(pos);
	if(Block::mDetectorRail->getBlockState(BlockState::RailDataBit).get<int>(data) != 0) {
		return;
	}

// 	if (entity.hasCategory(EntityCategory::Minecart)) {
// 		handlePressed(region, pos, data, true);
// 	}
}

bool DetectorRailBlock::shouldConnectToRedstone(BlockSource& region, const BlockPos& pos, int direction) const
{
	return true;
}

void DetectorRailBlock::tick(BlockSource& region, const BlockPos& pos, Random& random) const {
	int data = region.getData(pos);

	if (region.getLevel().isClientSide() || Block::mDetectorRail->getBlockState(BlockState::RailDataBit).get<int>(data) == 0) {
		return;
	}

	checkPressed(region, pos, data);
}

bool DetectorRailBlock::hasComparatorSignal() const {
	return true;
}

int DetectorRailBlock::getComparatorSignal(BlockSource& region, const BlockPos& pos, FacingID dir, int data) const {
	UNUSED_PARAMETER(dir, data);
	if (sMinecartComparatorCb) {
		return sMinecartComparatorCb(region, pos, getSearchBB(pos));
	}

	return Redstone::SIGNAL_NONE;
}

void DetectorRailBlock::updatePressedFromMinecarts(BlockSource& region, const BlockPos& pos) const {
	if (!region.getLevel().isClientSide()) {
		checkPressed(region, pos, region.getData(pos));
	}
}

void DetectorRailBlock::onLoaded(BlockSource& region, const BlockPos& pos) const {
	if (!region.getLevel().isClientSide()) {
		auto producer = region.getDimension().getCircuitSystem().create<ProducerComponent>(pos, &region, Facing::DOWN);
		if (producer) {
			int data = region.getData(pos);
			if (Block::mDetectorRail->getBlockState(BlockState::RailDataBit).get<int>(data) != 0) {
				producer->setStrength(Redstone::SIGNAL_MAX);
			}
			producer->allowAttachments(true);
		}
	}
}

void DetectorRailBlock::onPlace(BlockSource& region, const BlockPos& pos) const {
	BaseRailBlock::onPlace(region, pos);
	onLoaded(region, pos);
}

void DetectorRailBlock::onRedstoneUpdate(BlockSource& region, const BlockPos& pos, int strength, bool isFirstTime) const {
	//Do nothing.. the Base Rail has action needed, but not needed here
}

void DetectorRailBlock::checkPressed(BlockSource& region, const BlockPos& pos, int state) const {
	const AABB bb = getSearchBB(pos);
	bool shouldBePressed = false;
	if (sMinecartPresenceCb) {
		shouldBePressed = sMinecartPresenceCb(region, pos, bb);
	} else {
		EntityList entities = region.getEntities(EntityType::Minecart, bb);
		shouldBePressed = !entities.empty();
	}

	handlePressed(region, pos, state, shouldBePressed);
}

void DetectorRailBlock::handlePressed(BlockSource& region, const BlockPos& pos, int state, bool shouldBePressed) const {
	auto &railDataState = Block::mDetectorRail->getBlockState(BlockState::RailDataBit);
	bool wasPressed = railDataState.get<int>(state) != 0;

	DataID data = state;
	if (shouldBePressed && !wasPressed) {
		railDataState.set(data, 1);
		region.setBlockAndData(pos, mID, data, Block::UPDATE_ALL);
	}
	if (!shouldBePressed && wasPressed) {
		railDataState.set(data, 0);
		region.setBlockAndData(pos, mID,data, Block::UPDATE_ALL);
	}

	if (shouldBePressed) {
		if (auto* tq = region.getTickQueue(pos)) {
			tq->add(region, pos, mID, getTickDelay());
		}
	}

	if (shouldBePressed != wasPressed) {
		if (!region.getLevel().isClientSide()) {
			region.getDimension().getCircuitSystem().setStrength(pos, shouldBePressed ? Redstone::SIGNAL_MAX : Redstone::SIGNAL_NONE);
		}
	}
}

AABB DetectorRailBlock::getSearchBB(BlockPos pos) const {
	float b = 0.2f;

	return AABB(pos.x + b, (float)pos.y, pos.z + b, pos.x + 1 - b, pos.y + 1 - b, pos.z + 1 - b);
}


