/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"
#include "world/entity/EntityTypes.h"

class HangingEntityItem : public Item {
public:
	HangingEntityItem(const std::string& name, int id, EntityType type);
	EntityType getEntityType() const { return mEntityType; }

private:
	EntityType mEntityType = EntityType::Undefined;
};
