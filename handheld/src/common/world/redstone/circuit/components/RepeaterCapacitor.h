/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/CapacitorComponent.h"

class RepeaterCapacitor : public CapacitorComponent {
public:
	static constexpr uint64_t TYPE_ID = 0x4D435252ULL; // 'RRCM'

	enum class States {
		OFF = 0,
		ON = 1,
		OFF_LOCKED = 2,
		ON_LOCKED = 3
	};

	RepeaterCapacitor();

	uint64_t getBaseType() const override { return CapacitorComponent::TYPE_ID; }
	uint64_t getInstanceType() const override { return TYPE_ID; }

	FacingID getPoweroutDirection() const override;
	void setStrength(int strength) override;
	void setDelay(int delay);
	int getDelay() const { return mDelay; }

	void removeSource(const BlockPos& posSource, const BaseCircuitComponent* pComponent) override;
	bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) override;
	bool addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) override;
	void checkLock(CircuitSystem& system, const BlockPos& pos) override;
	void cacheValues(CircuitSystem& system, const BlockPos& pos) override;
	bool evaluate(CircuitSystem& system, const BlockPos& pos) override;

private:
	void delayPulse(States newState);
	void extendPulse();
	void alternatePulse();

	States mOnStates[5] = { States::OFF, States::OFF, States::OFF, States::OFF, States::OFF };
	int mInsertAt = 0;
	bool mPowered = false;
	bool mNextPower = false;
	bool mLocked = false;
	bool mPulse = false;
	bool mNextPulse = false;
	int mPulseCount = 0;
	int mDelay = 0;
	CircuitComponentList mSideComponents;
};
