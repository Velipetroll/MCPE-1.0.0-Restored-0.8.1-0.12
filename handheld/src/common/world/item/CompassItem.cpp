/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/CompassItem.h"

CompassItem::CompassItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	m_animatesInToolbar = true;
	m_frameCount = 32;
}
