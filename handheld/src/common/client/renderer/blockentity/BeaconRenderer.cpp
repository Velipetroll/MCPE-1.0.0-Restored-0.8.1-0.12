/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/BeaconRenderer.h"
#include "world/level/block/entity/BeaconBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>
#include <cmath>

void BeaconRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(region);
	UNUSED_PARAMETER(entity);
	UNUSED_PARAMETER(pos);
	UNUSED_PARAMETER(partialTicks);
	UNUSED_PARAMETER(destroyStage);
}

void BeaconRenderer::renderAlpha(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks) {
	auto& beacon = static_cast<BeaconBlockEntity&>(entity);
	if (beacon.getLevels() <= 0 || beacon.getBeamSections().empty()) {
		return;
	}
	if (!GuiComponent::bindTexture("textures/entity/beacon_beam.png")) {
		return;
	}

	float time = static_cast<float>(region.getLevel().getTime() % 24000) + partialTicks;
	float vOffset = -std::fmod(time * 0.025f, 1.0f);
	float angle = std::fmod(time * 2.25f, 360.0f);

	const float beamHeight = static_cast<float>(256 - beacon.getPosition().y);
	const float r = 0.2f;

	glPushMatrix();
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_CULL_FACE);

	glTranslatef(pos.x + 0.5f, pos.y + 0.75f, pos.z + 0.5f);
	glRotatef(angle, 0.0f, 1.0f, 0.0f);

	const auto& sec = beacon.getBeamSections().front();
	glColor4f(sec.color.r, sec.color.g, sec.color.b, 0.85f);

	const float vMax = vOffset + beamHeight;
	glBegin(GL_QUADS);
	glTexCoord2f(0.0f, vOffset); glVertex3f(-r, 0.0f, -r);
	glTexCoord2f(1.0f, vOffset); glVertex3f( r, 0.0f, -r);
	glTexCoord2f(1.0f, vMax);    glVertex3f( r, beamHeight, -r);
	glTexCoord2f(0.0f, vMax);    glVertex3f(-r, beamHeight, -r);

	glTexCoord2f(0.0f, vOffset); glVertex3f( r, 0.0f, -r);
	glTexCoord2f(1.0f, vOffset); glVertex3f( r, 0.0f,  r);
	glTexCoord2f(1.0f, vMax);    glVertex3f( r, beamHeight,  r);
	glTexCoord2f(0.0f, vMax);    glVertex3f( r, beamHeight, -r);

	glTexCoord2f(0.0f, vOffset); glVertex3f( r, 0.0f,  r);
	glTexCoord2f(1.0f, vOffset); glVertex3f(-r, 0.0f,  r);
	glTexCoord2f(1.0f, vMax);    glVertex3f(-r, beamHeight,  r);
	glTexCoord2f(0.0f, vMax);    glVertex3f( r, beamHeight,  r);

	glTexCoord2f(0.0f, vOffset); glVertex3f(-r, 0.0f,  r);
	glTexCoord2f(1.0f, vOffset); glVertex3f(-r, 0.0f, -r);
	glTexCoord2f(1.0f, vMax);    glVertex3f(-r, beamHeight, -r);
	glTexCoord2f(0.0f, vMax);    glVertex3f(-r, beamHeight,  r);
	glEnd();

	glEnable(GL_CULL_FACE);
	glPopMatrix();
}
