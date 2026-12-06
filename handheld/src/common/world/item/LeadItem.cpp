/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/LeadItem.h"

LeadItem::LeadItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
}

bool LeadItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(instance, entity, x, y, z, face, clickX, clickY, clickZ);
	return false;
}
