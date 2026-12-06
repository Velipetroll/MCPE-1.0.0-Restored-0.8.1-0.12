/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/CircuitComponentList.h"
#include "world/redstone/circuit/components/CircuitTrackingInfo.h"
#include <cstdint>

class CircuitSceneGraph;
class CircuitSystem;

class BaseCircuitComponent {
public:
	static constexpr uint64_t TYPE_BASE = 0x43535343ULL; // 'CSSC'

	BaseCircuitComponent();
	virtual ~BaseCircuitComponent() = default;

	virtual int getStrength() const { return mStrength; }
	virtual FacingID getDirection() const { return mDirection; }
	virtual void setStrength(int strength) { mStrength = strength; }
	virtual void setDirection(FacingID direction) { mDirection = direction; }

	virtual bool consumePowerAnyDirection() { return false; }
	virtual bool canSourcePower() { return false; }
	virtual bool canConsumerPower() { return false; }
	virtual bool canStopPower() { return false; }
	virtual void setStopPower(bool stop) { UNUSED_PARAMETER(stop); }
	virtual void allowAttachments(bool allow) { UNUSED_PARAMETER(allow); }

	virtual uint64_t getBaseType() const { return TYPE_BASE; }
	virtual uint64_t getInstanceType() const { return TYPE_BASE; }

	virtual void removeSource(const BlockPos& posSource, const BaseCircuitComponent* pComponent);
	virtual bool addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered);
	virtual bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered);

	virtual void checkLock(CircuitSystem& system, const BlockPos& pos) { UNUSED_PARAMETER(system, pos); }
	virtual bool evaluate(CircuitSystem& system, const BlockPos& pos) { UNUSED_PARAMETER(system, pos); return false; }
	virtual void cacheValues(CircuitSystem& system, const BlockPos& pos) { UNUSED_PARAMETER(system, pos); }
	virtual void updateDependencies(CircuitSceneGraph& graph, const BlockPos& pos) { UNUSED_PARAMETER(graph, pos); }

	virtual bool allowIndirect() { return false; }
	virtual bool isHalfPulse() { return false; }
	virtual bool hasSource(BaseCircuitComponent& source);
	virtual bool hasChildrenSource() { return false; }
	virtual bool isSecondaryPowered() { return false; }

	int calculateValue(CircuitSystem& system);
	bool trackPowerSource(const CircuitTrackingInfo& info, int dampening, bool directlyPowered, int data = 0);
	bool trackPowerSourceDuplicates(const CircuitTrackingInfo& info, int dampening, bool directlyPowered);
	bool hasDirectPower();

	void setAllowPowerUp(bool allow) { mAllowPowerUp = allow; }
	void setAllowPowerDown(bool allow) { mAllowPowerDown = allow; }
	bool canAllowPowerUp() const { return mAllowPowerUp; }
	bool canAllowPowerDown() const { return mAllowPowerDown; }

	void setRemoved() { mRemoved = true; }
	bool isRemoved() const { return mRemoved; }

	void clearFirstTimeFlag() { mIsFirstTime = false; }
	bool isFirstTime() const { return mIsFirstTime; }

	void setIgnoreFirstUpdate(bool ignore) { mIgnoreFirstUpdate = ignore; }
	bool shouldIgnoreFirstUpdate() const { return mIgnoreFirstUpdate; }

	void setNeedsUpdate(bool needs) { mNeedsUpdate = needs; }
	bool needsUpdate() const { return mNeedsUpdate; }

	void setChunkPosition(const BlockPos& chunkPos) { mChunkPosition = chunkPos; }
	const BlockPos& getChunkPosition() const { return mChunkPosition; }

	bool mIgnoreFirstUpdate = false;
	bool mIsFirstTime = true;
	bool mNeedsUpdate = false;
	BlockPos mChunkPosition;
	bool mShouldEvaluate = true;
	CircuitComponentList mSources;

protected:
	int mStrength = 0;
	FacingID mDirection = Facing::NOT_DEFINED;
	bool mAllowPowerUp = false;
	bool mAllowPowerDown = true;
	bool mRemoved = false;
};
