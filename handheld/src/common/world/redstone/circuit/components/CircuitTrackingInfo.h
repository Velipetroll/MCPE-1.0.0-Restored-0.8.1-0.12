/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "CommonTypes.h"
#include "world/Facing.h"
#include "world/level/BlockPos.h"
#include <cstdint>

class BaseCircuitComponent;

class CircuitTrackingInfo {
public:
	struct Entry {
		BaseCircuitComponent* mComponent = nullptr;
		BlockPos mPos;
		FacingID mDirection = Facing::NOT_DEFINED;
		uint64_t mTypeID = 0;

		Entry() = default;
		Entry(BaseCircuitComponent* component, const BlockPos& pos, FacingID direction, uint64_t typeId)
			: mComponent(component)
			, mPos(pos)
			, mDirection(direction)
			, mTypeID(typeId) {}
	};

	CircuitTrackingInfo() = default;
	CircuitTrackingInfo(BaseCircuitComponent* component, const BlockPos& pos, int dampening);

	Entry mCurrent;
	Entry mPower;
	Entry mNearest;
	Entry m2ndNearest;
	int mDampening = 0;
	bool mDirectlyPowered = false;
	int mData = 0;
};
