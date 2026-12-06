/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/PoweredBlockComponent.h"
#include "world/redstone/circuit/components/ProducerComponent.h"
#include "world/redstone/circuit/components/CapacitorComponent.h"
#include "world/redstone/circuit/components/TransporterComponent.h"
#include "world/redstone/circuit/components/ConsumerComponent.h"
#include "world/redstone/circuit/components/BaseRailTransporter.h"

PoweredBlockComponent::PoweredBlockComponent(unsigned char allowAsPowerSource)
	: mPromotedToProducer(allowAsPowerSource != 0) {
}

bool PoweredBlockComponent::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (!info.mCurrent.mComponent) {
		return false;
	}
	const uint64_t dstBase = info.mCurrent.mComponent->getBaseType();
	if (dstBase == PoweredBlockComponent::TYPE_ID) {
		return false;
	}
	if (dstBase == TransporterComponent::TYPE_ID) {
		return bDirectlyPowered;
	}
	return dstBase == ConsumerComponent::TYPE_ID ||
	       dstBase == CapacitorComponent::TYPE_ID ||
	       dstBase == BaseRailTransporter::TYPE_ID;
}

bool PoweredBlockComponent::addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (!info.mNearest.mComponent) {
		return false;
	}
	const uint64_t srcBase = info.mNearest.mComponent->getBaseType();
	if (srcBase == TransporterComponent::TYPE_ID) {
		bDirectlyPowered = false;
	} else if (srcBase == ProducerComponent::TYPE_ID || srcBase == CapacitorComponent::TYPE_ID) {
		bDirectlyPowered = true;
	} else if (srcBase == ConsumerComponent::TYPE_ID && info.mNearest.mComponent->canSourcePower()) {
		bDirectlyPowered = false;
	} else {
		return false;
	}
	return trackPowerSource(info, dampening, bDirectlyPowered, info.mData);
}

bool PoweredBlockComponent::evaluate(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(system, pos);
	return false;
}
