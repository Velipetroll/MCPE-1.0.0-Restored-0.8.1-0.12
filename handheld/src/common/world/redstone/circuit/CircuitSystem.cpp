/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/CircuitSystem.h"
#include "world/redstone/circuit/components/ProducerComponent.h"
#include "world/redstone/circuit/components/CapacitorComponent.h"
#include "world/redstone/Redstone.h"
#include "world/level/BlockSource.h"
#include "world/level/ChunkPos.h"
#include "world/level/block/Block.h"
#include <vector>

BaseCircuitComponent* CircuitSystem::createComponent(const BlockPos& pos, uint8_t direction, Unique<BaseCircuitComponent> newComponent) {
	if (!newComponent) {
		return nullptr;
	}
	newComponent->setDirection(static_cast<FacingID>(direction));
	if (mLockGraph) {
		return nullptr;
	}
	return mSceneGraph.add(pos, std::move(newComponent));
}

void CircuitSystem::removeComponents(const BlockPos& pos) {
	if (mLockGraph) {
		return;
	}
	if (BaseCircuitComponent* comp = mSceneGraph.getBaseComponent(pos)) {
		mSceneGraph.remove(pos, comp);
	} else {
		mSceneGraph.invalidatePos(pos);
	}
}

void CircuitSystem::setStrength(const BlockPos& pos, int strength) {
	if (BaseCircuitComponent* comp = mSceneGraph.getBaseComponent(pos)) {
		if (comp->getStrength() != strength) {
			comp->setNeedsUpdate(true);
		}
		comp->setStrength(strength);
	}
}

int CircuitSystem::getStrength(const BlockPos& pos) {
	if (BaseCircuitComponent* comp = mSceneGraph.getBaseComponent(pos)) {
		return comp->getStrength();
	}
	return Redstone::SIGNAL_NONE;
}

FacingID CircuitSystem::getDirection(const BlockPos& pos) {
	if (BaseCircuitComponent* comp = mSceneGraph.getBaseComponent(pos)) {
		return comp->getDirection();
	}
	return Facing::NOT_DEFINED;
}

bool CircuitSystem::hasDirectPower(const BlockPos& pos) {
	if (BaseCircuitComponent* comp = mSceneGraph.getBaseComponent(pos)) {
		return comp->hasDirectPower();
	}
	return false;
}

bool CircuitSystem::isAvailableAt(const BlockPos& pos) {
	return mSceneGraph.getBaseComponent(pos) != nullptr;
}

void CircuitSystem::invalidatePos(const BlockPos& pos) {
	if (!mLockGraph) {
		mSceneGraph.invalidatePos(pos);
	}
}

void CircuitSystem::preSetupPoweredBlocks(const ChunkPos& chunkPos) {
	UNUSED_PARAMETER(chunkPos);
}

void CircuitSystem::updateDependencies(BlockSource* region) {
	if (!mLockGraph) {
		mSceneGraph.update(region);
	}
}

void CircuitSystem::cacheValues() {
	for (auto& kv : mSceneGraph.getAllList()) {
		if (kv.second && !kv.second->isRemoved()) {
			kv.second->cacheValues(*this, kv.first);
		}
	}
}

void CircuitSystem::evaluateComponents(bool bOnlyProducers) {
	for (auto& kv : mSceneGraph.getAllList()) {
		BaseCircuitComponent* comp = kv.second.get();
		if (!comp || comp->isRemoved()) {
			continue;
		}
		const uint64_t base = comp->getBaseType();
		const bool isProducerOrCapacitor =
			(base == ProducerComponent::TYPE_ID || base == CapacitorComponent::TYPE_ID);
		if (isProducerOrCapacitor != bOnlyProducers) {
			continue;
		}
		if (comp->evaluate(*this, kv.first)) {
			comp->setNeedsUpdate(true);
		}
	}
}

void CircuitSystem::checkLocks() {
	for (auto& kv : mSceneGraph.getAllList()) {
		if (kv.second && !kv.second->isRemoved()) {
			kv.second->checkLock(*this, kv.first);
		}
	}
}

void CircuitSystem::evaluate() {
	cacheValues();
	evaluateComponents(true);
	evaluateComponents(false);
	checkLocks();
	mHasBeenEvaluated = true;
}

void CircuitSystem::updateIndividualBlock(BaseCircuitComponent* pComponent, const BlockPos& chunkPos, const BlockPos& pos, BlockSource& region) {
	UNUSED_PARAMETER(chunkPos);
	if (!pComponent || pComponent->isRemoved()) {
		return;
	}
	const bool isFirst = pComponent->isFirstTime();
	const bool needsUpdate = pComponent->needsUpdate();
	if (needsUpdate || isFirst) {
		pComponent->clearFirstTimeFlag();
		pComponent->setNeedsUpdate(false);
		if (pComponent->shouldIgnoreFirstUpdate() && isFirst && !needsUpdate) {
			return;
		}
		const Block* block = Block::mBlocks[region.getBlockID(pos)];
		if (block && block->mID != BlockID::AIR) {
			block->onRedstoneUpdate(region, pos, pComponent->getStrength(), isFirst);
		}
	}
}

void CircuitSystem::updateBlocks(BlockSource& region, const BlockPos& chunkPos) {
	const auto& perChunk = mSceneGraph.getActiveComponentsPerChunk();
	auto it = perChunk.find(chunkPos);
	if (it == perChunk.end()) {
		return;
	}
	const std::vector<BlockPos> positions = it->second;
	auto& allList = mSceneGraph.getAllList();
	for (const BlockPos& pos : positions) {
		auto compIt = allList.find(pos);
		if (compIt != allList.end() && compIt->second) {
			updateIndividualBlock(compIt->second.get(), chunkPos, pos, region);
		}
	}
}
