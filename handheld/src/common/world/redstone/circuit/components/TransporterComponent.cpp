/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/TransporterComponent.h"
#include "world/redstone/circuit/components/ProducerComponent.h"
#include "world/redstone/circuit/components/CapacitorComponent.h"
#include "world/redstone/circuit/components/ConsumerComponent.h"
#include "world/redstone/circuit/components/PoweredBlockComponent.h"
#include "world/redstone/circuit/components/BaseRailTransporter.h"
#include "world/redstone/Redstone.h"

bool TransporterComponent::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (!info.mCurrent.mComponent) {
		return false;
	}
	bDirectlyPowered = false;
	const uint64_t dstBase = info.mCurrent.mComponent->getBaseType();
	return dstBase == TransporterComponent::TYPE_ID ||
	       dstBase == ConsumerComponent::TYPE_ID ||
	       dstBase == CapacitorComponent::TYPE_ID ||
	       dstBase == PoweredBlockComponent::TYPE_ID ||
	       dstBase == BaseRailTransporter::TYPE_ID;
}

bool TransporterComponent::addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (!info.mNearest.mComponent) {
		return false;
	}
	const uint64_t srcBase = info.mNearest.mComponent->getBaseType();
	int effectiveDampening = dampening;
	if (srcBase == TransporterComponent::TYPE_ID) {
		effectiveDampening += 1;
	} else if (srcBase == PoweredBlockComponent::TYPE_ID) {
		if (!bDirectlyPowered) {
			return false;
		}
	} else if (srcBase != ProducerComponent::TYPE_ID && srcBase != CapacitorComponent::TYPE_ID &&
	           !(srcBase == ConsumerComponent::TYPE_ID && info.mNearest.mComponent->canSourcePower() && bDirectlyPowered)) {
		return false;
	}

	if (effectiveDampening >= Redstone::SIGNAL_MAX) {
		return false;
	}

	bDirectlyPowered = false;
	if (!trackPowerSource(info, effectiveDampening, false, info.mData)) {
		return false;
	}
	dampening = effectiveDampening;
	return true;
}

void TransporterComponent::cacheValues(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(pos);
	mNextStrength = calculateValue(system);
}

bool TransporterComponent::evaluate(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(system, pos);
	const bool changed = (mStrength != mNextStrength);
	mStrength = mNextStrength;
	return changed;
}
