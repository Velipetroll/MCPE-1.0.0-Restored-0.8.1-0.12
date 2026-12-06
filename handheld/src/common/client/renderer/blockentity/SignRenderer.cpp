/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/SignRenderer.h"
#include "world/level/block/entity/SignBlockEntity.h"
#include "world/level/block/Block.h"
#include "world/level/BlockSource.h"
#include "world/Facing.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>

void SignRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(partialTicks);
	UNUSED_PARAMETER(destroyStage);
	auto& sign = static_cast<SignBlockEntity&>(entity);

	if (!GuiComponent::bindTexture("textures/entity/sign.png")) {
		return;
	}

	const FullBlock fb = region.getBlockAndData(sign.getPosition());
	const bool isStanding = !(Block::mWallSign && fb.id == Block::mWallSign->mID);
	const float ps = (1.0f / 16.0f) * (2.0f / 3.0f);

	glPushMatrix();
	glEnable(GL_TEXTURE_2D);
	applyWorldLight(region, sign.getPosition());
	glTranslatef(pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.5f);

	if (isStanding) {
		float rotDeg = -static_cast<float>((fb.data & 0x0F) * 360) / 16.0f;
		glRotatef(rotDeg, 0.0f, 1.0f, 0.0f);
		// Board: 24x12x2 (tex 64x32), y_up [+2..+14] scaled by 2/3
		drawTexturedBox(-12.0f * ps, 2.0f * ps, -1.0f * ps,
		                12.0f * ps, 14.0f * ps, 1.0f * ps,
		                0, 0, 24, 12, 2, 64.0f, 32.0f);
		// Post: 2x14x2, y_up [-12..+2] scaled by 2/3
		drawTexturedBox(-1.0f * ps, -12.0f * ps, -1.0f * ps,
		                1.0f * ps, 2.0f * ps, 1.0f * ps,
		                0, 14, 2, 14, 2, 64.0f, 32.0f);
	} else {
		float rotDeg = 0.0f;
		if (fb.data == Facing::NORTH) rotDeg = 180.0f;
		else if (fb.data == Facing::WEST) rotDeg = -90.0f;
		else if (fb.data == Facing::EAST) rotDeg = 90.0f;
		glRotatef(rotDeg, 0.0f, 1.0f, 0.0f);
		glTranslatef(0.0f, -0.3125f, -0.4375f);
		drawTexturedBox(-12.0f * ps, 2.0f * ps, -1.0f * ps,
		                12.0f * ps, 14.0f * ps, 1.0f * ps,
		                0, 0, 24, 12, 2, 64.0f, 32.0f);
	}

	glPopMatrix();
}
