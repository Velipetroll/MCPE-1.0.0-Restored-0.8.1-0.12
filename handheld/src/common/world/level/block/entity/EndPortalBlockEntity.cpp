/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/EndPortalBlockEntity.h"

EndPortalBlockEntity::EndPortalBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::EndPortal, pos, "EndPortal") {
	mRendererId = TR_DEFAULT_RENDERER;
}
