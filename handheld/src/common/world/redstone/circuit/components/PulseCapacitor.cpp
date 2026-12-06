/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/PulseCapacitor.h"
#include "world/redstone/Redstone.h"

FacingID PulseCapacitor::getPoweroutDirection() const {
	if (mDirection < Facing::MAX) {
		return Facing::OPPOSITE_FACING[mDirection];
	}
	return Facing::NOT_DEFINED;
}

void PulseCapacitor::setStrength(int strength) {
	mNewPowered = (strength != Redstone::SIGNAL_NONE);
}

int PulseCapacitor::getStrength() const {
	return mPowered ? Redstone::SIGNAL_MAX : Redstone::SIGNAL_NONE;
}

bool PulseCapacitor::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	const FacingID outDir = getPoweroutDirection();
	if (outDir >= Facing::MAX || !info.mCurrent.mComponent) {
		return false;
	}
	if (info.mCurrent.mPos == info.mPower.mPos.relative(outDir)) {
		bDirectlyPowered = true;
		return true;
	}
	return false;
}

bool PulseCapacitor::addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph, info, dampening, bDirectlyPowered);
	return false;
}

bool PulseCapacitor::evaluate(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(system, pos);
	const bool changed = (mPowered != mNewPowered);
	mPowered = mNewPowered;
	mNewPowered = false;
	mStrength = mPowered ? Redstone::SIGNAL_MAX : Redstone::SIGNAL_NONE;
	return changed;
}
