/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/BaseCircuitComponent.h"

class BaseRailTransporter : public BaseCircuitComponent {
public:
	static constexpr uint64_t TYPE_ID = 0x4D435052ULL; // 'RPCM'

	enum class RailType {
		Activator = 0,
		Power = 1
	};

	BaseRailTransporter() = default;

	uint64_t getBaseType() const override { return TYPE_ID; }
	uint64_t getInstanceType() const override { return TYPE_ID; }

	bool canConsumerPower() override { return true; }
	bool canSourcePower() override { return true; }

	void setType(RailType type) { mRailType = type; }
	RailType getType() const { return mRailType; }

	bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) override;
	bool addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) override;
	bool evaluate(CircuitSystem& system, const BlockPos& pos) override;

private:
	RailType mRailType = RailType::Power;
};
