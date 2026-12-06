/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/DaylightDetectorBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/block/DaylightDetectorBlock.h"

DaylightDetectorBlockEntity::DaylightDetectorBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::DaylightDetector, pos, "DaylightDetector") {
	mRendererId = TR_DEFAULT_RENDERER;
}

void DaylightDetectorBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	if ((mTickCount % 20) == 0) {
		const Block& block = region.getBlock(mPosition);
		if (const auto* detector = dynamic_cast<const DaylightDetectorBlock*>(&block)) {
			detector->updateSignalStrength(region, mPosition);
		}
	}
}
