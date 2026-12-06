/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/phys/Vec3.h"
#include "world/level/BlockPos.h"

class BlockEntity;
class BlockSource;

class BlockEntityRenderer {
public:
	virtual ~BlockEntityRenderer() = default;

	virtual void render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage = -1) = 0;
	virtual void renderAlpha(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks) {
		(void)region;
		(void)entity;
		(void)pos;
		(void)partialTicks;
	}

	static void setSunFactor(float sunFactor);
	static float getSunFactor();
	static void setCurrentLight(float r, float g, float b);
	static void getWorldLightRGB(BlockSource& region, const BlockPos& pos, float& outR, float& outG, float& outB);
	static void applyWorldLight(BlockSource& region, const BlockPos& pos);

	static void drawTexturedBox(float x0, float y0, float z0, float x1, float y1, float z1,
	                            int u, int v, int sizeX, int sizeY, int sizeZ,
	                            float texW, float texH);
	static void drawColoredBox(float x0, float y0, float z0, float x1, float y1, float z1,
	                           float r, float g, float b, float a);
};
