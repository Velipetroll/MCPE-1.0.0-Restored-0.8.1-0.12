/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/EnchantingTableRenderer.h"
#include "world/level/block/entity/EnchantingTableEntity.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>
#include <cmath>

void EnchantingTableRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(destroyStage);
	auto& table = static_cast<EnchantingTableEntity&>(entity);

	if (!GuiComponent::bindTexture("textures/entity/enchanting_table_book.png")) {
		return;
	}

	constexpr float kPi = 3.14159265f;
	float time = static_cast<float>(table.mTime) + partialTicks;
	float rotDiff = table.mRot - table.mORot;
	while (rotDiff >= kPi) rotDiff -= kPi * 2.0f;
	while (rotDiff < -kPi) rotDiff += kPi * 2.0f;
	float rot = table.mORot + rotDiff * partialTicks;

	float open = table.mOOpen + (table.mOpen - table.mOOpen) * partialTicks;
	float bob = 0.75f + 0.1f + std::sin(time * 0.1f) * 0.01f;

	const float s = 1.0f / 16.0f;
	glPushMatrix();
	glEnable(GL_TEXTURE_2D);
	applyWorldLight(region, table.getPosition().above());
	glTranslatef(pos.x + 0.5f, pos.y + bob, pos.z + 0.5f);
	glRotatef(-rot * (180.0f / kPi), 0.0f, 1.0f, 0.0f);
	glRotatef(80.0f, 0.0f, 0.0f, 1.0f);

	float coverAngle = (1.1f - open) * 75.0f;
	// Left cover & pages
	glPushMatrix();
	glRotatef(-coverAngle, 0.0f, 1.0f, 0.0f);
	drawTexturedBox(-6.0f * s, -5.0f * s, -0.5f * s, 0.0f, 5.0f * s, 0.5f * s, 0, 0, 6, 10, 1, 64.0f, 32.0f);
	glPopMatrix();

	// Right cover & pages
	glPushMatrix();
	glRotatef(coverAngle, 0.0f, 1.0f, 0.0f);
	drawTexturedBox(0.0f, -5.0f * s, -0.5f * s, 6.0f * s, 5.0f * s, 0.5f * s, 16, 0, 6, 10, 1, 64.0f, 32.0f);
	glPopMatrix();

	// Spine
	drawTexturedBox(-1.0f * s, -5.0f * s, -0.5f * s, 1.0f * s, 5.0f * s, 0.5f * s, 12, 0, 2, 10, 1, 64.0f, 32.0f);

	glPopMatrix();
}
