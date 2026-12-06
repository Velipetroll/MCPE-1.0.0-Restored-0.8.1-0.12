/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/ConsumerComponent.h"
#include "world/redstone/circuit/components/ProducerComponent.h"
#include "world/redstone/circuit/components/CapacitorComponent.h"
#include "world/redstone/circuit/components/TransporterComponent.h"
#include "world/redstone/circuit/components/PoweredBlockComponent.h"
#include "world/redstone/Redstone.h"
#include <algorithm>

ConsumerComponent::ConsumerComponent() = default;

bool ConsumerComponent::addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (!info.mNearest.mComponent) {
		return false;
	}
	const uint64_t nearestBase = info.mNearest.mComponent->getBaseType();
	const bool validNearest =
		nearestBase == ProducerComponent::TYPE_ID ||
		nearestBase == CapacitorComponent::TYPE_ID ||
		nearestBase == TransporterComponent::TYPE_ID ||
		nearestBase == PoweredBlockComponent::TYPE_ID ||
		(nearestBase == ConsumerComponent::TYPE_ID && info.mNearest.mComponent->canSourcePower());
	if (!validNearest) {
		return false;
	}
	if (info.mNearest.mComponent->isHalfPulse() && !mAcceptHalfPulse) {
		return false;
	}
	if (!trackPowerSource(info, dampening, bDirectlyPowered, info.mData)) {
		return false;
	}
	return mPropagatePower;
}

bool ConsumerComponent::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph, info, bDirectlyPowered);
	return mPropagatePower;
}

bool ConsumerComponent::evaluate(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(system, pos);
	const int oldStrength = mStrength;
	int maxStrength = Redstone::SIGNAL_NONE;
	bool hasDirect = false;

	for (const auto& item : mSources) {
		if (!item.mComponent || item.mComponent->isRemoved()) {
			continue;
		}
		if (!mAcceptHalfPulse && item.mComponent->isHalfPulse()) {
			continue;
		}
		const int val = std::max(Redstone::SIGNAL_NONE, item.mComponent->getStrength() - item.mDampening);
		if (val > maxStrength) {
			maxStrength = val;
			hasDirect = item.mDirectlyPowered;
		} else if (val == maxStrength && val > 0 && item.mDirectlyPowered) {
			hasDirect = true;
		}
	}

	mStrength = std::min(Redstone::SIGNAL_MAX, maxStrength);
	mSecondaryPowered = (mStrength > 0 && !hasDirect);
	return oldStrength != mStrength;
}
