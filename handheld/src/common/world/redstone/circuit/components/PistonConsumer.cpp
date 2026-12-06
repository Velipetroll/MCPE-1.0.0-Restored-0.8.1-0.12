/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/PistonConsumer.h"

bool PistonConsumer::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph, info, bDirectlyPowered);
	return false;
}

bool PistonConsumer::addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) {
	if (mBlockedFace < Facing::MAX) {
		const FacingID frontFace = Facing::isHorizontal(mBlockedFace) ? Facing::OPPOSITE_FACING[mBlockedFace] : mBlockedFace;
		if (info.mNearest.mPos == info.mCurrent.mPos.relative(frontFace)) {
			return false;
		}
	}
	return ConsumerComponent::addSource(graph, info, dampening, bDirectlyPowered);
}
