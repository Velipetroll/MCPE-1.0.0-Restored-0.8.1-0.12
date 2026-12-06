/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/redstone/circuit/components/BaseCircuitComponent.h"
#include "world/redstone/Redstone.h"
#include <algorithm>

CircuitTrackingInfo::CircuitTrackingInfo(BaseCircuitComponent* component, const BlockPos& pos, int dampening)
	: mCurrent(component, pos, component ? component->getDirection() : Facing::NOT_DEFINED, component ? component->getInstanceType() : 0)
	, mPower(component, pos, component ? component->getDirection() : Facing::NOT_DEFINED, component ? component->getInstanceType() : 0)
	, mNearest(component, pos, component ? component->getDirection() : Facing::NOT_DEFINED, component ? component->getInstanceType() : 0)
	, m2ndNearest(component, pos, component ? component->getDirection() : Facing::NOT_DEFINED, component ? component->getInstanceType() : 0)
	, mDampening(dampening) {
}

BaseCircuitComponent::BaseCircuitComponent() = default;

void BaseCircuitComponent::removeSource(const BlockPos& posSource, const BaseCircuitComponent* pComponent) {
	mSources.removeSource(posSource, pComponent);
}

bool BaseCircuitComponent::addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph, info, dampening, bDirectlyPowered);
	return false;
}

bool BaseCircuitComponent::allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) {
	UNUSED_PARAMETER(graph, info, bDirectlyPowered);
	return true;
}

bool BaseCircuitComponent::hasSource(BaseCircuitComponent& source) {
	if (mSources.empty()) {
		return false;
	}
	for (const auto& item : mSources) {
		if (item.mComponent == &source) {
			return true;
		}
	}
	for (const auto& item : mSources) {
		if (item.mComponent && item.mComponent->hasChildrenSource() && item.mComponent->hasSource(source)) {
			return true;
		}
	}
	return false;
}

int BaseCircuitComponent::calculateValue(CircuitSystem& system) {
	UNUSED_PARAMETER(system);
	int maxVal = Redstone::SIGNAL_NONE;
	for (const auto& item : mSources) {
		if (!item.mComponent || item.mComponent->isRemoved()) {
			continue;
		}
		int val = item.mComponent->getStrength() - item.mDampening;
		if (val > maxVal) {
			maxVal = val;
		}
	}
	return std::min(Redstone::SIGNAL_MAX, std::max(Redstone::SIGNAL_NONE, maxVal));
}

bool BaseCircuitComponent::trackPowerSource(const CircuitTrackingInfo& info, int dampening, bool directlyPowered, int data) {
	if (!info.mPower.mComponent) {
		return false;
	}
	for (auto& existing : mSources) {
		if (existing.mComponent == info.mPower.mComponent && existing.mPos == info.mPower.mPos) {
			bool improved = false;
			if (dampening < existing.mDampening) {
				existing.mDampening = dampening;
				improved = true;
			}
			if (directlyPowered && !existing.mDirectlyPowered) {
				existing.mDirectlyPowered = true;
				improved = true;
			}
			if (data != existing.mData) {
				existing.mData = data;
			}
			return improved;
		}
	}

	CircuitComponentList::Item item;
	item.mComponent = info.mPower.mComponent;
	item.mPos = info.mPower.mPos;
	item.mDirection = info.mNearest.mDirection;
	item.mDampening = dampening;
	item.mDirectlyPowered = directlyPowered;
	item.mData = data;
	mSources.push_back(item);
	return true;
}

bool BaseCircuitComponent::trackPowerSourceDuplicates(const CircuitTrackingInfo& info, int dampening, bool directlyPowered) {
	if (!info.mPower.mComponent) {
		return false;
	}
	for (auto& existing : mSources) {
		if (existing.mComponent == info.mPower.mComponent && existing.mPos == info.mPower.mPos &&
		    existing.mDampening == dampening && existing.mDirectlyPowered == directlyPowered) {
			return false;
		}
	}
	CircuitComponentList::Item item;
	item.mComponent = info.mPower.mComponent;
	item.mPos = info.mPower.mPos;
	item.mDirection = info.mNearest.mDirection;
	item.mDampening = dampening;
	item.mDirectlyPowered = directlyPowered;
	item.mData = info.mData;
	mSources.push_back(item);
	return true;
}

bool BaseCircuitComponent::hasDirectPower() {
	for (const auto& item : mSources) {
		if (item.mDirectlyPowered && item.mComponent && !item.mComponent->isRemoved() &&
		    (item.mComponent->getStrength() - item.mDampening) > Redstone::SIGNAL_NONE) {
			return true;
		}
	}
	return false;
}
