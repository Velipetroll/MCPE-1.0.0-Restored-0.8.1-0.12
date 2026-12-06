/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/ConsumerComponent.h"

class PistonConsumer : public ConsumerComponent {
public:
	static constexpr uint64_t TYPE_ID = 0x4D435049ULL; // 'IPCM'

	PistonConsumer() = default;

	uint64_t getBaseType() const override { return ConsumerComponent::TYPE_ID; }
	uint64_t getInstanceType() const override { return TYPE_ID; }

	bool consumePowerAnyDirection() override { return true; }
	void setBlockPowerFace(FacingID blockFace) { mBlockedFace = blockFace; }

	bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) override;
	bool addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) override;

private:
	FacingID mBlockedFace = Facing::NOT_DEFINED;
};
