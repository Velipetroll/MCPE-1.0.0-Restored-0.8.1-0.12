/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/BaseCircuitComponent.h"

class TransporterComponent : public BaseCircuitComponent {
public:
	static constexpr uint64_t TYPE_ID = 0x43535452ULL; // 'RTSC'

	TransporterComponent() = default;

	uint64_t getBaseType() const override { return TYPE_ID; }
	uint64_t getInstanceType() const override { return TYPE_ID; }

	bool canConsumerPower() override { return true; }
	bool canSourcePower() override { return true; }

	bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) override;
	bool addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) override;
	void cacheValues(CircuitSystem& system, const BlockPos& pos) override;
	bool evaluate(CircuitSystem& system, const BlockPos& pos) override;

private:
	int mNextStrength = 0;
};
