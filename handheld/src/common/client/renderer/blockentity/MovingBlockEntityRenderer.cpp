/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/MovingBlockEntityRenderer.h"
#include "world/level/block/entity/MovingBlockEntity.h"
#include "world/level/block/Block.h"
#include "world/item/ItemInstance.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>

void MovingBlockEntityRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(destroyStage);
	auto& moving = static_cast<MovingBlockEntity&>(entity);
	const FullBlock& fb = moving.getBlock();
	if (fb.id == BlockID::AIR) {
		return;
	}

	Vec3 drawPos = moving.getDrawPos(region, partialTicks);
	Vec3 delta = drawPos - Vec3(moving.getPosition());

	glPushMatrix();
	glTranslatef(pos.x + delta.x + 0.5f, pos.y + delta.y + 0.5f, pos.z + delta.z + 0.5f);
	GuiComponent::drawBlock3DModel(ItemInstance(fb.id, 1, fb.data), 1.0f, false);
	glPopMatrix();
}
