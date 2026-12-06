/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/MobPlacerItem.h"
#include "world/entity/EntityTypes.h"

MonsterPlacerItem::MonsterPlacerItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setStackedByData(true);
}

bool MonsterPlacerItem::isLiquidClipItem(int auxValue) const {
	EntityType et = static_cast<EntityType>(auxValue);
	return et == EntityType::Squid || et == EntityType::Guardian || et == EntityType::ElderGuardian;
}
