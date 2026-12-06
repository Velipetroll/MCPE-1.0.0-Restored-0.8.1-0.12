/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/ExperiencePotionItem.h"

ExperiencePotionItem::ExperiencePotionItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(64);
}
