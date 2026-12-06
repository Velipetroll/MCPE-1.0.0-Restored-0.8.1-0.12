/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/BaseCircuitComponent.h"

class ConsumerComponent : public BaseCircuitComponent {
public:
	static constexpr uint64_t TYPE_ID = 0x43534343ULL; // 'CCSC'

	ConsumerComponent();

	uint64_t getBaseType() const override { return TYPE_ID; }
	uint64_t getInstanceType() const override { return TYPE_ID; }

	bool canConsumerPower() override { return true; }
	bool canSourcePower() override { return mPropagatePower; }
	bool isSecondaryPowered() override { return mSecondaryPowered; }
	bool allowIndirect() override { return mAcceptHalfPulse; }

	void setPropagatePower(bool propagate) { mPropagatePower = propagate; }
	void setAcceptHalfPulse(bool accept) { mAcceptHalfPulse = accept; }

	bool addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) override;
	bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) override;
	bool evaluate(CircuitSystem& system, const BlockPos& pos) override;

protected:
	bool mSecondaryPowered = false;
	bool mPropagatePower = false;
	bool mPromotedToProducer = false;
	bool mAcceptHalfPulse = false;
};
