/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/BlockEntityRenderer.h"
#include "world/level/BlockSource.h"
#include "world/level/dimension/Dimension.h"
#include <glad/glad.h>
#include <algorithm>
#include <cmath>

namespace {
float sSunFactor = 1.0f;
float sLightR = 1.0f;
float sLightG = 1.0f;
float sLightB = 1.0f;

void emitQuad(float ax, float ay, float az, float bx, float by, float bz,
              float cx, float cy, float cz, float dx, float dy, float dz,
              float u0, float v0, float u1, float v1) {
	// Counter-clockwise (CCW) outward-facing winding for GL_CULL_FACE (GL_BACK)
	glTexCoord2f(u0, v0); glVertex3f(ax, ay, az);
	glTexCoord2f(u0, v1); glVertex3f(dx, dy, dz);
	glTexCoord2f(u1, v1); glVertex3f(cx, cy, cz);
	glTexCoord2f(u1, v0); glVertex3f(bx, by, bz);
}
}

void BlockEntityRenderer::setSunFactor(float sunFactor) {
	sSunFactor = std::max(0.0f, std::min(1.0f, sunFactor));
}

float BlockEntityRenderer::getSunFactor() {
	return sSunFactor;
}

void BlockEntityRenderer::setCurrentLight(float r, float g, float b) {
	sLightR = r;
	sLightG = g;
	sLightB = b;
}

void BlockEntityRenderer::getWorldLightRGB(BlockSource& region, const BlockPos& pos, float& outR, float& outG, float& outB) {
	const DimensionId dimId = region.getDimension().getId();
	const float amb = (dimId == DimensionId::Nether) ? 0.10f : 0.06f;

	int sky = 15;
	int blk = 0;
	if (pos.y < 0) {
		sky = 0;
		blk = 0;
	} else if (pos.y < 128) {
		const BrightnessPair bp = region.getLightColor(pos);
		sky = static_cast<int>(bp.sky);
		blk = static_cast<int>(bp.block);
	}

	const float skyEff = (dimId == DimensionId::Nether || dimId == DimensionId::TheEnd)
		? 0.0f
		: ((sky == 0 ? 0.0f : std::pow(0.82f, static_cast<float>(15 - sky))) * sSunFactor);
	const float skyR = skyEff * (0.72f + 0.28f * sSunFactor);
	const float skyG = skyEff * (0.78f + 0.22f * sSunFactor);
	const float skyB = skyEff;

	const float blkEff = (blk == 0 ? 0.0f : std::pow(0.80f, static_cast<float>(15 - blk)));
	const float blkR = blkEff * 1.00f;
	const float blkG = blkEff * 0.88f;
	const float blkB = blkEff * 0.70f;

	outR = std::min(1.0f, std::max({ amb, skyR, blkR }) + std::min(skyR, blkR) * 0.15f);
	outG = std::min(1.0f, std::max({ amb, skyG, blkG }) + std::min(skyG, blkG) * 0.12f);
	outB = std::min(1.0f, std::max({ amb, skyB, blkB }) + std::min(skyB, blkB) * 0.10f);
}

void BlockEntityRenderer::applyWorldLight(BlockSource& region, const BlockPos& pos) {
	float r = 1.0f, g = 1.0f, b = 1.0f;
	getWorldLightRGB(region, pos, r, g, b);
	setCurrentLight(r, g, b);
	glColor4f(r, g, b, 1.0f);
}

void BlockEntityRenderer::drawTexturedBox(float x0, float y0, float z0, float x1, float y1, float z1,
                                          int u, int v, int sizeX, int sizeY, int sizeZ,
                                          float texW, float texH) {
	const float sx = static_cast<float>(sizeX);
	const float sy = static_cast<float>(sizeY);
	const float sz = static_cast<float>(sizeZ);
	const float fu = static_cast<float>(u);
	const float fv = static_cast<float>(v);

	glBegin(GL_QUADS);
	// Top (+Y)
	glColor4f(sLightR, sLightG, sLightB, 1.0f);
	emitQuad(x0, y1, z0, x1, y1, z0, x1, y1, z1, x0, y1, z1,
	         (fu + sz) / texW, fv / texH, (fu + sz + sx) / texW, (fv + sz) / texH);
	// Bottom (-Y)
	glColor4f(sLightR * 0.55f, sLightG * 0.55f, sLightB * 0.55f, 1.0f);
	emitQuad(x0, y0, z1, x1, y0, z1, x1, y0, z0, x0, y0, z0,
	         (fu + sz + sx) / texW, fv / texH, (fu + sz + sx + sx) / texW, (fv + sz) / texH);
	// North (-Z)
	glColor4f(sLightR * 0.85f, sLightG * 0.85f, sLightB * 0.85f, 1.0f);
	emitQuad(x1, y1, z0, x0, y1, z0, x0, y0, z0, x1, y0, z0,
	         (fu + sz + sx + sz) / texW, (fv + sz) / texH, (fu + sz + sx + sz + sx) / texW, (fv + sz + sy) / texH);
	// South (+Z)
	emitQuad(x0, y1, z1, x1, y1, z1, x1, y0, z1, x0, y0, z1,
	         (fu + sz) / texW, (fv + sz) / texH, (fu + sz + sx) / texW, (fv + sz + sy) / texH);
	// West (-X)
	glColor4f(sLightR * 0.72f, sLightG * 0.72f, sLightB * 0.72f, 1.0f);
	emitQuad(x0, y1, z0, x0, y1, z1, x0, y0, z1, x0, y0, z0,
	         fu / texW, (fv + sz) / texH, (fu + sz) / texW, (fv + sz + sy) / texH);
	// East (+X)
	emitQuad(x1, y1, z1, x1, y1, z0, x1, y0, z0, x1, y0, z1,
	         (fu + sz + sx) / texW, (fv + sz) / texH, (fu + sz + sx + sz) / texW, (fv + sz + sy) / texH);
	glEnd();
	glColor4f(sLightR, sLightG, sLightB, 1.0f);
}

void BlockEntityRenderer::drawColoredBox(float x0, float y0, float z0, float x1, float y1, float z1,
                                         float r, float g, float b, float a) {
	glColor4f(r, g, b, a);
	glBegin(GL_QUADS);
	// +Y (CCW outward)
	glVertex3f(x0, y1, z0); glVertex3f(x0, y1, z1); glVertex3f(x1, y1, z1); glVertex3f(x1, y1, z0);
	// -Y
	glVertex3f(x0, y0, z1); glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1);
	// -Z
	glVertex3f(x1, y1, z0); glVertex3f(x1, y0, z0); glVertex3f(x0, y0, z0); glVertex3f(x0, y1, z0);
	// +Z
	glVertex3f(x0, y1, z1); glVertex3f(x0, y0, z1); glVertex3f(x1, y0, z1); glVertex3f(x1, y1, z1);
	// -X
	glVertex3f(x0, y1, z0); glVertex3f(x0, y0, z0); glVertex3f(x0, y0, z1); glVertex3f(x0, y1, z1);
	// +X
	glVertex3f(x1, y1, z1); glVertex3f(x1, y0, z1); glVertex3f(x1, y0, z0); glVertex3f(x1, y1, z0);
	glEnd();
}
