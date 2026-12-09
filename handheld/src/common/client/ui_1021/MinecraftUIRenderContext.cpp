#include "client/ui_1021/MinecraftUIRenderContext.h"
#include "client/ui_1021/UIDefRepository.h"
#include "client/gui/GuiContext.h"
#include "client/gui/Options.h"
#include "client/gui/Font.h"
#include "locale/I18n.h"
#include "world/item/ArmorItem.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include <glad/glad.h>
#include "stb_image.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ui1021 {

namespace {

uint32_t packArgb(float r, float g, float b, float a) {
	auto clampByte = [](float f) -> uint32_t {
		return static_cast<uint32_t>(std::max(0.0f, std::min(255.0f, f * 255.0f)));
	};
	return (clampByte(a) << 24) | (clampByte(r) << 16) | (clampByte(g) << 8) | clampByte(b);
}

std::vector<std::string> wrapLines(Font* font, const std::string& cpText, float maxWidth, float scale) {
	std::vector<std::string> lines;
	if (!font || maxWidth <= 8.0f) {
		size_t start = 0;
		while (start <= cpText.size()) {
			size_t nl = cpText.find('\n', start);
			lines.push_back((nl == std::string::npos) ? cpText.substr(start) : cpText.substr(start, nl - start));
			if (nl == std::string::npos) break;
			start = nl + 1;
		}
		return lines;
	}

	size_t paraStart = 0;
	while (paraStart <= cpText.size()) {
		size_t nl = cpText.find('\n', paraStart);
		std::string para = (nl == std::string::npos) ? cpText.substr(paraStart) : cpText.substr(paraStart, nl - paraStart);

		if (static_cast<float>(font->width(para)) * scale <= maxWidth) {
			lines.push_back(std::move(para));
		} else {
			std::string cur;
			size_t i = 0;
			while (i < para.size()) {
				size_t sp = para.find(' ', i);
				std::string word = (sp == std::string::npos) ? para.substr(i) : para.substr(i, sp - i);
				std::string cand = cur.empty() ? word : (cur + " " + word);
				if (!cur.empty() && static_cast<float>(font->width(cand)) * scale > maxWidth) {
					lines.push_back(cur);
					cur = word;
				} else {
					cur = cand;
				}
				if (sp == std::string::npos) break;
				i = sp + 1;
			}
			if (!cur.empty() || lines.empty()) lines.push_back(cur);
		}
		if (nl == std::string::npos) break;
		paraStart = nl + 1;
	}
	return lines;
}

} // namespace

MinecraftUIRenderContext::MinecraftUIRenderContext(GuiContext* ctx, Font* font, int guiW, int guiH)
	: mCtx(ctx), mFont(font), mGuiW(std::max(1, guiW)), mGuiH(std::max(1, guiH)) {}

static std::unordered_map<std::string, GuiTextureInfo>& getTex1021Cache() {
	static std::unordered_map<std::string, GuiTextureInfo> sTex1021Cache;
	return sTex1021Cache;
}

GuiTextureInfo MinecraftUIRenderContext::load1021Texture(const std::string& relativePath) {
	if (relativePath.empty()) return GuiTextureInfo{};
	auto& cache = getTex1021Cache();
	auto it = cache.find(relativePath);
	if (it != cache.end()) {
		return it->second;
	}
	std::string basePath = relativePath;
	std::string tintSuffix;
	size_t tintPos = relativePath.find("#tint:");
	if (tintPos != std::string::npos) {
		basePath = relativePath.substr(0, tintPos);
		tintSuffix = relativePath.substr(tintPos);
	}
	std::string resolved = UIDefRepository::resolve1021AssetPath(basePath);
	GuiTextureInfo info = !resolved.empty()
		? GuiComponent::loadTexture(resolved + tintSuffix)
		: GuiComponent::loadTexture(relativePath);
	if (info.id != 0 || relativePath[0] != '/') {
		cache.emplace(relativePath, info);
	}
	return info;
}

void MinecraftUIRenderContext::invalidate1021Texture(const std::string& relativePath) {
	if (relativePath.empty()) return;
	auto& cache = getTex1021Cache();
	cache.erase(relativePath);
	std::string resolved = UIDefRepository::resolve1021AssetPath(relativePath);
	if (!resolved.empty()) {
		cache.erase(resolved);
		GuiComponent::invalidateTexture(resolved);
	}
	GuiComponent::invalidateTexture(relativePath);
}

ScissorRect MinecraftUIRenderContext::computeScissorRect(float guiX, float guiY, float guiW, float guiH) const {
	int winW = mCtx ? std::max(1, mCtx->windowWidth) : mGuiW;
	int winH = mCtx ? std::max(1, mCtx->windowHeight) : mGuiH;
	float sxScale = static_cast<float>(winW) / static_cast<float>(mGuiW);
	float syScale = static_cast<float>(winH) / static_cast<float>(mGuiH);

	int sx = static_cast<int>(std::floor(guiX * sxScale));
	int sw = static_cast<int>(std::ceil(guiW * sxScale));
	int sh = static_cast<int>(std::ceil(guiH * syScale));
	int sy = winH - static_cast<int>(std::ceil((guiY + guiH) * syScale));
	return ScissorRect{ sx, sy, std::max(0, sw), std::max(0, sh) };
}

ScissorRect MinecraftUIRenderContext::intersectScissor(const ScissorRect& a, const ScissorRect& b) {
	int x0 = std::max(a.x, b.x);
	int y0 = std::max(a.y, b.y);
	int x1 = std::min(a.x + a.w, b.x + b.w);
	int y1 = std::min(a.y + a.h, b.y + b.h);
	return ScissorRect{ x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0) };
}

void MinecraftUIRenderContext::setScissorRect(bool enabled, const ScissorRect& r) {
	if (!enabled) {
		glDisable(GL_SCISSOR_TEST);
		return;
	}
	glEnable(GL_SCISSOR_TEST);
	glScissor(r.x, r.y, r.w, r.h);
}

void MinecraftUIRenderContext::pushScissor(float guiX, float guiY, float guiW, float guiH) {
	ScissorRect r = computeScissorRect(guiX, guiY, guiW, guiH);
	if (!mScissorStack.empty()) {
		r = intersectScissor(mScissorStack.back(), r);
	}
	mScissorStack.push_back(r);
	applyTopScissor();
}

void MinecraftUIRenderContext::popScissor() {
	if (!mScissorStack.empty()) {
		mScissorStack.pop_back();
	}
	applyTopScissor();
}

void MinecraftUIRenderContext::clearScissors() {
	mScissorStack.clear();
	glDisable(GL_SCISSOR_TEST);
}

void MinecraftUIRenderContext::applyTopScissor() const {
	if (mScissorStack.empty()) {
		glDisable(GL_SCISSOR_TEST);
		return;
	}
	const ScissorRect& r = mScissorStack.back();
	glEnable(GL_SCISSOR_TEST);
	glScissor(r.x, r.y, r.w, r.h);
}

void MinecraftUIRenderContext::drawRectFilled(float x, float y, float w, float h, float r, float g, float b, float a) const {
	if (a <= 0.005f || w <= 0.0f || h <= 0.0f) return;
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(r, g, b, a);
	glBegin(GL_QUADS);
	glVertex2f(x, y + h);
	glVertex2f(x + w, y + h);
	glVertex2f(x + w, y);
	glVertex2f(x, y);
	glEnd();
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glEnable(GL_TEXTURE_2D);
}

void MinecraftUIRenderContext::drawGradient(float x, float y, float w, float h, uint32_t topArgb, uint32_t botArgb) const {
	mGuiHelper.fillGradient(
		static_cast<int>(std::floor(x)),
		static_cast<int>(std::floor(y)),
		static_cast<int>(std::ceil(x + w)),
		static_cast<int>(std::ceil(y + h)),
		topArgb, botArgb);
}

void MinecraftUIRenderContext::drawBorder(float x, float y, float w, float h, float t, float r, float g, float b, float a) const {
	drawRectFilled(x, y, w, t, r, g, b, a);
	drawRectFilled(x, y + h - t, w, t, r, g, b, a);
	drawRectFilled(x, y + t, t, std::max(0.0f, h - 2.0f * t), r, g, b, a);
	drawRectFilled(x + w - t, y + t, t, std::max(0.0f, h - 2.0f * t), r, g, b, a);
}

void MinecraftUIRenderContext::drawSubQuad(float x, float y, float w, float h, float u0, float v0, float u1, float v1) const {
	if (w <= 0.0f || h <= 0.0f) return;
	glBegin(GL_QUADS);
	glTexCoord2f(u0, v1); glVertex2f(x, y + h);
	glTexCoord2f(u1, v1); glVertex2f(x + w, y + h);
	glTexCoord2f(u1, v0); glVertex2f(x + w, y);
	glTexCoord2f(u0, v0); glVertex2f(x, y);
	glEnd();
}

void MinecraftUIRenderContext::drawTexturedQuad(
	const std::string& texPath,
	float x, float y, float w, float h,
	float u, float v, float uw, float vh,
	float r, float g, float b, float a,
	bool tiled,
	ClipDirection clipDir,
	float clipRatio) const {
	if (texPath.empty() || a <= 0.005f || w <= 0.0f || h <= 0.0f) return;

	GuiTextureInfo info = load1021Texture(texPath);
	if (info.id == 0 || info.width <= 0 || info.height <= 0) return;

	float texW = static_cast<float>(info.width);
	float texH = static_cast<float>(info.height);
	if (uw <= 0.0f || (!tiled && u <= 0.001f && uw > texW + 0.5f)) uw = texW;
	if (vh <= 0.0f || (!tiled && v <= 0.001f && vh > texH + 0.5f)) vh = texH;

	// Apply directional clipping (e.g. furnace arrow, flame, XP bar, boss bar)
	float cr = std::max(0.0f, std::min(1.0f, clipRatio));
	if (clipDir != ClipDirection::None && cr > 0.0f) {
		if (cr >= 1.0f) return;
		if (clipDir == ClipDirection::Left) {
			float keep = 1.0f - cr;
			w *= keep;
			uw *= keep;
		} else if (clipDir == ClipDirection::Right) {
			float dx = w * cr;
			float du = uw * cr;
			x += dx; w -= dx;
			u += du; uw -= du;
		} else if (clipDir == ClipDirection::Up) {
			float keep = 1.0f - cr;
			h *= keep;
			vh *= keep;
		} else if (clipDir == ClipDirection::Down) {
			float dy = h * cr;
			float dv = vh * cr;
			y += dy; h -= dy;
			v += dv; vh -= dv;
		}
	}

	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, info.id);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(r, g, b, a);

	if (tiled && uw > 0.0f && vh > 0.0f) {
		float u0 = u / texW, v0 = v / texH;
		for (float ty = 0.0f; ty < h; ty += vh) {
			float stepH = std::min(vh, h - ty);
			float v1 = (v + stepH) / texH;
			for (float tx = 0.0f; tx < w; tx += uw) {
				float stepW = std::min(uw, w - tx);
				float u1 = (u + stepW) / texW;
				drawSubQuad(x + tx, y + ty, stepW, stepH, u0, v0, u1, v1);
			}
		}
	} else {
		float u0 = u / texW;
		float v0 = v / texH;
		float u1 = (u + uw) / texW;
		float v1 = (v + vh) / texH;
		drawSubQuad(x, y, w, h, u0, v0, u1, v1);
	}
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void MinecraftUIRenderContext::drawNineSlice(
	const std::string& texPath,
	float x, float y, float w, float h,
	float u, float v, float uw, float vh,
	float left, float top, float right, float bottom,
	float r, float g, float b, float a,
	ClipDirection clipDir,
	float clipRatio) const {
	if (texPath.empty() || a <= 0.005f || w <= 0.0f || h <= 0.0f) return;

	float cr = std::max(0.0f, std::min(1.0f, clipRatio));
	float cx0 = x, cy0 = y, cx1 = x + w, cy1 = y + h;
	if (clipDir != ClipDirection::None && cr > 0.0f) {
		if (cr >= 1.0f) return;
		if (clipDir == ClipDirection::Left) cx1 = x + w * (1.0f - cr);
		else if (clipDir == ClipDirection::Right) cx0 = x + w * cr;
		else if (clipDir == ClipDirection::Up) cy1 = y + h * (1.0f - cr);
		else if (clipDir == ClipDirection::Down) cy0 = y + h * cr;
	}

	GuiTextureInfo info = load1021Texture(texPath);
	if (info.id == 0 || info.width <= 0 || info.height <= 0) return;

	float texW = static_cast<float>(info.width);
	float texH = static_cast<float>(info.height);
	if (uw <= 0.0f || (u <= 0.001f && uw > texW + 0.5f)) uw = texW;
	if (vh <= 0.0f || (v <= 0.001f && vh > texH + 0.5f)) vh = texH;

	// Texture-space slice widths: preserve asymmetric nine-slices like [8, 23, 8, 76] on 18x101!
	float uL = std::max(0.0f, left);
	float uR = std::max(0.0f, right);
	float uT = std::max(0.0f, top);
	float uB = std::max(0.0f, bottom);
	if (uL + uR > uw && (uL + uR) > 0.0f) {
		float s = uw / (uL + uR);
		uL *= s; uR *= s;
	}
	if (uT + uB > vh && (uT + uB) > 0.0f) {
		float s = vh / (uT + uB);
		uT *= s; uB *= s;
	}
	// Screen-space slice widths: clamp proportionally only if destination is smaller than borders
	float sL = uL, sR = uR, sT = uT, sB = uB;
	if (sL + sR > w && (sL + sR) > 0.0f) {
		float s = w / (sL + sR);
		sL *= s; sR *= s;
	}
	if (sT + sB > h && (sT + sB) > 0.0f) {
		float s = h / (sT + sB);
		sT *= s; sB *= s;
	}

	float xs[4] = { x, x + sL, x + w - sR, x + w };
	float ys[4] = { y, y + sT, y + h - sB, y + h };
	float us[4] = { u / texW, (u + uL) / texW, (u + uw - uR) / texW, (u + uw) / texW };
	float vs[4] = { v / texH, (v + uT) / texH, (v + vh - uB) / texH, (v + vh) / texH };

	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, info.id);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(r, g, b, a);

	for (int gy = 0; gy < 3; ++gy) {
		float y0 = ys[gy], y1 = ys[gy + 1];
		float qh = y1 - y0;
		if (qh <= 0.0f) continue;
		float ky0 = std::max(y0, cy0), ky1 = std::min(y1, cy1);
		if (ky1 <= ky0) continue;
		float tv0 = vs[gy] + (vs[gy + 1] - vs[gy]) * ((ky0 - y0) / qh);
		float tv1 = vs[gy] + (vs[gy + 1] - vs[gy]) * ((ky1 - y0) / qh);
		for (int gx = 0; gx < 3; ++gx) {
			float x0 = xs[gx], x1 = xs[gx + 1];
			float qw = x1 - x0;
			if (qw <= 0.0f) continue;
			float kx0 = std::max(x0, cx0), kx1 = std::min(x1, cx1);
			if (kx1 <= kx0) continue;
			float tu0 = us[gx] + (us[gx + 1] - us[gx]) * ((kx0 - x0) / qw);
			float tu1 = us[gx] + (us[gx + 1] - us[gx]) * ((kx1 - x0) / qw);
			drawSubQuad(kx0, ky0, kx1 - kx0, ky1 - ky0, tu0, tv0, tu1, tv1);
		}
	}
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void MinecraftUIRenderContext::drawImageControl(const UIControl& ctrl) const {
	float a = ctrl.effectiveAlpha * ctrl.color[3];
	if (a <= 0.005f || ctrl.texture.empty()) return;
	if (ctrl.hasNineSlice) {
		drawNineSlice(
			ctrl.texture,
			ctrl.rect.x, ctrl.rect.y, ctrl.rect.w, ctrl.rect.h,
			ctrl.hasUv ? ctrl.uv[0] : 0.0f,
			ctrl.hasUv ? ctrl.uv[1] : 0.0f,
			ctrl.hasUvSize ? ctrl.uvSize[0] : 0.0f,
			ctrl.hasUvSize ? ctrl.uvSize[1] : 0.0f,
			ctrl.nineslice[0], ctrl.nineslice[1], ctrl.nineslice[2], ctrl.nineslice[3],
			ctrl.color[0], ctrl.color[1], ctrl.color[2], a,
			ctrl.clipDirection, ctrl.clipRatio);
	} else {
		float drawX = ctrl.rect.x;
		float drawY = ctrl.rect.y;
		float drawW = ctrl.rect.w;
		float drawH = ctrl.rect.h;
		if (ctrl.hasExplicitKeepRatio && ctrl.keepRatio && !ctrl.tiled && drawW > 0.0f && drawH > 0.0f) {
			GuiTextureInfo info = load1021Texture(ctrl.texture);
			float srcW = ctrl.hasUvSize ? ctrl.uvSize[0] : static_cast<float>(info.width);
			float srcH = ctrl.hasUvSize ? ctrl.uvSize[1] : static_cast<float>(info.height);
			if (srcW > 0.0f && srcH > 0.0f) {
				float srcAR = srcW / srcH;
				float dstAR = drawW / drawH;
				if (dstAR > srcAR * 1.01f) {
					float fitW = drawH * srcAR;
					drawX += (drawW - fitW) * 0.5f;
					drawW = fitW;
				} else if (srcAR > dstAR * 1.01f) {
					float fitH = drawW / srcAR;
					drawY += (drawH - fitH) * 0.5f;
					drawH = fitH;
				}
			}
		}
		drawTexturedQuad(
			ctrl.texture,
			drawX, drawY, drawW, drawH,
			ctrl.hasUv ? ctrl.uv[0] : 0.0f,
			ctrl.hasUv ? ctrl.uv[1] : 0.0f,
			ctrl.hasUvSize ? ctrl.uvSize[0] : 0.0f,
			ctrl.hasUvSize ? ctrl.uvSize[1] : 0.0f,
			ctrl.color[0], ctrl.color[1], ctrl.color[2], a,
			ctrl.tiled, ctrl.clipDirection, ctrl.clipRatio);
	}
}

void MinecraftUIRenderContext::drawLabelControl(const UIControl& ctrl) const {
	Font* activeFont = mFont;
	if (ctrl.useRuneFont) {
		static Font sRuneFont;
		static bool sRuneInit = false;
		if (!sRuneInit) {
			sRuneInit = true;
			sRuneFont.init("font/ascii_sga.png");
		}
		activeFont = &sRuneFont;
	}
	if (!activeFont || ctrl.text.empty()) return;
	float r = ctrl.isEffectivelyEnabled() ? ctrl.color[0] : ctrl.lockedColor[0];
	float g = ctrl.isEffectivelyEnabled() ? ctrl.color[1] : ctrl.lockedColor[1];
	float b = ctrl.isEffectivelyEnabled() ? ctrl.color[2] : ctrl.lockedColor[2];
	float a = ctrl.effectiveAlpha * (ctrl.isEffectivelyEnabled() ? ctrl.color[3] : ctrl.lockedAlpha);
	// Font::draw forces opaque alpha when (color & 0xFC000000) == 0, so skip near-zero alpha!
	if (a <= 0.02f) return;

	std::string cpText = I18n::utf8ToCp437(ctrl.text);
	float scale = std::max(0.25f, ctrl.fontScale);
	float wrapW = (ctrl.rect.w > 12.0f) ? (ctrl.rect.w + 1.0f) : 0.0f;
	auto lines = wrapLines(activeFont, cpText, wrapW, scale);
	uint32_t argb = packArgb(r, g, b, a);

	float lineStep = 10.0f * scale;
	float totalH = static_cast<float>(lines.size()) * lineStep;
	float startY = ctrl.rect.y;
	if (ctrl.rect.h > totalH + 0.5f) {
		if (ctrl.anchorTo == AnchorPoint::Center || ctrl.anchorTo == AnchorPoint::LeftMiddle || ctrl.anchorTo == AnchorPoint::RightMiddle) {
			startY = ctrl.rect.y + (ctrl.rect.h - totalH) * 0.5f;
		} else if (ctrl.anchorTo == AnchorPoint::BottomLeft || ctrl.anchorTo == AnchorPoint::BottomMiddle || ctrl.anchorTo == AnchorPoint::BottomRight) {
			startY = ctrl.rect.y + ctrl.rect.h - totalH;
		}
	}

	// Bedrock 1.0.2.1 labels are left-aligned inside their rect; anchor_to positions the rect itself
	// (centered single-line labels use size:["default","default"] so rect.w == textWidth).
	glPushMatrix();
	if (std::fabs(scale - 1.0f) > 0.01f) {
		glScalef(scale, scale, 1.0f);
	}
	float invScale = 1.0f / scale;
	for (size_t i = 0; i < lines.size(); ++i) {
		float lx = ctrl.rect.x;
		float ly = startY + static_cast<float>(i) * lineStep + 1.0f * scale;
		if (ctrl.shadow) {
			activeFont->drawShadow(lines[i], lx * invScale, ly * invScale, argb);
		} else {
			activeFont->draw(lines[i], lx * invScale, ly * invScale, argb, false);
		}
	}
	glPopMatrix();
}

void MinecraftUIRenderContext::renderPanorama(float timeSec, int guiW, int guiH) const {
	// 3D rotating cubemap skybox using textures/gui/background/panorama_0..5.png (MCPE 1.0.2.1 CubemapBackgroundScreen)
	static const char* kFaces[6] = {
		"textures/gui/background/panorama_0.png", // front (+Z / north)
		"textures/gui/background/panorama_1.png", // right (+X / east)
		"textures/gui/background/panorama_2.png", // back (-Z / south)
		"textures/gui/background/panorama_3.png", // left (-X / west)
		"textures/gui/background/panorama_4.png", // top (+Y)
		"textures/gui/background/panorama_5.png"  // bottom (-Y)
	};

	GuiTextureInfo tex[6];
	bool anyLoaded = false;
	for (int i = 0; i < 6; ++i) {
		tex[i] = load1021Texture(kFaces[i]);
		if (tex[i].id != 0) anyLoaded = true;
	}
	if (!anyLoaded) {
		drawGradient(0.0f, 0.0f, static_cast<float>(guiW), static_cast<float>(guiH), 0xFF3E689A, 0xFF1A2840);
		return;
	}

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	float aspect = static_cast<float>(guiW) / static_cast<float>(std::max(1, guiH));
	float fovY = 85.0f * 3.14159265f / 180.0f;
	float zNear = 0.05f, zFar = 10.0f;
	float top = zNear * std::tan(fovY * 0.5f);
	float right = top * aspect;
	glFrustum(-right, right, -top, top, zNear, zFar);

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
	// Smooth authentic MCPE 1.0.2.1 horizon camera sweep
	glRotatef(std::sin(timeSec * 0.10f) * 14.0f + 16.0f, 1.0f, 0.0f, 0.0f);
	glRotatef(std::fmod(timeSec * 3.6f, 360.0f), 0.0f, 1.0f, 0.0f);

	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	auto drawFace = [&](int idx, float ax, float ay, float az, float bx, float by, float bz,
	                    float cx, float cy, float cz, float dx, float dy, float dz) {
		if (tex[idx].id == 0) return;
		glBindTexture(GL_TEXTURE_2D, tex[idx].id);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBegin(GL_QUADS);
		glTexCoord2f(0.0f, 0.0f); glVertex3f(ax, ay, az);
		glTexCoord2f(1.0f, 0.0f); glVertex3f(bx, by, bz);
		glTexCoord2f(1.0f, 1.0f); glVertex3f(cx, cy, cz);
		glTexCoord2f(0.0f, 1.0f); glVertex3f(dx, dy, dz);
		glEnd();
	};

	const float s = 1.0f;
	drawFace(0, -s,  s, -s,  s,  s, -s,  s, -s, -s, -s, -s, -s);
	drawFace(1,  s,  s, -s,  s,  s,  s,  s, -s,  s,  s, -s, -s);
	drawFace(2,  s,  s,  s, -s,  s,  s, -s, -s,  s,  s, -s,  s);
	drawFace(3, -s,  s,  s, -s,  s, -s, -s, -s, -s, -s, -s,  s);
	drawFace(4, -s,  s,  s,  s,  s,  s,  s,  s, -s, -s,  s, -s);
	drawFace(5, -s, -s, -s,  s, -s, -s,  s, -s,  s, -s, -s,  s);

	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glDepthMask(GL_TRUE);

	// Soft MCPE 1.0.2.1 title-screen white/dark gradient veil over panorama
	drawGradient(0.0f, 0.0f, static_cast<float>(guiW), static_cast<float>(guiH), 0x35FFFFFF, 0x50000000);
}

void MinecraftUIRenderContext::renderSplashText(const std::string& splash, float cx, float cy, float timeSec) const {
	if (!mFont || splash.empty()) return;
	std::string cpText = I18n::utf8ToCp437(splash);
	// Exact MCPE 1.0.2.1 SplashTextRenderer::render (0x00e31c50) + Font::drawTransformed (0x00e78320):
	//   pulse = pow(sin(timeSec * 7.2220000916), 4) * 0.06 + 1.30
	//   scale = (100.0 / (textWidth + 32.0)) * pulse, clamped by guiW * 0.3125
	const int w = mFont->width(cpText);
	const float sinVal = static_cast<float>(std::sin(static_cast<double>(timeSec) * 7.222000091552729));
	const float pulse = std::pow(sinVal, 4.0f) * 0.06f + 1.30f;
	float scale = (100.0f / static_cast<float>(w + 32)) * pulse;
	const float maxWidth = static_cast<float>(mGuiW) * 0.3125f;
	if (w > 0 && maxWidth > 0.0f && static_cast<float>(w) * scale > maxWidth) {
		scale = maxWidth / static_cast<float>(w);
	}

	glPushMatrix();
	glTranslatef(cx, cy, 0.0f);
	glRotatef(-20.0f, 0.0f, 0.0f, 1.0f);
	glScalef(scale, scale, 1.0f);
	mFont->drawShadow(cpText, -w / 2, -4, 0xFFFFFF00);
	glPopMatrix();
}

void MinecraftUIRenderContext::renderHoverTooltip(const std::string& text, int mouseX, int mouseY) const {
	if (!mFont || text.empty()) return;
	std::string cpText = I18n::utf8ToCp437(text);
	auto lines = wrapLines(mFont, cpText, 180.0f, 1.0f);
	int maxW = 0;
	for (const auto& l : lines) maxW = std::max(maxW, mFont->width(l));
	int boxW = maxW + 10;
	int boxH = static_cast<int>(lines.size()) * 10 + 8;

	int bx = mouseX + 10;
	int by = mouseY - 12;
	if (bx + boxW > mGuiW - 4) bx = std::max(4, mouseX - boxW - 10);
	if (by + boxH > mGuiH - 4) by = std::max(4, mGuiH - boxH - 4);
	if (by < 4) by = 4;

	// Classic Minecraft dark purple tooltip frame
	drawRectFilled(static_cast<float>(bx - 1), static_cast<float>(by), static_cast<float>(boxW + 2), static_cast<float>(boxH), 0.06f, 0.0f, 0.09f, 0.94f);
	drawRectFilled(static_cast<float>(bx), static_cast<float>(by - 1), static_cast<float>(boxW), static_cast<float>(boxH + 2), 0.06f, 0.0f, 0.09f, 0.94f);
	drawBorder(static_cast<float>(bx), static_cast<float>(by), static_cast<float>(boxW), static_cast<float>(boxH), 1.0f, 0.31f, 0.0f, 0.62f, 0.95f);

	for (size_t i = 0; i < lines.size(); ++i) {
		mFont->drawShadow(lines[i], static_cast<float>(bx + 5), static_cast<float>(by + 4 + static_cast<int>(i) * 10), 0xFFFFFFFF);
	}
}

void MinecraftUIRenderContext::renderItemInRect(const ItemInstance& item, const UIRect& rect, bool drawCount) const {
	if (item.isNull() || item.getStackSize() <= 0) return;
	int ix = static_cast<int>(std::floor(rect.x + (rect.w - 16.0f) * 0.5f));
	int iy = static_cast<int>(std::floor(rect.y + (rect.h - 16.0f) * 0.5f));
	mGuiHelper.drawItemInSlot(mFont, item, ix, iy, drawCount);
}

void MinecraftUIRenderContext::renderPaperDoll(
	const UIRect& rect,
	int mouseX,
	int mouseY,
	bool showArmor,
	float extraYawDeg,
	float timeSec,
	const std::string& skinTexPath,
	bool slimArms,
	bool trackCursor,
	const std::string& capeTexPath) const {
	// True 6-face 3D Steve/Alex + 64x64 outer layer + 3D armor preview (MCPE 1.0.2.1 PaperDoll / LivePlayer renderer)
	std::string texPath = skinTexPath;
	bool useSlim = slimArms;
	if (texPath.empty()) {
		if (mCtx && mCtx->options && !mCtx->options->selectedSkinTexture.empty()) {
			texPath = mCtx->options->selectedSkinTexture;
			useSlim = mCtx->options->selectedSkinSlim;
		} else {
			texPath = "textures/entity/steve.png";
		}
	}
	GuiTextureInfo steveTex = load1021Texture(texPath);
	if (steveTex.id == 0 || steveTex.width <= 0 || steveTex.height <= 0) {
		steveTex = load1021Texture("textures/entity/steve.png");
		useSlim = false;
	}
	if (steveTex.id == 0 || steveTex.width <= 0 || steveTex.height <= 0) return;

	const float texW = static_cast<float>(steveTex.width);
	const float texH = static_cast<float>(steveTex.height);
	const bool modern64 = (steveTex.height >= 64);

	struct SkinUvTraits {
		bool mirrorLeftArm = false;
		bool mirrorLeftLeg = false;
		bool hideHatOverlay = false;
	};
	static std::unordered_map<std::string, SkinUvTraits> sSkinTraitsCache;
	SkinUvTraits traits;
	if (modern64) {
		auto it = sSkinTraitsCache.find(texPath);
		if (it != sSkinTraitsCache.end()) {
			traits = it->second;
		} else {
			std::string resolved = UIDefRepository::resolve1021AssetPath(texPath);
			int iw = 0, ih = 0, ich = 0;
			stbi_set_flip_vertically_on_load(0);
			unsigned char* px = !resolved.empty() ? stbi_load(resolved.c_str(), &iw, &ih, &ich, 4) : nullptr;
			if (px && iw >= 64 && ih >= 64) {
				auto countOpaque = [&](int x0, int y0, int w, int h) {
					int cnt = 0;
					for (int y = y0; y < y0 + h && y < ih; ++y) {
						for (int x = x0; x < x0 + w && x < iw; ++x) {
							if (px[(y * iw + x) * 4 + 3] > 25) ++cnt;
						}
					}
					return cnt;
				};
				int rArmOp = countOpaque(44, 20, 4, 12);
				int lArmOp = countOpaque(36, 52, 4, 12);
				if (rArmOp >= 12 && lArmOp < 12) traits.mirrorLeftArm = true;

				int rLegOp = countOpaque(4, 20, 4, 12);
				int lLegOp = countOpaque(20, 52, 4, 12);
				if (rLegOp >= 12 && lLegOp < 12) traits.mirrorLeftLeg = true;

				int hatOp = countOpaque(40, 8, 8, 8);
				if (hatOp >= 63) {
					std::unordered_set<uint32_t> hatColors;
					for (int y = 8; y < 16; ++y) {
						for (int x = 40; x < 48; ++x) {
							const unsigned char* p = px + (y * iw + x) * 4;
							uint32_t rgb = (uint32_t(p[0]) << 16) | (uint32_t(p[1]) << 8) | uint32_t(p[2]);
							hatColors.insert(rgb);
						}
					}
					// Custom-geometry skins (e.g. ChrisCringle, Krampus) fill the hat front UV with a
					// flat-colored hat swatch rather than a detailed mask, hiding the face if drawn.
					if (hatColors.size() <= 14) {
						traits.hideHatOverlay = true;
					}
				}
			}
			if (px) stbi_image_free(px);
			sSkinTraitsCache[texPath] = traits;
		}
	}

	auto drawBox3DUV = [](float x0, float y0, float z0,
	                      float w, float h, float d,
	                      int u, int v, int iw, int ih, int id,
	                      float tw, float th,
	                      float cr = 1.0f, float cg = 1.0f, float cb = 1.0f) {
		const float x1 = x0 + w;
		const float y1 = y0 + h;
		const float z1 = z0 + d;

		auto quad = [&](float ax, float ay, float az,
		                float bx, float by, float bz,
		                float cx, float cy, float cz,
		                float dx, float dy, float dz,
		                int su, int sv, int sw, int sh,
		                float shade) {
			float u0 = static_cast<float>(su) / tw;
			float v0 = static_cast<float>(sv) / th;
			float u1 = static_cast<float>(su + sw) / tw;
			float v1 = static_cast<float>(sv + sh) / th;
			glColor4f(cr * shade, cg * shade, cb * shade, 1.0f);
			glTexCoord2f(u0, v1); glVertex3f(ax, ay, az);
			glTexCoord2f(u1, v1); glVertex3f(bx, by, bz);
			glTexCoord2f(u1, v0); glVertex3f(cx, cy, cz);
			glTexCoord2f(u0, v0); glVertex3f(dx, dy, dz);
		};

		glBegin(GL_QUADS);
		// Front (+Z)
		quad(x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1, u + id, v + id, iw, ih, 0.98f);
		// Back (-Z)
		quad(x1, y0, z0, x0, y0, z0, x0, y1, z0, x1, y1, z0, u + id + iw + id, v + id, iw, ih, 0.76f);
		// Right (-X)
		quad(x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0, u, v + id, id, ih, 0.82f);
		// Left (+X)
		quad(x1, y0, z1, x1, y0, z0, x1, y1, z0, x1, y1, z1, u + id + iw, v + id, id, ih, 0.82f);
		// Top (+Y)
		quad(x0, y1, z1, x1, y1, z1, x1, y1, z0, x0, y1, z0, u + id, v, iw, id, 1.00f);
		// Bottom (-Y)
		quad(x0, y0, z0, x1, y0, z0, x1, y0, z1, x0, y0, z1, u + id + iw, v, iw, id, 0.62f);
		glEnd();
	};

	auto drawSteveBox = [&](float x0, float y0, float z0, float w, float h, float d, int u, int v) {
		drawBox3DUV(x0, y0, z0, w, h, d, u, v, static_cast<int>(w), static_cast<int>(h), static_cast<int>(d), texW, texH);
	};

	auto getArmorTexAndTint = [](const ItemInstance& item, bool layer2, float tintOut[3]) -> std::string {
		tintOut[0] = tintOut[1] = tintOut[2] = 1.0f;
		if (item.isNull() || item.getStackSize() <= 0) return {};
		int id = item.getId();
		auto eq = [&](const Item* it) { return it && id == it->getId(); };
		if (eq(Item::mHelmet_cloth) || eq(Item::mChestplate_cloth) || eq(Item::mLeggings_cloth) || eq(Item::mBoots_cloth)) {
			// Default Minecraft leather brown tint
			tintOut[0] = 0.627f; tintOut[1] = 0.396f; tintOut[2] = 0.251f;
			return layer2 ? "textures/models/armor/cloth_2.png" : "textures/models/armor/cloth_1.png";
		}
		if (eq(Item::mHelmet_chain) || eq(Item::mChestplate_chain) || eq(Item::mLeggings_chain) || eq(Item::mBoots_chain)) {
			return layer2 ? "textures/models/armor/chain_2.png" : "textures/models/armor/chain_1.png";
		}
		if (eq(Item::mHelmet_iron) || eq(Item::mChestplate_iron) || eq(Item::mLeggings_iron) || eq(Item::mBoots_iron)) {
			return layer2 ? "textures/models/armor/iron_2.png" : "textures/models/armor/iron_1.png";
		}
		if (eq(Item::mHelmet_gold) || eq(Item::mChestplate_gold) || eq(Item::mLeggings_gold) || eq(Item::mBoots_gold)) {
			return layer2 ? "textures/models/armor/gold_2.png" : "textures/models/armor/gold_1.png";
		}
		if (eq(Item::mHelmet_diamond) || eq(Item::mChestplate_diamond) || eq(Item::mLeggings_diamond) || eq(Item::mBoots_diamond)) {
			return layer2 ? "textures/models/armor/diamond_2.png" : "textures/models/armor/diamond_1.png";
		}
		return {};
	};

	const float centerX = rect.x + rect.w * 0.5f;
	// Exact MCPE 1.0.2.1 PaperDollRenderer::render (0x00e2fbd2): min(w * 0.05, h * 0.025641) = min(w/20, h/39)
	const float scale = std::max(0.75f, std::min(rect.w / 20.0f, rect.h / 39.0f));
	const float dollH = 32.0f * scale;
	const float bottomY = rect.y + (rect.h + dollH) * 0.5f;

	const float dx = centerX - static_cast<float>(mouseX);
	const float headCenterY = bottomY - 28.0f * scale;
	const float dy = headCenterY - static_cast<float>(mouseY);
	const float lookYaw = std::atan(dx * 0.025f);
	const float lookPitch = std::atan(dy * 0.025f);

	// Exact MCPE 1.0.2.1 PaperDollRenderer::render (0x00e2f430) + PlayerModel::renderGui (0x0113c130) +
	// LivePlayerRenderer / HumanoidModel::setupAnim(0.0f, 0.01f, bob, headYaw, headPitch, 1.0f):
	//   - Body stays upright (yaw only from horizontal drag); ONLY the head tracks the cursor.
	//   - In live Inventory (showArmor=true), bob = timeSec * 20.0f drives the continuous idle breathing arm loop:
	//     zRot = cos(bob * 0.09) * 0.05 + 0.05 (0°..5.73° outward), xRot = sin(bob * 0.067) * 0.05 (±2.86°).
	//   - In static PaperDoll (Start/SkinPicker, showArmor=false), bob = 0 -> static 5.73° outward pose.
	const float bob = showArmor ? (timeSec * 20.0f) : 0.0f;
	const float bodyYaw = extraYawDeg;
	const float bodyPitch = 0.0f;
	const float headYaw = trackCursor ? std::max(-70.0f, std::min(70.0f, lookYaw * (showArmor ? 40.0f : 20.0f))) : 0.0f;
	const float headPitch = trackCursor ? std::max(-45.0f, std::min(45.0f, lookPitch * 20.0f)) : 0.0f;
	const float armSplayZ = (std::cos(bob * 0.09f) * 0.05f + 0.05f) * 57.2957795f;
	const float armBreathX = showArmor ? (std::sin(bob * 0.067f) * 0.05f * 57.2957795f) : 0.0f;
	const float armStanceX = 0.572958f; // 0.01 rad from PlayerModel::renderGui r=0.01f
	const float legStanceX = 0.802141f; // 0.014 rad from HumanoidModel::setupAnim (1.4 * 0.01f)

	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glDepthMask(GL_TRUE);
	glClearDepth(1.0);
	glClear(GL_DEPTH_BUFFER_BIT);
	glDisable(GL_CULL_FACE);
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, steveTex.id);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.1f);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	glPushMatrix();
	glTranslatef(centerX, bottomY, 80.0f);
	glScalef(scale, -scale, scale);
	glRotatef(bodyPitch, 1.0f, 0.0f, 0.0f);
	glRotatef(-bodyYaw, 0.0f, 1.0f, 0.0f);

	// Right Leg (pivot at hip y = 12)
	glPushMatrix();
	glTranslatef(-2.0f, 12.0f, 0.0f);
	glRotatef(legStanceX, 1.0f, 0.0f, 0.0f);
	drawSteveBox(-2.0f, -12.0f, -2.0f, 4.0f, 12.0f, 4.0f, 0, 16);
	if (modern64) {
		drawBox3DUV(-2.25f, -12.25f, -2.25f, 4.5f, 12.5f, 4.5f, 0, 32, 4, 12, 4, texW, texH);
	}
	glPopMatrix();

	// Left Leg (pivot at hip y = 12)
	glPushMatrix();
	glTranslatef(2.0f, 12.0f, 0.0f);
	glRotatef(-legStanceX, 1.0f, 0.0f, 0.0f);
	const bool useSepLeftLeg = modern64 && !traits.mirrorLeftLeg;
	drawSteveBox(-2.0f, -12.0f, -2.0f, 4.0f, 12.0f, 4.0f, useSepLeftLeg ? 16 : 0, useSepLeftLeg ? 48 : 16);
	if (useSepLeftLeg) {
		drawBox3DUV(-2.25f, -12.25f, -2.25f, 4.5f, 12.5f, 4.5f, 0, 48, 4, 12, 4, texW, texH);
	}
	glPopMatrix();

	// Torso (x: -4..4, y: 12..24, z: -2..2)
	drawSteveBox(-4.0f, 12.0f, -2.0f, 8.0f, 12.0f, 4.0f, 16, 16);
	if (modern64) {
		drawBox3DUV(-4.25f, 11.75f, -2.25f, 8.5f, 12.5f, 4.5f, 16, 32, 8, 12, 4, texW, texH);
	}

	const int armIW = useSlim ? 3 : 4;
	const float armW = static_cast<float>(armIW);
	const float armHalf = armW * 0.5f;
	const float armPivotX = 4.0f + armHalf;

	// Right Arm (pivot at shoulder y = 22)
	glPushMatrix();
	glTranslatef(-armPivotX, 22.0f, 0.0f);
	glRotatef(-armSplayZ, 0.0f, 0.0f, 1.0f);
	glRotatef(-armStanceX + armBreathX, 1.0f, 0.0f, 0.0f);
	drawBox3DUV(-armHalf, -10.0f, -2.0f, armW, 12.0f, 4.0f, 40, 16, armIW, 12, 4, texW, texH);
	if (modern64) {
		drawBox3DUV(-armHalf - 0.25f, -10.25f, -2.25f, armW + 0.5f, 12.5f, 4.5f, 40, 32, armIW, 12, 4, texW, texH);
	}
	glPopMatrix();

	// Left Arm (pivot at shoulder y = 22)
	glPushMatrix();
	glTranslatef(armPivotX, 22.0f, 0.0f);
	glRotatef(armSplayZ, 0.0f, 0.0f, 1.0f);
	glRotatef(armStanceX - armBreathX, 1.0f, 0.0f, 0.0f);
	const bool useSepLeftArm = modern64 && !traits.mirrorLeftArm;
	drawBox3DUV(-armHalf, -10.0f, -2.0f, armW, 12.0f, 4.0f, useSepLeftArm ? 32 : 40, useSepLeftArm ? 48 : 16, armIW, 12, 4, texW, texH);
	if (useSepLeftArm) {
		drawBox3DUV(-armHalf - 0.25f, -10.25f, -2.25f, armW + 0.5f, 12.5f, 4.5f, 48, 48, armIW, 12, 4, texW, texH);
	}
	glPopMatrix();

	// Head (x: -4..4, y: 24..32, z: -4..4) + outer hat layer + 3D Helmet
	glPushMatrix();
	glTranslatef(0.0f, 24.0f, 0.0f);
	glRotatef(-headYaw, 0.0f, 1.0f, 0.0f);
	glRotatef(-headPitch, 1.0f, 0.0f, 0.0f);
	drawSteveBox(-4.0f, 0.0f, -4.0f, 8.0f, 8.0f, 8.0f, 0, 0);
	if (!traits.hideHatOverlay) {
		drawBox3DUV(-4.3f, -0.3f, -4.3f, 8.6f, 8.6f, 8.6f, 32, 0, 8, 8, 8, texW, texH);
	}

	if (showArmor && mCtx && mCtx->armorSlots.size() >= 1) {
		float t[3] = { 1.0f, 1.0f, 1.0f };
		std::string helmPath = getArmorTexAndTint(mCtx->armorSlots[0], false, t);
		if (!helmPath.empty()) {
			GuiTextureInfo aTex = load1021Texture(helmPath);
			if (aTex.id != 0) {
				glBindTexture(GL_TEXTURE_2D, aTex.id);
				drawBox3DUV(-4.6f, -0.6f, -4.6f, 9.2f, 9.2f, 9.2f, 0, 0, 8, 8, 8,
				            static_cast<float>(aTex.width), static_cast<float>(aTex.height), t[0], t[1], t[2]);
			}
		}
	}
	glPopMatrix();

	// 3D Body Armor (Chestplate, Leggings, Boots)
	if (showArmor && mCtx && mCtx->armorSlots.size() >= 4) {
		// Chestplate (slot 1)
		{
			float t[3] = { 1.0f, 1.0f, 1.0f };
			std::string path = getArmorTexAndTint(mCtx->armorSlots[1], false, t);
			if (!path.empty()) {
				GuiTextureInfo aTex = load1021Texture(path);
				if (aTex.id != 0) {
					float aw = static_cast<float>(aTex.width), ah = static_cast<float>(aTex.height);
					glBindTexture(GL_TEXTURE_2D, aTex.id);
					drawBox3DUV(-4.6f, 11.4f, -2.6f, 9.2f, 13.2f, 5.2f, 16, 16, 8, 12, 4, aw, ah, t[0], t[1], t[2]);
					glPushMatrix();
					glTranslatef(-6.0f, 22.0f, 0.0f);
					glRotatef(-armSplayZ, 0.0f, 0.0f, 1.0f);
					glRotatef(-armStanceX + armBreathX, 1.0f, 0.0f, 0.0f);
					drawBox3DUV(-2.6f, -10.6f, -2.6f, 5.2f, 13.2f, 5.2f, 40, 16, 4, 12, 4, aw, ah, t[0], t[1], t[2]);
					glPopMatrix();
					glPushMatrix();
					glTranslatef(6.0f, 22.0f, 0.0f);
					glRotatef(armSplayZ, 0.0f, 0.0f, 1.0f);
					glRotatef(armStanceX - armBreathX, 1.0f, 0.0f, 0.0f);
					drawBox3DUV(-2.6f, -10.6f, -2.6f, 5.2f, 13.2f, 5.2f, 40, 16, 4, 12, 4, aw, ah, t[0], t[1], t[2]);
					glPopMatrix();
				}
			}
		}
		// Leggings (slot 2, layer 2)
		{
			float t[3] = { 1.0f, 1.0f, 1.0f };
			std::string path = getArmorTexAndTint(mCtx->armorSlots[2], true, t);
			if (!path.empty()) {
				GuiTextureInfo aTex = load1021Texture(path);
				if (aTex.id != 0) {
					float aw = static_cast<float>(aTex.width), ah = static_cast<float>(aTex.height);
					glBindTexture(GL_TEXTURE_2D, aTex.id);
					drawBox3DUV(-4.35f, 11.65f, -2.35f, 8.7f, 12.7f, 4.7f, 16, 16, 8, 12, 4, aw, ah, t[0], t[1], t[2]);
					glPushMatrix();
					glTranslatef(-2.0f, 12.0f, 0.0f);
					glRotatef(legStanceX, 1.0f, 0.0f, 0.0f);
					drawBox3DUV(-2.35f, -12.35f, -2.35f, 4.7f, 12.7f, 4.7f, 0, 16, 4, 12, 4, aw, ah, t[0], t[1], t[2]);
					glPopMatrix();
					glPushMatrix();
					glTranslatef(2.0f, 12.0f, 0.0f);
					glRotatef(-legStanceX, 1.0f, 0.0f, 0.0f);
					drawBox3DUV(-2.35f, -12.35f, -2.35f, 4.7f, 12.7f, 4.7f, 0, 16, 4, 12, 4, aw, ah, t[0], t[1], t[2]);
					glPopMatrix();
				}
			}
		}
		// Boots (slot 3, layer 1)
		{
			float t[3] = { 1.0f, 1.0f, 1.0f };
			std::string path = getArmorTexAndTint(mCtx->armorSlots[3], false, t);
			if (!path.empty()) {
				GuiTextureInfo aTex = load1021Texture(path);
				if (aTex.id != 0) {
					float aw = static_cast<float>(aTex.width), ah = static_cast<float>(aTex.height);
					glBindTexture(GL_TEXTURE_2D, aTex.id);
					glPushMatrix();
					glTranslatef(-2.0f, 12.0f, 0.0f);
					glRotatef(legStanceX, 1.0f, 0.0f, 0.0f);
					drawBox3DUV(-2.6f, -12.5f, -2.6f, 5.2f, 13.0f, 5.2f, 0, 16, 4, 12, 4, aw, ah, t[0], t[1], t[2]);
					glPopMatrix();
					glPushMatrix();
					glTranslatef(2.0f, 12.0f, 0.0f);
					glRotatef(-legStanceX, 1.0f, 0.0f, 0.0f);
					drawBox3DUV(-2.6f, -12.5f, -2.6f, 5.2f, 13.0f, 5.2f, 0, 16, 4, 12, 4, aw, ah, t[0], t[1], t[2]);
					glPopMatrix();
				}
			}
		}
	}

	// 3D Cape on back (exact MCPE 1.0.2.1 geometry.cape + PlayerRenderer::renderGui 0x012362d2):
	// Pivot at shoulders back (0, 24, -2.25), rotated 180° Y so front face points backward, tilted -6° X.
	// Skipped only when wearing Elytra in chestplate slot.
	{
		std::string resolvedCape = capeTexPath;
		if (resolvedCape == "__OPTIONS__") {
			resolvedCape = (mCtx && mCtx->options) ? mCtx->options->selectedCapeTexture : std::string();
		}
		bool wearingElytra = showArmor && mCtx && mCtx->armorSlots.size() >= 2 && ArmorItem::isElytra(mCtx->armorSlots[1]);
		bool wearingChest = showArmor && mCtx && mCtx->armorSlots.size() >= 2 &&
		                    !mCtx->armorSlots[1].isNull() && mCtx->armorSlots[1].getStackSize() > 0 && !wearingElytra;
		if (!resolvedCape.empty() && !wearingElytra) {
			GuiTextureInfo capeTex = load1021Texture(resolvedCape);
			if (capeTex.id != 0 && capeTex.width > 0 && capeTex.height > 0) {
				glBindTexture(GL_TEXTURE_2D, capeTex.id);
				glPushMatrix();
				glTranslatef(0.0f, 24.0f, wearingChest ? -2.65f : -2.25f);
				glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
				glRotatef(-6.0f, 1.0f, 0.0f, 0.0f);
				const float aspect = static_cast<float>(capeTex.width) / static_cast<float>(capeTex.height);
				if (aspect >= 1.5f) {
					// Standard 64x32 (or HD 2:1) Minecraft/MCPE cape atlas: box 10x16x1 at UV (0, 0)
					drawBox3DUV(-5.0f, -16.0f, 0.0f, 10.0f, 16.0f, 1.0f, 0, 0, 10, 16, 1, 64.0f, 32.0f);
				} else {
					// Portrait / raw custom cape image fallback: map full image onto front & back faces
					drawBox3DUV(-5.0f, -16.0f, 0.0f, 10.0f, 16.0f, 1.0f, 0, 0, capeTex.width, capeTex.height, 0,
					            static_cast<float>(capeTex.width), static_cast<float>(capeTex.height));
				}
				glPopMatrix();
			}
		}
	}

	glPopMatrix();

	// Restore clean 2D GUI GL state
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void MinecraftUIRenderContext::renderLiveHorse(const UIRect& rect, int /*mouseX*/, int /*mouseY*/) const {
	float cx = rect.x + rect.w * 0.5f;
	float cy = rect.y + rect.h * 0.58f;
	// Clean horse silhouette inside horse screen preview box
	drawRectFilled(cx - 12.0f, cy - 6.0f, 22.0f, 10.0f, 0.52f, 0.34f, 0.20f, 1.0f);
	drawRectFilled(cx + 6.0f, cy - 16.0f, 7.0f, 12.0f, 0.48f, 0.31f, 0.18f, 1.0f);
	drawRectFilled(cx + 9.0f, cy - 18.0f, 8.0f, 6.0f, 0.56f, 0.38f, 0.23f, 1.0f);
	drawRectFilled(cx - 11.0f, cy + 4.0f, 4.0f, 10.0f, 0.40f, 0.25f, 0.14f, 1.0f);
	drawRectFilled(cx + 5.0f, cy + 4.0f, 4.0f, 10.0f, 0.40f, 0.25f, 0.14f, 1.0f);
}

void MinecraftUIRenderContext::renderEnchantingBook(const UIRect& rect, float timeSec) const {
	float bob = std::sin(timeSec * 3.0f) * 2.0f;
	float cx = rect.x + rect.w * 0.5f;
	float cy = rect.y + rect.h * 0.5f + bob;
	drawRectFilled(cx - 13.0f, cy - 7.0f, 26.0f, 14.0f, 0.48f, 0.08f, 0.12f, 1.0f);
	drawRectFilled(cx - 11.0f, cy - 6.0f, 10.0f, 12.0f, 0.92f, 0.89f, 0.78f, 1.0f);
	drawRectFilled(cx + 1.0f, cy - 6.0f, 10.0f, 12.0f, 0.88f, 0.84f, 0.72f, 1.0f);
	drawBorder(cx - 13.0f, cy - 7.0f, 26.0f, 14.0f, 1.0f, 0.85f, 0.68f, 0.20f, 1.0f);
}

void MinecraftUIRenderContext::renderProgressBar(const UIRect& rect, float progress, float r, float g, float b, float a) const {
	float p = std::max(0.0f, std::min(1.0f, progress));
	drawRectFilled(rect.x, rect.y, rect.w, rect.h, 0.0f, 0.0f, 0.0f, 0.75f * a);
	drawRectFilled(rect.x, rect.y, rect.w * p, rect.h, r, g, b, a);
}

void MinecraftUIRenderContext::renderNameTag(const UIRect& rect, const std::string& name) const {
	if (!mFont || name.empty()) return;
	// Exact MCPE 1.0.2.1 NameTagRenderer::render (0x00e2d6c0):
	// cx = pos.x + size.x * 0.5f, cy = pos.y + size.y * 0.5f
	// halfW = getLineLength * 0.5f, halfH = getTextHeight * 0.5f (4.0f for 8px font)
	// backdrop = [cx - halfW - 1, cy - halfH - 1, cx + halfW, cy + halfH], Color(0,0,0,0.25f)
	// text = Font::draw(name, x0 + 1, y0 + 1, 0xFFFFFFFF, false) (no shadow)
	std::string cpText = I18n::utf8ToCp437(name);
	float tw = static_cast<float>(mFont->width(cpText));
	float halfW = tw * 0.5f;
	float halfH = 4.0f;
	float cx = rect.x + rect.w * 0.5f;
	float cy = rect.y + rect.h * 0.5f;
	float x0 = cx - halfW - 1.0f;
	float y0 = cy - halfH - 1.0f;
	float bw = tw + 1.0f;
	float bh = halfH * 2.0f + 1.0f; // 9px
	drawRectFilled(x0, y0, bw, bh, 0.0f, 0.0f, 0.0f, 0.25f);
	mFont->draw(cpText, x0 + 1.0f, y0 + 1.0f, 0xFFFFFFFF, false);
}

void MinecraftUIRenderContext::renderVignette() const {
	// Subtle dark border vignette
	drawGradient(0.0f, 0.0f, static_cast<float>(mGuiW), 24.0f, 0x30000000, 0x00000000);
	drawGradient(0.0f, static_cast<float>(mGuiH - 24), static_cast<float>(mGuiW), 24.0f, 0x00000000, 0x30000000);
}

} // namespace ui1021
