/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "CommonTypes.h"
#include "world/Facing.h"
#include "world/level/BlockPos.h"
#include "world/redstone/circuit/components/CircuitSceneGraph.h"
#include <type_traits>

class BlockSource;
class ChunkPos;

class CircuitSystem {
public:
	CircuitSystem() = default;
	~CircuitSystem() = default;

	void evaluate();
	void updateDependencies(BlockSource* region);
	void updateBlocks(BlockSource& region, const BlockPos& chunkPos);

	void lockGraph(bool bLock) { mLockGraph = bLock; }
	bool isLocked() const { return mLockGraph; }

	template<typename T>
	T* create(const BlockPos& pos, BlockSource* pSource, FacingID direction = Facing::NOT_DEFINED) {
		static_assert(std::is_base_of<BaseCircuitComponent, T>::value, "T must inherit BaseCircuitComponent");
		if (mLockGraph) {
			return getComponent<T>(pos);
		}
		auto temp = make_unique<T>();
		if (BaseCircuitComponent* existing = mSceneGraph.getBaseComponent(pos)) {
			if (existing->getInstanceType() == temp->getInstanceType()) {
				existing->setDirection(direction);
				mSceneGraph.invalidatePos(pos);
				return static_cast<T*>(existing);
			}
		}
		temp->setDirection(direction);
		return static_cast<T*>(createComponent(pos, static_cast<uint8_t>(direction), std::move(temp)));
	}

	template<typename T>
	T* getComponent(const BlockPos& pos) {
		auto probe = make_unique<T>();
		return static_cast<T*>(mSceneGraph.getComponent(pos, probe->getInstanceType()));
	}

	void removeComponents(const BlockPos& pos);
	void setStrength(const BlockPos& pos, int strength);
	int getStrength(const BlockPos& pos);
	FacingID getDirection(const BlockPos& pos);
	bool hasDirectPower(const BlockPos& pos);
	bool isAvailableAt(const BlockPos& pos);
	void invalidatePos(const BlockPos& pos);
	void preSetupPoweredBlocks(const ChunkPos& chunkPos);

private:
	BaseCircuitComponent* createComponent(const BlockPos& pos, uint8_t direction, Unique<BaseCircuitComponent> newComponent);
	void evaluateComponents(bool bOnlyProducers);
	void cacheValues();
	void checkLocks();
	void updateIndividualBlock(BaseCircuitComponent* pComponent, const BlockPos& chunkPos, const BlockPos& pos, BlockSource& region);

	bool mLockGraph = false;
	CircuitSceneGraph mSceneGraph;
	bool mHasBeenEvaluated = false;
};
