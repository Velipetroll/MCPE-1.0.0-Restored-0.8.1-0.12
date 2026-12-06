/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/StructureBlockRenderer.h"
#include "world/level/block/entity/StructureBlockEntity.h"
#include <glad/glad.h>

void StructureBlockRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(region);
	UNUSED_PARAMETER(partialTicks);
	UNUSED_PARAMETER(destroyStage);
	auto& sb = static_cast<StructureBlockEntity&>(entity);
	if (!sb.getShowBoundingBox()) {
		return;
	}

	const BlockPos& off = sb.getStructureOffset();
	const BlockPos& sz = sb.getStructureSize();
	if (sz.x <= 0 || sz.y <= 0 || sz.z <= 0) {
		return;
	}

	float x0 = pos.x + static_cast<float>(off.x);
	float y0 = pos.y + static_cast<float>(off.y);
	float z0 = pos.z + static_cast<float>(off.z);
	float x1 = x0 + static_cast<float>(sz.x);
	float y1 = y0 + static_cast<float>(sz.y);
	float z1 = z0 + static_cast<float>(sz.z);

	glPushMatrix();
	glDisable(GL_TEXTURE_2D);
	glColor4f(0.95f, 0.95f, 0.95f, 1.0f);
	glBegin(GL_LINES);
	// Bottom rectangle
	glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0);
	glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1);
	glVertex3f(x1, y0, z1); glVertex3f(x0, y0, z1);
	glVertex3f(x0, y0, z1); glVertex3f(x0, y0, z0);
	// Top rectangle
	glVertex3f(x0, y1, z0); glVertex3f(x1, y1, z0);
	glVertex3f(x1, y1, z0); glVertex3f(x1, y1, z1);
	glVertex3f(x1, y1, z1); glVertex3f(x0, y1, z1);
	glVertex3f(x0, y1, z1); glVertex3f(x0, y1, z0);
	// Vertical edges
	glVertex3f(x0, y0, z0); glVertex3f(x0, y1, z0);
	glVertex3f(x1, y0, z0); glVertex3f(x1, y1, z0);
	glVertex3f(x1, y0, z1); glVertex3f(x1, y1, z1);
	glVertex3f(x0, y0, z1); glVertex3f(x0, y1, z1);
	glEnd();
	glEnable(GL_TEXTURE_2D);
	glPopMatrix();
}
