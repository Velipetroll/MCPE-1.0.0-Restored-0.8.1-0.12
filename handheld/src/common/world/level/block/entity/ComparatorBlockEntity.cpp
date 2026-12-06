/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/ComparatorBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/level/dimension/Dimension.h"
#include "world/level/block/Block.h"
#include "world/redstone/circuit/CircuitSystem.h"
#include "world/redstone/circuit/components/ComparatorCapacitor.h"
#include "world/Direction.h"
#include "world/Facing.h"
#include "nbt/CompoundTag.h"

ComparatorBlockEntity::ComparatorBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::Comparator, pos, "Comparator") {
	mRendererId = TR_DEFAULT_RENDERER;
}

void ComparatorBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	mOutputSignal = tag.getInt("OutputSignal");
}

bool ComparatorBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	tag.putInt("OutputSignal", mOutputSignal);
	return true;
}

void ComparatorBlockEntity::setOutputSignal(int signal) {
	mOutputSignal = signal;
}

void ComparatorBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	if (region.getLevel().isClientSide()) {
		return;
	}

	auto& circuit = region.getDimension().getCircuitSystem();
	auto* component = circuit.getComponent<ComparatorCapacitor>(mPosition);
	if (!component) {
		return;
	}

	const FullBlock fb = region.getBlockAndData(mPosition);
	const Block* selfBlock = Block::mBlocks[fb.id];
	if (!selfBlock) {
		return;
	}
	int dirIdx = selfBlock->getBlockState(BlockState::Direction).get<int>(fb.data) & 3;
	FacingID rearFace = Direction::DIRECTION_FACING[dirIdx];
	BlockPos rearPos = mPosition.neighbor(rearFace);

	const Block& rearBlock = region.getBlock(rearPos);
	int analogStrength = -1;
	if (rearBlock.hasComparatorSignal()) {
		analogStrength = rearBlock.getComparatorSignal(region, rearPos, rearFace, region.getData(rearPos));
	} else if (region.isSolidBlockingBlock(rearPos)) {
		BlockPos behindPos = rearPos.neighbor(rearFace);
		const Block& behindBlock = region.getBlock(behindPos);
		if (behindBlock.hasComparatorSignal()) {
			analogStrength = behindBlock.getComparatorSignal(region, behindPos, rearFace, region.getData(behindPos));
		}
	}

	if (analogStrength >= 0) {
		component->setAnalogStrength(analogStrength, rearFace);
	} else {
		component->clearAnalogStrength(rearFace);
	}
}
