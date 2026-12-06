/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "CommonTypes.h"
#include "world/Facing.h"
#include "world/level/BlockPos.h"
#include <vector>

class BaseCircuitComponent;

class CircuitComponentList {
public:
	struct Item {
		BaseCircuitComponent* mComponent = nullptr;
		int mDampening = 0;
		BlockPos mPos;
		FacingID mDirection = Facing::NOT_DEFINED;
		bool mDirectlyPowered = false;
		int mData = 0;
	};

	void add(BaseCircuitComponent* pComponent, int dampening, const BlockPos& pos) {
		Item item;
		item.mComponent = pComponent;
		item.mDampening = dampening;
		item.mPos = pos;
		mComponents.push_back(item);
	}

	void push_back(const Item& item) {
		mComponents.push_back(item);
	}

	bool removeSource(const BlockPos& posSource, const BaseCircuitComponent* pComponent) {
		bool removed = false;
		for (auto it = mComponents.begin(); it != mComponents.end();) {
			if ((pComponent && it->mComponent == pComponent) || (!pComponent && it->mPos == posSource)) {
				it = mComponents.erase(it);
				removed = true;
			} else {
				++it;
			}
		}
		return removed;
	}

	size_t size() const { return mComponents.size(); }
	bool empty() const { return mComponents.empty(); }
	void clear() { mComponents.clear(); }

	std::vector<Item>::iterator begin() { return mComponents.begin(); }
	std::vector<Item>::iterator end() { return mComponents.end(); }
	std::vector<Item>::const_iterator begin() const { return mComponents.begin(); }
	std::vector<Item>::const_iterator end() const { return mComponents.end(); }

	Item& operator[](size_t index) { return mComponents[index]; }
	const Item& operator[](size_t index) const { return mComponents[index]; }

	std::vector<Item> mComponents;
};
