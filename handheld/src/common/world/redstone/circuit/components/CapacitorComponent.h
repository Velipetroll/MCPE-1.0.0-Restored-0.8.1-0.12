/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/BaseCircuitComponent.h"

class CapacitorComponent : public BaseCircuitComponent {
public:
	static constexpr uint64_t TYPE_ID = 0x43534341ULL; // 'ACSC'

	CapacitorComponent() = default;

	uint64_t getBaseType() const override { return TYPE_ID; }
	uint64_t getInstanceType() const override { return TYPE_ID; }

	bool canConsumerPower() override { return true; }
	bool canSourcePower() override { return true; }

	void allowAttachments(bool allow) override { mAttachedAllowed = allow; }
	virtual FacingID getPoweroutDirection() const { return Facing::NOT_DEFINED; }

protected:
	bool mAttachedAllowed = false;
};
