/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/SaplingBlockItem.h"
#include "world/level/block/Block.h"

SaplingBlockItem::SaplingBlockItem(const std::string& name, int id)
	: AuxDataBlockItem(name, id, Block::mSapling) {
}
