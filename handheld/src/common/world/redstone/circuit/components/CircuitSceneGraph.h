/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "CommonTypes.h"
#include "world/level/BlockPos.h"
#include "world/redstone/circuit/components/BaseCircuitComponent.h"
#include <unordered_map>
#include <unordered_set>
#include <vector>

class BlockSource;

class CircuitSceneGraph {
public:
	struct PendingEntry {
		BaseCircuitComponent* mRawComponentPtr = nullptr;
		Unique<BaseCircuitComponent> mComponent;
		BlockPos mPos;

		PendingEntry() = default;
		PendingEntry(const BlockPos& pos, Unique<BaseCircuitComponent> comp)
			: mRawComponentPtr(comp.get())
			, mComponent(std::move(comp))
			, mPos(pos) {}
		PendingEntry(const BlockPos& pos, BaseCircuitComponent* rawPtr)
			: mRawComponentPtr(rawPtr)
			, mPos(pos) {}
	};

	using ComponentMap = std::unordered_map<BlockPos, Unique<BaseCircuitComponent>>;
	using ComponentsPerChunkMap = std::unordered_map<BlockPos, std::vector<BlockPos>>;

	CircuitSceneGraph() = default;
	~CircuitSceneGraph() = default;

	void update(BlockSource* region);

	BaseCircuitComponent* add(const BlockPos& pos, Unique<BaseCircuitComponent> component);
	void remove(const BlockPos& pos, BaseCircuitComponent* component);

	BaseCircuitComponent* getComponent(const BlockPos& pos, uint64_t typeId);
	BaseCircuitComponent* getBaseComponent(const BlockPos& pos);
	BaseCircuitComponent* getFromPendingAdd(const BlockPos& pos);
	BaseCircuitComponent* getFromPendingAdd(const BlockPos& pos, uint64_t typeId);

	bool isPendingAdd(const BlockPos& pos) const;
	void invalidatePos(const BlockPos& pos);

	BaseCircuitComponent* addIfPoweredBlockAt(BlockSource& region, const BlockPos& pos);

	ComponentMap& getAllList() { return mAllList; }
	const ComponentMap& getAllList() const { return mAllList; }
	ComponentsPerChunkMap& getActiveComponentsPerChunk() { return mActiveComponentsPerChunk; }
	const ComponentsPerChunkMap& getActiveComponentsPerChunk() const { return mActiveComponentsPerChunk; }

	static BlockPos toChunkKey(const BlockPos& pos) {
		return BlockPos(pos.x & ~15, 0, pos.z & ~15);
	}

private:
	void processPendingRemoves();
	void processPendingAdds();
	void processPendingUpdates(BlockSource* region);
	void removeStaleRelationships();
	void removeComponent(const BlockPos& pos);
	void findRelationships(const BlockPos& pos, BaseCircuitComponent* producerTarget, BlockSource* region);
	void scheduleUpdate(const BlockPos& pos);
	bool isChunkPositionInMap(const BlockPos& chunkPos, const BlockPos& compPos) const;

	ComponentMap mAllList;
	std::unordered_map<BlockPos, PendingEntry> mPendingAdds;
	std::unordered_map<BlockPos, PendingEntry> mPendingUpdates;
	std::vector<PendingEntry> mPendingRemoves;
	std::unordered_set<BlockPos> mInvalidatedPositions;
	ComponentsPerChunkMap mActiveComponentsPerChunk;
};
