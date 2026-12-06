/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/Facing.h"
#include "world/level/block/Block.h"
#include <json/json.h>

class Item;
class ItemInstance;
class Entity;
class BlockPos;
class Vec3;

class SeedItemComponent {
public:
	explicit SeedItemComponent(Item& owner)
		: mOwner(owner) {}

	bool init(Json::Value& data);
	bool useOn(ItemInstance& instance, Entity& entity, const BlockPos& pos, FacingID face, const Vec3& clickPos);

	BlockID getResultId() const { return mResult; }
	BlockID getTargetLandId() const { return mTargetLand; }

private:
	Item& mOwner;
	BlockID mResult = BlockID::AIR;
	BlockID mTargetLand = BlockID::AIR;
};
