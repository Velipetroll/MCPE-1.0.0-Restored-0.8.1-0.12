/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/CapacitorComponent.h"

class RedstoneTorchCapacitor : public CapacitorComponent {
public:
	static constexpr uint64_t TYPE_ID = 0x4D435443ULL; // 'CTCM'

	struct State {
		bool mOn = true;
		bool mHalfFrame = false;
		bool mChanged = false;
	};

	RedstoneTorchCapacitor();

	uint64_t getBaseType() const override { return CapacitorComponent::TYPE_ID; }
	uint64_t getInstanceType() const override { return TYPE_ID; }

	FacingID getPoweroutDirection() const override;
	int getStrength() const override;
	bool isHalfPulse() override;

	void setOn(bool bOn, bool bLoading = false);

	bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) override;
	bool addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) override;
	void cacheValues(CircuitSystem& system, const BlockPos& pos) override;
	bool evaluate(CircuitSystem& system, const BlockPos& pos) override;

private:
	State mState[2];
	int mSelfPowerCount = 0;
	bool mCanReigniteFromBurnout = false;
	int mBurnoutTimer = 0;
};
