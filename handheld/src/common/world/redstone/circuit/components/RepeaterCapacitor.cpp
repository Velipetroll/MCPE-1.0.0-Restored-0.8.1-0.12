/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/RepeaterCapacitor.h"
#include "world/redstone/circuit/components/ComparatorCapacitor.h"
#include "world/redstone/circuit/components/ProducerComponent.h"
#include "world/redstone/circuit/components/TransporterComponent.h"
#include "world/redstone/circuit/components/PoweredBlockComponent.h"
#include "world/redstone/circuit/components/ConsumerComponent.h"
#include "world/redstone/Redstone.h"
#include "util/Math.h"

RepeaterCapacitor::RepeaterCapacitor() = default;

FacingID RepeaterCapacitor::getPoweroutDirection() const {
	if (mDirection < Facing::MAX) {
		return Facing::OPPOSITE_FACING[mDirection];
	}
	return Facing::NOT_DEFINED;
}

void RepeaterCapacitor::setDelay(int delay) {
	mDelay = Math::clamp(delay, 0, 3);
	mInsertAt = mInsertAt % (mDelay + 1);
}

void RepeaterCapacitor::setStrength(int strength) {
	mStrength = strength;
	mPowered = (strength > Redstone::SIGNAL_NONE);
	mNextPower = mPowered;
	const States s = mPowered ? States::ON : States::OFF;
	for (int i = 0; i < 5; ++i) {
		mOnStates[i] = s;
	}
}

void RepeaterCapacitor::removeSource(const BlockPos& posSource, const BaseCircuitComponent* pComponent) {
	BaseCircuitComponent::removeSource(posSource, pComponent);
	mSideComponents.removeSource(posSource, pComponent);
}

bool RepeaterCapacitor::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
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

bool RepeaterCapacitor::addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (!info.mNearest.mComponent || mDirection >= Facing::MAX) {
		return false;
	}

	// Rear input (mDirection points toward input block behind repeater)
	if (info.mNearest.mPos == info.mCurrent.mPos.relative(mDirection)) {
		const uint64_t srcBase = info.mNearest.mComponent->getBaseType();
		if (srcBase == ProducerComponent::TYPE_ID ||
		    srcBase == CapacitorComponent::TYPE_ID ||
		    srcBase == TransporterComponent::TYPE_ID ||
		    srcBase == PoweredBlockComponent::TYPE_ID ||
		    (srcBase == ConsumerComponent::TYPE_ID && info.mNearest.mComponent->canSourcePower())) {
			trackPowerSource(info, dampening, bDirectlyPowered, info.mData);
		}
		return false;
	}

	// Lateral side input (lockable only by another Repeater or Comparator)
	const FacingID outDir = getPoweroutDirection();
	if (info.mNearest.mPos.y == info.mCurrent.mPos.y &&
	    info.mNearest.mPos != info.mCurrent.mPos.relative(outDir)) {
		const uint64_t instType = info.mNearest.mComponent->getInstanceType();
		if (instType == RepeaterCapacitor::TYPE_ID || instType == ComparatorCapacitor::TYPE_ID) {
			if (!info.mPower.mComponent) {
				return false;
			}
			for (auto& existing : mSideComponents) {
				if (existing.mComponent == info.mPower.mComponent && existing.mPos == info.mPower.mPos) {
					if (dampening < existing.mDampening) {
						existing.mDampening = dampening;
					}
					return false;
				}
			}
			CircuitComponentList::Item item;
			item.mComponent = info.mPower.mComponent;
			item.mPos = info.mPower.mPos;
			item.mDampening = dampening;
			item.mDirectlyPowered = bDirectlyPowered;
			mSideComponents.push_back(item);
		}
	}
	return false;
}

void RepeaterCapacitor::checkLock(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(system, pos);
	bool sideLocked = false;
	for (const auto& item : mSideComponents) {
		if (item.mComponent && !item.mComponent->isRemoved() &&
		    (item.mComponent->getStrength() - item.mDampening) > Redstone::SIGNAL_NONE) {
			sideLocked = true;
			break;
		}
	}
	const bool prevLocked = mLocked;
	mLocked = sideLocked;
	if (mLocked != prevLocked) {
		setNeedsUpdate(true);
	}
	if (mLocked) {
		const States lockedState = mPowered ? States::ON_LOCKED : States::OFF_LOCKED;
		for (int i = 0; i < 5; ++i) {
			mOnStates[i] = lockedState;
		}
	}
}

void RepeaterCapacitor::cacheValues(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(pos);
	if (mLocked) {
		return;
	}
	mNextPower = (calculateValue(system) > Redstone::SIGNAL_NONE);
}

void RepeaterCapacitor::delayPulse(States newState) {
	const int slots = mDelay + 1;
	mOnStates[mInsertAt] = newState;
	mInsertAt = (mInsertAt + 1) % slots;
	const States outState = mOnStates[mInsertAt];
	mPowered = (outState == States::ON || outState == States::ON_LOCKED);
}

void RepeaterCapacitor::extendPulse() {
	const int slots = mDelay + 1;
	for (int i = 0; i < slots; ++i) {
		mOnStates[i] = States::ON;
	}
	mPowered = true;
}

void RepeaterCapacitor::alternatePulse() {
	mPulse = !mPulse;
	mPowered = mPulse;
}

bool RepeaterCapacitor::evaluate(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(system, pos);
	const int oldStrength = mStrength;
	if (!mLocked) {
		const States nextState = mNextPower ? States::ON : States::OFF;
		delayPulse(nextState);
		mStrength = mPowered ? Redstone::SIGNAL_MAX : Redstone::SIGNAL_NONE;
	}
	return oldStrength != mStrength;
}
