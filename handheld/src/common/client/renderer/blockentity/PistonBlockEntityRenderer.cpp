/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/PistonBlockEntityRenderer.h"
#include "world/level/block/entity/PistonBlockEntity.h"
#include "world/level/block/PistonBlock.h"
#include "world/level/BlockSource.h"
#include "world/Facing.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>

void PistonBlockEntityRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(destroyStage);
	auto& piston = static_cast<PistonBlockEntity&>(entity);
	float progress = piston.getProgress(partialTicks);

	const char* tex = piston.isSticky()
		? "textures/entity/pistonarm/pistonArmSticky.png"
		: "textures/entity/pistonarm/pistonArm.png";
	if (!GuiComponent::bindTexture(tex)) {
		return;
	}

	FacingID facing = PistonBlock::getFacing(region.getData(piston.getPosition()));
	const BlockPos& dir = PistonBlock::getFacingDir(facing);
	const float s = 1.0f / 16.0f;

	glPushMatrix();
	glEnable(GL_TEXTURE_2D);
	{
		float lr = 1.0f, lg = 1.0f, lb = 1.0f;
		float fr = 1.0f, fg = 1.0f, fb = 1.0f;
		getWorldLightRGB(region, piston.getPosition(), lr, lg, lb);
		getWorldLightRGB(region, piston.getPosition() + dir, fr, fg, fb);
		lr = std::max(lr, fr);
		lg = std::max(lg, fg);
		lb = std::max(lb, fb);
		setCurrentLight(lr, lg, lb);
		glColor4f(lr, lg, lb, 1.0f);
	}
	glTranslatef(pos.x + 0.5f + static_cast<float>(dir.x) * progress,
	             pos.y + 0.5f + static_cast<float>(dir.y) * progress,
	             pos.z + 0.5f + static_cast<float>(dir.z) * progress);

	// Align local +Y (head face) with dir = PistonBlock::getFacingDir(facing)
	if (dir.y < 0) {
		glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
	} else if (dir.z > 0) {
		glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
	} else if (dir.z < 0) {
		glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
	} else if (dir.x > 0) {
		glRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
	} else if (dir.x < 0) {
		glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
	}

	// Head plate (16x4x16) flush at +Y front [12/16..16/16] when progress == 0
	drawTexturedBox(-8.0f * s, 4.0f * s, -8.0f * s, 8.0f * s, 8.0f * s, 8.0f * s, 0, 0, 16, 4, 16, 128.0f, 32.0f);
	// Shaft (4x12x4) behind head when extending/extended
	if (progress > 0.01f) {
		drawTexturedBox(-2.0f * s, -8.0f * s, -2.0f * s, 2.0f * s, 4.0f * s, 2.0f * s, 64, 12, 4, 12, 4, 128.0f, 32.0f);
	}

	glPopMatrix();
}
