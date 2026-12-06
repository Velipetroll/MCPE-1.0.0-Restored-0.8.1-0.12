/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/ComparatorCapacitor.h"
#include "world/redstone/circuit/components/ProducerComponent.h"
#include "world/redstone/circuit/components/TransporterComponent.h"
#include "world/redstone/circuit/components/PoweredBlockComponent.h"
#include "world/redstone/circuit/components/ConsumerComponent.h"
#include "world/redstone/Redstone.h"
#include <algorithm>

FacingID ComparatorCapacitor::getPoweroutDirection() const {
	if (mDirection < Facing::MAX) {
		return Facing::OPPOSITE_FACING[mDirection];
	}
	return Facing::NOT_DEFINED;
}

void ComparatorCapacitor::setAnalogStrength(int strength, FacingID dir) {
	if (dir == mDirection) {
		mRearAnalogStrength = strength;
	} else if (mDirection < Facing::MAX) {
		const FacingID rightDir = Facing::getClockWise(mDirection);
		if (dir == rightDir) {
			mSideAnalogStrengthRight = strength;
		} else {
			mSideAnalogStrengthLeft = strength;
		}
	}
}

void ComparatorCapacitor::clearAnalogStrength(FacingID dir) {
	setAnalogStrength(-1, dir);
}

void ComparatorCapacitor::removeSource(const BlockPos& posSource, const BaseCircuitComponent* pComponent) {
	BaseCircuitComponent::removeSource(posSource, pComponent);
	mSideComponents.removeSource(posSource, pComponent);
}

bool ComparatorCapacitor::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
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

bool ComparatorCapacitor::addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (!info.mNearest.mComponent || mDirection >= Facing::MAX) {
		return false;
	}

	// Rear input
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

	// Side inputs (wire, producer, or capacitor)
	const FacingID outDir = getPoweroutDirection();
	if (info.mNearest.mPos.y == info.mCurrent.mPos.y &&
	    info.mNearest.mPos != info.mCurrent.mPos.relative(outDir)) {
		const uint64_t srcBase = info.mNearest.mComponent->getBaseType();
		if (srcBase == TransporterComponent::TYPE_ID ||
		    srcBase == ProducerComponent::TYPE_ID ||
		    srcBase == CapacitorComponent::TYPE_ID) {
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

void ComparatorCapacitor::cacheValues(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(pos);
	mRearStrength = calculateValue(system);

	int maxSide = Redstone::SIGNAL_NONE;
	for (const auto& item : mSideComponents) {
		if (!item.mComponent || item.mComponent->isRemoved()) {
			continue;
		}
		const int val = std::max(Redstone::SIGNAL_NONE, item.mComponent->getStrength() - item.mDampening);
		if (val > maxSide) {
			maxSide = val;
		}
	}
	mSideStrengths = std::min(Redstone::SIGNAL_MAX, maxSide);
}

bool ComparatorCapacitor::evaluate(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(system, pos);
	mOldStrength = mStrength;

	const int rear = (mRearAnalogStrength != -1) ? mRearAnalogStrength : mRearStrength;
	const int side = std::max(mSideStrengths, std::max(mSideAnalogStrengthRight, mSideAnalogStrengthLeft));

	if (mMode == Mode::SUBTRACT_MODE) {
		mStrength = std::max(Redstone::SIGNAL_NONE, rear - side);
	} else {
		mStrength = (side > rear) ? Redstone::SIGNAL_NONE : rear;
	}
	mStrength = std::min(Redstone::SIGNAL_MAX, std::max(Redstone::SIGNAL_NONE, mStrength));
	return mStrength != mOldStrength;
}
