/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/HangingEntityItem.h"

HangingEntityItem::HangingEntityItem(const std::string& name, int id, EntityType type)
	: Item(name, static_cast<short>(id))
	, mEntityType(type) {
}
