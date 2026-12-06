/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/BaseCircuitComponent.h"

class ProducerComponent : public BaseCircuitComponent {
public:
	static constexpr uint64_t TYPE_ID = 0x43535043ULL; // 'CPSC'

	ProducerComponent();

	uint64_t getBaseType() const override { return TYPE_ID; }
	uint64_t getInstanceType() const override { return TYPE_ID; }

	bool canSourcePower() override { return true; }
	bool canStopPower() override { return mStopPower; }
	void setStopPower(bool stop) override { mStopPower = stop; }

	void setStrength(int strength) override;
	void allowAttachments(bool allow) override { mAttachedAllowed = allow; }
	bool isAttachmentsAllowed() const { return mAttachedAllowed; }

	bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) override;
	bool evaluate(CircuitSystem& system, const BlockPos& pos) override;

protected:
	int mNextStrength = 0;
	bool mAttachedAllowed = false;
	bool mStopPower = false;
};
