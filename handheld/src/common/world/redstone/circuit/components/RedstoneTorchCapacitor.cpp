/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/RedstoneTorchCapacitor.h"
#include "world/redstone/circuit/components/PoweredBlockComponent.h"
#include "world/redstone/circuit/components/ProducerComponent.h"
#include "world/redstone/Redstone.h"

RedstoneTorchCapacitor::RedstoneTorchCapacitor() = default;

FacingID RedstoneTorchCapacitor::getPoweroutDirection() const {
	return Facing::UP;
}

int RedstoneTorchCapacitor::getStrength() const {
	return mState[0].mOn ? Redstone::SIGNAL_MAX : Redstone::SIGNAL_NONE;
}

bool RedstoneTorchCapacitor::isHalfPulse() {
	return mState[0].mHalfFrame;
}

void RedstoneTorchCapacitor::setOn(bool bOn, bool bLoading) {
	UNUSED_PARAMETER(bLoading);
	mState[0].mOn = bOn;
	mState[0].mHalfFrame = false;
	mState[0].mChanged = false;
	mState[1] = mState[0];
	mStrength = bOn ? Redstone::SIGNAL_MAX : Redstone::SIGNAL_NONE;
}

bool RedstoneTorchCapacitor::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (!info.mCurrent.mComponent) {
		return false;
	}
	if (mDirection < Facing::MAX) {
		const FacingID attachedDir = Facing::OPPOSITE_FACING[mDirection];
		if (info.mCurrent.mPos == info.mPower.mPos.relative(attachedDir)) {
			return false;
		}
	}
	bDirectlyPowered = true;
	return true;
}

bool RedstoneTorchCapacitor::addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (!info.mNearest.mComponent || mDirection >= Facing::MAX) {
		return false;
	}
	const FacingID attachedDir = Facing::OPPOSITE_FACING[mDirection];
	if (info.mNearest.mPos != info.mCurrent.mPos.relative(attachedDir)) {
		return false;
	}
	const uint64_t srcBase = info.mNearest.mComponent->getBaseType();
	if (srcBase == PoweredBlockComponent::TYPE_ID ||
	    srcBase == ProducerComponent::TYPE_ID ||
	    srcBase == CapacitorComponent::TYPE_ID) {
		trackPowerSource(info, dampening, bDirectlyPowered, info.mData);
	}
	return false;
}

void RedstoneTorchCapacitor::cacheValues(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(pos);
	const int inputStrength = calculateValue(system);
	bool nextOn = (inputStrength == Redstone::SIGNAL_NONE);

	if (mBurnoutTimer > 0) {
		--mBurnoutTimer;
		if (mBurnoutTimer == 0) {
			mSelfPowerCount = 0;
			mCanReigniteFromBurnout = true;
		}
	}

	if (mSelfPowerCount >= 16) {
		if (mBurnoutTimer == 0) {
			mBurnoutTimer = 60;
		}
		nextOn = false;
	} else if (nextOn != mState[0].mOn) {
		++mSelfPowerCount;
	} else if (mSelfPowerCount > 0 && mBurnoutTimer == 0) {
		--mSelfPowerCount;
	}

	mState[1].mOn = nextOn;
	mState[1].mChanged = (nextOn != mState[0].mOn);
	mState[1].mHalfFrame = mState[1].mChanged && mCanReigniteFromBurnout;
	mCanReigniteFromBurnout = false;
}

bool RedstoneTorchCapacitor::evaluate(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(system, pos);
	mState[0] = mState[1];
	mState[1].mChanged = false;
	mStrength = mState[0].mOn ? Redstone::SIGNAL_MAX : Redstone::SIGNAL_NONE;
	return mState[0].mChanged;
}
