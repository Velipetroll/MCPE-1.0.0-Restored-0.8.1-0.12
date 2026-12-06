/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/CircuitSceneGraph.h"
#include "world/redstone/circuit/components/ProducerComponent.h"
#include "world/redstone/circuit/components/CapacitorComponent.h"
#include "world/redstone/circuit/components/TransporterComponent.h"
#include "world/redstone/circuit/components/ConsumerComponent.h"
#include "world/redstone/circuit/components/PoweredBlockComponent.h"
#include "world/redstone/circuit/components/BaseRailTransporter.h"
#include "world/redstone/circuit/components/RepeaterCapacitor.h"
#include "world/redstone/circuit/components/ComparatorCapacitor.h"
#include "world/redstone/circuit/components/RedstoneTorchCapacitor.h"
#include "world/redstone/circuit/components/PulseCapacitor.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/Direction.h"
#include "world/redstone/Redstone.h"
#include <queue>
#include <unordered_set>

namespace {
bool isRootSourceComponent(const BaseCircuitComponent* comp) {
	if (!comp) {
		return false;
	}
	const uint64_t base = comp->getBaseType();
	return base == ProducerComponent::TYPE_ID || base == CapacitorComponent::TYPE_ID;
}

bool shouldWireFeedBlockSide(BlockSource& region, const BlockPos& wirePos, FacingID dir) {
	const BlockPos np = wirePos.relative(dir);
	if (region.getBlockID(np) == Block::mRedStoneDust->mID) {
		return false;
	}
	const BlockPos west = wirePos.west();
	const BlockPos east = wirePos.east();
	const BlockPos north = wirePos.north();
	const BlockPos south = wirePos.south();
	auto connAt = [&](const BlockPos& p, int d) -> bool {
		if (region.getBlock(p).shouldConnectToRedstone(region, p, d)) {
			return true;
		}
		if (!region.isSolidBlockingBlock(p) && region.getBlockID(p.below()) == Block::mRedStoneDust->mID) {
			return true;
		}
		if (!region.isSolidBlockingBlock(wirePos.above()) && region.isSolidBlockingBlock(p) &&
		    region.getBlockID(p.above()) == Block::mRedStoneDust->mID) {
			return true;
		}
		return false;
	};
	const bool cW = connAt(west, 1);
	const bool cE = connAt(east, 3);
	const bool cN = connAt(north, 2);
	const bool cS = connAt(south, 0);

	if (dir == Facing::NORTH) return cN || (!cW && !cE);
	if (dir == Facing::SOUTH) return cS || (!cW && !cE);
	if (dir == Facing::WEST) return cW || (!cN && !cS);
	if (dir == Facing::EAST) return cE || (!cN && !cS);
	return false;
}
} // namespace

bool CircuitSceneGraph::isChunkPositionInMap(const BlockPos& chunkPos, const BlockPos& compPos) const {
	auto it = mActiveComponentsPerChunk.find(chunkPos);
	if (it == mActiveComponentsPerChunk.end()) {
		return false;
	}
	for (const BlockPos& p : it->second) {
		if (p == compPos) {
			return true;
		}
	}
	return false;
}

BaseCircuitComponent* CircuitSceneGraph::add(const BlockPos& pos, Unique<BaseCircuitComponent> component) {
	if (!component) {
		return nullptr;
	}
	BaseCircuitComponent* raw = component.get();
	raw->setChunkPosition(toChunkKey(pos));
	mPendingAdds[pos] = PendingEntry(pos, std::move(component));
	scheduleUpdate(pos);
	return raw;
}

void CircuitSceneGraph::remove(const BlockPos& pos, BaseCircuitComponent* component) {
	if (component) {
		component->setRemoved();
	}
	mPendingRemoves.emplace_back(pos, component);
	mPendingAdds.erase(pos);
	scheduleUpdate(pos);
}

BaseCircuitComponent* CircuitSceneGraph::getComponent(const BlockPos& pos, uint64_t typeId) {
	BaseCircuitComponent* comp = getBaseComponent(pos);
	if (comp && !comp->isRemoved() && (comp->getInstanceType() == typeId || comp->getBaseType() == typeId)) {
		return comp;
	}
	return nullptr;
}

BaseCircuitComponent* CircuitSceneGraph::getBaseComponent(const BlockPos& pos) {
	if (auto* pending = getFromPendingAdd(pos)) {
		return pending;
	}
	auto it = mAllList.find(pos);
	if (it != mAllList.end() && it->second && !it->second->isRemoved()) {
		return it->second.get();
	}
	return nullptr;
}

BaseCircuitComponent* CircuitSceneGraph::getFromPendingAdd(const BlockPos& pos) {
	auto it = mPendingAdds.find(pos);
	if (it != mPendingAdds.end() && it->second.mRawComponentPtr && !it->second.mRawComponentPtr->isRemoved()) {
		return it->second.mRawComponentPtr;
	}
	return nullptr;
}

BaseCircuitComponent* CircuitSceneGraph::getFromPendingAdd(const BlockPos& pos, uint64_t typeId) {
	BaseCircuitComponent* comp = getFromPendingAdd(pos);
	if (comp && (comp->getInstanceType() == typeId || comp->getBaseType() == typeId)) {
		return comp;
	}
	return nullptr;
}

bool CircuitSceneGraph::isPendingAdd(const BlockPos& pos) const {
	return mPendingAdds.find(pos) != mPendingAdds.end();
}

void CircuitSceneGraph::scheduleUpdate(const BlockPos& pos) {
	if (mPendingUpdates.find(pos) == mPendingUpdates.end()) {
		mPendingUpdates[pos] = PendingEntry(pos, getBaseComponent(pos));
	}
}

void CircuitSceneGraph::invalidatePos(const BlockPos& pos) {
	mInvalidatedPositions.insert(pos);
	scheduleUpdate(pos);
	for (FacingID f = 0; f < Facing::MAX; ++f) {
		const BlockPos np = pos.relative(f);
		if (getBaseComponent(np)) {
			scheduleUpdate(np);
		}
	}
	// Also check diagonal wire neighbors that might be blocked/unblocked by a solid block at pos
	static const FacingID horiz[4] = { Facing::NORTH, Facing::SOUTH, Facing::WEST, Facing::EAST };
	for (FacingID f : horiz) {
		const BlockPos np = pos.relative(f);
		if (getBaseComponent(np.above())) scheduleUpdate(np.above());
		if (getBaseComponent(np.below())) scheduleUpdate(np.below());
	}
}

BaseCircuitComponent* CircuitSceneGraph::addIfPoweredBlockAt(BlockSource& region, const BlockPos& pos) {
	if (BaseCircuitComponent* existing = getBaseComponent(pos)) {
		return existing;
	}
	const Block& block = region.getBlock(pos);
	if (block.mID == BlockID::AIR || !block.isSolid() || block.hasProperty(BlockProperty::Power_NO)) {
		return nullptr;
	}
	auto comp = make_unique<PoweredBlockComponent>(0);
	BaseCircuitComponent* raw = comp.get();
	const BlockPos chunkKey = toChunkKey(pos);
	raw->setChunkPosition(chunkKey);
	mAllList[pos] = std::move(comp);
	if (!isChunkPositionInMap(chunkKey, pos)) {
		mActiveComponentsPerChunk[chunkKey].push_back(pos);
	}
	return raw;
}

void CircuitSceneGraph::removeComponent(const BlockPos& pos) {
	auto it = mAllList.find(pos);
	if (it == mAllList.end()) {
		return;
	}
	BaseCircuitComponent* target = it->second.get();
	for (auto& kv : mAllList) {
		if (kv.second && kv.second.get() != target) {
			kv.second->removeSource(pos, target);
		}
	}
	const BlockPos chunkKey = toChunkKey(pos);
	auto chunkIt = mActiveComponentsPerChunk.find(chunkKey);
	if (chunkIt != mActiveComponentsPerChunk.end()) {
		auto& vec = chunkIt->second;
		for (auto vit = vec.begin(); vit != vec.end();) {
			if (*vit == pos) {
				vit = vec.erase(vit);
			} else {
				++vit;
			}
		}
		if (vec.empty()) {
			mActiveComponentsPerChunk.erase(chunkIt);
		}
	}
	mAllList.erase(it);
}

void CircuitSceneGraph::processPendingRemoves() {
	if (mPendingRemoves.empty()) {
		return;
	}
	for (const PendingEntry& entry : mPendingRemoves) {
		// Before deleting, inspect neighbors' sources to ensure upstream roots re-trace without the removed node
		for (FacingID f = 0; f < Facing::MAX; ++f) {
			const BlockPos np = entry.mPos.relative(f);
			if (BaseCircuitComponent* nc = getBaseComponent(np)) {
				scheduleUpdate(np);
				for (const auto& s : nc->mSources) {
					if (s.mComponent && !s.mComponent->isRemoved()) {
						scheduleUpdate(s.mPos);
					}
				}
			}
		}
		static const FacingID horiz[4] = { Facing::NORTH, Facing::SOUTH, Facing::WEST, Facing::EAST };
		for (FacingID f : horiz) {
			const BlockPos np = entry.mPos.relative(f);
			for (const BlockPos& diag : { np.above(), np.below() }) {
				if (BaseCircuitComponent* nc = getBaseComponent(diag)) {
					scheduleUpdate(diag);
					for (const auto& s : nc->mSources) {
						if (s.mComponent && !s.mComponent->isRemoved()) {
							scheduleUpdate(s.mPos);
						}
					}
				}
			}
		}
		removeComponent(entry.mPos);
	}
	mPendingRemoves.clear();
}

void CircuitSceneGraph::processPendingAdds() {
	if (mPendingAdds.empty()) {
		return;
	}
	for (auto& kv : mPendingAdds) {
		const BlockPos& pos = kv.first;
		if (!kv.second.mComponent || kv.second.mComponent->isRemoved()) {
			continue;
		}
		if (mAllList.find(pos) != mAllList.end()) {
			removeComponent(pos);
		}
		BaseCircuitComponent* raw = kv.second.mComponent.get();
		const BlockPos chunkKey = toChunkKey(pos);
		raw->setChunkPosition(chunkKey);
		mAllList[pos] = std::move(kv.second.mComponent);
		if (!isChunkPositionInMap(chunkKey, pos)) {
			mActiveComponentsPerChunk[chunkKey].push_back(pos);
		}
		scheduleUpdate(pos);
	}
	mPendingAdds.clear();
}

void CircuitSceneGraph::removeStaleRelationships() {
	for (auto& kv : mAllList) {
		BaseCircuitComponent* comp = kv.second.get();
		if (!comp) {
			continue;
		}
		for (auto it = comp->mSources.begin(); it != comp->mSources.end();) {
			if (!it->mComponent || it->mComponent->isRemoved() || mAllList.find(it->mPos) == mAllList.end()) {
				it = comp->mSources.mComponents.erase(it);
			} else {
				++it;
			}
		}
	}
}

void CircuitSceneGraph::processPendingUpdates(BlockSource* region) {
	if (mPendingUpdates.empty()) {
		return;
	}
	removeStaleRelationships();

	// Gather all root source positions (Producers + Capacitors) affected by any pending update
	std::unordered_set<BlockPos> affectedRoots;
	auto collectRootsFrom = [&](const BlockPos& p) {
		auto it = mAllList.find(p);
		if (it == mAllList.end() || !it->second) {
			return;
		}
		BaseCircuitComponent* comp = it->second.get();
		if (isRootSourceComponent(comp)) {
			affectedRoots.insert(p);
		}
		for (const auto& s : comp->mSources) {
			if (s.mComponent && !s.mComponent->isRemoved()) {
				affectedRoots.insert(s.mPos);
			}
		}
	};

	for (const auto& kv : mPendingUpdates) {
		const BlockPos& p = kv.first;
		collectRootsFrom(p);
		for (FacingID f = 0; f < Facing::MAX; ++f) {
			collectRootsFrom(p.relative(f));
		}
		static const FacingID horiz[4] = { Facing::NORTH, Facing::SOUTH, Facing::WEST, Facing::EAST };
		for (FacingID f : horiz) {
			const BlockPos np = p.relative(f);
			collectRootsFrom(np.above());
			collectRootsFrom(np.below());
		}
		// Ensure nearby Producers/Capacitors (e.g., lever/torch just next to newly placed lamp/wire/block) also refresh
		for (FacingID f = 0; f < Facing::MAX; ++f) {
			const BlockPos np = p.relative(f);
			collectRootsFrom(np);
			for (FacingID f2 = 0; f2 < Facing::MAX; ++f2) {
				auto it2 = mAllList.find(np.relative(f2));
				if (it2 != mAllList.end() && it2->second && isRootSourceComponent(it2->second.get())) {
					affectedRoots.insert(it2->first);
				}
			}
		}
	}

	// Remove stale references belonging to any root in affectedRoots before re-tracing from those roots
	if (!affectedRoots.empty()) {
		std::vector<BaseCircuitComponent*> rootPtrs;
		rootPtrs.reserve(affectedRoots.size());
		for (const BlockPos& rp : affectedRoots) {
			auto it = mAllList.find(rp);
			if (it != mAllList.end() && it->second && isRootSourceComponent(it->second.get())) {
				rootPtrs.push_back(it->second.get());
			}
		}
		for (auto& kv : mAllList) {
			if (!kv.second) continue;
			for (BaseCircuitComponent* rp : rootPtrs) {
				kv.second->removeSource(BlockPos::ZERO, rp);
			}
		}
		for (const BlockPos& rp : affectedRoots) {
			auto it = mAllList.find(rp);
			if (it != mAllList.end() && it->second && isRootSourceComponent(it->second.get())) {
				findRelationships(rp, it->second.get(), region);
			}
		}
	}

	// Clean up unpowered implicit PoweredBlockComponents so they don't accumulate
	std::vector<BlockPos> stalePoweredBlocks;
	for (auto& kv : mAllList) {
		if (kv.second && kv.second->getInstanceType() == PoweredBlockComponent::TYPE_ID && kv.second->mSources.empty()) {
			stalePoweredBlocks.push_back(kv.first);
		}
	}
	for (const BlockPos& sp : stalePoweredBlocks) {
		removeComponent(sp);
	}

	for (const auto& kv : mPendingUpdates) {
		auto it = mAllList.find(kv.first);
		if (it != mAllList.end() && it->second) {
			it->second->updateDependencies(*this, kv.first);
		}
	}

	mPendingUpdates.clear();
	mInvalidatedPositions.clear();
}

void CircuitSceneGraph::findRelationships(const BlockPos& pos, BaseCircuitComponent* producerTarget, BlockSource* region) {
	if (!producerTarget || !isRootSourceComponent(producerTarget)) {
		return;
	}

	struct BFSNode {
		BlockPos pos;
		BaseCircuitComponent* comp;
		int dampening;
		bool directlyPowered;
		int data;
		BlockPos parentPos;
		BaseCircuitComponent* parentComp;
	};

	std::queue<BFSNode> q;
	std::unordered_map<BlockPos, int> bestDampening;

	BFSNode root;
	root.pos = pos;
	root.comp = producerTarget;
	root.dampening = 0;
	root.directlyPowered = true;
	root.data = 0;
	root.parentPos = pos;
	root.parentComp = producerTarget;
	q.push(root);
	bestDampening[pos] = -1;

	auto tryVisitNeighbor = [&](const BFSNode& cur, const BlockPos& nextPos, bool allowImplicitSolidBlock) {
		if (nextPos == pos) {
			return;
		}
		BaseCircuitComponent* nextComp = getBaseComponent(nextPos);
		if (!nextComp && allowImplicitSolidBlock && region) {
			nextComp = addIfPoweredBlockAt(*region, nextPos);
		}
		if (!nextComp) {
			return;
		}

		CircuitTrackingInfo info;
		info.mPower = CircuitTrackingInfo::Entry(producerTarget, pos, producerTarget->getDirection(), producerTarget->getInstanceType());
		info.mNearest = CircuitTrackingInfo::Entry(cur.comp, cur.pos, cur.comp->getDirection(), cur.comp->getInstanceType());
		info.m2ndNearest = CircuitTrackingInfo::Entry(cur.parentComp, cur.parentPos, cur.parentComp ? cur.parentComp->getDirection() : Facing::NOT_DEFINED, cur.parentComp ? cur.parentComp->getInstanceType() : 0);
		info.mCurrent = CircuitTrackingInfo::Entry(nextComp, nextPos, nextComp->getDirection(), nextComp->getInstanceType());
		info.mDampening = cur.dampening;
		info.mDirectlyPowered = cur.directlyPowered;
		info.mData = cur.data;

		bool directlyPowered = cur.directlyPowered;
		if (!cur.comp->allowConnection(*this, info, directlyPowered)) {
			return;
		}

		int nextDampening = cur.dampening;
		const bool propagate = nextComp->addSource(*this, info, nextDampening, directlyPowered);
		if (!propagate) {
			return;
		}

		int nextData = cur.data;
		if (nextComp->getInstanceType() == BaseRailTransporter::TYPE_ID) {
			for (const auto& item : nextComp->mSources) {
				if (item.mComponent == producerTarget && item.mPos == pos) {
					nextData = item.mData;
					break;
				}
			}
		}

		const int score = (nextComp->getInstanceType() == BaseRailTransporter::TYPE_ID) ? nextData : nextDampening;
		auto visIt = bestDampening.find(nextPos);
		if (visIt != bestDampening.end() && visIt->second <= score) {
			return;
		}
		bestDampening[nextPos] = score;

		BFSNode nxt;
		nxt.pos = nextPos;
		nxt.comp = nextComp;
		nxt.dampening = nextDampening;
		nxt.directlyPowered = directlyPowered;
		nxt.data = nextData;
		nxt.parentPos = cur.pos;
		nxt.parentComp = cur.comp;
		q.push(nxt);
	};

	while (!q.empty()) {
		BFSNode cur = q.front();
		q.pop();

		const uint64_t curInst = cur.comp->getInstanceType();
		const uint64_t curBase = cur.comp->getBaseType();

		if (curInst == TransporterComponent::TYPE_ID) {
			static const FacingID horiz[4] = { Facing::NORTH, Facing::SOUTH, Facing::WEST, Facing::EAST };
			// Block directly underneath wire can be weakly powered
			tryVisitNeighbor(cur, cur.pos.below(), true);
			// Adjacent components + blocks that wire points toward
			for (FacingID f : horiz) {
				const BlockPos np = cur.pos.relative(f);
				const bool feedSolid = region && shouldWireFeedBlockSide(*region, cur.pos, f);
				if (BaseCircuitComponent* nc = getBaseComponent(np)) {
					const uint64_t ncInst = nc->getInstanceType();
					const uint64_t ncBase = nc->getBaseType();
					if (ncInst == RepeaterCapacitor::TYPE_ID ||
					    ncInst == ComparatorCapacitor::TYPE_ID ||
					    ncBase == ConsumerComponent::TYPE_ID) {
						const FacingID oppDir = (f < Facing::MAX) ? Facing::OPPOSITE_FACING[f] : Facing::NOT_DEFINED;
						const int mcDir = (oppDir < Facing::MAX) ? Direction::FACING_DIRECTION[oppDir] : Direction::UNDEFINED;
						const bool connects = feedSolid || (region && mcDir != Direction::UNDEFINED &&
						                                    region->getBlock(np).shouldConnectToRedstone(*region, np, mcDir));
						if (connects) {
							tryVisitNeighbor(cur, np, feedSolid);
						}
					} else {
						tryVisitNeighbor(cur, np, feedSolid);
					}
				} else {
					tryVisitNeighbor(cur, np, feedSolid);
				}
				if (region) {
					const bool aboveBlocked = region->isSolidBlockingBlock(cur.pos.above());
					if (!aboveBlocked && region->isSolidBlockingBlock(np) &&
					    getBaseComponent(np.above()) &&
					    getBaseComponent(np.above())->getInstanceType() == TransporterComponent::TYPE_ID) {
						tryVisitNeighbor(cur, np.above(), false);
					}
					if (!region->isSolidBlockingBlock(np) &&
					    getBaseComponent(np.below()) &&
					    getBaseComponent(np.below())->getInstanceType() == TransporterComponent::TYPE_ID) {
						tryVisitNeighbor(cur, np.below(), false);
					}
				}
			}
		} else if (curInst == BaseRailTransporter::TYPE_ID) {
			static const FacingID horiz[4] = { Facing::NORTH, Facing::SOUTH, Facing::WEST, Facing::EAST };
			for (FacingID f : horiz) {
				const BlockPos np = cur.pos.relative(f);
				for (const BlockPos& cand : { np, np.above(), np.below() }) {
					BaseCircuitComponent* nc = getBaseComponent(cand);
					if (nc && nc->getInstanceType() == BaseRailTransporter::TYPE_ID) {
						tryVisitNeighbor(cur, cand, false);
					}
				}
			}
		} else if (curInst == RepeaterCapacitor::TYPE_ID ||
		           curInst == ComparatorCapacitor::TYPE_ID ||
		           curInst == PulseCapacitor::TYPE_ID) {
			const FacingID outDir = static_cast<const CapacitorComponent*>(cur.comp)->getPoweroutDirection();
			if (outDir < Facing::MAX) {
				tryVisitNeighbor(cur, cur.pos.relative(outDir), true);
			}
		} else if (curInst == RedstoneTorchCapacitor::TYPE_ID) {
			const FacingID torchFacing = cur.comp->getDirection();
			const FacingID attachedDir = (torchFacing < Facing::MAX) ? Facing::OPPOSITE_FACING[torchFacing] : Facing::NOT_DEFINED;
			for (FacingID f = 0; f < Facing::MAX; ++f) {
				if (f == attachedDir) {
					continue;
				}
				const bool allowSolid = (f == Facing::UP);
				tryVisitNeighbor(cur, cur.pos.relative(f), allowSolid);
			}
		} else if (curBase == ProducerComponent::TYPE_ID) {
			const FacingID attachedDir = cur.comp->getDirection();
			for (FacingID f = 0; f < Facing::MAX; ++f) {
				const bool allowSolid = (attachedDir < Facing::MAX && f == attachedDir);
				tryVisitNeighbor(cur, cur.pos.relative(f), allowSolid);
			}
		} else {
			// PoweredBlockComponent / propagating ConsumerComponent
			for (FacingID f = 0; f < Facing::MAX; ++f) {
				tryVisitNeighbor(cur, cur.pos.relative(f), false);
			}
		}
	}
}

void CircuitSceneGraph::update(BlockSource* region) {
	processPendingRemoves();
	processPendingAdds();
	processPendingUpdates(region);
}
