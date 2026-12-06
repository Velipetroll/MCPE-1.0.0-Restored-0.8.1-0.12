/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/ChalkboardRenderer.h"
#include "world/level/block/entity/ChalkboardBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/Direction.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>

void ChalkboardRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(partialTicks);
	UNUSED_PARAMETER(destroyStage);
	auto& board = static_cast<ChalkboardBlockEntity&>(entity);
	if (!board.isBaseChalkboard()) {
		return;
	}

	float w = 1.0f;
	float h = 0.75f;
	float yOff = 0.25f;
	if (board.getChalkboardSize() == ChalkboardSize::TwobyOne) {
		w = 2.0f;
		h = 1.0f;
		yOff = 0.0f;
	} else if (board.getChalkboardSize() == ChalkboardSize::ThreebyTwo) {
		w = 3.0f;
		h = 2.0f;
		yOff = 0.0f;
	}

	int dir = region.getData(board.getPosition()) & 0x03;
	float rotDeg = 0.0f;
	switch (dir) {
	case Direction::SOUTH: rotDeg = 0.0f; break;
	case Direction::WEST:  rotDeg = 90.0f; break;
	case Direction::NORTH: rotDeg = 180.0f; break;
	case Direction::EAST:  rotDeg = -90.0f; break;
	default: break;
	}

	glPushMatrix();
	glDisable(GL_TEXTURE_2D);
	glTranslatef(pos.x + 0.5f, pos.y + yOff, pos.z + 0.5f);
	glRotatef(rotDeg, 0.0f, 1.0f, 0.0f);
	float lr = 1.0f, lg = 1.0f, lb = 1.0f;
	getWorldLightRGB(region, board.getPosition(), lr, lg, lb);
	// Dark slate backing + wood frame tint
	drawColoredBox(-0.5f, 0.0f, -0.49f, w - 0.5f, h, -0.38f, 0.14f * lr, 0.16f * lg, 0.14f * lb, 1.0f);
	glEnable(GL_TEXTURE_2D);
	glPopMatrix();
}
