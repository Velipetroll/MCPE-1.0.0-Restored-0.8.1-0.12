/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/MapItem.h"

MapItem::MapItem()
	: Item("map", 102) {
	setStackedByData(true);
}
