/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/ProducerComponent.h"

ProducerComponent::ProducerComponent() = default;

void ProducerComponent::setStrength(int strength) {
	mNextStrength = strength;
	if (isFirstTime()) {
		mStrength = strength;
	}
}

bool ProducerComponent::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (info.mCurrent.mTypeID == BaseCircuitComponent::TYPE_BASE) {
		return false;
	}
	if (mAttachedAllowed) {
		return true;
	}
	if (mDirection < Facing::MAX && info.mCurrent.mPos == info.mPower.mPos.relative(mDirection)) {
		return false;
	}
	bDirectlyPowered = false;
	return true;
}

bool ProducerComponent::evaluate(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(system, pos);
	bool changed = (mStrength != mNextStrength);
	mStrength = mNextStrength;
	return changed;
}
