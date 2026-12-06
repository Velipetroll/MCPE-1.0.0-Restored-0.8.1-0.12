/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/BaseRailTransporter.h"
#include "world/redstone/circuit/components/ProducerComponent.h"
#include "world/redstone/circuit/components/CapacitorComponent.h"
#include "world/redstone/circuit/components/PoweredBlockComponent.h"
#include "world/redstone/circuit/components/TransporterComponent.h"
#include "world/redstone/Redstone.h"

bool BaseRailTransporter::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph, bDirectlyPowered);
	if (!info.mCurrent.mComponent || info.mCurrent.mComponent->getInstanceType() != BaseRailTransporter::TYPE_ID) {
		return false;
	}
	const auto* other = static_cast<const BaseRailTransporter*>(info.mCurrent.mComponent);
	return other->mRailType == mRailType;
}

bool BaseRailTransporter::addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph);
	if (!info.mNearest.mComponent) {
		return false;
	}
	const uint64_t srcType = info.mNearest.mComponent->getBaseType();
	int railDepth = 0;

	if (srcType == BaseRailTransporter::TYPE_ID) {
		const auto* other = static_cast<const BaseRailTransporter*>(info.mNearest.mComponent);
		if (other->mRailType != mRailType) {
			return false;
		}
		railDepth = info.mData + 1;
	} else if (srcType == ProducerComponent::TYPE_ID ||
	           srcType == CapacitorComponent::TYPE_ID ||
	           srcType == PoweredBlockComponent::TYPE_ID ||
	           srcType == TransporterComponent::TYPE_ID) {
		railDepth = 0;
	} else {
		return false;
	}

	// MCPE 1.0.2.1 (0x00dc82c6): cmp r1, #9 -> origin rail (0) + 8 additional rails = 9 blocks
	if (railDepth >= 9) {
		return false;
	}

	bDirectlyPowered = false;
	if (!trackPowerSource(info, dampening, false, railDepth)) {
		return false;
	}
	return true;
}

bool BaseRailTransporter::evaluate(CircuitSystem& system, const BlockPos& pos) {
	UNUSED_PARAMETER(system, pos);
	const int oldStrength = mStrength;
	bool active = false;
	for (const auto& item : mSources) {
		if (!item.mComponent || item.mComponent->isRemoved()) {
			continue;
		}
		if (item.mComponent->getStrength() > item.mDampening) {
			active = true;
			break;
		}
	}
	mStrength = active ? Redstone::SIGNAL_MAX : Redstone::SIGNAL_NONE;
	return oldStrength != mStrength;
}
