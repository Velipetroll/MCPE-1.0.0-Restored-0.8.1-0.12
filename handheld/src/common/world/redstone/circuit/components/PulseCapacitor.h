/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/CapacitorComponent.h"

class PulseCapacitor : public CapacitorComponent {
public:
	static constexpr uint64_t TYPE_ID = 0x4D435043ULL; // 'CPCM'

	PulseCapacitor() = default;

	uint64_t getBaseType() const override { return CapacitorComponent::TYPE_ID; }
	uint64_t getInstanceType() const override { return TYPE_ID; }

	FacingID getPoweroutDirection() const override;
	void setStrength(int strength) override;
	int getStrength() const override;

	bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) override;
	bool addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) override;
	bool evaluate(CircuitSystem& system, const BlockPos& pos) override;

private:
	bool mPowered = false;
	bool mNewPowered = false;
};
